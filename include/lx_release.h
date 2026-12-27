// SPDX-License-Identifier: Apache-2.0
// Optional authenticated update provider. Create one per device, serialize
// access with the local recorder, and cancel on every disconnect.
#pragma once
#include "lx_wire.h"
#ifdef __cplusplus
extern "C" {
#endif

enum { LX_RELEASE_HEADER=168, LX_RELEASE_SIGNED=232, LX_RELEASE_INFO=173 };
typedef enum { LX_BOOT_HEALTHY, LX_BOOT_TRIAL, LX_BOOT_REVERTED } lx_boot_state;

typedef struct {
    uint8_t maker[16], project[32], board[32], public_key[65], running_hash[32];
    uint32_t layout, boot_api, release, running_size, capacity;
    lx_boot_state boot;
} lx_release_target;

typedef struct {
    uint8_t id[32], digest[32];
    uint32_t version, size;
} lx_release_offer;

typedef struct {
    void *ctx;
    // Return only factory-checked identity, currently trusted (unrevoked)
    // key, confirmed anti-rollback floor and measured runtime state.
    lx_result (*target)(void *, lx_release_target *);
    // Recheck power, local admission, owner and the previous bootable slot
    // before each operation. Final approval must bind this exact offer.
    lx_result (*allow)(void *, const lx_release_offer *, bool selecting);
    lx_result (*begin)(void *, const lx_release_offer *);
    lx_result (*write)(void *, uint32_t at, const uint8_t *, size_t);
    // End writes, verify the native image including target and format,
    // and lock the inactive region for readback until select or abort.
    lx_result (*finish)(void *, const lx_release_offer *);
    lx_result (*read)(void *, uint32_t at, uint8_t *, size_t);
    // Atomically recheck local approval and stage a trial. Reboot only
    // after returning the receipt. Do not confirm or migrate settings here.
    lx_result (*select)(void *, const lx_release_offer *);
    // Idempotent, including a partially failed begin. Never selects a slot.
    void (*abort)(void *);
} lx_release_ops;

typedef struct {
    lx_release_ops ops;
    lx_release_offer offer;
    uint8_t manifest[LX_RELEASE_SIGNED];
    uint32_t written;
    bool active, sealed, selected;
} lx_release;

bool lx_release_init(lx_release *, const lx_release_ops *);
void lx_release_cancel(lx_release *);
// Dispatch op 18 only, after the protected session has checked its grant.
// The scratch output buffer is LX_MAX_READ bytes and does not alias input.
lx_result lx_release_command(lx_release *, const uint8_t *in, size_t length,
                             uint8_t *out, size_t *produced);
#ifdef __cplusplus
}
#endif
