// SPDX-License-Identifier: Apache-2.0
// Blocking TLS driver for a single bounded byte stream. Run outside the radio callback.
#ifndef LX_SECURE_H
#define LX_SECURE_H
#include "lx_device.h"
typedef struct {
    uint16_t key_size;
    uint16_t cert_size;
    uint8_t key[256];
    uint8_t cert[768];
} lx_identity;

typedef struct {
    void *ctx;
    int (*rx)(void *, unsigned char *, size_t);        // count, <= 0 is fatal
    int (*tx)(void *, const unsigned char *, size_t);  // allow short writes
    // Before handshake: only a known leaf or a locally opened pairing window.
    bool (*candidate)(void *, const uint8_t phone[32]);
    // After proof of possession and OPEN. Persist a new grant only with local approval.
    bool (*approve)(void *, const uint8_t device[32], const uint8_t phone[32]);
    // Optional dynamic check after enrollment, before each further operation.
    bool (*active)(void *, const uint8_t phone[32]);
} lx_io;

int lx_make_identity(lx_identity *id);
int lx_serve(const lx_identity *id, const lx_source *src, const lx_io *io);
#endif
