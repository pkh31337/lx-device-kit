// SPDX-License-Identifier: Apache-2.0
// Volatile guard for a measured trial. Serialize calls with boot selection.
// A receipt never selects an image. The board must still commit and read back
// the bootloader state before replying. Clear observations on disconnection.
#pragma once
#include "lx_device.h"
#include <string.h>

// While a local install awaits the phone's receipt, the source may answer
// identity, state and card listing requests. Keep mutations and additional
// radio work disabled even for a previously authorized manager.
#define LX_TRIAL_READS (LX_CAP_STATE_READ|LX_CAP_SETTINGS_READ|LX_CAP_RECORD_READ|\
                        LX_CAP_ANALYSIS_READ|LX_CAP_COPY_READ|LX_CAP_TRACK_READ)
static inline bool lx_trial_allows(uint32_t mask) {
    return (mask & ~LX_TRIAL_READS)==0;
}

typedef struct {
    uint8_t image[32], phone[32];
    bool pending, attempted;
    unsigned seen;
} lx_trial;

static inline bool lx_trial_nonzero(const uint8_t *p) {
    const uint8_t zero[32]={0};
    return p && memcmp(p,zero,32);
}
static inline bool lx_trial_begin(lx_trial *t,const uint8_t measured[32],bool pending) {
    if (!t) return false;
    memset(t,0,sizeof *t);
    if (!lx_trial_nonzero(measured)) return false;
    memcpy(t->image,measured,32);
    t->pending=pending;
    return true;
}
// After a targeted transfer, or after comparing both identities locally.
// A retry with another target must start the observations over.
static inline bool lx_trial_bind(lx_trial *t,const uint8_t phone[32]) {
    if (!t || !t->pending || !lx_trial_nonzero(t->image) || !lx_trial_nonzero(phone)) return false;
    memcpy(t->phone,phone,32);
    t->seen=0;
    return true;
}
static inline void lx_trial_observe(lx_trial *t,const uint8_t phone[32],unsigned op) {
    if (!t || !t->pending) return;
    if (!phone || memcmp(t->phone,phone,32)) t->seen=0;
    else if (op==LX_OP_STATE) t->seen|=1;
    else if (op==LX_OP_ACTIVITY) t->seen|=2;
}
// On a later boot a known controller may retrieve a lost receipt for the
// exact image that is already valid. Never write boot metadata in this case.
static inline lx_result lx_trial_check(const lx_trial *t,const uint8_t phone[32],const uint8_t image[32],
                                      bool healthy,bool busy) {
    if (!t || !healthy || !lx_trial_nonzero(phone) || !lx_trial_nonzero(image) ||
        memcmp(t->image,image,32)) return LX_DENIED;
    if (!t->pending) return LX_OK;
    if (memcmp(t->phone,phone,32) || t->seen!=3) return LX_DENIED;
    return busy ? LX_BUSY : LX_OK;
}

// Trusted boot storage belongs to the board. Serialize these functions with
// provisioning and reboot. read() must inspect *this running image*, never a
// pending download. save() rechecks the phone and the hardware interlocks
// immediately before a write. LX_IO means the write might have taken effect.
typedef enum { LX_SLOT_UNKNOWN, LX_SLOT_TRIAL, LX_SLOT_VALID } lx_trial_slot;
typedef struct {
    void *ctx;
    lx_trial_slot (*read)(void *);
    lx_result (*save)(void *,const uint8_t phone[32]);
} lx_trial_port;

static inline lx_result lx_trial_commit(lx_trial *t,const lx_trial_port *port,
                                        const uint8_t phone[32],const uint8_t image[32],
                                        bool healthy,bool busy) {
    lx_result rc=lx_trial_check(t,phone,image,healthy,busy);
    if (rc!=LX_OK || !t->pending) return rc;
    if (!port || !port->read || !port->save) return LX_IO;
    lx_trial_slot slot=port->read(port->ctx);
    if (slot==LX_SLOT_TRIAL) {
        rc=port->save(port->ctx,phone);
        if (rc==LX_OK || rc==LX_IO) t->attempted=true;
        if (rc!=LX_OK) return rc;
        slot=port->read(port->ctx);
    }
    // A dropped readback must never cause the next ACK to write again
    // after storage already committed. An unrelated change is not an ACK.
    if (slot!=LX_SLOT_VALID || !t->attempted) return LX_IO;
    t->pending=false;
    return LX_OK;
}

// Check before shutting down the radio. On RECHECK leave all boot metadata
// intact. A platform that cannot safely resolve the selection on reset must
// stay read-only and request local recovery. Never erase the previous image.
typedef enum { LX_TRIAL_WAIT, LX_TRIAL_KEEP, LX_TRIAL_RETURN, LX_TRIAL_RECHECK } lx_trial_action;
static inline lx_trial_action lx_trial_expire(lx_trial *t,const lx_trial_port *port,
                                              bool expired,bool busy) {
    if (!t || !t->pending || !expired || busy) return LX_TRIAL_WAIT;
    lx_trial_slot slot=(port && port->read) ? port->read(port->ctx) : LX_SLOT_UNKNOWN;
    if (slot==LX_SLOT_VALID && t->attempted) {
        t->pending=false;
        return LX_TRIAL_KEEP;
    }
    return slot==LX_SLOT_TRIAL && !t->attempted ? LX_TRIAL_RETURN : LX_TRIAL_RECHECK;
}
