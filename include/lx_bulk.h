// SPDX-License-Identifier: Apache-2.0
// A serialized Wi-Fi transfer for exactly one previously authorized object.
// Own the volume lock for run. Release it between offer and run. Always call
// lx_bulk_cancel from the source's cancel callback, including on link loss.
#pragma once
#include "lx_device.h"
#include "network_info.h"
#ifdef __cplusplus
extern "C" {
#endif

enum { LX_RAW=1, LX_GET=2, LX_PUT=3, LX_BULK_OFFER=97, LX_BULK_RUN=128 };
// Allow a full size phone copy on a slow removable card. The short
// per-I/O stall and join limits stay independent of this absolute cap.
static inline uint32_t lx_bulk_seconds(uint64_t remaining) {
    const uint32_t rate=LX_BULK_BYTES_PER_SECOND;
    uint64_t seconds=LX_BULK_JOIN_SECONDS + remaining/rate + (remaining%rate != 0);
    if(seconds<LX_BULK_MINIMUM_SECONDS) return LX_BULK_MINIMUM_SECONDS;
    return seconds>LX_BULK_MAXIMUM_SECONDS ? LX_BULK_MAXIMUM_SECONDS : (uint32_t)seconds;
}
typedef struct {
    uint8_t direction, medium[16], id[16], hash[32];
    uint64_t bytes, offset, track, revision;
} lx_object;
typedef struct {
    void *ctx;
    // A password and a token from independent fresh random bytes. No
    // permanent AP, persistent credentials, other stations or uplink.
    lx_result (*begin)(void *,wifi_info_t *);
    uint64_t (*millis)(void *);
    lx_result (*check)(void *,uint32_t permissions);
    // Polling callbacks return zero on a short timeout (<=100 ms), negative
    // on closed/error, positive one for accept or the actual I/O byte count.
    int (*accept)(void *);
    int (*recv)(void *,uint8_t *,size_t);
    int (*send)(void *,const uint8_t *,size_t);
    void (*end)(void *);
} lx_network;
typedef struct {
    void *ctx;
    // Recheck size, hash, identity, medium and exact resume position under
    // the same storage lock used for all chunks. No commit in close.
    lx_result (*open)(void *,const lx_object *,const lx_record *);
    lx_result (*chunk)(void *,const lx_object *,const lx_record *,uint64_t at,uint8_t *,uint32_t n);
    lx_result (*close)(void *,const lx_object *,uint64_t at);
} lx_storage;
typedef struct {
    lx_network net;
    lx_storage media;
    lx_object target;
    uint8_t token[WIFI_TOKEN_LEN];
    uint64_t started, last;
    uint32_t required;
    bool pending;
    uint8_t *block;
    uint32_t room;
} lx_bulk;
bool lx_bulk_init(lx_bulk *,const lx_network *,const lx_storage *,uint8_t *scratch,uint32_t room);
lx_result lx_bulk_step(lx_bulk *,const lx_record *selected,const uint8_t *,size_t,
                       uint8_t out[LX_MAX_READ],size_t *used);
void lx_bulk_cancel(lx_bulk *);
#ifdef __cplusplus
}
#endif
