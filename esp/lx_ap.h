// SPDX-License-Identifier: Apache-2.0
// Dedicated local Wi-Fi, one per booted product profile. The application
// supplies the current connection, permission, power and recording policy.
#pragma once
#include "lx_bulk.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef lx_result (*lx_ap_guard)(uint32_t grants);
// Use a fixed, locally permitted 2.4 GHz channel (1..11). No credential,
// IP route or station configuration survives a transfer. The caller owns
// esp_netif_init and the default event loop, once, before starting BLE.
lx_network lx_ap_network(lx_ap_guard guard, unsigned channel);
// Call from the normal UI loop. On true, drop the BLE session so that the
// owner of the medium runs cancel. Never tear down a socket from the UI.
bool lx_ap_overdue(void);
// True also while opening, waiting or closing. The recorder may cancel
// an offer under the volume lock. RUN checks guard before each block.
bool lx_ap_busy(void);

#ifdef __cplusplus
}
#endif
