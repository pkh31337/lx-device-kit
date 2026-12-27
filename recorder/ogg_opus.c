// SPDX-License-Identifier: Apache-2.0
#include "ogg_opus.h"

#include <string.h>

#define FLAG_BOS 0x02
#define FLAG_EOS 0x04

static uint32_t s_crc_table[256];
static int s_crc_ready;

static void crc_init(void)
{
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t r = i << 24;
        for (int b = 0; b < 8; b++) {
            r = (r & 0x80000000u) ? ((r << 1) ^ 0x04C11DB7u) : (r << 1);
        }
        s_crc_table[i] = r;
    }
    s_crc_ready = 1;
}

uint32_t ogg_crc(uint32_t crc, const uint8_t *data, size_t len)
{
    if (!s_crc_ready) {
        crc_init();
    }
    for (size_t i = 0; i < len; i++) {
        crc = (crc << 8) ^ s_crc_table[((crc >> 24) ^ data[i]) & 0xFF];
    }
    return crc;
}

uint32_t opus_packet_samples_48k(const uint8_t *packet, size_t len)
{
    static const uint16_t silk[4] = {480, 960, 1920, 2880};
    static const uint16_t celt[4] = {120, 240, 480, 960};
    if (packet == NULL || len == 0) {
        return 0;
    }
    const uint8_t toc = packet[0];
    const uint8_t config = toc >> 3;
    uint32_t per_frame;
    if (config < 12) {
        per_frame = silk[config & 3];                 // SILK-only NB / MB / WB
    } else if (config < 16) {
        per_frame = (config & 1) ? 960 : 480;         // hybrid SWB / FB
    } else {
        per_frame = celt[config & 3];                 // CELT-only NB / WB / SWB / FB
    }
    uint32_t frames;
    switch (toc & 3) {
    case 0:  frames = 1; break;
    case 1:
    case 2:  frames = 2; break;
    default: frames = (len > 1) ? (packet[1] & 0x3F) : 0; break;
    }
    return per_frame * frames;
}

static void put_le(uint8_t *p, uint64_t v, int bytes)
{
    for (int i = 0; i < bytes; i++) {
        p[i] = (uint8_t)(v >> (8 * i));
    }
}

static int emit_page(ogg_opus_t *o, uint8_t flags, uint64_t granule)
{
    uint8_t head[27 + 255];
    memcpy(head, "OggS", 4);
    head[4] = 0;                                      // stream structure version
    head[5] = flags;
    put_le(head + 6, granule, 8);
    put_le(head + 14, o->serial, 4);
    put_le(head + 18, o->seq, 4);
    put_le(head + 22, 0, 4);                          // CRC placeholder
    head[26] = (uint8_t)o->nseg;
    memcpy(head + 27, o->lacing, o->nseg);
    const size_t head_len = 27u + o->nseg;

    uint32_t crc = ogg_crc(0, head, head_len);
    crc = ogg_crc(crc, o->body, o->body_len);
    put_le(head + 22, crc, 4);

    if (o->error == 0) {
        o->error = o->write(o->ctx, head, head_len);
    }
    if (o->error == 0 && o->body_len > 0) {
        o->error = o->write(o->ctx, o->body, o->body_len);
    }
    o->seq++;
    o->nseg = 0;
    o->body_len = 0;
    o->packets = 0;
    return o->error;
}

static void append(ogg_opus_t *o, const uint8_t *packet, size_t len)
{
    size_t rest = len;
    while (rest >= 255) {
        o->lacing[o->nseg++] = 255;
        rest -= 255;
    }
    o->lacing[o->nseg++] = (uint8_t)rest;
    memcpy(o->body + o->body_len, packet, len);
    o->body_len = (uint16_t)(o->body_len + len);
    o->packets++;
}

int ogg_opus_begin(ogg_opus_t *o, ogg_write_fn write, void *ctx, uint32_t serial, uint16_t pre_skip,
                   uint32_t input_rate, uint16_t packets_per_page)
{
    static const char vendor[] = "badge-recorder";
    memset(o, 0, offsetof(ogg_opus_t, lacing));
    o->write = write;
    o->ctx = ctx;
    o->serial = serial;
    o->packets_per_page = packets_per_page ? packets_per_page : 1;

    uint8_t head[19];
    memcpy(head, "OpusHead", 8);
    head[8] = 1;                                      // version
    head[9] = 1;                                      // channels
    put_le(head + 10, pre_skip, 2);
    put_le(head + 12, input_rate, 4);
    put_le(head + 16, 0, 2);                          // output gain
    head[18] = 0;                                     // channel mapping family
    append(o, head, sizeof(head));
    emit_page(o, FLAG_BOS, 0);

    uint8_t tags[8 + 4 + sizeof(vendor) - 1 + 4];
    memcpy(tags, "OpusTags", 8);
    put_le(tags + 8, sizeof(vendor) - 1, 4);
    memcpy(tags + 12, vendor, sizeof(vendor) - 1);
    put_le(tags + 12 + sizeof(vendor) - 1, 0, 4);     // no user comments
    append(o, tags, sizeof(tags));
    return emit_page(o, 0, 0);
}

int ogg_opus_write(ogg_opus_t *o, const uint8_t *packet, size_t len)
{
    if (packet == NULL || len == 0 || len > OGG_MAX_PACKET) {
        return o->error;
    }
    const size_t segments = len / 255 + 1;
    if (o->nseg + segments > 255 || o->body_len + len > OGG_BODY_MAX) {
        emit_page(o, 0, o->granule);                  // no room: close the page first
    }
    append(o, packet, len);
    o->granule += opus_packet_samples_48k(packet, len);
    if (o->packets >= o->packets_per_page) {
        emit_page(o, 0, o->granule);
    }
    return o->error;
}

int ogg_opus_flush(ogg_opus_t *o)
{
    if (o->packets > 0) {
        emit_page(o, 0, o->granule);
    }
    return o->error;
}

int ogg_opus_end(ogg_opus_t *o)
{
    return emit_page(o, FLAG_EOS, o->granule);
}

int ogg_opus_last(ogg_opus_t *o,const uint8_t *packet,size_t len,uint32_t trim48)
{
    if (!o || !packet || !len || len>OGG_MAX_PACKET) return -1;
    uint32_t duration=opus_packet_samples_48k(packet,len);
    if (!duration || trim48>=duration || o->granule>UINT64_MAX-duration) return -1;
    if (o->error) return o->error;
    if (o->nseg+len/255+1>255 || o->body_len+len>OGG_BODY_MAX)
        if (emit_page(o,0,o->granule)) return o->error;
    append(o,packet,len);
    o->granule+=duration-trim48;
    return emit_page(o,FLAG_EOS,o->granule);
}
