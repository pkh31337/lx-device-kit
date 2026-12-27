// SPDX-License-Identifier: Apache-2.0
// A bounded single-controller stream. Serialize these calls. The only code
// allowed to start/stop a physical capture is the local recorder.
#pragma once
#include "lx_device.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    uint64_t index;
    uint8_t size, bytes[LX_MAX_PACKET];
} lx_frame;
typedef struct {
    lx_frame *slots;
    size_t capacity, first, count;
    uint64_t next, end;
    uint8_t id[16];
    bool local, following, ended;
} lx_live;
bool lx_live_init(lx_live *, lx_frame *storage, size_t frames, const uint8_t first_id[16]);
bool lx_live_begin(lx_live *, uint8_t id[16]); // pass this ID to the recording writer
bool lx_live_packet(lx_live *, uint64_t frame, const uint8_t *packet, size_t length);
bool lx_live_end(lx_live *, const uint8_t next_id[16]);
lx_result lx_live_start(lx_live *, uint8_t id[16], uint64_t *first);
lx_result lx_live_pull(lx_live *, lx_audio *);
void lx_live_stop(lx_live *);
#ifdef __cplusplus
}
#endif
