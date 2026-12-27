// SPDX-License-Identifier: Apache-2.0
// Bounded, single producer / single consumer. Slots retain their addresses.
// Keep the two counters in memory where 32-bit atomic operations are supported.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *data;
    uint32_t count, stride, head, tail;
} lx_fifo;

// One extra slot distinguishes a full queue from an empty queue.
bool lx_fifo_init(lx_fifo *,void *memory,size_t bytes,uint32_t stride);
bool lx_fifo_put(lx_fifo *,const void *block,size_t size);
const uint8_t *lx_fifo_first(lx_fifo *);
bool lx_fifo_remove(lx_fifo *);
