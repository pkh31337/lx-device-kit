// SPDX-License-Identifier: Apache-2.0
// Short-lived handoff on an existing protected connection. There is no
// enrollment, media access, deletion, or installation on this service.
#pragma once
#include "lx_profile.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { LX_MIGRATION_OFFER=88, LX_MIGRATION_PAYLOAD=84, LX_MIGRATION_PIECE=17 };
typedef struct {
    uint8_t offer[LX_MIGRATION_OFFER], reply[LX_MIGRATION_PAYLOAD];
    uint64_t until;
    unsigned next;
    bool read, checked, committed;
} lx_migration;
typedef struct { uint8_t phone[32]; uint32_t rights; } lx_prepared;

// Use an independent nonce per protected link. A null image means no trial.
// Pass true only after re-checking the same pre-existing encrypted bond.
bool lx_migration_start(lx_migration *, bool trusted, uint64_t now_ms, uint32_t duration_ms,
                        const uint8_t nonce[16], const uint8_t device[32], uint32_t allowed,
                        const uint8_t image[32]);
bool lx_migration_read(lx_migration *, bool trusted, uint64_t now_ms, uint8_t out[LX_MIGRATION_OFFER]);
bool lx_migration_write(lx_migration *, bool trusted, uint64_t now_ms, const uint8_t *, size_t length);
bool lx_migration_take(lx_migration *, uint64_t now_ms, lx_prepared *);
void lx_migration_clear(lx_migration *);
#ifdef __cplusplus
}
#endif
