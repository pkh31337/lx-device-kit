// SPDX-License-Identifier: Apache-2.0
// A single, serialized volume using the recorder's storage modules.
// The caller owns the mount and lock. Invalidate before any original is
// opened for writing, moved, removed, recovered, or the card is unmounted.
#pragma once
#include "lx_device.h"
#include <stdio.h>
#include <dirent.h>

#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    char root[120];
    lx_snapshot view;
    // Computed during the existing snapshot walk. Valid only when
    // view.generation is nonzero. 'newest' is a display hint only.
    uint64_t original_bytes;
    uint32_t newest;
    DIR *dir, *months;
    char month[8];
    FILE *file;
    uint64_t next, offset;
    uint8_t id[16], hash[32];
    // Receipt for one successful BEGIN on this serialized connection.
    uint8_t upload_id[16], upload_sum[32];
    uint32_t upload_size;
    bool (*stop)(void);
    uint64_t (*free_bytes)(void);
    // Opt in only on a volume whose filenames always encode UTC. A wall
    // clock name written in the local timezone is not an instant.
    bool names_are_utc, existing_only;
} lx_folder;

enum { LX_STORAGE_HEADER=9, LX_STORAGE_PAYLOAD=LX_MAX_READ-LX_STORAGE_HEADER };
bool lx_folder_init(lx_folder *, const char *root, bool (*stop)(void), uint64_t (*free_bytes)(void));
// Keep a pre-existing external checksum index consistent with verified deletion.
bool lx_folder_indexed(lx_folder *,const char *root,bool (*stop)(void),uint64_t (*free_bytes)(void),
                       bool (*source_removed)(const char *));
// No identity creation, mirror repair, imports, deletion or module dispatch.
// Use only after closing the previous volume, with a serialized owner.
bool lx_folder_existing(lx_folder *, const char *root, bool (*stop)(void), uint64_t (*free_bytes)(void));
void lx_folder_invalidate(lx_folder *);
void lx_folder_close(lx_folder *);
lx_result lx_folder_snapshot(lx_folder *, lx_snapshot *);
lx_result lx_folder_list(lx_folder *, uint64_t index, lx_record *);
lx_result lx_folder_read(lx_folder *, const lx_record *, uint64_t offset, uint8_t *out, uint32_t length);
lx_result lx_folder_remove(lx_folder *, const lx_record *);
// Original analysis and copy commands are carried unchanged inside the
// protected message. Multi-piece lists use high-bit opcode + u32 cursor
// before their normal arguments. Reply is status, offset, total, payload.
lx_result lx_folder_module(lx_folder *, uint32_t op, const uint8_t *, size_t,
                           uint8_t out[LX_MAX_READ], size_t *used);
#ifdef __cplusplus
}
#endif
