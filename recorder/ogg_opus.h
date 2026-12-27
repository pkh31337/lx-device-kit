// SPDX-License-Identifier: Apache-2.0
// Minimal Ogg Opus writer (RFC 7845, RFC 3533) for the SD-card recording.
//
// Portable C with no allocation. The caller provides an output callback.
// Validate packet counts, page checksums and the final sample count with
// scripts/capture.py. A complete stream has an end-of-stream page.
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OGG_BODY_MAX     8192     // a page is closed before its body would exceed this
#define OGG_MAX_PACKET   1500     // one Opus frame is at most 1275 bytes

typedef int (*ogg_write_fn)(void *ctx, const void *data, size_t len);     // 0 = ok

typedef struct {
    ogg_write_fn write;
    void        *ctx;
    uint32_t     serial;
    uint32_t     seq;                 // page sequence number
    uint64_t     granule;             // 48 kHz samples in all packets accepted so far
    uint16_t     packets_per_page;
    uint16_t     packets;             // packets in the page under construction
    uint16_t     nseg;
    uint16_t     body_len;
    int          error;               // first write error, sticky
    uint8_t      lacing[255];
    uint8_t      body[OGG_BODY_MAX];
} ogg_opus_t;

uint32_t ogg_crc(uint32_t crc, const uint8_t *data, size_t len);

// Duration of one Opus packet in 48 kHz samples, from its TOC byte (RFC 6716, section 3.1).
uint32_t opus_packet_samples_48k(const uint8_t *packet, size_t len);

// Writes the two header pages. `input_rate` is informational (the microphone rate).
int ogg_opus_begin(ogg_opus_t *o, ogg_write_fn write, void *ctx, uint32_t serial, uint16_t pre_skip,
                   uint32_t input_rate, uint16_t packets_per_page);

// Adds one Opus packet; writes a page whenever one is full.
int ogg_opus_write(ogg_opus_t *o, const uint8_t *packet, size_t len);

// Writes out the page under construction, if any. Call before syncing the file.
int ogg_opus_flush(ogg_opus_t *o);

// Writes the last page with the end-of-stream flag.
int ogg_opus_end(ogg_opus_t *o);

// End on a final packet with an exact audible sample count. trim48 excludes
// only padding in that packet, never previous pages or pre-skip.
int ogg_opus_last(ogg_opus_t *o,const uint8_t *packet,size_t len,uint32_t trim48);

#ifdef __cplusplus
}
#endif
