// SPDX-License-Identifier: Apache-2.0
// A temporary GATT database for authenticated migration only, using the old
// BLE identity. Stop it completely before starting the normal Kit radio.
#pragma once
#include "lx_migrate.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t address[6];                       // previous static random address (native byte order)
    bool random_address;
    bool (*owner)(uint8_t type,const uint8_t addr[6]); // optional local restriction on top of a stored bond
    uint32_t capabilities, rights, duration_ms;
    uint8_t image[32];                        // measured trial hash, all zero outside a trial
} lx_previous_config;

typedef enum { LX_PREV_RUNNING, LX_PREV_READY, LX_PREV_DONE, LX_PREV_ERROR } lx_previous_state;

// Serialize these on the local control task. Use only after a deliberate local
// request or an upgrade initiated by a registered phone. Never add/remove bonds.
bool lx_previous_start(const lx_previous_config *);
lx_previous_state lx_previous_tick(void);
// False means the radio is not safe to restart. Reboot into the protected slot.
// Passing NULL cancels. A successful stop can return empty rights (no migration).
bool lx_previous_end(lx_prepared *out);
#ifdef __cplusplus
}
#endif
