// SPDX-License-Identifier: Apache-2.0
#include "analysis_store.h"
#include "analysis_crypto.h"
#include "record_names.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#ifdef ESP_PLATFORM
#include "esp_log.h"
#endif
static int io_error(const char *operation, int line) {
#ifdef ESP_PLATFORM
    ESP_LOGE("analysis", "%s:%d filesystem error %d", operation, line, errno);
#else
    (void)operation; (void)line;
#endif
    return AS_IO;
}

// All disk control records are explicitly encoded little endian and SHA-256
// sealed. They are distinct from the public ZIP/JSON format, which the firmware
// never decompresses.
enum { R_NAME = 0, R_ID = 40, R_SIZE = 56, R_HASH = 60, R_DELETED = 92, R_LEN = 96 };
enum {
    T_NAME = 0,
    T_VOLUME = 40,
    T_ID = 56,
    T_BASE = 72,
    T_TX = 88,
    T_SIZE = 104,
    T_HASH = 108,
    T_OFFSET = 140,
    T_PREFIX = 144,
    T_SEQ = 176,
    T_REV = 180,
    T_DOC = 184,
    T_COUNT = 200,
    T_REFS = 204,
    T_LEN = 204 + 8 * 92
};
typedef struct {
    uint8_t record[16], owner[16], fingerprint[32];
    uint64_t until;
} lease_t;
static lease_t leases[8];
static uint64_t monotonic_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}
static char root[160];
static const uint8_t primary_doc[16];
static analysis_hooks_t hooks;
static FILE *upload;
static uint8_t active[T_LEN];
static uint32_t received;
static as_sha running_hash;
static bool hashing;
static uint8_t fragments[ANALYSIS_REQUEST_MAX];
static uint16_t fragment_id, fragment_total, fragment_used;

static uint32_t u32(const uint8_t *p) {
    return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void put32(uint8_t *p, uint32_t n) {
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(n >> (8 * i));
}
static bool stopped(void) { return hooks.stop && hooks.stop(); }
static void hex(char *out, const uint8_t *p, size_t n) {
    static const char h[] = "0123456789abcdef";
    for (size_t i = 0; i < n; i++) {
        out[2 * i] = h[p[i] >> 4];
        out[2 * i + 1] = h[p[i] & 15];
    }
    out[2 * n] = 0;
}
static bool zero(const uint8_t *p, size_t n) {
    uint8_t v = 0;
    while (n--)
        v |= *p++;
    return v == 0;
}
static bool exists(const char *p) {
    struct stat s;
    return stat(p, &s) == 0;
}
static int mkdir_ok(const char *p) { return mkdir(p, 0700) == 0 || errno == EEXIST ? 0 : io_error(__func__, __LINE__); }
static void path(char *p, const char *dir, const uint8_t *id, size_t n, const char *suffix) {
    char key[65];
    hex(key, id, n);
    snprintf(p, 256, "%s/LX/%s/%s%s", root, dir, key, suffix);
}
static void source_path(char *p, const char *name) { snprintf(p, 256, "%s/%s", root, name); }
static bool valid_name(const uint8_t *p) {
    return memchr(p, 0, 40) != NULL && card_file_number((const char *)p) >= 0;
}

static int sealed_read(const char *p, uint8_t *out, size_t n) {
    FILE *f = fopen(p, "rb");
    if (!f)
        return errno == ENOENT ? AS_MISSING : io_error(__func__, __LINE__);
    uint8_t actual[32], expected[32];
    bool ok = fread(out, 1, n, f) == n && fread(actual, 1, 32, f) == 32 && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    as_hash(out, n, expected);
    return ok && !memcmp(actual, expected, 32) ? 0 : AS_CORRUPT;
}
static int sealed_write(const char *p, const uint8_t *data, size_t n, bool exclusive) {
    int fd = open(p, O_WRONLY | O_CREAT | (exclusive ? O_EXCL : O_TRUNC), 0600);
    if (fd < 0)
        return io_error(__func__, __LINE__);
    FILE *f = fdopen(fd, "wb");
    if (!f) {
        close(fd);
        return io_error(__func__, __LINE__);
    }
    uint8_t hash[32];
    as_hash(data, n, hash);
    bool ok =
        fwrite(data, 1, n, f) == n && fwrite(hash, 1, 32, f) == 32 && fflush(f) == 0 && fsync(fd) == 0;
    if (fclose(f) != 0)
        ok = false;
    return ok ? 0 : io_error(__func__, __LINE__);
}
static int file_hash(const char *p, uint32_t length, bool exact, uint8_t *out) {
    FILE *f = fopen(p, "rb");
    if (!f)
        return AS_MISSING;
    as_sha s;
    as_start(&s);
    uint8_t buf[2048];
    uint32_t done = 0;
    int err = 0;
    while (done < length) {
        if (stopped()) {
            err = AS_STOPPED;
            break;
        }
        size_t n = length - done;
        if (n > sizeof(buf))
            n = sizeof(buf);
        if (fread(buf, 1, n, f) != n) {
            err = AS_CORRUPT;
            break;
        }
        as_update(&s, buf, n);
        done += (uint32_t)n;
    }
    if (exact && !err && (fgetc(f) != EOF || ferror(f)))
        err = AS_CORRUPT;
    as_end(&s, out);
    fclose(f);
    return err;
}
int analysis_existing_volume(uint8_t id[16]) {
    if (!id) return AS_FORMAT;
    char p[256];
    uint8_t other[16];
    snprintf(p, sizeof p, "%s/LX/storage.a", root);
    int ea = sealed_read(p, id, 16);
    snprintf(p, sizeof p, "%s/LX/storage.b", root);
    int eb = sealed_read(p, other, 16);
    if (ea && eb) return ea == AS_MISSING && eb == AS_MISSING ? AS_MISSING : AS_CORRUPT;
    if (!ea && !eb && memcmp(id, other, 16)) return AS_CORRUPT;
    if (ea) memcpy(id, other, 16);
    return zero(id, 16) ? AS_CORRUPT : 0;
}
static int volume(uint8_t *id) {
    char dir[256], a[256], b[256];
    snprintf(dir, sizeof(dir), "%s/LX", root);
    bool old = exists(dir);
    if (mkdir_ok(dir))
        return io_error(__func__, __LINE__);
    snprintf(a, sizeof(a), "%s/LX/storage.a", root);
    snprintf(b, sizeof(b), "%s/LX/storage.b", root);
    int ea = sealed_read(a, id, 16), eb;
    uint8_t other[16];
    eb = sealed_read(b, other, 16);
    if (!ea && !eb && memcmp(id, other, 16))
        return AS_CORRUPT;
    if (ea && !eb)
        memcpy(id, other, 16);
    if (ea && eb) {
        // A partially initialized empty directory is repairable only when no
        // identity was ever written. Existing identity bytes are never replaced
        // with a different ID.
        if (old && (exists(a) || exists(b)))
            return AS_CORRUPT;
        const char *dirs[] = {"records", "analysis", "staging"};
        for (size_t i = 0; i < 3; i++) {
            snprintf(dir, sizeof(dir), "%s/LX/%s", root, dirs[i]);
            if (exists(dir))
                return AS_CORRUPT;
        }
        as_random(id, 16);
    }
    if (ea && sealed_write(a, id, 16, false))
        return io_error(__func__, __LINE__);
    if (eb && sealed_write(b, id, 16, false))
        return io_error(__func__, __LINE__);
    const char *dirs[] = {"records", "analysis", "staging"};
    for (size_t i = 0; i < 3; i++) {
        snprintf(dir, sizeof(dir), "%s/LX/%s", root, dirs[i]);
        if (mkdir_ok(dir))
            return io_error(__func__, __LINE__);
    }
    return 0;
}
static void ref_paths(const char *name, char *a, char *b) {
    uint8_t key[32];
    as_hash(name, strlen(name), key);
    path(a, "records", key, 32, ".a");
    path(b, "records", key, 32, ".b");
}
// Capture provenance is written before the first frame. Its stable record ID therefore
// survives a reconnect or a crash before the file is finalized.
#define P_LEN 56
static void capture_paths(const char *name, char *a, char *b) {
    uint8_t key[32];
    as_hash(name, strlen(name), key);
    path(a, "records", key, 32, ".live.a");
    path(b, "records", key, 32, ".live.b");
}
static int capture_read(const char *name, uint8_t *p) {
    char a[256], b[256];
    capture_paths(name, a, b);
    uint8_t other[P_LEN];
    int ea = sealed_read(a, p, P_LEN), eb = sealed_read(b, other, P_LEN);
    if (ea && eb)
        return ea == AS_MISSING && eb == AS_MISSING ? AS_MISSING : AS_CORRUPT;
    if (ea || (!eb && u32(other + 48) > u32(p + 48)))
        memcpy(p, other, P_LEN);
    return 0;
}
int analysis_capture_available(const char *name) {
    if (!name || strlen(name)>=ANALYSIS_NAME_SIZE || card_file_number(name)<1) return AS_FORMAT;
    char paths[4][256];
    capture_paths(name,paths[0],paths[1]);
    ref_paths(name,paths[2],paths[3]);
    for (unsigned i=0;i<4;i++) {
        struct stat st;
        if (!stat(paths[i],&st)) return AS_CONFLICT;
        if (errno!=ENOENT) return AS_IO;
    }
    return 0;
}
int analysis_capture_matches(const char *name,const uint8_t capture[16]) {
    if (!name || !capture || strlen(name)>=ANALYSIS_NAME_SIZE || card_file_number(name)<1)
        return AS_FORMAT;
    uint8_t entry[P_LEN];
    int e=capture_read(name,entry);
    if (e) return e;
    return !memcmp(entry+16,capture,16)?0:AS_CONFLICT;
}
int analysis_capture_start(const char *name, const uint8_t *capture) {
    uint8_t v[16];
    int e = volume(v);
    if (e)
        return e;
    char a[256], b[256];
    capture_paths(name, a, b);
    if (exists(a) || exists(b))
        return AS_CONFLICT;
    uint8_t p[P_LEN] = {0};
    as_random(p, 16);
    memcpy(p + 16, capture, 16);
    if (sealed_write(a, p, P_LEN, true) || sealed_write(b, p, P_LEN, true))
        return io_error(__func__, __LINE__);
    return 0;
}
// The recording was thrown away before it was finished (the switch was only flicked): what was
// noted about it at its start goes too, so that the name stands for nothing.
int analysis_capture_abandon(const char *name) {
    char a[256], b[256];
    capture_paths(name, a, b);
    int e = 0;
    if (unlink(a) && errno != ENOENT)
        e = AS_IO;
    if (unlink(b) && errno != ENOENT)
        e = AS_IO;
    return e;
}
int analysis_capture_finish(const char *name, uint32_t bytes, const uint8_t *hash, uint32_t first,
                            uint32_t until, uint32_t frames, bool whole) {
    uint8_t p[P_LEN];
    int e = capture_read(name, p);
    if (e)
        return e;
    put32(p + 32, first);
    put32(p + 36, until);
    put32(p + 40, frames);
    put32(p + 44, whole && until - first == frames ? 1 : 0);
    put32(p + 48, 1);
    char a[256], b[256];
    capture_paths(name, a, b);
    if (sealed_write(a, p, P_LEN, false) || sealed_write(b, p, P_LEN, false))
        return io_error(__func__, __LINE__);
    if (whole && hash && bytes) {
        uint8_t r[R_LEN] = {0};
        strncpy((char *)r, name, 39);
        memcpy(r + R_ID, p, 16);
        put32(r + R_SIZE, bytes);
        memcpy(r + R_HASH, hash, 32);
        ref_paths(name, a, b);
        if (sealed_write(a, r, R_LEN, true) || sealed_write(b, r, R_LEN, true))
            return io_error(__func__, __LINE__);
    }
    return 0;
}
static int lookup_record(const char *name, uint8_t *r, bool existing) {
    char a[256], b[256], p[256];
    ref_paths(name, a, b);
    source_path(p, name);
    struct stat st;
    if (stat(p, &st) != 0 || !S_ISREG(st.st_mode))
        return AS_DELETED;
    if (st.st_size <= 0 || (uint64_t)st.st_size > UINT32_MAX)
        return AS_LIMIT;
    uint8_t other[R_LEN];
    int ea = sealed_read(a, r, R_LEN), eb = sealed_read(b, other, R_LEN);
    if (ea && !eb)
        memcpy(r, other, R_LEN);
    if (!ea && !eb && memcmp(r, other, R_LEN)) {
        // Tombstones are monotonic: a power cut between their two writes still
        // deletes.
        if (!memcmp(r, other, R_DELETED) && other[R_DELETED])
            memcpy(r, other, R_LEN);
        else if (memcmp(r, other, R_DELETED))
            return AS_CORRUPT;
    }
    if (!ea || !eb) {
        if (!memchr(r, 0, ANALYSIS_NAME_SIZE) || strcmp((char *)r, name) || u32(r + R_SIZE) != (uint32_t)st.st_size)
            return AS_CORRUPT;
        if (r[R_DELETED])
            return AS_DELETED;
        if (existing) return 0;
        if (ea && sealed_write(a, r, R_LEN, false))
            return io_error(__func__, __LINE__);
        if (eb && sealed_write(b, r, R_LEN, false))
            return io_error(__func__, __LINE__);
        return 0;
    }
    if (ea != AS_MISSING || eb != AS_MISSING)
        return AS_CORRUPT;
    memset(r, 0, R_LEN);
    strcpy((char *)r, name);
    uint8_t provenance[P_LEN];
    int provenance_error = capture_read(name, provenance);
    if (!provenance_error)
        memcpy(r + R_ID, provenance, 16);
    else if (!existing && provenance_error == AS_MISSING)
        as_random(r + R_ID, 16);
    else
        return provenance_error;
    put32(r + R_SIZE, (uint32_t)st.st_size);
    // A recovered partial has sealed provenance but may not have a reference.
    // A missing reference for a complete recording is damage, never a new ID.
    if (existing && (!u32(provenance + 48) || u32(provenance + 44))) return AS_CORRUPT;
    int err = file_hash(p, (uint32_t)st.st_size, true, r + R_HASH);
    if (existing) return err;
    if (err)
        return err;
    if (sealed_write(a, r, R_LEN, true) || sealed_write(b, r, R_LEN, true))
        return io_error(__func__, __LINE__);
    return 0;
}
static int record(const char *name, uint8_t *r) { return lookup_record(name, r, false); }
int analysis_existing_record(const char *name, uint8_t id[16], uint8_t hash[32],
                             uint32_t *bytes, uint8_t source[32]) {
    if (!name || !id || !hash || !bytes || !source || strlen(name)>=ANALYSIS_NAME_SIZE ||
        card_file_number(name)<1) return AS_FORMAT;
    uint8_t r[R_LEN], p[P_LEN];
    int e = lookup_record(name, r, true);
    if (e) return e;
    e = capture_read(name, p);
    if (e) return e;
    if (!u32(p + 48) || !u32(p + 40) || memcmp(r + R_ID, p, 16) ||
        zero(p, 16) || zero(p + 16, 16)) return AS_CORRUPT;
    memcpy(id, p, 16);
    memcpy(hash, r + R_HASH, 32);
    *bytes = u32(r + R_SIZE);
    memcpy(source, p + 16, 32);
    return 0;
}
static void bundle_dir(char *p, const uint8_t *id) { path(p, "analysis", id, 16, ""); }
static void bundle_path(char *p, const uint8_t *t, const char *suffix) {
    char dir[256], tx[33];
    bundle_dir(dir, t + T_ID);
    hex(tx, t + T_TX, 16);
    snprintf(p, 256, "%.210s/%s%s", dir, tx, suffix);
}
static int valid_bundle(const uint8_t *t) {
    if (!u32(t + T_SIZE) || u32(t + T_SIZE) > ANALYSIS_BUNDLE_MAX)
        return AS_CORRUPT;
    char p[256];
    uint8_t hash[32];
    bundle_path(p, t, ".zip");
    int e = file_hash(p, u32(t + T_SIZE), true, hash);
    return e ? e : memcmp(hash, t + T_HASH, 32) ? AS_CORRUPT : 0;
}
static int head(const uint8_t *r, const uint8_t *doc, uint8_t *best) {
    memset(best, 0, T_LEN);
    char dir[256];
    bundle_dir(dir, r + R_ID);
    DIR *d = opendir(dir);
    if (!d)
        return errno == ENOENT ? 0 : io_error(__func__, __LINE__);
    struct dirent *ent;
    int err = 0;
    bool damaged = false;
    while ((ent = readdir(d))) {
        size_t n = strlen(ent->d_name);
        if (n != 39 || strcmp(ent->d_name + 32, ".commit"))
            continue;
        if (stopped()) {
            err = AS_STOPPED;
            break;
        }
        char p[256];
        snprintf(p, sizeof(p), "%.210s/%.40s", dir, ent->d_name);
        uint8_t t[T_LEN];
        int e = sealed_read(p, t, T_LEN);
        if (e || memcmp(t + T_ID, r + R_ID, 16) || !u32(t + T_REV)) {
            damaged = true;
            continue;
        }
        if (memcmp(t + T_DOC, doc, 16))
            continue;
        if (u32(t + T_REV) <= u32(best + T_REV))
            continue;
        e = valid_bundle(t);
        if (e == AS_STOPPED) {
            err = e;
            break;
        }
        if (e) {
            damaged = true;
            continue;
        }
        memcpy(best, t, T_LEN);
    }
    closedir(d);
    return err ? err : damaged && !u32(best + T_REV) ? AS_CORRUPT : 0;
}
static int references(const uint8_t *t) {
    unsigned count = u32(t + T_COUNT);
    if (count > 8)
        return AS_FORMAT;
    for (unsigned i = 0; i < count; i++) {
        const uint8_t *ref = t + T_REFS + 92 * i;
        if (!valid_name(ref))
            return AS_FORMAT;
        uint8_t r[R_LEN];
        int e = record((const char *)ref, r);
        if (e)
            return e;
        if (memcmp(ref + 40, r + R_ID, 16) || memcmp(ref + 56, r + R_SIZE, 36))
            return AS_CORRUPT;
    }
    return 0;
}
// A bounded index rebuilt from immutable commit records. It is never the authority.
static int documents(const uint8_t *r, uint8_t ids[32][16], unsigned *count) {
    char dir[256], p[256];
    bundle_dir(dir, r + R_ID);
    DIR *d = opendir(dir);
    *count = 0;
    if (!d)
        return errno == ENOENT ? 0 : io_error(__func__, __LINE__);
    struct dirent *ent;
    int err = 0;
    while ((ent = readdir(d))) {
        if (stopped()) {
            err = AS_STOPPED;
            break;
        }
        if (strlen(ent->d_name) != 39 || strcmp(ent->d_name + 32, ".commit"))
            continue;
        snprintf(p, sizeof(p), "%.210s/%.39s", dir, ent->d_name);
        uint8_t t[T_LEN];
        if (sealed_read(p, t, T_LEN) || memcmp(t + T_ID, r + R_ID, 16))
            continue;
        bool found = false;
        for (unsigned i = 0; i < *count; i++)
            if (!memcmp(ids[i], t + T_DOC, 16))
                found = true;
        if (found)
            continue;
        if (*count == 32) {
            err = AS_LIMIT;
            break;
        }
        memcpy(ids[(*count)++], t + T_DOC, 16);
    }
    closedir(d);
    return err;
}
static void pack_head(uint8_t *out, const uint8_t *v, const uint8_t *r, const uint8_t *h) {
    memcpy(out, v, 16);
    memcpy(out + 16, r + R_ID, 16);
    memcpy(out + 32, r + R_SIZE, 36);
    memcpy(out + 68, h + T_TX, 16);
    memcpy(out + 84, h + T_REV, 4);
    memcpy(out + 88, h + T_SIZE, 4);
    memcpy(out + 92, h + T_HASH, 32);
}
static int checkpoint(void) {
    if (!upload)
        return 0;
    if (fflush(upload) || fsync(fileno(upload)))
        return io_error(__func__, __LINE__);
    uint8_t next[T_LEN];
    memcpy(next, active, T_LEN);
    put32(next + T_OFFSET, received);
    as_sha snapshot;
    as_clone(&snapshot, &running_hash);
    as_end(&snapshot, next + T_PREFIX);
    char p[256];
    int e;
    uint32_t seq = u32(active + T_SEQ) + 1;
    put32(next + T_SEQ, seq);
    path(p, "staging", active + T_TX, 16, seq & 1 ? ".a" : ".b");
    e = sealed_write(p, next, T_LEN, false);
    if (!e)
        memcpy(active, next, T_LEN);
    return e;
}
static int close_upload(bool persist) {
    int e = persist ? checkpoint() : 0;
    if (upload && fclose(upload) != 0 && !e)
        e = io_error(__func__, __LINE__);
    upload = NULL;
    if (hashing) {
        uint8_t unused[32];
        as_end(&running_hash, unused);
        hashing = false;
    }
    memset(active, 0, T_LEN);
    received = 0;
    return e;
}
int analysis_pause(void) { return close_upload(true); }
void analysis_init(const char *base, const analysis_hooks_t *h) {
    analysis_pause();
    snprintf(root, sizeof(root), "%s", base);
    memset(&hooks, 0, sizeof(hooks));
    if (h)
        hooks = *h;
}
static int resume(const uint8_t *tx, uint8_t *t) {
    char p[256];
    uint8_t a[T_LEN], b[T_LEN];
    path(p, "staging", tx, 16, ".a");
    int ea = sealed_read(p, a, T_LEN);
    path(p, "staging", tx, 16, ".b");
    int eb = sealed_read(p, b, T_LEN);
    if (ea && eb)
        return ea == AS_MISSING && eb == AS_MISSING ? AS_MISSING : AS_CORRUPT;
    // Try the newest checkpoint first, then its predecessor if media data was
    // torn.
    uint8_t *first = (!ea && (eb || u32(a + T_SEQ) >= u32(b + T_SEQ))) ? a : b;
    uint8_t *second = first == a ? b : a;
    int second_err = first == a ? eb : ea;
    path(p, "staging", tx, 16, ".zip");
    for (int i = 0; i < 2; i++) {
        uint8_t *candidate = i ? second : first;
        if (i && second_err)
            continue;
        if (memcmp(candidate + T_TX, tx, 16) || !valid_name(candidate) ||
            u32(candidate + T_OFFSET) > u32(candidate + T_SIZE))
            continue;
        uint8_t hash[32];
        int e = file_hash(p, u32(candidate + T_OFFSET), false, hash);
        if (e == AS_STOPPED)
            return e;
        if (!e && !memcmp(hash, candidate + T_PREFIX, 32)) {
            memcpy(t, candidate, T_LEN);
            return 0;
        }
        // A commit may have moved the complete ZIP before power was lost.
        if (!valid_bundle(candidate)) {
            memcpy(t, candidate, T_LEN);
            put32(t + T_OFFSET, u32(t + T_SIZE));
            return 0;
        }
    }
    return AS_CORRUPT;
}
static int open_upload(const uint8_t *tx) {
    if (upload && !memcmp(active + T_TX, tx, 16))
        return 0;
    int e = analysis_pause();
    if (e)
        return e;
    e = resume(tx, active);
    if (e)
        return e;
    uint8_t v[16];
    e = volume(v);
    if (e)
        return e;
    if (memcmp(v, active + T_VOLUME, 16))
        return AS_VOLUME;
    uint8_t r[R_LEN];
    e = record((char *)active, r);
    if (!e)
        e = references(active);
    if (e)
        return e;
    if (memcmp(r + R_ID, active + T_ID, 16))
        return AS_DELETED;
    char p[256];
    path(p, "staging", tx, 16, ".zip");
    upload = fopen(p, "r+b");
    if (!upload)
        return AS_MISSING;
    received = u32(active + T_OFFSET);
    if (ftruncate(fileno(upload), received)) {
        fclose(upload);
        upload = NULL;
        return io_error(__func__, __LINE__);
    }
    // ESP-IDF FatFs ftruncate leaves the underlying position at the truncation point;
    // POSIX hosts leave it unchanged. Rewind explicitly before rebuilding the prefix hash.
    if (fseek(upload, 0, SEEK_SET)) {
        close_upload(false);
        return io_error(__func__, __LINE__);
    }
    as_start(&running_hash);
    hashing = true;
    uint8_t block[2048];
    uint32_t pos = 0;
    while (pos < received) {
        size_t count = received - pos;
        if (count > sizeof(block))
            count = sizeof(block);
        bool cancel = stopped();
        if (cancel || fread(block, 1, count, upload) != count) {
            // The running hash is only a prefix of the durable offset. Never
            // checkpoint it.
            close_upload(false);
            return cancel ? AS_STOPPED : io_error(__func__, __LINE__);
        }
        as_update(&running_hash, block, count);
        pos += (uint32_t)count;
    }
    if (fseek(upload, (long)received, SEEK_SET)) {
        analysis_pause();
        return io_error(__func__, __LINE__);
    }
    return 0;
}
static int drop_stage(const uint8_t *tx) {
    char p[256];
    int e = 0;
    const char *suffix[] = {".zip", ".a", ".b"};
    for (unsigned i = 0; i < 3; i++) {
        path(p, "staging", tx, 16, suffix[i]);
        if (unlink(p) && errno != ENOENT)
            e = io_error(__func__, __LINE__);
    }
    return e;
}
static bool unhex_id(const char *name, uint8_t *id) {
    for (unsigned i = 0; i < 16; i++) {
        unsigned a, b;
        char x = name[i * 2], y = name[i * 2 + 1];
        if (x >= '0' && x <= '9')
            a = x - '0';
        else if (x >= 'a' && x <= 'f')
            a = x - 'a' + 10;
        else
            return false;
        if (y >= '0' && y <= '9')
            b = y - '0';
        else if (y >= 'a' && y <= 'f')
            b = y - 'a' + 10;
        else
            return false;
        id[i] = (uint8_t)((a << 4) | b);
    }
    return true;
}
// Eviction only discards uncommitted bytes. The phone retains its immutable
// outbox and BEGIN recreates an evicted transaction at offset zero. No
// correctness depends on mtime.
static int room_for_stage(void) {
    char dir[256], p[256];
    snprintf(dir, sizeof(dir), "%s/LX/staging", root);
    DIR *d = opendir(dir);
    if (!d)
        return io_error(__func__, __LINE__);
    unsigned count = 0;
    time_t oldest = 0;
    uint8_t victim[16] = {0};
    struct dirent *ent;
    while ((ent = readdir(d))) {
        if (stopped()) {
            closedir(d);
            return AS_STOPPED;
        }
        if (strlen(ent->d_name) != 36 || strcmp(ent->d_name + 32, ".zip"))
            continue;
        uint8_t tx[16];
        if (!unhex_id(ent->d_name, tx))
            continue;
        snprintf(p, sizeof(p), "%.210s/%.36s", dir, ent->d_name);
        struct stat st;
        if (stat(p, &st)) {
            closedir(d);
            return io_error(__func__, __LINE__);
        }
        if (!count || st.st_mtime <= oldest) {
            oldest = st.st_mtime;
            memcpy(victim, tx, 16);
        }
        count++;
    }
    closedir(d);
    return count >= 8 ? drop_stage(victim) : 0;
}
// Called only by the serialized card worker after a verified commit. A read
// uses the same worker; the client's complete read and complete upload are
// serialized as well.
static int prune(const uint8_t *r, const uint8_t *latest) {
    char dir[256], p[256];
    bundle_dir(dir, r + R_ID);
    DIR *d = opendir(dir);
    if (!d)
        return io_error(__func__, __LINE__);
    uint8_t previous[T_LEN] = {0};
    struct dirent *ent;
    while ((ent = readdir(d))) {
        if (stopped()) {
            closedir(d);
            return AS_STOPPED;
        }
        if (strlen(ent->d_name) != 39 || strcmp(ent->d_name + 32, ".commit"))
            continue;
        snprintf(p, sizeof(p), "%.210s/%.39s", dir, ent->d_name);
        uint8_t t[T_LEN];
        if (sealed_read(p, t, T_LEN) || memcmp(t + T_ID, r + R_ID, 16))
            continue;
        if (memcmp(t + T_DOC, latest + T_DOC, 16))
            continue;
        uint32_t rev = u32(t + T_REV);
        if (rev < u32(latest + T_REV) && rev > u32(previous + T_REV)) {
            int e = valid_bundle(t);
            if (e == AS_STOPPED) {
                closedir(d);
                return e;
            }
            if (!e)
                memcpy(previous, t, T_LEN);
        }
    }
    rewinddir(d);
    while ((ent = readdir(d))) {
        if (stopped()) {
            closedir(d);
            return AS_STOPPED;
        }
        if (strlen(ent->d_name) != 39 || strcmp(ent->d_name + 32, ".commit"))
            continue;
        snprintf(p, sizeof(p), "%.210s/%.39s", dir, ent->d_name);
        uint8_t t[T_LEN];
        if (sealed_read(p, t, T_LEN))
            continue;
        if (memcmp(t + T_DOC, latest + T_DOC, 16) || !memcmp(t + T_TX, latest + T_TX, 16) ||
            !memcmp(t + T_TX, previous + T_TX, 16))
            continue;
        if (unlink(p) && errno != ENOENT) {
            closedir(d);
            return io_error(__func__, __LINE__);
        }
        bundle_path(p, t, ".zip");
        if (unlink(p) && errno != ENOENT) {
            closedir(d);
            return io_error(__func__, __LINE__);
        }
        int e = drop_stage(t + T_TX);
        if (e) {
            closedir(d);
            return e;
        }
    }
    closedir(d);
    return 0;
}
static bool refers_to(const uint8_t *t, const uint8_t *id) {
    if (!memcmp(t + T_ID, id, 16))
        return true;
    unsigned count = u32(t + T_COUNT);
    if (count > 8)
        return false;
    for (unsigned i = 0; i < count; i++)
        if (!memcmp(t + T_REFS + i * 92 + 40, id, 16))
            return true;
    return false;
}
// Full scans rebuild a related-document index without making it a second source of truth.
// At most 64 distinct related documents are returned (11.5 KiB on the wire).
static int related(const uint8_t *id, uint8_t entries[64][72], unsigned *count, bool remove) {
    char rootdir[256];
    snprintf(rootdir, sizeof(rootdir), "%s/LX/analysis", root);
    DIR *rootlist = opendir(rootdir);
    if (!rootlist)
        return io_error(__func__, __LINE__);
    struct dirent *folder;
    int err = 0;
    *count = 0;
    while (!err && (folder = readdir(rootlist))) {
        if (strlen(folder->d_name) != 32)
            continue;
        char dir[256];
        snprintf(dir, sizeof(dir), "%.200s/%.32s", rootdir, folder->d_name);
        DIR *list = opendir(dir);
        if (!list) {
            err = io_error(__func__, __LINE__);
            break;
        }
        struct dirent *entry;
        while ((entry = readdir(list))) {
            if (stopped()) {
                err = AS_STOPPED;
                break;
            }
            if (strlen(entry->d_name) != 39 || strcmp(entry->d_name + 32, ".commit"))
                continue;
            char p[256];
            snprintf(p, sizeof(p), "%.210s/%.39s", dir, entry->d_name);
            uint8_t t[T_LEN];
            if (sealed_read(p, t, T_LEN) || !refers_to(t, id))
                continue;
            if (remove) {
                if (unlink(p) && errno != ENOENT) {
                    err = io_error(__func__, __LINE__);
                    break;
                }
                bundle_path(p, t, ".zip");
                if (unlink(p) && errno != ENOENT) {
                    err = io_error(__func__, __LINE__);
                    break;
                }
                err = drop_stage(t + T_TX);
                if (err)
                    break;
                continue;
            }
            int e = references(t);
            if (e == AS_DELETED)
                continue;
            if (e) {
                err = e;
                break;
            }
            bool seen = false;
            for (unsigned i = 0; i < *count; i++)
                if (!memcmp(entries[i] + 40, t + T_DOC, 16) && !memcmp(entries[i] + 56, t + T_ID, 16))
                    seen = true;
            if (seen)
                continue;
            if (*count == 64) {
                err = AS_LIMIT;
                break;
            }
            memcpy(entries[*count], t, 40);
            memcpy(entries[*count] + 40, t + T_DOC, 16);
            memcpy(entries[*count] + 56, t + T_ID, 16);
            (*count)++;
        }
        closedir(list);
        if (remove)
            rmdir(dir); // succeeds only when no other document uses the folder
    }
    closedir(rootlist);
    return err;
}
static int delete_staging(const uint8_t *record_id) {
    char dir[256], p[256];
    snprintf(dir, sizeof(dir), "%s/LX/staging", root);
    DIR *d = opendir(dir);
    if (!d)
        return io_error(__func__, __LINE__);
    struct dirent *ent;
    int err = 0;
    while ((ent = readdir(d))) {
        if (stopped()) {
            err = AS_STOPPED;
            break;
        }
        if (strlen(ent->d_name) != 34 ||
            (strcmp(ent->d_name + 32, ".a") && strcmp(ent->d_name + 32, ".b")))
            continue;
        snprintf(p, sizeof(p), "%.210s/%.34s", dir, ent->d_name);
        uint8_t t[T_LEN];
        if (!sealed_read(p, t, T_LEN) && refers_to(t, record_id)) {
            err = drop_stage(t + T_TX);
            if (err)
                break;
        }
    }
    closedir(d);
    return err;
}
// Deletion must also work after an interrupted file creation or cleanup. Never replace a
// damaged identity with a fresh one: a valid identity still owns its related documents.
static int deletion_record(const char *name, uint8_t *r) {
    memset(r, 0, R_LEN);
    int e = record(name, r);
    if (!e || (e == AS_DELETED && r[R_DELETED])) return 0;
    char p[256], a[256], b[256];
    source_path(p, name);
    struct stat st;
    bool missing = stat(p, &st) != 0;
    if (missing && errno != ENOENT) return AS_IO;
    if (!missing && (!S_ISREG(st.st_mode) || st.st_size != 0)) return e;
    ref_paths(name, a, b);
    uint8_t other[R_LEN];
    int ea = sealed_read(a, r, R_LEN), eb = sealed_read(b, other, R_LEN);
    if (ea && eb) {
        if (ea != AS_MISSING || eb != AS_MISSING) return AS_CORRUPT;
        if (missing) return AS_MISSING;
        memset(r, 0, R_LEN);
        strcpy((char *)r, name);
        uint8_t capture[P_LEN];
        int ce = capture_read(name, capture);
        if (!ce) memcpy(r + R_ID, capture, 16);
        else if (ce == AS_MISSING) as_random(r + R_ID, 16);
        else return ce;
        as_hash("", 0, r + R_HASH);
    } else {
        if (!ea && !eb && memcmp(r, other, R_DELETED)) return AS_CORRUPT;
        if (ea || (!eb && other[R_DELETED])) memcpy(r, other, R_LEN);
        if (strcmp((char *)r, name)) return AS_CORRUPT;
    }
    return 0;
}

int analysis_delete(const char *name) {
    uint8_t v[16];
    int e = volume(v);
    if (e)
        return e;
    uint8_t r[R_LEN] = {0};
    e = deletion_record(name, r);
    if (e == AS_MISSING) return 0;
    if (e)
        return e;
    if (stopped()) return AS_STOPPED;
    if (upload && !memcmp(active + T_ID, r + R_ID, 16)) {
        e = analysis_pause();
        if (e)
            return e;
    }
    r[R_DELETED] = 1;
    char a[256], b[256];
    ref_paths(name, a, b);
    if (sealed_write(a, r, R_LEN, false) || sealed_write(b, r, R_LEN, false))
        return io_error(__func__, __LINE__);
    // Tombstone precedes removing the analysis. Repeated deletion resumes this
    // cleanup.
    char dir[256];
    bundle_dir(dir, r + R_ID);
    DIR *d = opendir(dir);
    struct dirent *ent;
    if (d) {
        while ((ent = readdir(d))) {
            if (stopped()) { e = AS_STOPPED; break; }
            if (ent->d_name[0] == '.')
                continue;
            char p[256];
            snprintf(p, sizeof(p), "%.190s/%.60s", dir, ent->d_name);
            if (unlink(p))
                e = io_error(__func__, __LINE__);
        }
        closedir(d);
        if (!e)
            rmdir(dir);
    }
    if (!e) {
        unsigned unused;
        e = related(r + R_ID, NULL, &unused, true);
    }
    if (!e)
        e = delete_staging(r + R_ID);
    return e;
}

static int remove_source(const char *name) {
    char p[256], partial[272];
    source_path(p, name);
    snprintf(partial, sizeof(partial), "%s.part", p);
    // A surviving recovery source must never recreate a deleted final recording.
    if (unlink(partial) && errno != ENOENT) return AS_IO;
    if (unlink(p) && errno != ENOENT) return AS_IO;
    if (hooks.source_removed && !hooks.source_removed(name)) return AS_IO;
    return 0;
}

int analysis_prepare_recovery(const char *name) {
    if (strlen(name) >= ANALYSIS_NAME_SIZE || card_file_number(name) < 0) return AS_FORMAT;
    char a[256], b[256], p[256];
    uint8_t r[R_LEN], other[R_LEN];
    ref_paths(name, a, b);
    int ea = sealed_read(a, r, R_LEN), eb = sealed_read(b, other, R_LEN);
    if (ea && eb) return ea == AS_MISSING && eb == AS_MISSING ? 0 : AS_CORRUPT;
    if (!ea && !eb && memcmp(r, other, R_DELETED)) return AS_CORRUPT;
    if (ea || (!eb && other[R_DELETED])) memcpy(r, other, R_LEN);
    if (!memchr(r, 0, 40) || strcmp((char *)r, name)) return AS_CORRUPT;
    if (!r[R_DELETED]) return 0;
    source_path(p, name);
    struct stat st;
    if (stat(p, &st) == 0) {
        uint8_t hash[32];
        if (!S_ISREG(st.st_mode) || st.st_size != u32(r + R_SIZE)) return AS_CORRUPT;
        int e = file_hash(p, u32(r + R_SIZE), true, hash);
        if (e) return e;
        if (memcmp(hash, r + R_HASH, 32)) return AS_CORRUPT;
    } else if (errno != ENOENT) return AS_IO;
    int e = analysis_delete(name);
    if (!e) e = remove_source(name);
    return e ? e : AS_DELETED;
}

void analysis_handle(const uint8_t *q, size_t n, analysis_reply_fn reply, void *ctx) {
    uint8_t v[16], r[R_LEN], h[T_LEN], out[ANALYSIS_HEAD_SIZE];
    int err = 0;
    if (!n) {
        reply(ctx, AS_FORMAT, 0, 0, NULL, 0);
        return;
    }
    if (q[0] == AS_RELEASE) {
        err = analysis_pause();
        goto finish;
    }
    err = volume(v);
    if (err)
        goto finish;
    switch (q[0]) {
    case AS_INFO:
        memcpy(out, v, 16);
        put32(out + 16, ANALYSIS_BUNDLE_MAX);
        put32(out + 20, ANALYSIS_REQUEST_MAX);
        put32(out + 24, 1); // capability bit 0: identity-checked, replayable deletion
        reply(ctx, 0, 0, 28, out, 28);
        return;
    case AS_DELETE_VERIFIED: {
        // opcode, filename[40], volume[16], record[16], audio size u32, SHA-256[32].
        if (n != 109 || !valid_name(q + 1)) { err = AS_FORMAT; break; }
        if (memcmp(v, q + 41, 16)) { err = AS_VOLUME; break; }
        char p[256]; source_path(p, (const char *)q + 1);
        struct stat st;
        bool present = stat(p, &st) == 0;
        if (!present && errno != ENOENT) { err = AS_IO; break; }
        const uint32_t bytes = u32(q + 73);
        // An empty file has no readable analysis head. This explicit case may only remove
        // an empty regular file, never a nonempty recording or damaged identity.
        if (!bytes && (!zero(q + 57, 16) || !zero(q + 77, 32) ||
                       (present && (!S_ISREG(st.st_mode) || st.st_size != 0)))) {
            err = AS_CONFLICT; break;
        }
        err = deletion_record((const char *)q + 1, r);
        if (err) break;
        if (bytes && (memcmp(r + R_ID, q + 57, 16) || u32(r + R_SIZE) != bytes ||
                      memcmp(r + R_HASH, q + 77, 32))) { err = AS_CONFLICT; break; }
        if (present && bytes) {
            uint8_t hash[32];
            err = file_hash(p, bytes, true, hash);
            if (!err && memcmp(hash, q + 77, 32)) err = AS_CORRUPT;
            if (err) break;
        }
        err = analysis_delete((const char *)q + 1);
        if (!err) err = remove_source((const char *)q + 1);
        break;
    }
    case AS_HEAD:
        if ((n != 41 && n != 57) || !valid_name(q + 1)) {
            err = AS_FORMAT;
            break;
        }
        err = record((char *)q + 1, r);
        if (err)
            break;
        err = head(r, n == 57 ? q + 41 : primary_doc, h);
        if (err)
            break;
        if (u32(h + T_REV)) {
            err = references(h);
            if (err)
                break;
        }
        pack_head(out, v, r, h);
        reply(ctx, 0, 0, sizeof(out), out, sizeof(out));
        return;
    case AS_LEASE: {
        if (n != 122 || q[1] > 2 || !valid_name(q + 2)) {
            err = AS_FORMAT;
            break;
        }
        if (memcmp(v, q + 42, 16)) {
            err = AS_VOLUME;
            break;
        }
        err = record((char *)q + 2, r);
        if (err)
            break;
        if (memcmp(r + R_ID, q + 58, 16)) {
            err = AS_DELETED;
            break;
        }
        uint64_t now = monotonic_ms();
        lease_t *found = NULL, *free_slot = NULL;
        for (unsigned i = 0; i < 8; i++) {
            if (leases[i].until <= now)
                free_slot = &leases[i];
            else if (!memcmp(leases[i].record, r + R_ID, 16))
                found = &leases[i];
        }
        if (q[1] && found && memcmp(found->owner, q + 74, 16)) {
            err = AS_BUSY;
            break;
        }
        if (q[1] == 1) {
            if (zero(q + 74, 16)) {
                err = AS_FORMAT;
                break;
            }
            if (!found)
                found = free_slot;
            if (!found) {
                err = AS_BUSY;
                break;
            }
            memcpy(found->record, r + R_ID, 16);
            memcpy(found->owner, q + 74, 16);
            memcpy(found->fingerprint, q + 90, 32);
            found->until = now + 600000;
        } else if (q[1] == 2 && found) {
            found->until = 0;
            found = NULL;
        }
        memset(out, 0, 52);
        if (found) {
            memcpy(out, found->owner, 16);
            memcpy(out + 16, found->fingerprint, 32);
            put32(out + 48, (uint32_t)(found->until - now));
        }
        reply(ctx, 0, 0, 52, out, 52);
        return;
    }
    case AS_PREVIOUS: {
        if (n != 77 || !valid_name(q + 1)) {
            err = AS_FORMAT;
            break;
        }
        err = record((char *)q + 1, r);
        if (err)
            break;
        char dir[256];
        bundle_dir(dir, r + R_ID);
        DIR *d = opendir(dir);
        if (!d) {
            err = AS_MISSING;
            break;
        }
        uint8_t best[T_LEN] = {0};
        struct dirent *entry;
        while ((entry = readdir(d))) {
            if (stopped()) {
                err = AS_STOPPED;
                break;
            }
            if (strlen(entry->d_name) != 39 || strcmp(entry->d_name + 32, ".commit"))
                continue;
            char p[256];
            snprintf(p, sizeof(p), "%.210s/%.39s", dir, entry->d_name);
            uint8_t t[T_LEN];
            if (sealed_read(p, t, T_LEN) || memcmp(t + T_DOC, q + 41, 16) ||
                u32(t + T_REV) >= u32(q + 73) || u32(t + T_REV) <= u32(best + T_REV))
                continue;
            int e = valid_bundle(t);
            if (e == AS_STOPPED) {
                err = e;
                break;
            }
            if (!e)
                memcpy(best, t, T_LEN);
        }
        closedir(d);
        if (err)
            break;
        if (!u32(best + T_REV)) {
            err = AS_MISSING;
            break;
        }
        err = references(best);
        if (err)
            break;
        pack_head(out, v, r, best);
        reply(ctx, 0, 0, sizeof(out), out, sizeof(out));
        return;
    }
    case AS_SOURCE: {
        if (n != 41 || !valid_name(q + 1)) {
            err = AS_FORMAT;
            break;
        }
        err = record((char *)q + 1, r);
        if (err)
            break;
        uint8_t provenance[P_LEN];
        err = capture_read((char *)q + 1, provenance);
        if (err)
            break;
        if (memcmp(provenance, r + R_ID, 16)) {
            err = AS_CORRUPT;
            break;
        }
        reply(ctx, 0, 0, 32, provenance + 16, 32);
        return;
    }
    case AS_RELATED: {
        if (n != 41 || !valid_name(q + 1)) {
            err = AS_FORMAT;
            break;
        }
        err = record((char *)q + 1, r);
        if (err)
            break;
        uint8_t (*entries)[72] = malloc(64 * 72);
        if (!entries) {
            err = AS_BUSY;
            break;
        }
        unsigned count;
        err = related(r + R_ID, entries, &count, false);
        if (!err && !count)
            reply(ctx, 0, 0, 0, NULL, 0);
        for (unsigned i = 0; !err && i < count; i++) {
            uint8_t item[180];
            err = record((char *)entries[i], r);
            if (err)
                break;
            err = head(r, entries[i] + 40, h);
            if (err)
                break;
            memcpy(item, entries[i], 56);
            pack_head(item + 56, v, r, h);
            if (!reply(ctx, 0, i * 180, count * 180, item, 180))
                err = AS_STOPPED;
        }
        free(entries);
        if (!err)
            return;
        break;
    }
    case AS_REFERENCES: {
        if (n != 73 || !valid_name(q + 1)) {
            err = AS_FORMAT;
            break;
        }
        err = record((char *)q + 1, r);
        if (err)
            break;
        uint8_t t[T_LEN] = {0};
        memcpy(t + T_ID, r + R_ID, 16);
        memcpy(t + T_TX, q + 57, 16);
        char p[256];
        bundle_path(p, t, ".commit");
        err = sealed_read(p, t, T_LEN);
        if (err)
            break;
        if (memcmp(t + T_DOC, q + 41, 16)) {
            err = AS_CONFLICT;
            break;
        }
        err = references(t);
        if (err)
            break;
        size_t size = 4 + 92 * u32(t + T_COUNT);
        reply(ctx, 0, 0, size, t + T_COUNT, size);
        return;
    }
    case AS_DOCUMENTS: {
        if (n != 41 || !valid_name(q + 1)) {
            err = AS_FORMAT;
            break;
        }
        err = record((char *)q + 1, r);
        if (err)
            break;
        uint8_t ids[32][16];
        unsigned count;
        err = documents(r, ids, &count);
        if (err)
            break;
        if (!count) {
            reply(ctx, 0, 0, 0, NULL, 0);
            return;
        }
        for (unsigned i = 0; i < count; i++) {
            err = head(r, ids[i], h);
            if (err)
                break;
            err = references(h);
            if (err)
                break;
            uint8_t item[140];
            memcpy(item, ids[i], 16);
            pack_head(item + 16, v, r, h);
            if (!reply(ctx, 0, i * 140, count * 140, item, 140)) {
                err = AS_STOPPED;
                break;
            }
        }
        if (!err)
            return;
        break;
    }
    case AS_BEGIN: {
        if ((n != 141 && (n < 158 || q[157] > 8 || n != 158u + 92u * q[157])) || !valid_name(q + 1) ||
            zero(q + 89, 16)) {
            err = AS_FORMAT;
            break;
        }
        if (memcmp(v, q + 41, 16)) {
            err = AS_VOLUME;
            break;
        }
        err = record((char *)q + 1, r);
        if (err)
            break;
        if (memcmp(r + R_ID, q + 57, 16)) {
            err = AS_DELETED;
            break;
        }
        const uint8_t *doc = n == 141 ? primary_doc : q + 141;
        uint8_t descriptor[T_LEN] = {0};
        memcpy(descriptor + T_DOC, doc, 16);
        if (n > 141) {
            put32(descriptor + T_COUNT, q[157]);
            memcpy(descriptor + T_REFS, q + 158, n - 158);
        }
        err = references(descriptor);
        if (err)
            break;
        uint8_t ids[32][16];
        unsigned count;
        err = documents(r, ids, &count);
        if (err)
            break;
        bool known = false;
        for (unsigned i = 0; i < count; i++)
            if (!memcmp(ids[i], doc, 16))
                known = true;
        if (!known && count >= 32) {
            err = AS_LIMIT;
            break;
        }
        err = head(r, doc, h);
        if (err)
            break;
        if (memcmp(h + T_TX, q + 73, 16)) {
            err = AS_CONFLICT;
            break;
        }
        uint32_t size = u32(q + 105);
        if (!size || size > ANALYSIS_BUNDLE_MAX) {
            err = AS_LIMIT;
            break;
        }
        if (upload) {
            err = analysis_pause();
            if (err)
                break;
        }
        uint8_t t[T_LEN];
        err = resume(q + 89, t);
        if (!err) {
            if (memcmp(t, q + 1, 140) || memcmp(t + T_DOC, descriptor + T_DOC, T_LEN - T_DOC)) {
                err = AS_CONFLICT;
                break;
            }
            memcpy(out, t + T_OFFSET, 4);
            memcpy(out + 4, t + T_OFFSET, 4);
            reply(ctx, 0, 0, 8, out, 8);
            return;
        }
        if (err != AS_MISSING)
            break;
        memset(t, 0, T_LEN);
        memcpy(t, q + 1, 140);
        memcpy(t + T_DOC, descriptor + T_DOC, T_LEN - T_DOC);
        as_hash(NULL, 0, t + T_PREFIX);
        err = room_for_stage();
        if (err)
            break;
        if (hooks.free_bytes && hooks.free_bytes() < (uint64_t)size + 1024 * 1024) {
            err = AS_SPACE;
            break;
        }
        char p[256];
        path(p, "staging", t + T_TX, 16, ".zip");
        // No checkpoint exists for this ID. A crash between creating the empty data
        // file and its first sealed record left nothing acknowledged and is safe to
        // restart.
        if (exists(p) && unlink(p)) {
            err = io_error(__func__, __LINE__);
            break;
        }
        int fd = open(p, O_CREAT | O_EXCL | O_WRONLY, 0600);
        if (fd < 0) {
            err = io_error(__func__, __LINE__);
            break;
        }
        err = fsync(fd) ? io_error(__func__, __LINE__) : 0;
        close(fd);
        if (err)
            break;
        path(p, "staging", t + T_TX, 16, ".a");
        err = sealed_write(p, t, T_LEN, true);
        if (err)
            break;
        path(p, "staging", t + T_TX, 16, ".b");
        err = sealed_write(p, t, T_LEN, true);
        if (err)
            break;
        memset(out, 0, 8);
        reply(ctx, 0, 0, 8, out, 8);
        return;
    }
    case AS_WRITE: {
        if (n < 22) {
            err = AS_FORMAT;
            break;
        }
        err = open_upload(q + 1);
        if (err)
            break;
        uint32_t off = u32(q + 17);
        size_t count = n - 21;
        if (off < received && count <= received - off) {
            uint8_t check[256];
            size_t pos = 0;
            if (fflush(upload) || fseek(upload, off, SEEK_SET)) {
                err = io_error(__func__, __LINE__);
                break;
            }
            while (pos < count) {
                size_t take = count - pos;
                if (take > sizeof(check))
                    take = sizeof(check);
                if (fread(check, 1, take, upload) != take || memcmp(check, q + 21 + pos, take)) {
                    err = AS_CONFLICT;
                    break;
                }
                pos += take;
            }
            if (fseek(upload, received, SEEK_SET))
                err = io_error(__func__, __LINE__);
            if (err)
                break;
            put32(out, received);
            memcpy(out + 4, active + T_OFFSET, 4);
            reply(ctx, 0, 0, 8, out, 8);
            return;
        }
        if (off != received || received > u32(active + T_SIZE) ||
            count > u32(active + T_SIZE) - received) {
            err = AS_CONFLICT;
            break;
        }
        if (stopped()) {
            err = AS_STOPPED;
            break;
        }
        if (fwrite(q + 21, 1, count, upload) != count) {
            err = io_error(__func__, __LINE__);
            break;
        }
        as_update(&running_hash, q + 21, count);
        received += (uint32_t)count;
        if (received - u32(active + T_OFFSET) >= ANALYSIS_CHECKPOINT || received == u32(active + T_SIZE))
            err = checkpoint();
        if (err)
            break;
        put32(out, received);
        memcpy(out + 4, active + T_OFFSET, 4);
        reply(ctx, 0, 0, 8, out, 8);
        return;
    }
    case AS_STATUS: {
        if (n != 17) {
            err = AS_FORMAT;
            break;
        }
        if (upload) {
            err = analysis_pause();
            if (err)
                break;
        }
        uint8_t t[T_LEN];
        err = resume(q + 1, t);
        if (err)
            break;
        if (memcmp(v, t + T_VOLUME, 16)) {
            err = AS_VOLUME;
            break;
        }
        memcpy(out, t + T_OFFSET, 4);
        memcpy(out + 4, t + T_OFFSET, 4);
        reply(ctx, 0, 0, 8, out, 8);
        return;
    }
    case AS_COMMIT: {
        if (n != 17) {
            err = AS_FORMAT;
            break;
        }
        err = analysis_pause();
        if (err)
            break;
        uint8_t t[T_LEN];
        err = resume(q + 1, t);
        if (err)
            break;
        if (memcmp(v, t + T_VOLUME, 16)) {
            err = AS_VOLUME;
            break;
        }
        err = record((char *)t, r);
        if (err)
            break;
        if (memcmp(r + R_ID, t + T_ID, 16)) {
            err = AS_DELETED;
            break;
        }
        err = references(t);
        if (err)
            break;
        char p[256], dest[256], mark[256];
        bundle_path(mark, t, ".commit");
        uint8_t committed[T_LEN];
        if (!sealed_read(mark, committed, T_LEN) && !valid_bundle(committed)) {
            pack_head(out, v, r, committed);
            reply(ctx, 0, 0, sizeof(out), out, sizeof(out));
            return;
        }
        // A torn, unsealed marker from this same transaction is not an accepted
        // version.
        if (exists(mark) && sealed_read(mark, committed, T_LEN) != 0 && unlink(mark)) {
            err = io_error(__func__, __LINE__);
            break;
        }
        err = references(t);
        if (err)
            break;
        err = head(r, t + T_DOC, h);
        if (err)
            break;
        if (memcmp(h + T_TX, t + T_BASE, 16)) {
            err = AS_CONFLICT;
            break;
        }
        if (u32(t + T_OFFSET) != u32(t + T_SIZE)) {
            err = AS_CORRUPT;
            break;
        }
        uint8_t hash[32];
        path(p, "staging", t + T_TX, 16, ".zip");
        bundle_path(dest, t, ".zip");
        err = file_hash(exists(p) ? p : dest, u32(t + T_SIZE), true, hash);
        if (err)
            break;
        if (memcmp(hash, t + T_HASH, 32)) {
            err = AS_CORRUPT;
            break;
        }
        char dir[256];
        bundle_dir(dir, t + T_ID);
        err = mkdir_ok(dir);
        if (err)
            break;
        if (exists(p) && rename(p, dest)) {
            err = io_error(__func__, __LINE__);
            break;
        }
        if (u32(h + T_REV) == UINT32_MAX) {
            err = AS_LIMIT;
            break;
        }
        put32(t + T_REV, u32(h + T_REV) + 1);
        err = sealed_write(mark, t, T_LEN, true);
        if (err)
            break;
        uint8_t check[T_LEN];
        err = sealed_read(mark, check, T_LEN);
        if (err || memcmp(check, t, T_LEN)) {
            err = AS_CORRUPT;
            break;
        }
        pack_head(out, v, r, t);
        reply(ctx, 0, 0, sizeof(out), out, sizeof(out));
        // Cleanup is best effort after success, never the condition for an accepted
        // result.
        (void)prune(r, t);
        return;
    }
    case AS_READ: {
        // Name + expected record ID + commit ID + byte offset + requested length.
        if (n != 81 || !valid_name(q + 1)) {
            err = AS_FORMAT;
            break;
        }
        err = record((char *)q + 1, r);
        if (err)
            break;
        if (memcmp(r + R_ID, q + 41, 16)) {
            err = AS_DELETED;
            break;
        }
        uint8_t t[T_LEN] = {0};
        memcpy(t + T_ID, q + 41, 16);
        memcpy(t + T_TX, q + 57, 16);
        char p[256];
        bundle_path(p, t, ".commit");
        err = sealed_read(p, t, T_LEN);
        if (err)
            break;
        err = references(t);
        if (err)
            break;
        uint32_t off = u32(q + 73), len = u32(q + 77);
        if (len > 32768 || off > u32(t + T_SIZE)) {
            err = AS_LIMIT;
            break;
        }
        if (len > u32(t + T_SIZE) - off)
            len = u32(t + T_SIZE) - off;
        bundle_path(p, t, ".zip");
        FILE *f = fopen(p, "rb");
        if (!f) {
            err = AS_CORRUPT;
            break;
        }
        if (fseek(f, off, SEEK_SET)) {
            fclose(f);
            err = io_error(__func__, __LINE__);
            break;
        }
        uint8_t block[1024];
        uint32_t sent = 0;
        while (sent < len) {
            size_t count = len - sent;
            if (count > sizeof(block))
                count = sizeof(block);
            if (stopped()) {
                err = AS_STOPPED;
                break;
            }
            if (fread(block, 1, count, f) != count) {
                err = AS_CORRUPT;
                break;
            }
            if (!reply(ctx, 0, sent, len, block, count)) {
                err = AS_STOPPED;
                break;
            }
            sent += (uint32_t)count;
        }
        fclose(f);
        if (!err && !len)
            reply(ctx, 0, 0, 0, NULL, 0);
        if (!err)
            return;
        break;
    }
    default:
        err = AS_UNSUPPORTED;
        break;
    }
finish:
    reply(ctx, (uint8_t)err, 0, 0, NULL, 0);
}

void analysis_fragment_reset(void) { fragment_id = fragment_total = fragment_used = 0; }
int analysis_fragment(const uint8_t *f, size_t n, uint16_t *id, const uint8_t **body, size_t *size) {
    if (n <= 7 || f[0] != ANALYSIS_WIRE)
        return -1;
    uint16_t rid = f[1] | (f[2] << 8), off = f[3] | (f[4] << 8), total = f[5] | (f[6] << 8);
    if (!rid || !total || total > sizeof(fragments) || off + n - 7 > total)
        return -1;
    if (off == 0) {
        fragment_id = rid;
        fragment_total = total;
        fragment_used = 0;
    }
    if (rid != fragment_id || total != fragment_total || off != fragment_used)
        return -1;
    memcpy(fragments + off, f + 7, n - 7);
    fragment_used += (uint16_t)(n - 7);
    if (fragment_used != total)
        return 0;
    *id = rid;
    *body = fragments;
    *size = total;
    analysis_fragment_reset();
    return 1;
}
