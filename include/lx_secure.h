// SPDX-License-Identifier: Apache-2.0
// Blocking TLS driver for a single bounded byte stream. Run outside the radio callback.
#ifndef LX_SECURE_H
#define LX_SECURE_H
#include "lx_device.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    uint16_t key_size;
    uint16_t cert_size;
    uint8_t key[256];
    uint8_t cert[768];
} lx_identity;

// Optional first-owner proof. Mutual TLS is established and both pins are
// known before exchanging the three messages. Never persist a grant here.
enum { LX_SETUP_LIMIT=1024 };
typedef struct {
    void *ctx;
    bool (*step)(void *, unsigned index, const uint8_t device[32], const uint8_t phone[32],
                 const uint8_t *message, size_t length, uint8_t *response, size_t *used);
    void (*finish)(void *);  // clear all per-connection state, even on failure
} lx_proof;

typedef struct {
    void *ctx;
    int (*rx)(void *, unsigned char *, size_t);        // count, <= 0 is fatal
    int (*tx)(void *, const unsigned char *, size_t);  // allow short writes
    // Before handshake: only a known leaf or a locally opened pairing window.
    bool (*candidate)(void *, const uint8_t phone[32]);
    // After mutual TLS, before OPEN. Display both full fingerprints to
    // allow the controller to compare them first. Never save here.
    bool (*present)(void *, const uint8_t device[32], const uint8_t phone[32]);
    // After proof of possession and OPEN. Persist a new grant only with local approval.
    bool (*approve)(void *, const uint8_t device[32], const uint8_t phone[32]);
    // Mandatory dynamic check after enrollment, before each further operation.
    bool (*active)(void *, const uint8_t phone[32]);
    const lx_proof *proof;
} lx_io;

int lx_fingerprint(const lx_identity *, uint8_t out[32]);
int lx_make_identity(lx_identity *id);
int lx_serve(const lx_identity *id, const lx_source *src, const lx_io *io);
#ifdef __cplusplus
}
#endif
#endif
