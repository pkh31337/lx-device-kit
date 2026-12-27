// SPDX-License-Identifier: Apache-2.0
// Single NimBLE service. Use on an isolated board profile, never co-register
// it with a legacy database under the same BLE identity.
#pragma once
#include "lx_secure.h"
#include "lx_access.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {LX_IDLE, LX_WINDOW, LX_SHOW_PINS, LX_CONFIRM, LX_CONNECTED, LX_LOCKED} lx_panel_mode;
typedef struct {
    lx_panel_mode mode;
    uint8_t device[32], phone[32];
    uint32_t offered;
} lx_panel_state;

// One local owner. Initialize NVS first. Never erase NVS on failure.
// Begin may be repeated only after a successful shutdown.
// The radio supplies source.authorize and revoke for this grant table.
bool lx_link_begin(const lx_source *source);
// Call outside a radio callback. Stop all local UI calls first. On failure
// quarantine the board. Do not assume buffers can be reused or unmounted.
bool lx_link_shutdown(void);
void lx_link_tick(void);
bool lx_link_open(uint32_t rights);          // trusted local action only
// Keep the proof context alive until shutdown. Calls are serialized on the link task.
bool lx_link_first(const lx_proof *, uint32_t rights);
// Use after authenticating the old owner over a protected handoff, or directly
// at the local USB console. Never get the controller pin from an advertisement.
bool lx_link_prepare(const uint8_t phone[32], uint32_t rights);
// Optional source.invite implementation. The bound window starts when
// requested. Disconnect the sponsor for the new controller to connect.
lx_result lx_link_invite(void *ctx, const uint8_t phone[32], uint32_t rights, uint32_t *lifetime);
// Authenticated connection only. Returns an empty pin after disconnection.
bool lx_link_current(uint8_t phone[32]);
void lx_link_panel(lx_panel_state *state);   // both full pins in trusted UI
bool lx_link_accept(const lx_panel_state *displayed);
void lx_link_decide(bool accept);            // fresh local action in LX_CONFIRM
void lx_link_reject(void);
void lx_link_drop(void);
bool lx_link_serving(void);
bool lx_link_active(void);
bool lx_link_permitted(uint32_t mask);
bool lx_link_slot(unsigned slot, uint8_t phone[32], uint32_t *rights); // local panel only
bool lx_link_forget(const uint8_t phone[32]); // local revocation
#ifdef __cplusplus
}
#endif
