// SPDX-License-Identifier: Apache-2.0
// Strict canonical CBOR, no owned memory. Decoded spans live only as long as the input.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "lx_profile.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint64_t seq, op;
    uint64_t arg[5];
    const uint8_t *id, *blob;
    size_t size;
} lx_request;
typedef struct {
    uint8_t *data;
    size_t used;
    bool failed;
} lx_writer;

bool lx_decode(lx_request *out, const uint8_t *data, size_t size, uint64_t expected);
void lx_array(lx_writer *out, unsigned count);
void lx_uint(lx_writer *out, uint64_t value);
void lx_bytes(lx_writer *out, const void *data, size_t count);
void lx_text(lx_writer *out, const char *text);
bool lx_valid_name(const char *name);
#ifdef __cplusplus
}
#endif
