// SPDX-License-Identifier: Apache-2.0
// User-managed copies of phone recordings. See deposit_store.h.
#include "deposit_store.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "analysis_crypto.h"
#include "analysis_store.h"

#define HEAD_MAGIC  "LXD1"
#define HEAD_LEN    (4 + 4 + 4 + DEPOSIT_SUM_LEN + 1 + DEPOSIT_LABEL_MAX)
#define PATH_ROOM   320
#define BLOCK       4096

typedef struct {
    uint32_t size, time;
    uint8_t  sum[DEPOSIT_SUM_LEN];
    uint8_t  label_len;
    char     label[DEPOSIT_LABEL_MAX];
} head_t;

static char s_root[200];
static deposit_hooks_t s_hooks;
static int s_put = -1, s_get = -1;
static uint32_t s_put_at, s_put_size;
static char s_put_path[PATH_ROOM];

static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static void path_of(char *out, const uint8_t id[DEPOSIT_ID_LEN], const char *ext)
{
    static const char digits[] = "0123456789abcdef";
    int n = snprintf(out, PATH_ROOM, "%s/LX/phone/", s_root);
    for (int i = 0; i < DEPOSIT_ID_LEN; i++) {
        out[n++] = digits[id[i] >> 4];
        out[n++] = digits[id[i] & 15];
    }
    snprintf(out + n, PATH_ROOM - (size_t)n, ".%s", ext);
}

// The size of the file, or -1 when it is not there.
static long size_of(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode) ? (long)st.st_size : -1;
}

static bool folders(void)
{
    char dir[PATH_ROOM];
    snprintf(dir, sizeof(dir), "%s/LX", s_root);
    if (mkdir(dir, 0777) != 0 && errno != EEXIST) return false;
    snprintf(dir, sizeof(dir), "%s/LX/phone", s_root);
    return mkdir(dir, 0777) == 0 || errno == EEXIST;
}

static bool head_read(const char *path, head_t *h)
{
    uint8_t raw[HEAD_LEN];
    FILE *f = fopen(path, "rb");
    if (f == NULL) return false;
    const bool whole = fread(raw, 1, HEAD_LEN, f) == HEAD_LEN;
    fclose(f);
    if (!whole || memcmp(raw, HEAD_MAGIC, 4) != 0 || raw[44] > DEPOSIT_LABEL_MAX) return false;
    h->size = u32(raw + 4);
    h->time = u32(raw + 8);
    memcpy(h->sum, raw + 12, DEPOSIT_SUM_LEN);
    h->label_len = raw[44];
    memcpy(h->label, raw + 45, DEPOSIT_LABEL_MAX);
    return true;
}

static bool head_write(const char *path, const head_t *h)
{
    uint8_t raw[HEAD_LEN] = { 0 };
    memcpy(raw, HEAD_MAGIC, 4);
    put32(raw + 4, h->size);
    put32(raw + 8, h->time);
    memcpy(raw + 12, h->sum, DEPOSIT_SUM_LEN);
    raw[44] = h->label_len;
    memcpy(raw + 45, h->label, h->label_len);
    FILE *f = fopen(path, "wb");
    if (f == NULL) return false;
    bool ok = fwrite(raw, 1, HEAD_LEN, f) == HEAD_LEN && fflush(f) == 0 && fsync(fileno(f)) == 0;
    ok = fclose(f) == 0 && ok;
    return ok;
}

static bool is_suffix(const char *name, const char *suffix)
{
    const size_t n = strlen(name), m = strlen(suffix);
    return n == 2 * DEPOSIT_ID_LEN + m && strcmp(name + n - m, suffix) == 0;
}

// Count sealed and unfinished records independently. Never turn a failed
// directory scan into a grant. A replacement reuses its existing slot.
static int copy_count(const uint8_t *skip, int *kept, int *pending)
{
    char dir[PATH_ROOM], other[2 * PATH_ROOM], mine[PATH_ROOM] = "";
    snprintf(dir, sizeof(dir), "%s/LX/phone", s_root);
    const char *own = NULL;
    if (skip != NULL) {
        path_of(mine, skip, "head");
        own = strrchr(mine, '/') + 1;
    }
    *kept = *pending = 0;
    DIR *d = opendir(dir);
    if (d == NULL) return errno == ENOENT ? 0 : AS_IO;
    int err = 0;
    for (;;) {
        errno = 0;
        struct dirent *e = readdir(d);
        if (!e) {
            if (errno) err = AS_IO;
            break;
        }
        if (own && !strncmp(own, e->d_name, 2 * DEPOSIT_ID_LEN)) continue;
        if (is_suffix(e->d_name, ".new")) ++*pending;
        if (is_suffix(e->d_name, ".head")) {
            snprintf(other, sizeof(other), "%s/%.*s.lxz", dir, 2 * DEPOSIT_ID_LEN, e->d_name);
            if (size_of(other) >= 0) ++*kept;
            else if (errno != ENOENT) { err = AS_IO; break; }
        }
        if (*kept > 65534 || *pending > 65534) { err = AS_LIMIT; break; }
    }
    if (closedir(d) != 0) return AS_IO;
    return err;
}

static int quota(const uint8_t *id, bool starting)
{
    int kept, pending;
    int err = copy_count(id, &kept, &pending);
    if (err) return err;
    return kept >= DEPOSIT_MAX_COUNT || (starting && pending >= DEPOSIT_MAX_COUNT) ? AS_LIMIT : 0;
}

// During replacement keep the previous pair until the new header has its final
// name. FAT rename does not replace a destination. A .new still present means
// roll back, leaving the new bytes resumable. All moves are restartable.
static bool remove_if_present(const char *path)
{
    return unlink(path) == 0 || errno == ENOENT;
}

static int recover_swap(const uint8_t *id)
{
    char old[PATH_ROOM], backup[PATH_ROOM], fresh[PATH_ROOM], head[PATH_ROOM], lxz[PATH_ROOM], part[PATH_ROOM];
    path_of(old, id, "old");
    path_of(backup, id, "bak");
    if (size_of(old) < 0 && size_of(backup) < 0) return 0;
    path_of(fresh, id, "new");
    path_of(head, id, "head");
    path_of(lxz, id, "lxz");
    path_of(part, id, "part");
    if (size_of(fresh) < 0) {
        if (size_of(head) < 0 || size_of(lxz) < 0) return AS_IO;
        return remove_if_present(backup) && remove_if_present(old) ? 0 : AS_IO;
    }
    if (size_of(backup) >= 0) {
        if (size_of(lxz) >= 0 && (size_of(part) >= 0 || rename(lxz, part) != 0)) return AS_IO;
        if (rename(backup, lxz) != 0) return AS_IO;
    }
    if (size_of(old) >= 0 && (size_of(head) >= 0 || rename(old, head) != 0)) return AS_IO;
    return 0;
}

static bool read_id(const char *name, uint8_t *id)
{
    for (int i = 0; i < DEPOSIT_ID_LEN; i++) {
        const char *hex = "0123456789abcdef";
        const char *a = strchr(hex, name[2*i]), *b = strchr(hex, name[2*i+1]);
        if (!a || !b || !*a || !*b) return false;
        id[i] = (uint8_t)((a-hex)*16 + (b-hex));
    }
    return true;
}

// The listing may be the first request after power loss. Reopen after a
// rename so no directory position from before the repair is reused.
static int recover_folder(const char *dir)
{
    for (unsigned pass = 0; pass <= DEPOSIT_MAX_COUNT; pass++) {
        DIR *d = opendir(dir);
        if (d == NULL) return errno == ENOENT ? 0 : AS_IO;
        uint8_t id[DEPOSIT_ID_LEN];
        struct dirent *e;
        bool found = false;
        while ((e = readdir(d)) != NULL) {
            if ((is_suffix(e->d_name, ".old") || is_suffix(e->d_name, ".bak")) && read_id(e->d_name, id)) {
                found = true;
                break;
            }
        }
        closedir(d);
        if (!found) return 0;
        if (recover_swap(id)) return AS_IO;
    }
    return AS_IO;
}

// 0 and the checksum of the first [size] bytes of [path], or an AS_ code.
static int sum_of(const char *path, uint32_t size, uint8_t out[DEPOSIT_SUM_LEN])
{
    // Read directly into the hashing buffer. Verification runs with the
    // radio closed. A fragmented heap must not prevent an otherwise valid save.
    int fd = open(path, O_RDONLY);
    if (fd < 0) return AS_IO;
    size_t block = 4 * BLOCK;
    uint8_t *buf = malloc(block);
    if (!buf) {
        block = BLOCK;
        buf = malloc(block);
    }
    if (!buf) {
        close(fd);
        return AS_IO;
    }
    as_sha sha;
    as_start(&sha);
    int err = 0;
    uint32_t left = size;
    while (left > 0 && err == 0) {
        if (s_hooks.stop != NULL && s_hooks.stop()) {
            err = AS_STOPPED;
            break;
        }
        const size_t want = left < block ? left : block;
        if (read(fd, buf, want) != (ssize_t)want) err = AS_IO;
        else as_update(&sha, buf, want);
        left -= (uint32_t)want;
    }
    as_end(&sha, out);
    free(buf);
    close(fd);
    return err;
}

// A .new without a .part can mean zero bytes received OR an interrupted
// publish. Never apply a new description based on the old file's size alone.
// Also check the fast path for stale digests on older media.
static int matches(const char *path, const head_t *h, bool *same)
{
    *same = false;
    if (size_of(path) != (long)h->size) return 0;
    uint8_t actual[DEPOSIT_SUM_LEN];
    int err = sum_of(path, h->size, actual);
    if (!err) *same = memcmp(h->sum, actual, sizeof(actual)) == 0;
    return err;
}

static int finish(const uint8_t *id, const head_t *want, bool *done)
{
    char part[PATH_ROOM], lxz[PATH_ROOM], fresh[PATH_ROOM], head[PATH_ROOM];
    path_of(part, id, "part");
    path_of(lxz, id, "lxz");
    path_of(fresh, id, "new");
    path_of(head, id, "head");
    *done = false;
    if (size_of(part) >= 0) return 0;
    bool same;
    const int err = matches(lxz, want, &same);
    if (err || !same) return err;
    if (!remove_if_present(head) || rename(fresh, head) != 0) return AS_IO;
    *done = true;
    return 0;
}

void deposit_init(const char *root, const deposit_hooks_t *hooks)
{
    snprintf(s_root, sizeof(s_root), "%s", root);
    memset(&s_hooks, 0, sizeof(s_hooks));
    if (hooks != NULL) s_hooks = *hooks;
    s_put = s_get = -1;
}

void deposit_pause(void)
{
    deposit_put_close();
    deposit_get_close();
}

bool deposit_is_request(const uint8_t *q, size_t n)
{
    return q != NULL && n > 0 && q[0] >= DP_INFO && q[0] <= DP_DISCARD;
}

// What has come of the record [id] is to be [want]. 0 and how much of it is there, with [kept]
// when all of it is there and kept; or an AS_ code.
static int begin(const uint8_t id[DEPOSIT_ID_LEN], const head_t *want, uint32_t *there, bool *kept)
{
    char part[PATH_ROOM], lxz[PATH_ROOM], fresh[PATH_ROOM], head[PATH_ROOM];
    head_t has;
    path_of(part, id, "part");
    path_of(lxz, id, "lxz");
    path_of(fresh, id, "new");
    path_of(head, id, "head");
    *kept = false;
    *there = 0;
    if (want->size == 0) return AS_FORMAT;
    if (want->size > DEPOSIT_MAX_BYTES) return AS_LIMIT;
    if (!folders()) return AS_IO;
    int err = recover_swap(id);
    if (err) return err;
    if (head_read(head, &has) && has.size == want->size && memcmp(has.sum, want->sum, DEPOSIT_SUM_LEN) == 0) {
        err = matches(lxz, want, kept);
        if (err) return err;
        if (*kept) {
            if (!remove_if_present(part) || !remove_if_present(fresh)) return AS_IO;
            *there = want->size;
            return 0;
        }
    }
    // it was coming before: go on from where it stopped
    if (head_read(fresh, &has) && has.size == want->size && memcmp(has.sum, want->sum, DEPOSIT_SUM_LEN) == 0) {
        err = finish(id, &has, kept);
        if (err) return err;
        if (*kept) {
            *there = want->size;
            *kept = true;
            return 0;
        }
        const long had = size_of(part);
        if (had >= 0 && (uint32_t)had <= want->size) {
            *there = (uint32_t)had;
            return 0;
        }
    }
    // anew (another record under this id was coming, or nothing was)
    err = quota(id, true);
    if (err) return err;
    if (s_hooks.free_bytes) {
        uint64_t room = s_hooks.free_bytes();
        if (room < want->size || room - want->size < DEPOSIT_KEEP_FREE) return AS_SPACE;
    }
    if (!remove_if_present(part) || !remove_if_present(fresh)) return AS_IO;
    if (!head_write(fresh, want)) {
        unlink(fresh);
        return AS_IO;
    }
    return 0;
}

// The record that is coming under [id], and how much of it is there. 0, or AS_MISSING.
static int coming(const uint8_t id[DEPOSIT_ID_LEN], head_t *h, uint32_t *there)
{
    char part[PATH_ROOM], fresh[PATH_ROOM];
    path_of(part, id, "part");
    path_of(fresh, id, "new");
    if (!head_read(fresh, h)) return AS_MISSING;
    const long had = size_of(part);
    if (had > 0 && (uint64_t)had > h->size) return AS_CORRUPT;
    *there = had < 0 ? 0 : (uint32_t)had;
    return *there > h->size ? AS_CORRUPT : 0;
}

static int commit(const uint8_t id[DEPOSIT_ID_LEN], uint32_t *size)
{
    char part[PATH_ROOM], lxz[PATH_ROOM], fresh[PATH_ROOM], head[PATH_ROOM];
    head_t h, has;
    uint32_t there = 0;
    uint8_t sum[DEPOSIT_SUM_LEN];
    path_of(part, id, "part");
    path_of(lxz, id, "lxz");
    path_of(fresh, id, "new");
    path_of(head, id, "head");
    int err = recover_swap(id);
    if (err) return err;
    err = coming(id, &h, &there);
    if (err == AS_MISSING) {
        // said twice (the answer to the first was lost): it is kept
        if (head_read(head, &has) && size_of(lxz) == (long)has.size) {
            bool same;
            err = matches(lxz, &has, &same);
            if (err || !same) return err ? err : AS_CORRUPT;
            *size = has.size;
            return 0;
        }
        return AS_MISSING;
    }
    bool done = false;
    if (!err) err = finish(id, &h, &done);
    if (err) return err;
    if (done) {
        *size = h.size;
        return 0;
    }
    if (err == 0 && there != h.size) err = AS_CONFLICT;       // not all of it has come
    // Two different IDs may have begun while there was one slot left.
    if (!err) err = quota(id, false);
    if (!err) err = sum_of(part, h.size, sum);
    if (err) return err;  // keep resumable bytes on interruption or I/O failure
    if (err == 0 && memcmp(sum, h.sum, DEPOSIT_SUM_LEN) != 0) err = AS_CORRUPT;
    if (err != 0) {
        unlink(part);
        unlink(fresh);
        return err;
    }
    char backup[PATH_ROOM], old[PATH_ROOM];
    path_of(backup, id, "bak");
    path_of(old, id, "old");
    if ((size_of(head) >= 0 && rename(head, old) != 0) ||
        (size_of(lxz) >= 0 && rename(lxz, backup) != 0) ||
        rename(part, lxz) != 0 || rename(fresh, head) != 0) {
        recover_swap(id);
        return AS_IO;
    }
    // Leftover backup names are cleaned on the next request if interrupted.
    remove_if_present(backup);
    remove_if_present(old);
    *size = h.size;
    return 0;
}

static int list(uint16_t from, uint8_t mode, uint8_t *out, size_t room, size_t *used)
{
    char dir[PATH_ROOM], path[2 * PATH_ROOM];
    snprintf(dir, sizeof(dir), "%s/LX/phone", s_root);
    int err = recover_folder(dir);
    if (err) return err;
    const bool pending = mode == 2;
    const size_t extra = mode == 0 ? 0 : DEPOSIT_SUM_LEN + (pending ? 4 : 0);
    size_t n = 4;
    unsigned index = 0, next = 0xFFFF;
    DIR *d = opendir(dir);
    if (d == NULL && errno != ENOENT) return AS_IO;
    if (d != NULL) {
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            head_t h;
            if (!is_suffix(e->d_name, pending ? ".new" : ".head")) continue;
            snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
            if (!head_read(path, &h)) continue;
            snprintf(path, sizeof(path), "%s/%.*s.%s", dir, 2 * DEPOSIT_ID_LEN, e->d_name, pending ? "part" : "lxz");
            long bytes = size_of(path);
            if (!pending && bytes != (long)h.size) continue;
            if (pending && bytes < 0) {
                // A legacy commit may have renamed the data but not the header.
                snprintf(path, sizeof(path), "%s/%.*s.lxz", dir, 2 * DEPOSIT_ID_LEN, e->d_name);
                if (size_of(path) == (long)h.size) {
                    snprintf(path, sizeof(path), "%s/%.*s.head", dir, 2 * DEPOSIT_ID_LEN, e->d_name);
                    if (size_of(path) < 0) continue;
                }
                bytes = 0;
            }
            uint8_t record_id[DEPOSIT_ID_LEN];
            if (!read_id(e->d_name, record_id)) continue;
            if (index >= 65534) { closedir(d); return AS_LIMIT; }
            if (index++ < from) continue;
            if (next != 0xFFFF) continue;                     // (counted on, for the total)
            if (n + 25 + h.label_len + extra > room) {
                next = index - 1;
                continue;
            }
            memcpy(out+n, record_id, DEPOSIT_ID_LEN);
            put32(out + n + 16, h.size);
            put32(out + n + 20, h.time);
            out[n + 24] = h.label_len;
            memcpy(out + n + 25, h.label, h.label_len);
            n += 25 + h.label_len;
            if (mode) {
                memcpy(out + n, h.sum, DEPOSIT_SUM_LEN);
                n += DEPOSIT_SUM_LEN;
            }
            if (pending) {
                put32(out + n, (uint32_t)bytes);
                n += 4;
            }
        }
        closedir(d);
    }
    out[0] = (uint8_t)index;
    out[1] = (uint8_t)(index >> 8);
    out[2] = (uint8_t)next;
    out[3] = (uint8_t)(next >> 8);
    *used = n;
    return 0;
}

void deposit_handle(const uint8_t *q, size_t n, deposit_reply_fn reply, void *ctx)
{
    uint8_t out[16];
    int err = 0;
    if (!deposit_is_request(q, n)) {
        reply(ctx, AS_FORMAT, 0, 0, NULL, 0);
        return;
    }
    deposit_pause();                                          // nothing is left open across requests
    switch (q[0]) {
    case DP_INFO: {
        if (!folders()) { err = AS_IO; break; }
        char folder[PATH_ROOM];
        snprintf(folder, sizeof(folder), "%s/LX/phone", s_root);
        err = recover_folder(folder);
        if (err) break;
        const uint64_t free = s_hooks.free_bytes != NULL ? s_hooks.free_bytes() : 0;
        const uint64_t room = free > DEPOSIT_KEEP_FREE ? (free - DEPOSIT_KEEP_FREE) / 1024 : 0;
        out[0] = 1;
        put32(out + 1, DEPOSIT_MAX_BYTES);
        int kept, pending;
        err = copy_count(NULL, &kept, &pending);
        if (err) break;
        out[5] = (uint8_t)kept;
        out[6] = (uint8_t)(kept >> 8);
        put32(out + 7, room > 0xFFFFFFFFull ? 0xFFFFFFFFu : (uint32_t)room);
        reply(ctx, 0, 0, 11, out, 11);
        return;
    }
    case DP_BEGIN: {
        if (n < 58 || q[57] > DEPOSIT_LABEL_MAX || n != (size_t)58 + q[57]) { err = AS_FORMAT; break; }
        head_t want = { .size = u32(q + 17), .time = u32(q + 21), .label_len = q[57] };
        memcpy(want.sum, q + 25, DEPOSIT_SUM_LEN);
        memcpy(want.label, q + 58, q[57]);
        uint32_t there = 0;
        bool kept = false;
        err = begin(q + 1, &want, &there, &kept);
        if (err != 0) break;
        put32(out, there);
        put32(out + 4, want.size);
        out[8] = kept ? 1 : 0;
        reply(ctx, 0, 0, 9, out, 9);
        return;
    }
    case DP_WRITE: {
        if (n < 22) { err = AS_FORMAT; break; }
        head_t h;
        uint32_t there = 0;
        const uint32_t offset = u32(q + 17);
        const size_t len = n - 21;
        err = coming(q + 1, &h, &there);
        if (err != 0) break;
        if (offset > h.size || len > h.size - offset) { err = AS_FORMAT; break; }
        if (offset == there) {
            char part[PATH_ROOM];
            path_of(part, q + 1, "part");
            FILE *f = fopen(part, "ab");
            if (f == NULL) { err = AS_IO; break; }
            bool ok = fwrite(q + 21, 1, len, f) == len && fflush(f) == 0 && fsync(fileno(f)) == 0;
            ok = fclose(f) == 0 && ok;
            if (!ok) { err = AS_IO; break; }
            there += (uint32_t)len;
        }
        put32(out, there);
        reply(ctx, 0, 0, 4, out, 4);
        return;
    }
    case DP_COMMIT: {
        if (n != 17) { err = AS_FORMAT; break; }
        uint32_t size = 0;
        err = commit(q + 1, &size);
        if (err != 0) break;
        put32(out, size);
        reply(ctx, 0, 0, 4, out, 4);
        return;
    }
    case DP_LIST: {
        if (n != 3 && (n != 4 || q[3] > 2)) { err = AS_FORMAT; break; }
        uint8_t *buf = malloc(DEPOSIT_LIST_ROOM);
        if (buf == NULL) { err = AS_IO; break; }
        size_t used = 0;
        err = list((uint16_t)(q[1] | (q[2] << 8)), n == 4 ? q[3] : 0, buf, DEPOSIT_LIST_ROOM, &used);
        reply(ctx, (uint8_t)err, 0, (uint32_t)used, buf, used);
        free(buf);
        return;
    }
    case DP_READ: {
        if (n != 25) { err = AS_FORMAT; break; }
        uint32_t size = 0, length = u32(q + 21);
        if (length > DEPOSIT_READ_MAX) length = DEPOSIT_READ_MAX;
        err = deposit_get_open(q + 1, u32(q + 17), &size);
        if (err != 0) break;
        uint8_t *buf = malloc(length > 0 ? length : 1);
        if (buf == NULL) { deposit_get_close(); err = AS_IO; break; }
        const size_t got = deposit_get_read(buf, length);
        deposit_get_close();
        reply(ctx, 0, 0, (uint32_t)got, buf, got);
        free(buf);
        return;
    }
    case DP_DISCARD: {
        if (n != 53) { err = AS_FORMAT; break; }
        err = recover_swap(q + 1);
        if (err) break;
        head_t h;
        uint32_t there;
        err = coming(q + 1, &h, &there);
        if (err) break;
        if (memcmp(h.sum, q + 17, DEPOSIT_SUM_LEN) != 0 || there != u32(q + 49)) { err = AS_CONFLICT; break; }
        // Do not delete the only description left during a legacy interrupted
        // publish, and never rename or remove a committed file during discard.
        char path[PATH_ROOM];
        if (!there) {
            path_of(path, q + 1, "head");
            if (size_of(path) < 0) {
                path_of(path, q + 1, "lxz");
                if (size_of(path) >= 0) { err = AS_CONFLICT; break; }
            }
        }
        path_of(path, q + 1, "part");
        if (!remove_if_present(path)) { err = AS_IO; break; }
        path_of(path, q + 1, "new");
        if (!remove_if_present(path)) { err = AS_IO; break; }
        reply(ctx, 0, 0, 0, NULL, 0);
        return;
    }
    case DP_DELETE: {
        if (n != 17 && n != 49) { err = AS_FORMAT; break; }
        char path[PATH_ROOM];
        err = recover_swap(q + 1);
        if (err) break;
        // The extended request targets the completed copy the user selected.
        // A different upload, possibly from another phone, is independent.
        if (n == 49) {
            head_t h;
            path_of(path, q + 1, "head");
            if (size_of(path) < 0) { err = AS_MISSING; break; }
            if (!head_read(path, &h)) { err = AS_IO; break; }
            if (memcmp(q + 17, h.sum, DEPOSIT_SUM_LEN)) { err = AS_CONFLICT; break; }
        }
        static const char *const all[] = { "lxz", "head", "part", "new" };
        bool any = false;
        for (int i = 0; i < (n == 49 ? 2 : 4); i++) {
            path_of(path, q + 1, all[i]);
            if (unlink(path) == 0) any = true;
            else if (errno != ENOENT) { err = AS_IO; break; }
        }
        if (err) break;
        if (!any) { err = AS_MISSING; break; }
        reply(ctx, 0, 0, 0, NULL, 0);
        return;
    }
    default:
        err = AS_FORMAT;
        break;
    }
    reply(ctx, (uint8_t)err, 0, 0, NULL, 0);
}

int deposit_guard(const uint8_t id[DEPOSIT_ID_LEN], const uint8_t sum[DEPOSIT_SUM_LEN],
                  uint32_t size, const uint8_t *prior)
{
    if (!id || !sum || !size) return AS_FORMAT;
    int rc = recover_swap(id);
    if (rc) return rc;
    head_t h;
    char path[PATH_ROOM];
    path_of(path, id, "new");
    bool pending = size_of(path) >= 0;
    if (pending) {
        if (!head_read(path, &h)) return AS_CORRUPT;
        if (size != h.size || memcmp(sum, h.sum, DEPOSIT_SUM_LEN)) return AS_CONFLICT;
    } else {
        path_of(path, id, "part");
        if (size_of(path) >= 0) return AS_CONFLICT;
    }
    path_of(path, id, "head");
    if (size_of(path) < 0) {
        path_of(path, id, "lxz");
        if (size_of(path) >= 0 && !pending) return AS_CONFLICT;
        return prior ? AS_CONFLICT : AS_OK;
    }
    if (!head_read(path, &h)) return AS_CORRUPT;
    if (h.size == size && !memcmp(h.sum, sum, DEPOSIT_SUM_LEN)) return AS_OK;
    return prior && !memcmp(h.sum, prior, DEPOSIT_SUM_LEN) ? AS_OK : AS_CONFLICT;
}

int deposit_match(const uint8_t id[DEPOSIT_ID_LEN], const uint8_t sum[DEPOSIT_SUM_LEN],
                  uint32_t size, uint32_t offset, bool upload)
{
    if (!id || !sum || !size || offset >= size) return AS_FORMAT;
    head_t h;
    if (upload) {
        uint32_t at = 0;
        int err = coming(id, &h, &at);
        if (err) return err;
        if (at != offset) return AS_CONFLICT;
    } else {
        char head[PATH_ROOM];
        path_of(head, id, "head");
        if (!head_read(head, &h)) return AS_MISSING;
    }
    return h.size == size && !memcmp(h.sum, sum, DEPOSIT_SUM_LEN) ? AS_OK : AS_CONFLICT;
}

int deposit_put_open(const uint8_t id[DEPOSIT_ID_LEN], uint32_t *size, uint32_t *at)
{
    head_t h;
    uint32_t there = 0;
    deposit_put_close();
    const int err = coming(id, &h, &there);
    if (err != 0) return err;
    path_of(s_put_path, id, "part");
    // wifi_xfer batches the small TCP reads in its own buffer. Do not
    // reserve a second 8 KiB of internal RAM for the same bytes here.
    s_put = open(s_put_path, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (s_put < 0) return AS_IO;
    s_put_at = there;
    s_put_size = h.size;
    *size = h.size;
    *at = there;
    return 0;
}

size_t deposit_put_write(const uint8_t *data, size_t n)
{
    if (s_put < 0) return 0;
    if (n > s_put_size - s_put_at) n = s_put_size - s_put_at;
    const ssize_t done = write(s_put, data, n);
    if (done < 0) return 0;
    s_put_at += (uint32_t)done;
    return done;
}

uint32_t deposit_put_close(void)
{
    if (s_put < 0) return 0;
    const int sync_error = fsync(s_put);
    const int close_error = close(s_put);
    s_put = -1;
    if (sync_error || close_error) return 0;
    const long there = size_of(s_put_path);
    return there < 0 ? 0 : (uint32_t)there;
}

int deposit_get_open(const uint8_t id[DEPOSIT_ID_LEN], uint32_t offset, uint32_t *size)
{
    char lxz[PATH_ROOM], head[PATH_ROOM];
    head_t h;
    deposit_get_close();
    path_of(lxz, id, "lxz");
    path_of(head, id, "head");
    if (!head_read(head, &h) || size_of(lxz) != (long)h.size) return AS_MISSING;
    s_get = open(lxz, O_RDONLY);
    if (s_get < 0) return AS_IO;
    if (offset > h.size) offset = h.size;
    if (lseek(s_get, (off_t)offset, SEEK_SET) != (off_t)offset) {
        deposit_get_close();
        return AS_IO;
    }
    *size = h.size;
    return 0;
}

size_t deposit_get_read(uint8_t *buf, size_t room)
{
    const ssize_t n = s_get < 0 ? -1 : read(s_get, buf, room);
    return n > 0 ? (size_t)n : 0;
}

void deposit_get_close(void)
{
    if (s_get >= 0) {
        close(s_get);
        s_get = -1;
    }
}
