// SPDX-License-Identifier: Apache-2.0
// A selected, measured pair from one or two interleaved stereo lines.
// Each encoder instance starts at the beginning of one file with zero history.
#pragma once
#include "pcm.h"
#include "agc.h"
#include "ogg_opus.h"

enum { LX_AUDIO_HZ=16000, LX_PACKET_BYTES=240, LX_LOOKAHEAD=104, LX_FILE_FRAMES=1440000 };
typedef struct {
    void *ctx;
    // Returns one encoded 20 ms mono packet or a negative error.
    int (*encode)(void *,const int16_t *pcm, uint8_t *packet, size_t room);
    // Optional synchronous publication of the private recording timeline.
    // A slow observer must queue or drop. It cannot hold the media writer.
    void (*packet)(void *,uint32_t index,const uint8_t *packet,size_t len);
} lx_encoder;
typedef struct {
    lx_pcm input;
    lx_encoder encoder;
    ogg_opus_t ogg;
    agc_t gain;
    int32_t px,py;
    int16_t mono[LX_SAMPLES],peak;
    uint8_t packet[OGG_MAX_PACKET];
    uint32_t samples, packets, clipped, frame_limit;
    bool failed, ended, discontinuity;
} lx_capture;

bool lx_capture_begin(lx_capture *,lx_pcm_map,lx_encoder,ogg_write_fn,void *ctx,
                      uint32_t serial,uint32_t frame_limit);
// The source declares the number of actually clocked channels on each block.
// A change, a missing lane or a DMA overrun terminates this stream.
// A successful short count means the file limit was reached. Close the file,
// reset the encoder and offer exactly the unused suffix to the next stream.
size_t lx_capture_write(lx_capture *,const uint8_t *data,size_t bytes,unsigned lanes);
bool lx_capture_full(const lx_capture *);
bool lx_capture_end(lx_capture *,bool lost);
