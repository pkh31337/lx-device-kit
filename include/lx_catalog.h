// SPDX-License-Identifier: Apache-2.0
// Optional constant-space, rebuildable index. The source owns storage, its
// lock and view generation. The index is never a record or deletion authority.
#pragma once
#include <stdio.h>
#include "lx_device.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { LX_CATALOG_STRIDE = 256 };
typedef struct {
    FILE *file;
    lx_snapshot snapshot;
    uint64_t next;
    bool writing;
} lx_catalog;

// Pass a new, empty, seekable binary file (never an existing recording).
// On success append exactly view->count sealed rows in the selected order.
// Flush/close, re-open and validate against the *current* trusted view.
// A power loss can discard this cache. It never changes the originals.
lx_result lx_catalog_begin(lx_catalog *index, FILE *fresh, const lx_snapshot *view);
lx_result lx_catalog_append(lx_catalog *index, const lx_record *);
lx_result lx_catalog_seal(lx_catalog *index);
lx_result lx_catalog_open(lx_catalog *index, FILE *file, const lx_snapshot *view);
lx_result lx_catalog_get(void *index, uint64_t pos, lx_record *);
#ifdef __cplusplus
}
#endif
