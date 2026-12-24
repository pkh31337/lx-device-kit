// SPDX-License-Identifier: Apache-2.0
// Adapt these callbacks for a flash region, memory, or a read-only card.
// sample.inc is generated from the local sample.opus at build time.
#include <string.h>
#include "lx_device.h"
#include "sample.inc"

static size_t count(void *ctx) {
    (void)ctx;
    return 1;
}

static lx_result list(void *ctx, uint32_t index, lx_record *item) {
    (void)ctx;
    if (index != 0) return LX_BAD_RANGE;
    *item = (lx_record){.revision=1, .bytes=sizeof(sample_file),
                        .format=LX_FORMAT_OGG, .title="Sample 01"};
    memcpy(item->id, sample_sha, sizeof(item->id));
    memcpy(item->sha256, sample_sha, sizeof(item->sha256));
    return LX_OK;
}

static lx_result read_file(void *ctx, const lx_record *item, uint32_t offset,
                           uint8_t *out, uint32_t length) {
    (void)ctx;
    if (item->revision != 1 || memcmp(item->id, sample_sha, 16) ||
        memcmp(item->sha256, sample_sha, 32)) return LX_STALE;
    if (offset >= sizeof(sample_file) || !length || length > sizeof(sample_file)-offset)
        return LX_BAD_RANGE;
    memcpy(out, sample_file+offset, length);
    return LX_OK;
}

static void close_file(void *ctx, const lx_record *item) {
    (void)ctx;
    (void)item;
    // Close your handle here. An embedded constant needs no cleanup.
}

lx_source lx_file_source(const char *name) {
    return (lx_source){.name=name, .caps=LX_CAP_FILES, .count=count,
                       .list=list, .read=read_file, .close=close_file};
}
