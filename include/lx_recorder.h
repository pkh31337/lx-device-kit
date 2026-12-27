// SPDX-License-Identifier: Apache-2.0
// One serialized card shared by the local recorder, BLE and optional Wi-Fi.
// All operations run in a task, never in a controller interrupt or BLE callback.
#pragma once
#include "lx_folder.h"
#include "lx_bulk.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void *ctx;
    void (*lock)(void *);                   // same lock as the writer
    void (*unlock)(void *);
    // Check local capture priority, power, active link and current rights.
    // A zero mask still requires an authenticated connection.
    lx_result (*check)(void *,uint32_t mask);
    lx_result (*mount)(void *);              // no formatting, leave closed on error
    void (*unmount)(void *);
    // Optional, called while mounted, before the final guard and unlock.
    // Use for refreshing cached statistics. Never start a new operation here.
    void (*after)(void *,uint32_t op,lx_result result);
    void (*cancel_update)(void *);            // outside the card lock
} lx_media_port;

typedef struct {
    lx_media_port port;
    lx_folder *folder;
    lx_bulk *bulk;
    bool opened;
} lx_recorder;

// Call once with an initialized folder and optional initialized bulk transport.
// Source.ctx must be NULL. It becomes the recorder. Device-specific callbacks
// can use ((lx_recorder *)ctx)->port.ctx to reach their own object.
// Keep the source and adapter alive until the radio has fully stopped.
bool lx_recorder_bind(lx_recorder *,lx_source *,const lx_media_port *,lx_folder *,lx_bulk *);
// Under the same lock, before local writing, card removal or standby.
// Signal capture priority first so a Wi-Fi RUN yields its lock promptly.
// No active writer is touched. Repeated close and cancel are harmless.
void lx_recorder_pause(lx_recorder *);

#ifdef __cplusplus
}
#endif
