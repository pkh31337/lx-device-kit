// SPDX-License-Identifier: Apache-2.0
// Serialize calls. Persistent storage must be local, protected and atomic.
#pragma once
#include "lx_profile.h"
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { LX_MAX_CONTROLLERS=4, LX_GRANT_SIZE=36, LX_ACCESS_SIZE=8+LX_MAX_CONTROLLERS*LX_GRANT_SIZE };
typedef bool (*lx_save_grants)(void *, const uint8_t *, size_t);
typedef struct {
    uint8_t store[LX_ACCESS_SIZE], offered[32];
    uint8_t target[32], sponsor[32];       // RAM only, never exported in the persistent grant table
    bool one_time;                          // first commissioning, persisted with the first grant only
    uint32_t allowed, offered_rights;
    uint64_t until, offered_until;
    lx_save_grants save;
    void *ctx;
} lx_access;

// A missing store at first installation is represented by (NULL,0).
// For I/O errors or corruption never substitute an empty store.
bool lx_access_init(lx_access *, uint32_t allowed, const uint8_t *data, size_t n, lx_save_grants, void *);
bool lx_access_open(lx_access *, uint64_t now_ms, uint32_t duration_ms, uint32_t rights);
// Factory provisioning only. Must require the separate product proof before OPEN.
bool lx_access_first(lx_access *, uint64_t now_ms, uint32_t rights);
// Authenticated USB/previous-bond handoff or a grant by a trusted controller.
// A bound window accepts only this new certificate. Existing peers keep their
// original rights. No grant is stored until a fresh physical confirmation.
bool lx_access_prepare(lx_access *, const uint8_t target[32], uint64_t now_ms, uint32_t rights);
bool lx_access_invite(lx_access *, const uint8_t sponsor[32], const uint8_t target[32],
                      uint64_t now_ms, uint32_t rights);
void lx_access_close(lx_access *);
// Single-link radio admission while a handoff is pending. Other controllers
// keep all their existing rights, but cannot occupy the link until expiry.
bool lx_access_admit(const lx_access *,const uint8_t pin[32],uint64_t now);
bool lx_access_candidate(const lx_access *, const uint8_t peer[32], uint64_t now_ms);
bool lx_access_present(lx_access *, const uint8_t peer[32], uint64_t now_ms);
bool lx_access_accept(lx_access *, const uint8_t peer[32], uint64_t now_ms);
uint32_t lx_access_rights(const lx_access *, const uint8_t peer[32]);
// For the local controller list only. Slots are stable until removal. Empty
// slots and invalid requests return false, never a reusable previous pin.
bool lx_access_slot(const lx_access *, unsigned slot, uint8_t peer[32], uint32_t *rights);
bool lx_access_restrict(lx_access *, const uint8_t peer[32], uint32_t keep);
#ifdef __cplusplus
}
#endif
