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
static analysis_capture_reader capture_reader;
void analysis_capture_provider(analysis_capture_reader reader) { capture_reader = reader; }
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
static bool clock_fields(uint8_t clock, uint32_t seconds) {
    if (clock == 1) return seconds >= 946684800u && seconds < 4102444800u;
    return (clock == 0 || clock == 2) && !seconds;
}
int analysis_capture_build(const uint8_t source[68], uint8_t clock, uint32_t start_utc,
                           const uint8_t key_id[32], analysis_capture_signer signer,
                           uint8_t proof[LX_CAPTURE_PROOF_SIZE]) {
    if (!proof) return AS_FORMAT;
    memset(proof, 0, LX_CAPTURE_PROOF_SIZE);
    if (!source || zero(source, 16) || zero(source+16, 16) || !u32(source+32) ||
        zero(source+36, 32) || !clock_fields(clock, start_utc) || (!signer && !clock) ||
        (!!signer != !!key_id) || (key_id && zero(key_id, 32))) return AS_FORMAT;
    memcpy(proof, "LXCP", 4);
    proof[4] = 1;
    proof[5] = clock;
    memcpy(proof+8, source, 68);
    put32(proof+76, start_utc);
    if (signer) {
        uint8_t digest[32];
        as_sha hash;
        proof[6] = 1;
        memcpy(proof+84, key_id, 32);
        as_start(&hash);
        as_update(&hash, proof, 116);
        as_end(&hash, digest);
        if (!signer(digest, proof+116) || zero(proof+116, 32) || zero(proof+148, 32)) {
            memset(proof, 0, LX_CAPTURE_PROOF_SIZE);
            return AS_IO;
        }
    }
    return AS_OK;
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
static int local_stat(const char *name, struct stat *st) {
#ifdef ESP_PLATFORM
    return stat(name,st);
#else
    return lstat(name,st);
#endif
}
enum audio_intent { AUDIO_LOOKUP, AUDIO_CREATE, AUDIO_RECOVER };

// A partially published take still owns its leaf. Resolve it before creating,
// recovering or deleting. Listing/reading complete files need not walk two
// long FAT directories again just to discover whether a .part exists.
static int audio_entry(const char *file, enum audio_intent intent, struct stat *st) {
    bool found = local_stat(file, st) == 0;
    if (!found && errno != ENOENT) return AS_IO;
    if (found && (!S_ISREG(st->st_mode) || intent == AUDIO_CREATE)) return AS_CONFLICT;
    if (intent != AUDIO_LOOKUP) {
        struct stat part;
        char tmp[262];
        snprintf(tmp, sizeof tmp, "%s.part", file);
        if (!local_stat(tmp, &part)) {
            if (!S_ISREG(part.st_mode) || intent == AUDIO_CREATE) return AS_CONFLICT;
            found = true;
        } else if (errno != ENOENT) return AS_IO;
    }
    return found ? 0 : AS_MISSING;
}

static int resolve_audio(const char *name, char out[256], enum audio_intent intent,
                         struct stat *selected) {
    char month[8], nested[256];
    struct stat st;
    // A case variant could open the same FAT file under a second metadata key.
    if (!out || !card_number_width(name) || !card_month(name, month)) return AS_FORMAT;
    snprintf(out, 256, "%s/%s", root, name);
    int flat = audio_entry(out, intent, selected);
    if (flat && flat != AS_MISSING) return flat;
    for (int level = 0; level < 2; level++) {
        snprintf(nested, sizeof nested, "%s/" CARD_RECORDINGS "%s%s", root,
                 level ? "/" : "", level ? month : "");
        if (local_stat(nested, &st)) {
            if (errno != ENOENT) return AS_IO;
            if (intent != AUDIO_CREATE) return flat;
            if (mkdir_ok(nested) || local_stat(nested, &st)) return AS_IO;
        }
        if (!S_ISDIR(st.st_mode)) return AS_CONFLICT;
    }
    snprintf(nested, sizeof nested, "%s/" CARD_RECORDINGS "/%s/%s", root, month, name);
    int e = audio_entry(nested, intent, &st);
    if (e && e != AS_MISSING) return e;
    if (!e && !flat) return AS_CONFLICT;
    if (!e || intent == AUDIO_CREATE) {
        if (!e && intent == AUDIO_LOOKUP) *selected = st;
        strcpy(out, nested);
        return 0;
    }
    return flat;
}

int analysis_audio_path(const char *name, char out[256], bool create) {
    struct stat st;
    int e = resolve_audio(name, out, create ? AUDIO_CREATE : AUDIO_LOOKUP, &st);
    return e == AS_MISSING ? 0 : e;
}

int analysis_recovery_path(const char *name, char out[256]) {
    struct stat st;
    return resolve_audio(name, out, AUDIO_RECOVER, &st);
}

// Retrying a verified delete after both files disappeared is successful.
static int deletion_path(const char *name, char out[256]) {
    int e = analysis_recovery_path(name, out);
    return e == AS_MISSING ? 0 : e;
}
static bool valid_padded_name(const uint8_t *p, size_t width) {
    const uint8_t *end = memchr(p, 0, width);
    return end && zero(end, width - (size_t)(end - p)) &&
           card_number_width((const char *)p) != 0;
}
static bool valid_name(const uint8_t *p) {
    return valid_padded_name(p, ANALYSIS_NAME_SIZE);
}

static int sealed_read(const char *p, uint8_t *out, size_t n) {
    FILE *f = fopen(p, "rb");
    if (!f)
        return errno == ENOENT ? AS_MISSING : io_error(__func__, __LINE__);
    uint8_t actual[32], expected[32];
    bool ok = fread(out, 1, n, f) == n && fread(actual, 1, 32, f) == 32 && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (!ok) return AS_CORRUPT;
    as_hash(out, n, expected);
    return !memcmp(actual, expected, 32) ? 0 : AS_CORRUPT;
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
        const char *dirs[] = {"records", "analysis", "staging", "r2", "index"};
        for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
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
    const char *dirs[] = {"records", "analysis", "staging", "r2", "index"};
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
        snprintf(dir, sizeof(dir), "%s/LX/%s", root, dirs[i]);
        if (mkdir_ok(dir))
            return io_error(__func__, __LINE__);
    }
    return 0;
}
// New recordings keep the two mirrors together in a bounded hash directory.
// Old cards keep their original paths. Never move files on a read.
enum { P_LEN = 56 };
static void shard_path(char dst[256], const char *kind, uint8_t prefix) {
    snprintf(dst,256,"%s/LX/%s/%02x",root,kind,prefix);
}
static void metadata_paths(const char *name, char a[256], char b[256], bool live, bool fresh) {
    uint8_t key[32];
    char dir[16];
    as_hash(name,strlen(name),key);
    snprintf(dir,sizeof dir,"r2/%02x",key[0]);
    path(a,dir,key,32,".live.a");
    path(b,dir,key,32,".live.b");
    if (!fresh && !exists(a) && !exists(b)) {
        // A disappeared live pair must not hide a completed reference or tombstone.
        path(a,dir,key,32,".a");
        path(b,dir,key,32,".b");
        if (!exists(a) && !exists(b)) strcpy(dir,"records");
    }
    path(a,dir,key,32,live?".live.a":".a");
    path(b,dir,key,32,live?".live.b":".b");
}
static void ref_paths(const char *name, char a[256], char b[256]) {
    metadata_paths(name,a,b,false,false);
}
static void capture_paths(const char *name, char a[256], char b[256]) {
    metadata_paths(name,a,b,true,false);
}
static int capture_read_for(const char *name, uint8_t *p, const uint8_t *journal) {
    char a[256], b[256];
    capture_paths(name, a, b);
    uint8_t other[P_LEN];
    int ea = sealed_read(a, p, P_LEN), eb = sealed_read(b, other, P_LEN);
    if (ea && eb)
        return ea == AS_MISSING && eb == AS_MISSING ? AS_MISSING : AS_CORRUPT;
    // A torn close may leave one start and one finish for the SAME take.
    // A second interruption during recovery can leave mirror A downgraded
    // to incomplete and B still whole. Only the original journal may resume
    // this exact transition, and the caller must check the frame count again.
    if (!ea && !eb) {
        if (memcmp(p, other, 32) || u32(p+48) > 1 || u32(other+48) > 1) return AS_CORRUPT;
        if (u32(p+48) == u32(other+48) && memcmp(p, other, P_LEN)) {
            if (!journal || memcmp(journal,p+16,16) || !u32(p+48) ||
                u32(p+44) || u32(other+44)!=1 || memcmp(p,other,44) ||
                memcmp(p+48,other+48,P_LEN-48)) return AS_CORRUPT;
        }
        if (u32(p+48) != u32(other+48) &&
            !zero((u32(p+48) ? other : p) + 32, P_LEN - 32)) return AS_CORRUPT;
    }
    if (ea || (!eb && u32(other + 48) > u32(p + 48)))
        memcpy(p, other, P_LEN);
    if (u32(p+48) > 1 || u32(p+44) > 1 || (!u32(p+48) && !zero(p+32, P_LEN-32)))
        return AS_CORRUPT;
    return 0;
}
static int capture_read(const char *name, uint8_t *p) {
    return capture_read_for(name,p,NULL);
}
int analysis_capture_available(const char *name) {
    if (!name || strlen(name)>=ANALYSIS_NAME_SIZE || !card_number_width(name)) return AS_FORMAT;
    char paths[4][256];
    capture_paths(name,paths[0],paths[1]);
    ref_paths(name,paths[2],paths[3]);
    for (unsigned i=0;i<4;i++) {
        struct stat st;
        if (!local_stat(paths[i],&st)) return AS_CONFLICT;
        if (errno!=ENOENT) return AS_IO;
    }
    return 0;
}
int analysis_capture_matches(const char *name,const uint8_t capture[16]) {
    if (!name || !capture || zero(capture,16) || strlen(name)>=ANALYSIS_NAME_SIZE || !card_number_width(name))
        return AS_FORMAT;
    uint8_t entry[P_LEN];
    int e=capture_read_for(name,entry,capture);
    if (e) return e;
    return !memcmp(entry+16,capture,16)?0:AS_CONFLICT;
}
int analysis_capture_unfinished(const char *name,const uint8_t capture[16]) {
    if (!name || !capture || zero(capture,16) || !card_number_width(name)) return AS_FORMAT;
    uint8_t entry[P_LEN];
    int e=capture_read(name,entry);
    if (e) return e;
    if (memcmp(entry+16,capture,16) || u32(entry+48)) return AS_CONFLICT;
    char a[256],b[256];
    ref_paths(name,a,b);
    struct stat st;
    if (!local_stat(a,&st)) return AS_CONFLICT;
    if (errno!=ENOENT) return AS_IO;
    if (!local_stat(b,&st)) return AS_CONFLICT;
    return errno==ENOENT ? 0 : AS_IO;
}
static int lookup_record(const char *name, uint8_t *r, bool existing);
// This is the inverse of the ordered lx_catalog view. Its key survives
// snapshot changes. Invalid, stale or missing rows force a directory search.
// A collision permanently disables the shortcut for that capture. Split takes
// must never become a single hit just because one part has been removed.
enum { I_VOLUME=0, I_CAPTURE=16, I_RECORD=32, I_NAME=48, I_LEN=88 };
// The catalog alone reserves its last byte for an unfinished index pass.
// It is never part of the filename or of the name returned to a controller.
static bool valid_index_name(const uint8_t *row) {
    return row[I_LEN-1] <= 1 && valid_padded_name(row+I_NAME, I_LEN-I_NAME-1);
}
static int catalog_path(char dst[256], const uint8_t *cap, bool create) {
    uint8_t key[32];
    char dir[16];
    as_hash(cap,16,key);
    if (create) {
        shard_path(dst,"index",key[0]);
        if (mkdir_ok(dst)) return AS_IO;
    }
    snprintf(dir,sizeof dir,"index/%02x",key[0]);
    path(dst,dir,key,32,".idx");
    return 0;
}
static int catalog_note(const char *name,const uint8_t *volume_id,const uint8_t *p,bool provisional) {
    if (zero(p,16) || zero(p+16,16)) return AS_MISSING;
    uint8_t row[I_LEN]={0};
    char dst[256];
    if (catalog_path(dst,p+16,true)) return AS_IO;
    int e=sealed_read(dst,row,sizeof row);
    if (!e) {
        if (!memcmp(row+I_VOLUME,volume_id,16) && !memcmp(row+I_CAPTURE,p+16,16) &&
            !memcmp(row+I_RECORD,p,16) && valid_index_name(row) &&
            !strcmp((char *)row+I_NAME,name)) return 0;
        if (zero(row,I_LEN)) return AS_CONFLICT;
        memset(row,0,I_LEN);
        return sealed_write(dst,row,I_LEN,false) ? AS_IO : AS_CONFLICT;
    }
    if (e!=AS_MISSING) return e;
    memcpy(row+I_VOLUME,volume_id,16);
    memcpy(row+I_CAPTURE,p+16,16);
    memcpy(row+I_RECORD,p,16);
    strcpy((char *)row+I_NAME,name);
    // At most 35 bytes for a valid dated leaf. Reserve the last byte of
    // the padded field for a pre-upgrade entry until the old sweep finishes.
    if (provisional) row[I_LEN-1]=1;
    return sealed_write(dst,row,I_LEN,true);
}
static int catalog_add(const char *name,bool provisional) {
    uint8_t v[16],p[P_LEN];
    if (!name || strlen(name)>=ANALYSIS_NAME_SIZE || !card_number_width(name)) return AS_FORMAT;
    if (stopped()) return AS_STOPPED;
    int e=analysis_existing_volume(v);
    if (e) return e;
    e=capture_read(name,p);
    if (e) return e;
    if (!u32(p+48)) return AS_MISSING;
    if (stopped()) return AS_STOPPED;
    char d[256];
    snprintf(d,sizeof d,"%s/LX/index",root);
    if (mkdir_ok(d)) return AS_IO;
    return catalog_note(name,v,p,provisional);
}
int analysis_catalog_add(const char *name) { return catalog_add(name,false); }

// Local maintenance only. No controller request authorizes a write. The old
// writer used the root exclusively. The caller owns the mounted filesystem.
// Closing a cursor early leaves only provisional entries. Reopening reuses
// them without rewriting, including conflict markers for split captures.
static DIR *sweep;
static uint8_t sweep_volume[16];
static void end_sweep(void) {
    if (sweep) closedir(sweep);
    sweep=NULL;
}
static bool sweep_done(const uint8_t *v) {
    char marker[256]; uint8_t old[16];
    snprintf(marker,sizeof marker,"%s/LX/index/complete",root);
    return !sealed_read(marker,old,16) && !memcmp(old,v,16);
}
bool analysis_catalog_idle(bool writable) {
    if (!writable || upload || stopped() || !hooks.free_bytes) goto done;
    if (!sweep) {
        if (analysis_existing_volume(sweep_volume) || sweep_done(sweep_volume)) goto done;
        sweep=opendir(root);
        if (!sweep) goto done;
    }
    errno=0;
    struct dirent *entry=readdir(sweep);
    if (!entry) {
        int err=errno;
        end_sweep();
        uint8_t check[16];
        if (!err && !stopped() && !analysis_existing_volume(check) &&
            !memcmp(check,sweep_volume,16) && hooks.free_bytes()>=67108864u) {
            char marker[256];
            snprintf(marker,sizeof marker,"%s/LX/index/complete",root);
            (void)sealed_write(marker,check,16,false);
        }
        return false;
    }
    if (!card_number_width(entry->d_name)) return true;
    if (hooks.free_bytes()<67108864u || stopped()) goto done;
    int e=catalog_add(entry->d_name,true);
    if (!e || e==AS_MISSING || e==AS_CONFLICT) return true;
done:
    end_sweep();
    return false;
}
// A new row can coexist with an older, unindexed part of the same
// capture. Do not let the order of the idle pass choose a winner. New
// cards have no legacy live mirrors, and a completed pass skips this
// check entirely. Bound radio work on slow cards and allow preemption.
static int check_unswept(const uint8_t *cap, const uint8_t *id, const char *name) {
    char file[256];
    snprintf(file, sizeof file, "%s/LX/records", root);
    DIR *d = opendir(file);
    if (!d) return errno == ENOENT ? 0 : AS_IO;
    uint8_t key[32];
    char leaf[65];
    as_hash(name, strlen(name), key);
    hex(leaf, key, sizeof key);
    int result = 0;
    uint64_t start = monotonic_ms();
    for (;;) {
        if (stopped()) { result = AS_STOPPED; break; }
        if (hooks.stop && monotonic_ms() - start >= 150) { result = AS_MISSING; break; }
        errno = 0;
        struct dirent *entry = readdir(d);
        if (!entry) { if (errno) result = AS_IO; break; }
        const char *n = entry->d_name;
        if (strlen(n) != 71 || (strcmp(n+64, ".live.a") && strcmp(n+64, ".live.b"))) continue;
        uint8_t p[P_LEN];
        snprintf(file, sizeof file, "%s/LX/records/%.71s", root, n);
        if (sealed_read(file, p, P_LEN) || (!memcmp(p+16, cap, 16) &&
            (memcmp(n, leaf, 64) || memcmp(p, id, 16)))) {
            result = AS_MISSING;
            break;
        }
    }
    closedir(d);
    return result;
}

int analysis_catalog_find(const uint8_t v[16],const uint8_t cap[16],char out[ANALYSIS_NAME_SIZE]) {
    if (!v || !cap || !out || zero(cap,16)) return AS_FORMAT;
    char dst[256];
    uint8_t current[16],row[I_LEN],p[P_LEN];
    int e=analysis_existing_volume(current);
    if (e || memcmp(current,v,16)) return e ? e : AS_CONFLICT;
    if (stopped()) return AS_STOPPED;
    catalog_path(dst,cap,false);
    e=sealed_read(dst,row,I_LEN);
    if (e) return e;
    if (!valid_index_name(row) || memcmp(row+I_VOLUME,v,16) ||
        memcmp(row+I_CAPTURE,cap,16)) return AS_MISSING;
    if (!sweep_done(v)) {
        if (row[I_LEN-1]) return AS_MISSING;
        e = check_unswept(cap, row+I_RECORD, (const char *)row+I_NAME);
        if (e) return e;
    }
    const char *name=(char *)row+I_NAME;
    e=capture_read(name,p);
    if (e) return e;
    if (!u32(p+48) || !u32(p+44) || memcmp(p+16,cap,16) ||
        memcmp(row+I_RECORD,p,16)) return AS_MISSING;
    uint8_t r[R_LEN];
    e=lookup_record(name,r,true);
    if (e) return e;
    if (memcmp(r+R_ID,p,16)) return AS_CORRUPT;
    memset(out,0,ANALYSIS_NAME_SIZE);
    strcpy(out,name);
    return 0;
}
int analysis_capture_start(const char *name, const uint8_t *capture) {
    if (!name || !capture || zero(capture, 16) || strlen(name)>=ANALYSIS_NAME_SIZE || !card_number_width(name)) return AS_FORMAT;
    uint8_t v[16];
    int e = volume(v);
    if (e)
        return e;
    char a[256], b[256];
    e=analysis_capture_available(name);
    if (e) return e;
    uint8_t key[32];
    as_hash(name,strlen(name),key);
    shard_path(a,"r2",key[0]);
    if (mkdir_ok(a)) return AS_IO;
    metadata_paths(name,a,b,true,true);
    uint8_t p[P_LEN] = {0};
    as_random(p, 16);
    memcpy(p + 16, capture, 16);
    // Reserve before publishing the mirrors. Even a stale row left by an
    // interrupted start will fail the finalized mirror checks in find().
    e=catalog_note(name,v,p,false);
    // A failed collision write must not leave the earlier recording as
    // the sole candidate for a second one with the same capture.
    if (e==AS_IO) {
        char dst[256];
        catalog_path(dst,capture,false);
        if (unlink(dst) && errno!=ENOENT) return AS_IO;
    }
    if (sealed_write(a, p, P_LEN, true) || sealed_write(b, p, P_LEN, true))
        return io_error(__func__, __LINE__);
    return 0;
}
// The recording was thrown away before it was finished (the switch was only flicked): what was
// noted about it at its start goes too, so that the name stands for nothing.
int analysis_capture_abandon(const char *name) {
    char a[256], b[256];
    uint8_t p[P_LEN],row[I_LEN];
    if (!name || strlen(name) >= ANALYSIS_NAME_SIZE || !card_number_width(name)) return AS_FORMAT;
    int status = capture_read(name, p);
    if (status) return status == AS_MISSING ? 0 : status;
    if (u32(p+48)) return AS_CONFLICT;
    {
        catalog_path(a,p+16,false);
        if (!sealed_read(a,row,I_LEN) && !memcmp(row+I_RECORD,p,16) &&
            !memcmp(row+I_CAPTURE,p+16,16) && valid_index_name(row) &&
            !strcmp((char *)row+I_NAME,name)) (void)unlink(a);
    }
    capture_paths(name, a, b);
    int e = 0;
    if (unlink(a) && errno != ENOENT)
        e = AS_IO;
    if (unlink(b) && errno != ENOENT)
        e = AS_IO;
    return e;
}
static int finish_capture(const char *name, uint32_t bytes, const uint8_t *hash, uint32_t first,
                          uint32_t until, uint32_t frames, bool whole, const uint8_t *journal) {
    if (!name || strlen(name) >= ANALYSIS_NAME_SIZE || !card_number_width(name)) return AS_FORMAT;
    uint8_t p[P_LEN];
    int e = capture_read_for(name, p, journal);
    if (e)
        return e;
    // A delayed second close must never change the clock of an already
    // finalized take, even if the later reference write would fail.
    if (journal) {
        if (memcmp(p + 16, journal, 16)) return AS_CONFLICT;
        if (u32(p + 48) && (u32(p + 32) || u32(p + 36) != until || u32(p + 40) != frames))
            return AS_CORRUPT;
    } else if (u32(p + 48)) return AS_CONFLICT;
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
int analysis_capture_finish(const char *name, uint32_t bytes, const uint8_t *hash, uint32_t first,
                            uint32_t until, uint32_t frames, bool whole) {
    return finish_capture(name, bytes, hash, first, until, frames, whole, NULL);
}
int analysis_capture_recovered(const char *name, const uint8_t capture[16], uint32_t frames) {
    if (!capture || zero(capture, 16) || !frames) return AS_FORMAT;
    return finish_capture(name, 0, NULL, 0, frames, frames, false, capture);
}
static int lookup_record(const char *name, uint8_t *r, bool existing) {
    char a[256], b[256], p[256];
    ref_paths(name, a, b);
    struct stat st;
    int path_error = resolve_audio(name, p, AUDIO_LOOKUP, &st);
    if (path_error) return path_error == AS_MISSING ? AS_DELETED : path_error;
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
        if (!valid_name(r) || strcmp((char *)r, name) || u32(r + R_SIZE) != (uint32_t)st.st_size)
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
    if (!provenance_error && (u32(provenance + 44) || (existing && !u32(provenance + 48))))
        return AS_CORRUPT;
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
        !card_number_width(name)) return AS_FORMAT;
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
static int end_result_scan(void);
int analysis_pause(void) {
    end_sweep();
    int err = end_result_scan();
    int pending = close_upload(true);
    return pending ? pending : err;
}
void analysis_init(const char *base, const analysis_hooks_t *h) {
    analysis_pause();
    capture_reader = NULL;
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
    int path_error = deletion_path(name, p);
    if (path_error) return path_error;
    struct stat st;
    bool missing = stat(p, &st) != 0;
    if (missing && errno != ENOENT) return AS_IO;
    if (!missing && (!S_ISREG(st.st_mode) || st.st_size != 0)) return e;
    if (!missing) {
        // A failed publication can leave an empty final next to the only
        // playable copy. Selecting an empty entry must not discard that copy.
        char partial[262];
        snprintf(partial, sizeof partial, "%s.part", p);
        if (!local_stat(partial, &st)) {
            if (!S_ISREG(st.st_mode) || st.st_size) return AS_CONFLICT;
        } else if (errno != ENOENT) return AS_IO;
    }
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
        if (!valid_name(r) || strcmp((char *)r, name)) return AS_CORRUPT;
    }
    return 0;
}

// Hold the record that was actually checked through the tombstone writes.
// The caller owns the mounted card. Do not reopen or allocate a second identity.
static int mark_deleted(const char *name, uint8_t r[R_LEN]) {
    int e = 0;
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

int analysis_delete(const char *name) {
    if (end_result_scan()) return AS_IO;
    char source[256];
    int e = deletion_path(name, source);
    if (e) return e;
    uint8_t v[16], r[R_LEN];
    e = volume(v);
    if (e) return e;
    e = deletion_record(name, r);
    if (e == AS_MISSING) return 0;
    return e ? e : mark_deleted(name, r);
}

static int remove_source(const char *name) {
    char p[256], partial[272];
    int path_error = deletion_path(name, p);
    if (path_error) return path_error;
    snprintf(partial, sizeof(partial), "%s.part", p);
    // A surviving recovery source must never recreate a deleted final recording.
    if (unlink(partial) && errno != ENOENT) return AS_IO;
    if (unlink(p) && errno != ENOENT) return AS_IO;
    if (hooks.source_removed && !hooks.source_removed(name)) return AS_IO;
    return 0;
}

static int prepare_recovery(const char *name, const uint8_t *record_id, analysis_recovery_t *expected) {
    if (!name || strlen(name) >= ANALYSIS_NAME_SIZE || !card_number_width(name)) return AS_FORMAT;
    char a[256], b[256], p[256];
    uint8_t r[R_LEN], other[R_LEN];
    ref_paths(name, a, b);
    int ea = sealed_read(a, r, R_LEN), eb = sealed_read(b, other, R_LEN);
    if (ea && eb) return ea == AS_MISSING && eb == AS_MISSING ? 0 : AS_CORRUPT;
    if (!ea && !eb && memcmp(r, other, R_DELETED)) return AS_CORRUPT;
    if (ea || (!eb && other[R_DELETED])) memcpy(r, other, R_LEN);
    if (!valid_name(r) || strcmp((char *)r, name)) return AS_CORRUPT;
    if (expected) {
        if (memcmp(record_id, r+R_ID, 16)) return AS_CONFLICT;
        if (!r[R_DELETED]) {
            if (!expected->finished || !u32(r+R_SIZE)) return AS_CORRUPT;
            expected->bytes = u32(r+R_SIZE);
            memcpy(expected->hash, r+R_HASH, 32);
        }
    }
    if (!r[R_DELETED]) return 0;
    int path_error = deletion_path(name, p);
    if (path_error) return path_error;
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

int analysis_prepare_recovery(const char *name) {
    return prepare_recovery(name, NULL, NULL);
}

int analysis_prepare_take_recovery(const char *name, const uint8_t capture[16],
                                   analysis_recovery_t *expected) {
    if (!expected || !capture || zero(capture,16) || !name ||
        strlen(name) >= ANALYSIS_NAME_SIZE || !card_number_width(name)) return AS_FORMAT;
    uint8_t entry[P_LEN];
    int e = capture_read_for(name, entry, capture);
    if (e) return e;
    if (memcmp(entry+16,capture,16)) return AS_CONFLICT;
    memset(expected,0,sizeof *expected);
    expected->finished = u32(entry+48) != 0;
    if (expected->finished) {
        expected->frames = u32(entry+40);
        if (u32(entry+32) || !expected->frames || u32(entry+36) != expected->frames)
            return AS_CORRUPT;
    }
    return prepare_recovery(name, entry, expected);
}

// A page belongs to the physical recording and one logical document. Pages
// are sealed before publication. Retrying the same page never appends twice.
static int history_page(const uint8_t *q, size_t n, const uint8_t *volume_id,
                        uint8_t *r, analysis_reply_fn reply, void *ctx) {
    bool write = q[0] == AS_HISTORY_APPEND;
    if (n < 129 || n > 129 + 3800 || write != (n > 129) || !valid_name(q + 1)) return AS_FORMAT;
    if (memcmp(volume_id, q + 41, 16)) return AS_VOLUME;
    uint32_t i = u32(q + 125);
    if (i > 8192 || (write && i == 8192)) return AS_LIMIT;
    int e = record((const char *)q + 1, r);
    if (e) return e;
    if (memcmp(r + R_ID, q + 57, 16) || u32(r + R_SIZE) != u32(q + 73) ||
        memcmp(r + R_HASH, q + 77, 32)) return AS_CONFLICT;
    if (stopped()) return AS_STOPPED;
    if (!zero(q + 109, 16)) {
        uint8_t t[T_LEN];
        e = head(r, q + 109, t);
        if (e || !u32(t + T_REV)) return e ? e : AS_MISSING;
    }
    char dir[256], doc[33], p[256];
    bundle_dir(dir, r + R_ID);
    if (strlen(dir) > 190) return AS_LIMIT;
    hex(doc, q + 109, 16);
    snprintf(p, sizeof(p), "%.190s/h%s%08x.log", dir, doc, (unsigned)i);
    struct stat st;
    if (stat(p, &st) == 0) {
        if (st.st_size <= 32 || st.st_size > 3832) return AS_CORRUPT;
        size_t len = (size_t)st.st_size - 32;
        uint8_t *buf = malloc(len);
        if (!buf) return AS_BUSY;
        e = sealed_read(p, buf, len);
        if (!e && write && (len != n - 129 || memcmp(q + 129, buf, len))) e = AS_CONFLICT;
        if (!e && !write) reply(ctx, 0, 0, (uint32_t)len, buf, len);
        free(buf);
        if (e || !write) return e;
    } else {
        if (errno != ENOENT) return AS_IO;
        if (write) {
            if (hooks.free_bytes && hooks.free_bytes() < 1024 * 1024 + n) return AS_SPACE;
            char tmp[256];
            if (i) {
                snprintf(tmp, sizeof(tmp), "%.190s/h%s%08x.log", dir, doc, (unsigned)i - 1);
                if (!exists(tmp)) return AS_CONFLICT;
            }
            if (mkdir_ok(dir)) return AS_IO;
            snprintf(tmp, sizeof(tmp), "%.190s/history.tmp", dir);
            e = sealed_write(tmp, q + 129, n - 129, false);
            if (e || stopped()) return e ? e : AS_STOPPED;
            if (rename(tmp, p)) return AS_IO;
        }
    }
    reply(ctx, 0, 0, 0, NULL, 0);
    return 0;
}

// Most originals on a large card may never have had results. Walk the
// smaller commit directory once, without opening or repairing originals.
// Collisions cause additional checks only. Any incomplete walk discards
// the entire answer. A controller can then use ordinary per-file discovery.
enum { HINT_BYTES = 1024 };
static int flag_result(uint8_t *bits, const uint8_t *name) {
    if (!valid_name(name)) return AS_CORRUPT;
    long number = card_file_number((const char *)name);
    if (number <= 0) return AS_CORRUPT;
    bits[(number >> 3) % HINT_BYTES] |= (uint8_t)(1u << (number & 7));
    return 0;
}
// Keep only the two directory handles and one bitmap. Nothing is written to
// the card. The continuation is single-use and valid only on this mount.
typedef struct {
    DIR *folders, *files;
    char directory[256], id[33];
    uint8_t answer[32 + HINT_BYTES]; // volume, next token, complete bitmap
    unsigned pages;
} result_scan_t;
static result_scan_t *scan;

static int close_result_dirs(void) {
    int err = 0;
    if (scan->files && closedir(scan->files)) err = AS_IO;
    if (scan->folders && closedir(scan->folders)) err = AS_IO;
    scan->files = scan->folders = NULL;
    return err;
}
static int end_result_scan(void) {
    if (!scan) return 0;
    int err = close_result_dirs();
    free(scan);
    scan = NULL;
    return err;
}

// Legacy readers get exactly one bounded response. Paged readers can stop
// between entries, even inside a directory with many saved revisions.
// A continuation contains no bits. Only EOF on both directories can say
// that an original definitely has no published result.
static int scan_results(bool paged, uint8_t *t, bool *complete) {
    uint64_t start = monotonic_ms();
    unsigned entries = 0, directories = 0, commits = 0;
    *complete = false;
    if (++scan->pages > 2048) return AS_LIMIT;
    for (;;) {
        if (stopped()) return AS_STOPPED;
        uint64_t elapsed = monotonic_ms() - start;
        if (paged && entries && (directories >= 32 || commits >= 32 || entries >= 256 || elapsed >= 450)) return 0;
        if (elapsed >= 1500) return AS_LIMIT;
        errno = 0;
        struct dirent *entry = readdir(scan->files ? scan->files : scan->folders);
        if (!entry) {
            if (errno) return AS_IO;
            if (!scan->files) {
                *complete = true;
                return close_result_dirs();
            }
            DIR *done = scan->files;
            scan->files = NULL;
            if (closedir(done)) return AS_IO;
            continue;
        }
        if (++entries > 2048) return AS_LIMIT;
        if (!scan->files) {
            if (strlen(entry->d_name) != 32) continue;
            if (++directories > 256) return AS_LIMIT;
            memcpy(scan->id, entry->d_name, sizeof scan->id);
            snprintf(scan->directory, sizeof scan->directory, "%s/LX/analysis/%s", root, scan->id);
            scan->files = opendir(scan->directory);
            if (!scan->files) return AS_IO;
            continue;
        }
        if (strlen(entry->d_name) != 39 || strcmp(entry->d_name + 32, ".commit")) continue;
        if (++commits > 256) return AS_LIMIT;
        char pathbuf[256], actual[33];
        snprintf(pathbuf, sizeof pathbuf, "%.210s/%.39s", scan->directory, entry->d_name);
        int err = sealed_read(pathbuf, t, T_LEN);
        if (err) return err;
        hex(actual, t + T_ID, 16);
        if (strcmp(actual, scan->id) || memcmp(t + T_VOLUME, scan->answer, 16) ||
            !u32(t + T_REV) || u32(t + T_COUNT) > 8) return AS_CORRUPT;
        err = flag_result(scan->answer + 32, t);
        for (unsigned i = 0; !err && i < u32(t + T_COUNT); ++i)
            err = flag_result(scan->answer + 32, t + T_REFS + i * 92);
        if (err) return err;
    }
}

static int result_page(const uint8_t *q, size_t n, uint8_t *t, analysis_reply_fn reply, void *ctx) {
    bool paged = q[0] == AS_RESULT_PAGE;
    if (n != (paged ? 33u : 17u)) return AS_FORMAT;
    uint8_t v[16];
    int err = analysis_existing_volume(v);
    if (err || memcmp(v, q + 1, 16)) {
        end_result_scan();
        return err && err != AS_MISSING ? err : AS_VOLUME;
    }
    if (!paged || zero(q + 17, 16)) {
        err = end_result_scan();
        if (err) return err;
        scan = calloc(1, sizeof *scan);
        if (!scan) return AS_LIMIT;
        memcpy(scan->answer, v, 16);
        snprintf(scan->directory, sizeof scan->directory, "%s/LX/analysis", root);
        scan->folders = opendir(scan->directory);
        if (!scan->folders) { end_result_scan(); return AS_IO; }
    } else if (!scan || memcmp(q + 1, scan->answer, 32)) {
        return AS_CONFLICT;
    }
    bool complete;
    err = scan_results(paged, t, &complete);
    if (!err && stopped()) err = AS_STOPPED;
    if (!err && (analysis_existing_volume(v) || memcmp(v, scan->answer, 16))) err = AS_VOLUME;
    if (!err && !complete) {
        uint8_t next[16];
        as_random(next, sizeof next);
        if (zero(next, 16) || !memcmp(next, scan->answer + 16, 16)) {
            err = AS_LIMIT;
        } else {
            memcpy(scan->answer + 16, next, 16);
            if (reply(ctx, 0, 0, 32, scan->answer, 32)) return 0;
        }
    } else if (!err) {
        memset(scan->answer + 16, 0, 16);
        uint8_t *out = scan->answer + (paged ? 0 : 16);
        if (!paged) memcpy(out, v, 16);
        size_t size = (paged ? 32 : 16) + HINT_BYTES;
        reply(ctx, 0, 0, size, out, size);
    }
    end_result_scan();
    return err;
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
    if (q[0] == AS_RESULT_HINTS || q[0] == AS_RESULT_PAGE) {
        err = result_page(q, n, h, reply, ctx);
        if (!err) return;
        goto finish;
    }
    // Another operation may create, prune or remove a result. Never
    // resume an old directory walk after it, even under the same name.
    if (q[0] != AS_INFO && (err = end_result_scan()) != 0) goto finish;
    if (q[0] == AS_CAPTURE_FIND) {
        if (n != 33) { err=AS_FORMAT; goto finish; }
        char name[ANALYSIS_NAME_SIZE];
        err=analysis_catalog_find(q+1,q+17,name);
        if (err) goto finish;
        reply(ctx,0,0,sizeof name,name,sizeof name);
        return;
    }
    if (q[0] == AS_CAPTURE_HINT) {
        // A directory search must never repair or create a reference for an
        // unrelated file. Check the medium on every request, including misses.
        if (n != 57 || !valid_name(q + 1)) {
            err = AS_FORMAT;
            goto finish;
        }
        err = analysis_existing_volume(v);
        if (err == AS_MISSING || (!err && memcmp(v, q + 41, 16))) err = AS_CONFLICT;
        if (err) goto finish;
        if (stopped()) { err = AS_STOPPED; goto finish; }
        uint8_t provenance[P_LEN];
        err = capture_read((char *)q + 1, provenance);
        if (err) goto finish;
        // Only an ID. This does not attest to size, deletion, or frame coverage.
        reply(ctx, 0, 0, 16, provenance + 16, 16);
        return;
    }
    err = volume(v);
    if (err)
        goto finish;
    switch (q[0]) {
    case AS_INFO:
        memcpy(out, v, 16);
        put32(out + 16, ANALYSIS_BUNDLE_MAX);
        put32(out + 20, ANALYSIS_REQUEST_MAX);
        put32(out + 24, 128u | 64u | 32u | 16u | (capture_reader ? 15u : 7u));
        reply(ctx, 0, 0, 28, out, 28);
        return;
    case AS_CAPTURE_PROOF: {
        if (!capture_reader) { err = AS_UNSUPPORTED; break; }
        if (n != 109 || !valid_name(q + 1)) { err = AS_FORMAT; break; }
        if (memcmp(v, q + 41, 16)) { err = AS_VOLUME; break; }
        err = record((const char *)q + 1, r);
        if (err) break;
        if (memcmp(r + R_ID, q + 57, 16) || u32(r + R_SIZE) != u32(q + 73) ||
            memcmp(r + R_HASH, q + 77, 32)) { err = AS_CONFLICT; break; }
        if (stopped()) { err = AS_STOPPED; break; }
        uint8_t p[LX_CAPTURE_PROOF_SIZE] = {0};
        err = capture_reader(q + 41, p);
        if (err == AS_MISSING) { reply(ctx, 0, 0, 0, NULL, 0); return; }
        if (err) break;
        if (memcmp(p, "LXCP", 4) || p[4] != 1 || p[5] > 2 || p[6] > 1 || p[7] ||
            memcmp(p + 8, q + 41, 68) ||
            u32(p + 80) || !clock_fields(p[5], u32(p + 76)) ||
            (!p[6] && (!p[5] || !zero(p + 84, 96))) ||
            (p[6] && (zero(p + 84, 32) || zero(p + 116, 32) || zero(p + 148, 32)))) {
            err = AS_CORRUPT; break;
        }
        reply(ctx, 0, 0, sizeof(p), p, sizeof(p));
        return;
    }
    case AS_HISTORY_READ:
    case AS_HISTORY_APPEND:
        err = history_page(q, n, v, r, reply, ctx);
        if (!err) return;
        break;
    case AS_DELETE_VERIFIED: {
        // opcode, filename[40], volume[16], record[16], audio size u32, SHA-256[32].
        if (n != 109 || !valid_name(q + 1)) { err = AS_FORMAT; break; }
        if (memcmp(v, q + 41, 16)) { err = AS_VOLUME; break; }
        char p[256]; err = deletion_path((const char *)q + 1, p);
        if (err) break;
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
        // A stale list, even with an old reference, is not permission to
        // erase the only remaining .part. Missing audio is accepted only
        // when replaying a deletion that was already durably authorized.
        if (!present && (!r[R_DELETED] || (!bytes && u32(r + R_SIZE)))) {
            err = AS_CONFLICT; break;
        }
        if (bytes && (memcmp(r + R_ID, q + 57, 16) || u32(r + R_SIZE) != bytes ||
                      memcmp(r + R_HASH, q + 77, 32))) { err = AS_CONFLICT; break; }
        if (present && bytes) {
            uint8_t hash[32];
            err = file_hash(p, bytes, true, hash);
            if (!err && memcmp(hash, q + 77, 32)) err = AS_CORRUPT;
            if (err) break;
        }
        err = mark_deleted((const char *)q + 1, r);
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
