// SPDX-License-Identifier: Apache-2.0
#include "lx_device.h"
#include <string.h>

// Definite arrays, bytes and uint32. No general-purpose object tree or recursion.
typedef struct { const uint8_t *p; size_t left; bool bad; } reader;
typedef struct { uint8_t *p; size_t len; bool bad; } writer;

static uint32_t get(reader *r, unsigned major) {
    if (!r->left || r->bad || (*r->p >> 5) != major) { r->bad = true; return 0; }
    unsigned a = *r->p++ & 31u;
    --r->left;
    if (a < 24) return a;
    if (a > 26) { r->bad = true; return 0; }
    unsigned n = 1u << (a - 24u);
    if (n > r->left) { r->bad = true; return 0; }
    uint32_t x = 0;
    r->left -= n;
    for (unsigned i = 0; i < n; ++i) x = (x << 8) | *r->p++;
    if (x < (n == 1 ? 24u : n == 2 ? 256u : 65536u)) r->bad = true;
    return x;
}

static void emit(writer *w, const void *src, size_t n) {
    if (w->bad || n > LX_MAX_MESSAGE - w->len) { w->bad = true; return; }
    memcpy(w->p + w->len, src, n);
    w->len += n;
}
static void put(writer *w, unsigned major, uint32_t x) {
    uint8_t hdr[5];
    unsigned n = x < 24 ? 0 : x <= 255 ? 1 : x <= 65535 ? 2 : 4;
    hdr[0] = (uint8_t)((major << 5) | (n == 0 ? x : n == 1 ? 24u : n == 2 ? 25u : 26u));
    for (unsigned i = n; i; --i) { hdr[i] = (uint8_t)x; x >>= 8; }
    emit(w, hdr, n + 1);
}
static void number(writer *w, uint32_t x) { put(w, 0, x); }
static void bytes(writer *w, const void *p, unsigned n) { put(w, 2, n); emit(w, p, n); }
bool lx_valid_name(const char *name) {
    if (!name || !*name) return false;
    bool non_space = false;
    for (unsigned i = 0; i <= LX_NAME_BYTES;) {
        uint32_t ch = (unsigned char)name[i++];
        if (!ch) return non_space;
        if (ch >= 128) {
            if (ch < 0xc2 || ch > 0xf4) return false;
            unsigned n = ch < 0xe0 ? 1 : ch < 0xf0 ? 2 : 3;
            if (i + n > LX_NAME_BYTES) return false;
            ch &= (1u << (6 - n)) - 1;
            uint32_t lo = n == 1 ? 0x80 : n == 2 ? 0x800 : 0x10000;
            while (n--) {
                unsigned tail = (unsigned char)name[i++];
                if ((tail & 0xc0) != 0x80) return false;
                ch = (ch << 6) | (tail & 63);
            }
            if (ch < lo || ch > 0x10ffff || (ch >= 0xd800 && ch <= 0xdfff)) return false;
        }
        if (ch < 32 || (ch >= 127 && ch <= 159) || ch == 0x61c || ch == 0xfeff ||
            (ch >= 0x200b && ch <= 0x200f) || (ch >= 0x2028 && ch <= 0x202e) ||
            (ch >= 0x2066 && ch <= 0x2069)) return false;
        if (ch != 32 && ch != 0xa0 && ch != 0x1680 && !(ch >= 0x2000 && ch <= 0x200a) &&
            ch != 0x202f && ch != 0x205f && ch != 0x3000) non_space = true;
    }
    return false;
}
static void label(writer *w, const char *s) {
    put(w, 3, (uint32_t)strlen(s));
    emit(w, s, strlen(s));
}
static void close_file(lx_session *s) {
    if (s->selected) {
        if (s->src->close) s->src->close(s->src->ctx, &s->record);
        s->selected = false;
    }
}
static void stop_live(lx_session *s) {
    if (s->streaming) {
        s->src->stop(s->src->ctx);
        s->streaming = false;
    }
}
void lx_init(lx_session *s, const lx_source *src) {
    memset(s, 0, sizeof(*s));
    s->src = src;
    s->next_request = 1;
}
void lx_end(lx_session *s) {
    close_file(s);
    stop_live(s);
    memset(s, 0, sizeof(*s));
    s->finished = true;
}

static lx_result dispatch(lx_session *s, uint32_t op, uint32_t arg, uint32_t off, uint32_t max,
                          const uint8_t *id, writer *w, unsigned *fields) {
    const lx_source *src = s->src;
    void *ctx = src->ctx;
    if (op == LX_OPEN) {
        if (s->opened || !lx_valid_name(src->name) || !src->caps || (src->caps & ~3u)) return LX_BAD_DATA;
        if (src->caps & LX_CAP_FILES) {
            if (!src->count || !src->list || !src->read) return LX_BAD_DATA;
            size_t total = src->count(ctx);
            if (total > LX_MAX_FILES) return LX_BAD_DATA;
            s->total = (uint32_t)total;
        }
        if ((src->caps & LX_CAP_LIVE) && (!src->start || !src->pull || !src->stop)) return LX_BAD_DATA;
        label(w, src->name);
        number(w, src->caps);
        number(w, LX_MAX_READ);
        number(w, s->total);
        *fields = 4;
        s->opened = true;
        return LX_OK;
    }
    if (!s->opened) return LX_DENIED;
    if (op >= LX_INFO && op <= LX_CLOSE && !(src->caps & LX_CAP_FILES)) return LX_UNSUPPORTED;
    if (op >= LX_LIVE_START && op <= LX_LIVE_STOP && !(src->caps & LX_CAP_LIVE)) return LX_UNSUPPORTED;
    if (s->streaming && op != LX_LIVE_PULL && op != LX_LIVE_STOP) return LX_BUSY;
    if (op == LX_CLOSE) { close_file(s); return LX_OK; }
    if (op == LX_INFO) {
        if (arg >= s->total) return LX_BAD_RANGE;
        close_file(s);
        lx_record *f = &s->record;
        memset(f, 0, sizeof(*f));
        lx_result res = src->list(ctx, arg, f);
        if (res != LX_OK) return res;
        s->selected = true;
        if (!f->revision || !f->bytes || f->bytes > LX_MAX_OBJECT || !lx_valid_name(f->title) ||
            (f->format != LX_FORMAT_OGG && f->format != LX_FORMAT_WAV)) {
            close_file(s);
            return LX_BAD_DATA;
        }
        bytes(w, f->id, 16);
        number(w, f->revision);
        number(w, f->bytes);
        bytes(w, f->sha256, 32);
        label(w, f->title);
        number(w, f->format);
        *fields = 6;
        return LX_OK;
    }
    if (op == LX_READ) {
        const lx_record *f = &s->record;
        if (!s->selected || arg != f->revision || memcmp(id, f->id, 16)) return LX_STALE;
        if (off >= f->bytes || !max || max > LX_MAX_READ) return LX_BAD_RANGE;
        uint32_t n = f->bytes - off;
        if (n > max) n = max;
        memset(s->buffer.file, 0, n);
        lx_result res = src->read(ctx, f, off, s->buffer.file, n);
        if (res != LX_OK) { close_file(s); return res; }
        number(w, off);
        bytes(w, s->buffer.file, n);
        *fields = 2;
        return LX_OK;
    }
    if (op == LX_LIVE_START) {
        close_file(s);
        lx_result res = src->start(ctx);
        s->streaming = res == LX_OK;
        s->next_frame = 0;
        if (s->streaming) {
            number(w, 16000);
            number(w, LX_OPUS_SAMPLES);
            *fields = 2;
        }
        return res;
    }
    if (op == LX_LIVE_STOP) { stop_live(s); return LX_OK; }
    if (op == LX_LIVE_PULL) {
        if (!s->streaming) return LX_DENIED;
        lx_audio *a = &s->buffer.batch;
        memset(a, 0, sizeof(*a));
        lx_result res = src->pull(ctx, a);
        if (res != LX_OK) { stop_live(s); return res; }
        if (a->count > LX_MAX_LIVE || a->first < s->next_frame ||
            a->first > UINT32_MAX - a->count) { stop_live(s); return LX_BAD_DATA; }
        number(w, a->first);
        number(w, a->last ? 1 : 0);
        put(w, 4, a->count);
        for (unsigned i = 0; i < a->count; ++i) {
            if (!a->lengths[i] || a->lengths[i] > LX_MAX_PACKET) { stop_live(s); return LX_BAD_DATA; }
            bytes(w, a->data[i], a->lengths[i]);
        }
        s->next_frame = a->first + a->count;
        if (a->last) stop_live(s);
        *fields = 3;
        return LX_OK;
    }
    if (op == LX_REVOKE && src->revoke) {
        close_file(s);
        lx_result res = src->revoke(ctx);
        if (res == LX_OK) s->finished = true;
        return res;
    }
    return LX_UNSUPPORTED;
}

size_t lx_handle(lx_session *s, const uint8_t *request, size_t n, uint8_t response[LX_MAX_MESSAGE]) {
    if (!s || !s->src || !request || !response || !n || n > LX_MAX_MESSAGE || s->finished) return 0;
    reader r = {request, n, false};
    uint32_t fields = get(&r, 4);
    if (get(&r, 0) != LX_WIRE) return 0;
    uint32_t seq = get(&r, 0);
    if (seq != s->next_request || !seq || seq == UINT32_MAX) return 0;
    uint32_t op = get(&r, 0);
    uint32_t arg = 0, off = 0, max = 0;
    const uint8_t *id = NULL;
    if (fields != (op == LX_READ ? 7u : op == LX_INFO ? 4u : 3u)) return 0;
    if (op == LX_INFO) arg = get(&r, 0);
    if (op == LX_READ) {
        if (get(&r, 2) != 16 || r.left < 16) return 0;
        id = r.p;
        r.p += 16;
        r.left -= 16;
        arg = get(&r, 0);
        off = get(&r, 0);
        max = get(&r, 0);
    }
    if (r.bad || r.left) return 0;  // Never act on an incompletely decoded command.
    ++s->next_request;
    writer w = {response, 1, false};
    number(&w, LX_WIRE);
    number(&w, seq);
    number(&w, op);
    size_t status = w.len;
    number(&w, 0);
    unsigned count = 0;
    lx_result res = dispatch(s, op, arg, off, max, id, &w, &count);
    if ((unsigned)res > LX_CANCELLED || w.bad) return 0;
    if (res != LX_OK) { w.len = status + 1; count = 0; }
    response[status] = (uint8_t)res;
    response[0] = (uint8_t)(0x84 + count);
    return w.len;
}
