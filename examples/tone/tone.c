// SPDX-License-Identifier: Apache-2.0
// The three callbacks below are the only media-specific code for a read-only file.
#include "tone.h"
#include <string.h>
#include "sample.inc"   // built from the supplied file by scripts/fixture.py

static lx_result snapshot(void *ctx, lx_snapshot *out) {
    (void)ctx;
    memcpy(out->medium,sample_sha+16,16);
    out->generation=1;
    out->count=1;
    out->max_object=sizeof(sample_file);
    return LX_OK;
}
static bool authorized(void *ctx, uint32_t *grants) {
    lx_tone *t=ctx;
    return t->authorized && t->authorized(grants);
}
static lx_result list(void *ctx, uint64_t index, lx_record *out) {
    (void)ctx;
    if (index != 0) return LX_RANGE;
    memcpy(out->id, sample_sha, 16);
    memcpy(out->capture, sample_sha+16, 16);
    out->frames = 500;
    out->revision = 1;
    out->bytes = sizeof(sample_file);
    out->format = LX_FORMAT_OGG;
    memcpy(out->sha256, sample_sha, 32);
    strcpy(out->title, "Sample 01");
    return LX_OK;
}
static lx_result read_bytes(void *ctx, const lx_record *item, uint64_t offset,
                            uint8_t *out, uint32_t length) {
    (void)ctx;
    if (item->revision != 1 || memcmp(item->sha256, sample_sha, 32)) return LX_STALE;
    if (offset > sizeof(sample_file) || length > sizeof(sample_file) - offset) return LX_RANGE;
    memcpy(out, sample_file + offset, length);
    return LX_OK;
}
static void done(void *ctx, const lx_record *item) { (void)ctx; (void)item; }

// A second, independent profile. Never reads a microphone. Pace from a monotonic clock.
static lx_result start(void *ctx, uint8_t capture[16], uint64_t *first) {
    lx_tone *t = ctx;
    if (!t->millis || !t->wait_ms || !t->indicator || !t->confirm_live || !t->confirm_live())
        return LX_DENIED;
    memcpy(capture,sample_sha+16,16);
    *first=0;
    t->indicator(true);
    t->frame = 0;
    t->started = t->millis();
    return LX_OK;
}
static lx_result pull(void *ctx, lx_audio *out) {
    lx_tone *t = ctx;
    if (t->frame >= 500) return LX_RANGE;
    uint32_t target = t->frame + LX_MAX_PACKETS;
    if (target > 500) target = 500;
    uint64_t elapsed = t->millis() - t->started;
    if (elapsed < target * 20) t->wait_ms((unsigned)(target * 20 - elapsed));
    out->first = t->frame;
    while (t->frame < target) {
        unsigned n = out->count++;
        out->lengths[n] = sizeof(tone_packets[0]);
        memcpy(out->data[n], tone_packets[t->frame++], sizeof(tone_packets[0]));
    }
    out->last = t->frame == 500;
    return LX_OK;
}
static void stop(void *ctx) { lx_tone *t = ctx; t->indicator(false); }
lx_source lx_tone_source(lx_tone *tone, const char *name, uint8_t caps) {
    return (lx_source){.ctx=tone, .name=name, .caps=caps,
        .authorize=authorized, .snapshot=snapshot, .list=list, .read=read_bytes, .close=done,
        .start=start, .pull=pull, .stop=stop};
}
