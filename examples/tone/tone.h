// SPDX-License-Identifier: Apache-2.0
#ifndef LX_TONE_H
#define LX_TONE_H
#include "lx_device.h"

typedef struct {
    uint64_t (*millis)(void);
    void (*wait_ms)(unsigned);
    bool (*confirm_live)(void);
    bool (*authorized)(uint32_t *grants);
    void (*indicator)(bool);
    uint64_t started;
    uint32_t frame;
} lx_tone;

lx_source lx_tone_source(lx_tone *tone, const char *name, uint8_t caps);
#endif
