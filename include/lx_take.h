// SPDX-License-Identifier: Apache-2.0
// Single-owner filesystem writer. Supply a private mounted directory. No
// format, no overwrite of completed files, no publication until close.
#pragma once
#include "lx_capture.h"
#include "analysis_crypto.h"
#include <stdio.h>

enum { LX_TAKE_RESERVE=64*1024*1024, LX_TAKE_PATH=192 };
typedef enum {
    LX_TAKE_OK, LX_TAKE_BUSY, LX_TAKE_FULL, LX_TAKE_IO, LX_TAKE_BAD,
    LX_TAKE_UNKNOWN, LX_TAKE_EMPTY, LX_TAKE_PARTIAL, LX_TAKE_RECOVERED,
    LX_TAKE_DELETED, LX_TAKE_STOPPED
} lx_take_status;
typedef enum {
    LX_BEFORE_AUDIO, LX_WRITE, LX_SYNC, LX_CLOSE, LX_METADATA,
    LX_PUBLISH, LX_FINISHED
} lx_take_step;
typedef struct {
    uint64_t (*available)(void);
    bool (*stop)(void);
    // Optional fault and observability hook. Returning false simulates failure.
    bool (*allow)(lx_take_step);
    // Optional trusted UTC start, sampled once by the board. Zero = unknown.
    uint32_t start_utc;
} lx_take_hooks;
typedef struct {
    lx_capture audio;
    as_sha digest;
    FILE *file;
    lx_take_hooks hooks;
    uint8_t capture[16],hash[32];
    uint32_t bytes,number,serial;
    char name[40],part[LX_TAKE_PATH],final[LX_TAKE_PATH],journal[LX_TAKE_PATH];
    lx_take_status result;
    bool hashing,owned;
} lx_take;

// Initialize the parent folder and its analysis store using lx_folder_init.
// Call recover once on mounting, before enumerating and before starting work.
// The object is scratch for recovery too. It must be initialized to zero.
lx_take_status lx_take_recover(lx_take *,const char *root,lx_take_hooks);
lx_take_status lx_take_begin(lx_take *,const char *root,lx_take_hooks,lx_pcm_map,
                             lx_encoder,uint32_t frame_limit);
// Optional live view. Pass a fresh, locally generated ID obtained from
// lx_live_begin after local consent. Never accept an ID from the controller.
// Rotate it with lx_live_end on completion or failure, even with no subscriber.
lx_take_status lx_take_begin_linked(lx_take *,const char *root,lx_take_hooks,lx_pcm_map,
                                    lx_encoder,uint32_t frame_limit,const uint8_t capture[16]);
size_t lx_take_write(lx_take *,const uint8_t *,size_t bytes,unsigned lanes);
lx_take_status lx_take_end(lx_take *,bool lost);
// Relinquish handles. Keep the recovery journal and partial data.
void lx_take_pause(lx_take *);
