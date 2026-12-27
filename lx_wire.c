// SPDX-License-Identifier: Apache-2.0
#include "lx_wire.h"
#include <string.h>

typedef struct { const uint8_t *p; size_t left; bool bad; } reader;
static const char *const shapes[] = LX_ARG_SHAPES;

static unsigned width(uint64_t value) {
    return value < 24 ? 0 : value <= 255 ? 1 : value <= 65535 ? 2 :
           value <= UINT32_MAX ? 4 : 8;
}

static uint64_t field(reader *r, unsigned tag) {
    if (r->bad || !r->left || (*r->p >> 5) != tag) {
        r->bad = true;
        return 0;
    }
    const unsigned info = *r->p++ & 31;
    r->left--;
    if (info < 24) return info;
    if (info > 27 || (1u << (info - 24)) > r->left) {
        r->bad = true;
        return 0;
    }
    const unsigned bytes = 1u << (info - 24);
    r->left -= bytes;
    uint64_t value = 0;
    for (unsigned i = 0; i < bytes; i++) value = value << 8 | *r->p++;
    if (width(value) != bytes || value > LX_MAX_INTEGER) r->bad = true;
    return value;
}

bool lx_decode(lx_request *out, const uint8_t *data, size_t size, uint64_t expected) {
    if (!out || !data || !size || size > LX_MAX_MESSAGE || !expected || expected > LX_MAX_SEQUENCE)
        return false;
    reader r = { data, size, false };
    uint64_t count = field(&r, 4);
    if (field(&r, 0) != LX_WIRE) return false;
    *out = (lx_request){0};
    out->seq = field(&r, 0);
    out->op = field(&r, 0);
    if (r.bad || out->seq != expected || (expected == 1 && out->op != LX_OP_OPEN)) return false;
    const char *shape = out->op < sizeof(shapes)/sizeof(*shapes) ? shapes[out->op] : "";
    if (count != strlen(shape)+3 || count > 8) return false;
    for (unsigned i = 0; shape[i]; ++i) {
        if (shape[i] == 'u') {
            out->arg[i] = field(&r, 0);
        } else {
            uint64_t n = field(&r, 2);
            if (r.bad || n > r.left || n > LX_MAX_READ ||
                (shape[i] == 'i' && n != 16) || (shape[i] == 'h' && n != 32)) return false;
            if (shape[i] == 'i') out->id = r.p;
            else { out->blob = r.p; out->size = (size_t)n; }
            r.p += (size_t)n;
            r.left -= (size_t)n;
        }
    }
    return !r.bad && r.left == 0;
}

static void emit(lx_writer *w, const void *p, size_t size) {
    if (w->failed || w->used > LX_MAX_MESSAGE || size > LX_MAX_MESSAGE - w->used || (size && !p)) {
        w->failed = true;
        return;
    }
    if (size) memcpy(w->data+w->used, p, size);
    w->used += size;
}

static void put(lx_writer *w, unsigned tag, uint64_t value) {
    if (value > LX_MAX_INTEGER) { w->failed = true; return; }
    uint8_t h[9];
    const unsigned n = width(value);
    h[0] = (uint8_t)((tag << 5) | (!n ? value : n == 1 ? 24 : n == 2 ? 25 : n == 4 ? 26 : 27));
    for (unsigned i = n; i; i--) { h[i] = (uint8_t)value; value >>= 8; }
    emit(w, h, n+1);
}
void lx_array(lx_writer *w, unsigned n) {
    if (n > 16) w->failed = true;
    put(w, 4, n);
}
void lx_uint(lx_writer *w, uint64_t n) { put(w, 0, n); }
void lx_bytes(lx_writer *w, const void *p, size_t n) {
    if (n > LX_MAX_READ) w->failed = true;
    put(w, 2, n);
    emit(w, p, n);
}
void lx_text(lx_writer *w, const char *p) {
    if (!lx_valid_name(p)) { w->failed = true; return; }
    size_t n = strlen(p);
    put(w, 3, n);
    emit(w, p, n);
}
bool lx_valid_name(const char *name) {
    if (!name || !*name) return false;
    bool non_space = false;
    for (unsigned i = 0; i <= LX_MAX_LABEL;) {
        uint32_t ch = (unsigned char)name[i++];
        if (!ch) return non_space;
        if (ch >= 128) {
            if (ch < 0xc2 || ch > 0xf4) return false;
            unsigned n = ch < 0xe0 ? 1 : ch < 0xf0 ? 2 : 3;
            if (i + n > LX_MAX_LABEL) return false;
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
