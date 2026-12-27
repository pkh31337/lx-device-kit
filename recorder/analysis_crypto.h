// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef ESP_PLATFORM
#include "esp_random.h"
#include "esp_idf_version.h"
#if ESP_IDF_VERSION_MAJOR >= 6
#include "psa/crypto.h"
#include <stdlib.h>
typedef psa_hash_operation_t as_sha;
// Never persist an unchecked digest.
static inline void as_check(psa_status_t rc) { if (rc != PSA_SUCCESS) abort(); }
static inline void as_start(as_sha *s) {
    *s = psa_hash_operation_init();
    as_check(psa_hash_setup(s, PSA_ALG_SHA_256));
}
static inline void as_update(as_sha *s, const void *p, size_t n) {
    if (n) as_check(psa_hash_update(s, (const uint8_t *)p, n));
}
static inline void as_clone(as_sha *d, const as_sha *s) {
    *d = psa_hash_operation_init();
    as_check(psa_hash_clone(s, d));
}
static inline void as_end(as_sha *s, uint8_t *h) {
    size_t n = 0;
    as_check(psa_hash_finish(s, h, 32, &n));
    if (n != 32) abort();
    as_check(psa_hash_abort(s));
}
#else
#include "mbedtls/sha256.h"
#include <stdlib.h>
typedef mbedtls_sha256_context as_sha;
static inline void as_start(as_sha *s) {
    mbedtls_sha256_init(s);
    if (mbedtls_sha256_starts(s, 0) != 0) abort();
}
static inline void as_update(as_sha *s, const void *p, size_t n) { if (mbedtls_sha256_update(s, p, n) != 0) abort(); }
static inline void as_clone(as_sha *d, const as_sha *s) {
    mbedtls_sha256_init(d);
    mbedtls_sha256_clone(d, s);
}
static inline void as_end(as_sha *s, uint8_t *h) {
    if (mbedtls_sha256_finish(s, h) != 0) abort();
    mbedtls_sha256_free(s);
}
#endif
static inline void as_random(void *p, size_t n) { esp_fill_random(p, n); }
#elif defined(__APPLE__)
#include <CommonCrypto/CommonDigest.h>
#include <stdlib.h>
typedef CC_SHA256_CTX as_sha;
static inline void as_start(as_sha *s) { CC_SHA256_Init(s); }
static inline void as_update(as_sha *s, const void *p, size_t n) { CC_SHA256_Update(s, p, (CC_LONG)n); }
static inline void as_clone(as_sha *d, const as_sha *s) { *d = *s; }
static inline void as_end(as_sha *s, uint8_t *h) { CC_SHA256_Final(h, s); }
static inline void as_random(void *p, size_t n) { arc4random_buf(p, n); }
#else
#include <openssl/sha.h>
#include <stdlib.h>
typedef SHA256_CTX as_sha;
static inline void as_start(as_sha *s) { SHA256_Init(s); }
static inline void as_update(as_sha *s, const void *p, size_t n) { SHA256_Update(s, p, n); }
static inline void as_clone(as_sha *d, const as_sha *s) { *d = *s; }
static inline void as_end(as_sha *s, uint8_t *h) { SHA256_Final(h, s); }
static inline void as_random(void *p, size_t n) { arc4random_buf(p, n); }
#endif
static inline void as_hash(const void *p, size_t n, uint8_t *h) {
    as_sha s;
    as_start(&s);
    as_update(&s, p, n);
    as_end(&s, h);
}
