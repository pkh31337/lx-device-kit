// SPDX-License-Identifier: Apache-2.0
// Interleaved signed little-endian PCM input. No hardware or media access.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { LX_SAMPLES = 320, LX_CHANNELS = 4 };

// After confirming S3 slot order on the assembled board: slot[mic] in each
// little-endian time sample. For a single stereo line only slots 0,1 are used.
typedef struct {
    bool qualified;
    unsigned channels;  // two or four, fixed for the segment
    uint8_t slot[LX_CHANNELS];
    unsigned first_mic; // 0 for MK1+2, 2 for MK3+4 when all four are present
} lx_pcm_map;

typedef struct {
    lx_pcm_map map;
    int32_t sum[LX_SAMPLES];  // two-microphone scale before the DC blocker
    uint8_t partial[2 * LX_CHANNELS];
    size_t pending, valid;
    uint64_t first_sample;
    bool active, closed, discontinuity;
} lx_pcm;

// Start a new segment with a new context, after discarding settling samples.
// The source must already be synchronized to a whole interleaved sample.
bool lx_pcm_open(lx_pcm *q, lx_pcm_map map);
size_t lx_pcm_take(lx_pcm *q, const uint8_t *bytes, size_t count);
bool lx_pcm_ready(const lx_pcm *q);
// Release only after synchronous consumption or copying to an owned queue slot.
bool lx_pcm_release(lx_pcm *q);
// Freeze complete samples and report any incomplete bytes in pending. On loss,
// close the segment and reacquire hardware alignment before the next segment.
void lx_pcm_close(lx_pcm *q, bool overrun);
