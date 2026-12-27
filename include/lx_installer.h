// SPDX-License-Identifier: Apache-2.0
// Optional two-slot service. Caller owns synchronization and local policy.
#pragma once
#include "lx_slot.h"
#ifdef __cplusplus
extern "C" {
#endif

enum { LX_INSTALL_JOURNAL = 208, LX_INSTALL_APPROVAL = 200 };
typedef enum { LX_INSTALL_EMPTY, LX_INSTALL_STORED, LX_INSTALL_UNCERTAIN } lx_install_read;
typedef struct {
    void *ctx;
    uint8_t magic[4]; // Local storage namespace, e.g. "LXJ1".
    lx_install_read (*read)(void *, uint8_t out[LX_INSTALL_JOURNAL]);
    bool (*write)(void *, const uint8_t in[LX_INSTALL_JOURNAL]);
    bool (*safe)(void *);
    // Nonnegative monotonic microseconds. Return -1 on failure.
    int64_t (*now)(void *);
    // Obtain authenticated IDs and recheck explicit firmware.update rights.
    bool (*peer)(void *, uint8_t device[32], uint8_t phone[32]);
} lx_install_store;

typedef struct {
    lx_slot_port port;
    lx_slot slot;
    lx_slot_grant local;
    lx_install_store store;
    lx_slot_intent previous;
    bool available, signed_trial, armed, dirty, unresolved;
} lx_installer;

// Serialize all operations. The caller supplies a measured running image,
// the compiled policy and a readback of the bootloader state.
bool lx_installer_start(lx_installer *, const lx_slot_grant *, const lx_install_store *,
                  const lx_slot_port *, bool reverted, bool bridge);
// Local control only. Never connect this entry to a remote command.
bool lx_installer_arm(lx_installer *, const char *hex, bool resume);
void lx_installer_stop(lx_installer *);
lx_result lx_installer_call(lx_installer *, const uint8_t *, size_t, uint8_t *, size_t *);

// Only for the original controller, after local self-tests. The board must
// confirm with its bootloader and verify that result before calling healthy.
bool lx_installer_owner(lx_installer *, const uint8_t phone[32]);
bool lx_installer_healthy(lx_installer *);
#ifdef __cplusplus
}
#endif
