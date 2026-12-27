// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lx_release.h"
#ifdef __cplusplus
extern "C" {
#endif

// Issued locally for one device, phone, current image and signed header.
// Never populate these fields from advertising, a package, or peer input.
// The board's protected provisioning record supplies both versions and target.
// A grant may be issued only after the previous USB-only slot was explicitly
// retired and the running firmware, its boot settings and rollback were checked.
typedef struct {
    lx_release_target current;
    uint8_t device[32], phone[32], header[32];
    // Separate authorization to retire exactly this inactive region.
    // SHA-256 covers the entire partition, including unused space.
    uint32_t retire_address;
    uint8_t retire_digest[32];
    char running_version[32], offered_version[32];
    // A zero offer with no header/version is a read-only boot receipt.
    uint32_t offered_release;
    int64_t expires_us;
} lx_slot_grant;

// Typed storage contract. Do not serialize C structs or treat a plain file
// as authority. The signed header binds the full target and public key.
typedef struct {
    uint8_t device[32], phone[32], header[32], before[32], after[32];
    uint32_t release, size, address;
} lx_slot_intent;

typedef struct {
    void *ctx;
    // Recheck protected local issuer/board records, device identity,
    // authenticated session, revocation, release floor, reversible settings,
    // reserve power and ownership of the inactive region. False on unknown.
    bool (*current)(void *, const lx_slot_grant *);
    // Physical confirmation bound to the exact header and controller,
    // checked before retiring the inactive slot and again before selecting
    // a trial. Read the approval state without waiting for UI.
    bool (*confirmed)(void *, const lx_slot_grant *, const lx_release_offer *);
    // Use independent, protected durable storage. Neither operation may
    // select or confirm an image. Reconcile uncertainty before reopening.
    bool (*persist)(void *, const lx_slot_intent *);
    bool (*load)(void *, lx_slot_intent *);
} lx_slot_authority;

// The port owns two disjoint equal-sized regions for the entire session.
// layout rechecks the bootloader, rollback and exclusion of protected slots.
// ready checks the live session, permission, clock, power and busy state.
// native verifies the platform image, exact project, version and length.
// finish consumes its handle even on failure. select verifies boot readback.
typedef struct {
    void *ctx;
    uint32_t running, spare, capacity;
    bool (*layout)(void *, bool trial);
    lx_result (*ready)(void *, const lx_slot_grant *);
    bool (*native)(void *, uint32_t address, const lx_slot_grant *, const char version[32], uint32_t);
    bool (*read)(void *, uint32_t address, uint32_t offset, uint8_t *, size_t);
    bool (*begin)(void *);
    bool (*write)(void *, uint32_t offset, const uint8_t *, size_t);
    bool (*finish)(void *);
    bool (*select)(void *);
    void (*abort)(void *);
    bool (*reboot_ready)(void *);
} lx_slot_port;

bool lx_slot_valid(const lx_slot_port *);

typedef struct {
    lx_release engine;
    lx_slot_grant grant;
    lx_slot_authority authority;
    lx_slot_port port;
    uint32_t written;
    bool open, writing, sealed, spent, selected;
} lx_slot;

// A fresh zero-initialized owner per authorized service window. Do not
// reopen this object after disconnect, error, cancellation or selection.
bool lx_slot_open(lx_slot *, const lx_slot_grant *, const lx_slot_authority *,
                  const lx_slot_port *, uint8_t scratch[LX_MAX_READ]);
lx_result lx_slot_command(lx_slot *, const uint8_t *, size_t, uint8_t *, size_t *);
// Required on disconnect, loss of authorization, timeout or recording start.
// Must run on the serialized update worker after signalling recording priority.
void lx_slot_cancel(lx_slot *);
// True only for confirmed selection of the next trial. The caller must
// still deliver the receipt and wait for an idle physical recorder.
bool lx_slot_reboot_ready(const lx_slot *);

#ifdef __cplusplus
}
#endif
