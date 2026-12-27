// SPDX-License-Identifier: Apache-2.0
// Compose a local, independently serialized installer with an existing source.
// No dependencies on flash, crypto or a specific RTOS in USB-only products.
#pragma once
#include "lx_device.h"

#ifdef __cplusplus
extern "C" {
#endif

// Build before starting the link. A NULL provider preserves USB handling.
// Failure leaves the original source and descriptor untouched. Keep the
// provider immutable through shutdown. No old registration gains rights.
static inline bool lx_updates_bind(lx_source *s,lx_descriptor *d,const lx_update_provider *p)
{
    if (!s || !d || s->descriptor!=d || d->updates==LX_PATH_PUBLISHER ||
        s->install || s->publisher || (s->caps & LX_CAP_FIRMWARE_UPDATE)) return false;
    if (!p) return true;
    if (!p->command || !p->disconnect || !p->ack || !p->admit ||
        !(s->caps & LX_CAP_STATE_READ) || !s->activity || !s->state ||
        !p->admit(p->ctx)) return false;
    s->publisher=p;
    s->caps|=LX_CAP_FIRMWARE_UPDATE;
    d->updates=LX_PATH_PUBLISHER;
    return true;
}

#ifdef __cplusplus
}
#endif
