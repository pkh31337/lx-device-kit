// SPDX-License-Identifier: Apache-2.0
// Opt-in first-owner provisioning for ESP-IDF targets with protected
// per-unit parameters. No demonstration verifier or password is built in.
#pragma once
#include "lx_radio.h"
#include "protocomm_security2.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    protocomm_security2_params_t params;
    protocomm_security_handle_t session;
    uint32_t rights;
    unsigned next;
} lx_first_owner;

// A single, protected, read-back-verified manufacturing record. Neither
// function copies the parameters. Keep the record immutable for the window.
#define LX_FIRST_RECORD_SIZE 440u
bool lx_first_record_valid(const uint8_t *record, size_t len,
                           const uint8_t device[32], uint32_t expected);
bool lx_first_open_record(lx_first_owner *state, const uint8_t *record,
                          size_t len, uint32_t expected);

// Local gesture only. Retain parameters for the entire window. Use fresh,
// device-specific values from manufacturing and erase unused provisioning
// material according to the product's recovery policy.
bool lx_first_open(lx_first_owner *state, const protocomm_security2_params_t *params, uint32_t rights);
#ifdef __cplusplus
}
#endif
