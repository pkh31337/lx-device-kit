// SPDX-License-Identifier: Apache-2.0
// Mbed TLS 3.6 / 4.1. Self-issued leaves are authenticated by local fingerprint enrollment.
// No CA store, shared secrets, anonymous media access, resumption tickets or early data.
#include "lx_secure.h"
#include <stdlib.h>
#include <string.h>
#include "mbedtls/build_info.h"
#if MBEDTLS_VERSION_MAJOR < 4
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
#endif
#include "mbedtls/platform_util.h"
#include "mbedtls/oid.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "psa/crypto.h"
#if defined(ESP_PLATFORM) && defined(CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC)
#include "esp_heap_caps.h"
#endif

#define TRY(code) do { ret = (code); if (ret != 0) goto done; } while (0)
#if MBEDTLS_VERSION_MAJOR < 4
#define RNG mbedtls_ctr_drbg_random, &w->rng
#endif
typedef struct {
#if MBEDTLS_VERSION_MAJOR < 4
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context rng;
#endif
    mbedtls_pk_context key;
    mbedtls_x509_crt own;
    mbedtls_ssl_config conf;
    mbedtls_ssl_context ssl;
    const lx_io *io;
    uint8_t phone[32];
    bool identified;
    uint8_t request[LX_MAX_MESSAGE], reply[LX_MAX_MESSAGE + 2];
    lx_session session;
} worker;

static worker *make_worker(void) {
#if defined(ESP_PLATFORM) && defined(CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC)
    // Match the board's TLS allocation policy for the session and its two
    // large frames too. Leave DMA-capable internal RAM to the radios and SD.
    return heap_caps_calloc(1,sizeof(worker),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#else
    return calloc(1,sizeof(worker));
#endif
}

static int init(worker *w) {
    if (psa_crypto_init() != PSA_SUCCESS) return -1;
#if MBEDTLS_VERSION_MAJOR < 4
    mbedtls_entropy_init(&w->entropy);
    mbedtls_ctr_drbg_init(&w->rng);
#endif
    mbedtls_pk_init(&w->key);
    mbedtls_x509_crt_init(&w->own);
    mbedtls_ssl_config_init(&w->conf);
    mbedtls_ssl_init(&w->ssl);
#if MBEDTLS_VERSION_MAJOR >= 4
    return 0;
#else
    const uint8_t who[] = "LX device v2";
    return mbedtls_ctr_drbg_seed(&w->rng, mbedtls_entropy_func, &w->entropy, who, sizeof(who)-1);
#endif
}
static void release(worker *w) {
    lx_end(&w->session);
    mbedtls_ssl_free(&w->ssl);
    mbedtls_ssl_config_free(&w->conf);
    mbedtls_pk_free(&w->key);
    mbedtls_x509_crt_free(&w->own);
#if MBEDTLS_VERSION_MAJOR < 4
    mbedtls_ctr_drbg_free(&w->rng);
    mbedtls_entropy_free(&w->entropy);
#endif
    mbedtls_platform_zeroize(w, sizeof(*w));
    free(w);
}

static int hash_leaf(const uint8_t *p, size_t n, uint8_t out[32]) {
    size_t len=0;
    return psa_hash_compute(PSA_ALG_SHA_256,p,n,out,32,&len)==PSA_SUCCESS && len==32 ? 0 : -1;
}

int lx_fingerprint(const lx_identity *id, uint8_t out[32]) {
    if (!id || !out || !id->cert_size || id->cert_size>sizeof(id->cert) ||
        psa_crypto_init()!=PSA_SUCCESS) return -1;
    return hash_leaf(id->cert,id->cert_size,out);
}

static bool p256(const mbedtls_pk_context *key) {
#if MBEDTLS_VERSION_MAJOR >= 4
    psa_key_type_t type=mbedtls_pk_get_key_type(key);
    return PSA_KEY_TYPE_IS_ECC(type) && PSA_KEY_TYPE_ECC_GET_FAMILY(type)==PSA_ECC_FAMILY_SECP_R1 &&
           mbedtls_pk_get_bitlen(key)==256;
#else
    return mbedtls_pk_can_do(key,MBEDTLS_PK_ECDSA) && mbedtls_pk_ec(*key) &&
           mbedtls_ecp_keypair_get_group_id(mbedtls_pk_ec(*key))==MBEDTLS_ECP_DP_SECP256R1;
#endif
}

int lx_make_identity(lx_identity *id) {
    if (!id) return -1;
    memset(id, 0, sizeof(*id));
    int ret, size;
    worker *w = make_worker();
    if (!w) return -1;
    mbedtls_x509write_cert crt;
    mbedtls_x509write_crt_init(&crt);
    TRY(init(w));
#if MBEDTLS_VERSION_MAJOR >= 4
    psa_key_attributes_t attrs=PSA_KEY_ATTRIBUTES_INIT;
    mbedtls_svc_key_id_t ephemeral=MBEDTLS_SVC_KEY_ID_INIT;
    psa_set_key_type(&attrs,PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&attrs,256);
    psa_set_key_usage_flags(&attrs,PSA_KEY_USAGE_EXPORT|PSA_KEY_USAGE_SIGN_HASH);
    psa_set_key_algorithm(&attrs,PSA_ALG_ECDSA(PSA_ALG_SHA_256));
    ret=psa_generate_key(&attrs,&ephemeral);
    psa_reset_key_attributes(&attrs);
    if (ret) goto done;
    ret=mbedtls_pk_copy_from_psa(ephemeral,&w->key);
    if (psa_destroy_key(ephemeral)!=PSA_SUCCESS) ret=-1;
    if (ret) goto done;
#else
    TRY(mbedtls_pk_setup(&w->key, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)));
    TRY(mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(w->key), RNG));
#endif
    uint8_t serial[16];
    TRY(psa_generate_random(serial, sizeof(serial)));
    serial[0] = (serial[0] & 0x7f) | 1;
    mbedtls_x509write_crt_set_md_alg(&crt, MBEDTLS_MD_SHA256);
    mbedtls_x509write_crt_set_subject_key(&crt, &w->key);
    mbedtls_x509write_crt_set_issuer_key(&crt, &w->key);
    TRY(mbedtls_x509write_crt_set_serial_raw(&crt, serial, sizeof(serial)));
    TRY(mbedtls_x509write_crt_set_subject_name(&crt, "CN=lx-device.invalid"));
    TRY(mbedtls_x509write_crt_set_issuer_name(&crt, "CN=lx-device.invalid"));
    TRY(mbedtls_x509write_crt_set_validity(&crt,"20250101000000","20491231235959"));
    TRY(mbedtls_x509write_crt_set_basic_constraints(&crt, 0, -1));
    TRY(mbedtls_x509write_crt_set_key_usage(&crt, MBEDTLS_X509_KU_DIGITAL_SIGNATURE));
#if MBEDTLS_VERSION_MAJOR >= 4
    size = mbedtls_x509write_crt_der(&crt, id->cert, sizeof(id->cert));
#else
    size = mbedtls_x509write_crt_der(&crt, id->cert, sizeof(id->cert), RNG);
#endif
    if (size <= 0) { ret = -1; goto done; }
    memmove(id->cert, id->cert + sizeof(id->cert) - size, size);
    id->cert_size = (uint16_t)size;
    size = mbedtls_pk_write_key_der(&w->key, id->key, sizeof(id->key));
    if (size <= 0) { ret = -1; goto done; }
    memmove(id->key, id->key + sizeof(id->key) - size, size);
    id->key_size = (uint16_t)size;
    mbedtls_platform_zeroize(id->key+size, sizeof(id->key)-size);
done:
    mbedtls_x509write_crt_free(&crt);
    release(w);
    if (ret) mbedtls_platform_zeroize(id, sizeof(*id));
    return ret;
}

// Private trust domain: a single self-issued P-256 certificate, no intermediary.
// Trust is granted to this exact DER leaf. TLS itself checks CertificateVerify.
static int check_leaf(void *ctx, mbedtls_x509_crt *crt, int depth, uint32_t *flags) {
    worker *w = ctx;
    if (depth || crt->next || crt->raw.len > 1536 ||
        crt->version != 3 || MBEDTLS_OID_CMP(MBEDTLS_OID_ECDSA_SHA256, &crt->sig_oid) ||
        !p256(&crt->pk) ||
        mbedtls_x509_crt_check_key_usage(crt, MBEDTLS_X509_KU_DIGITAL_SIGNATURE) ||
        crt->issuer_raw.len != crt->subject_raw.len ||
        memcmp(crt->issuer_raw.p, crt->subject_raw.p, crt->issuer_raw.len) ||
        (*flags & ~MBEDTLS_X509_BADCERT_NOT_TRUSTED) ||
        hash_leaf(crt->raw.p, crt->raw.len, w->phone) ||
        !w->io->candidate(w->io->ctx, w->phone)) return MBEDTLS_ERR_X509_CERT_VERIFY_FAILED;
    *flags &= ~MBEDTLS_X509_BADCERT_NOT_TRUSTED;
    w->identified = true;
    return 0;
}
static int read_n(worker *w, uint8_t *p, size_t n) {
    while (n) {
        int got = mbedtls_ssl_read(&w->ssl, p, n);
        if (got <= 0) return got ? got : -1;
        p += got;
        n -= (size_t)got;
    }
    return 0;
}
static int write_n(worker *w, size_t n) {
    size_t sent = 0;
    while (sent < n) {
        int count = mbedtls_ssl_write(&w->ssl, w->reply + sent, n - sent);
        if (count <= 0) return count ? count : -1;
        sent += (size_t)count;
    }
    return 0;
}
// Separate pre-OPEN substream on a factory QR window only. No application
// command, including a well-formed OPEN, is accepted as a proof message.
static bool prove(worker *w, const uint8_t device[32], const lx_proof *proof) {
    if (!proof->step || !proof->finish) return false;
    bool ok=false;
    for (unsigned step=0;step<3;step++) {
        uint8_t header[2];
        if (read_n(w,header,2)) goto done;
        size_t n=(size_t)header[0]*256+header[1],used=0;
        if (n<=5 || n>5+LX_SETUP_LIMIT || read_n(w,w->request,n) ||
            memcmp(w->request,"LXQ2",4) || w->request[4]!=step ||
            !proof->step(proof->ctx,step,device,w->phone,w->request+5,n-5,w->reply+7,&used) ||
            !used || used>LX_SETUP_LIMIT) goto done;
        w->reply[0]=(uint8_t)((used+5)>>8);
        w->reply[1]=(uint8_t)(used+5);
        memcpy(w->reply+2,"LXQ2",4);
        w->reply[6]=(uint8_t)step;
        if (write_n(w,7+used)) goto done;
    }
    ok=true;
done:
    proof->finish(proof->ctx);
    return ok;
}

int lx_serve(const lx_identity *id, const lx_source *src, const lx_io *io) {
    if (!id || !src || !io || !io->tx || !io->rx || !io->candidate || !io->approve || !io->active ||
        !id->cert_size || id->cert_size > sizeof(id->cert) ||
        !id->key_size || id->key_size > sizeof(id->key)) return -1;
    int ret;
    worker *w = make_worker();
    if (!w) return -1;
    w->io = io;
    TRY(init(w));
#if MBEDTLS_VERSION_MAJOR >= 4
    TRY(mbedtls_pk_parse_key(&w->key, id->key, id->key_size, NULL, 0));
#else
    TRY(mbedtls_pk_parse_key(&w->key, id->key, id->key_size, NULL, 0, RNG));
#endif
    TRY(mbedtls_x509_crt_parse_der(&w->own, id->cert, id->cert_size));
    TRY(mbedtls_ssl_config_defaults(&w->conf, MBEDTLS_SSL_IS_SERVER, MBEDTLS_SSL_TRANSPORT_STREAM,
                                    MBEDTLS_SSL_PRESET_DEFAULT));
    mbedtls_ssl_conf_min_tls_version(&w->conf, MBEDTLS_SSL_VERSION_TLS1_3);
    mbedtls_ssl_conf_max_tls_version(&w->conf, MBEDTLS_SSL_VERSION_TLS1_3);
    mbedtls_ssl_conf_tls13_key_exchange_modes(&w->conf, MBEDTLS_SSL_TLS1_3_KEY_EXCHANGE_MODE_EPHEMERAL);
#if MBEDTLS_VERSION_MAJOR < 4
    mbedtls_ssl_conf_rng(&w->conf, RNG);
#endif
    mbedtls_ssl_conf_authmode(&w->conf, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&w->conf, &w->own, NULL);
    mbedtls_ssl_conf_cert_req_ca_list(&w->conf, MBEDTLS_SSL_CERT_REQ_CA_LIST_DISABLED);
    mbedtls_ssl_conf_verify(&w->conf, check_leaf, w);
    TRY(mbedtls_ssl_conf_own_cert(&w->conf, &w->own, &w->key));
    TRY(mbedtls_ssl_setup(&w->ssl, &w->conf));
    mbedtls_ssl_set_bio(&w->ssl, io->ctx, io->tx, io->rx, NULL);
    TRY(mbedtls_ssl_handshake(&w->ssl));
    if (!w->identified || mbedtls_ssl_get_verify_result(&w->ssl) != 0) { ret = -2; goto done; }
    if (!lx_init(&w->session, src)) { ret=-8; goto done; }
    uint8_t device[32];
    TRY(lx_fingerprint(id,device));
    if (io->present && !io->present(io->ctx,device,w->phone)) { ret=-9; goto done; }
    if (io->proof && !prove(w,device,io->proof)) { ret=-10; goto done; }
    while (!w->session.finished) {
        uint8_t h[2];
        TRY(read_n(w,h,2));
        size_t n = (size_t)h[0] * 256 + h[1];
        if (!n || n > LX_MAX_MESSAGE) { ret = -3; goto done; }
        TRY(read_n(w,w->request,n));
        if (!w->session.opened) {
            static const uint8_t open[] = {0x83, LX_WIRE, 1, LX_OP_OPEN};
            if (n != sizeof(open) || memcmp(w->request, open, n)) { ret = -4; goto done; }
            if (!io->approve(io->ctx, device, w->phone)) { ret = -5; goto done; }
        }
        if (!io->active(io->ctx, w->phone)) { ret = -6; goto done; }
        n = lx_handle(&w->session, w->request, n, w->reply + 2);
        if (!n) { ret = -7; goto done; }
        w->reply[0] = (uint8_t)(n >> 8);
        w->reply[1] = (uint8_t)n;
        TRY(write_n(w,n+2));
    }
    (void)mbedtls_ssl_close_notify(&w->ssl);
done:
    release(w);
    return ret;
}
