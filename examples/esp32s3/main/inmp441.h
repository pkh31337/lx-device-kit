// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stdint.h>
#include <stddef.h>

// The mic drives the high 24 bits of the left slot. Drop eight low
// signal bits and the trailing high-impedance bits. Never mix in the right slot.
static inline void lx_inmp441_left(const uint32_t *slots, int16_t *pcm, size_t frames) {
    for (size_t i=0; i<frames; i++) {
        int32_t high=(int32_t)(slots[2*i] >> 16);
        pcm[i]=(int16_t)(high >= 32768 ? high-65536 : high);
    }
}
