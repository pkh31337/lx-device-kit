// SPDX-License-Identifier: Apache-2.0
#include "lx_release.h"
#include <string.h>
#include "psa/crypto.h"

static bool present(const uint8_t *p,size_t n) {
    while (n--) if (*p++) return true;
    return false;
}

static bool project(const uint8_t p[32]) {
    for (unsigned i=0;i<32;i++) {
        uint8_t c=p[i];
        if (!c) return i && !present(p+i,32-i);
        if ((c<'0'||c>'9') && (c<'a'||c>'z') && (c<'A'||c>'Z') &&
            c!='_' && c!='-' && c!='.') return false;
    }
    return false;
}

static void put(uint8_t *p,uint32_t x) {
    for (unsigned i=0;i<4;i++) p[i]=(uint8_t)(x>>(8*i));
}

static uint32_t get(const uint8_t *p) {
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}

static bool digest(const uint8_t *p,size_t n,uint8_t out[32]) {
    size_t len=0;
    return psa_hash_compute(PSA_ALG_SHA_256,p,n,out,32,&len)==PSA_SUCCESS && len==32;
}

static bool signature(const uint8_t *pub,const uint8_t *hash,const uint8_t *sig) {
    psa_key_attributes_t a=PSA_KEY_ATTRIBUTES_INIT;
    mbedtls_svc_key_id_t key;
    psa_set_key_usage_flags(&a,PSA_KEY_USAGE_VERIFY_HASH);
    psa_set_key_algorithm(&a,PSA_ALG_ECDSA(PSA_ALG_SHA_256));
    psa_set_key_type(&a,PSA_KEY_TYPE_ECC_PUBLIC_KEY(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&a,256);
    psa_status_t ok=psa_import_key(&a,pub,65,&key);
    psa_reset_key_attributes(&a);
    if (ok!=PSA_SUCCESS) return false;
    ok=psa_verify_hash(key,PSA_ALG_ECDSA(PSA_ALG_SHA_256),hash,32,sig,64);
    return psa_destroy_key(key)==PSA_SUCCESS && ok==PSA_SUCCESS;
}

bool lx_release_init(lx_release *r,const lx_release_ops *p) {
    if (!r || !p || !p->target || !p->allow || !p->begin || !p->write ||
        !p->finish || !p->read || !p->select || !p->abort ||
        psa_crypto_init()!=PSA_SUCCESS) return false;
    *r=(lx_release){.ops=*p};
    return true;
}

void lx_release_cancel(lx_release *r) {
    if (!r || !r->active) return;
    r->ops.abort(r->ops.ctx);
    *r=(lx_release){.ops=r->ops};
}

// Both the board descriptor and the authority must come from local provisioning.
static lx_result describe(lx_release *r,lx_release_target *t,uint8_t *out) {
    lx_result rc=r->ops.target(r->ops.ctx,t);
    if (rc) return rc;
    if (!present(t->maker,16) || !project(t->project) || !present(t->board,32) ||
        t->public_key[0]!=4 || !present(t->running_hash,32) || !t->layout ||
        !t->boot_api || !t->release || !t->running_size || !t->capacity ||
        (unsigned)t->boot>LX_BOOT_REVERTED) return LX_DENIED;
    memcpy(out,"LXSTAT2",8);
    memcpy(out+8,t->maker,16);
    memcpy(out+24,t->project,32);
    memcpy(out+56,t->board,32);
    if (!digest(t->public_key,65,out+88)) return LX_IO;
    put(out+120,t->layout); put(out+124,t->boot_api);
    put(out+128,t->release); put(out+132,t->running_size);
    memcpy(out+136,t->running_hash,32);
    put(out+168,t->capacity); out[172]=(uint8_t)t->boot;
    return LX_OK;
}

static lx_result matches(lx_release *r,const lx_release_target *t,const uint8_t *local) {
    const uint8_t *p=r->manifest;
    if (memcmp(p,"LXFW2\0\0",8) || memcmp(p+8,local+8,116) ||
        get(p+124)==0 || get(p+124)>t->boot_api || !present(p+136,32)) return LX_DENIED;
    if (t->boot==LX_BOOT_TRIAL) return LX_BUSY;
    if (get(p+128)<=t->release) return LX_STALE;
    if (!get(p+132) || get(p+132)>t->capacity) return LX_SPACE;
    return LX_OK;
}

static lx_result authenticate(lx_release *r,const lx_release_target *t) {
    uint8_t hash[32];
    if (!digest(r->manifest,LX_RELEASE_HEADER,hash)) return LX_IO;
    return signature(t->public_key,hash,r->manifest+LX_RELEASE_HEADER) ? LX_OK : LX_INTEGRITY;
}

static lx_result readback(lx_release *r,uint8_t *scratch) {
    psa_hash_operation_t h=PSA_HASH_OPERATION_INIT;
    lx_result rc=LX_IO;
    if (psa_hash_setup(&h,PSA_ALG_SHA_256)!=PSA_SUCCESS) goto done;
    for (uint32_t at=0;at<r->written;) {
        size_t n=r->written-at;
        if (n>LX_MAX_READ) n=LX_MAX_READ;
        lx_result e=r->ops.allow(r->ops.ctx,&r->offer,false);
        if (!e) e=r->ops.read(r->ops.ctx,at,scratch,n);
        if (e) { rc=e; goto done; }
        if (psa_hash_update(&h,scratch,n)!=PSA_SUCCESS) goto done;
        at+=(uint32_t)n;
    }
    rc=psa_hash_verify(&h,r->offer.digest,32)==PSA_SUCCESS ? LX_OK : LX_INTEGRITY;
done:
    psa_hash_abort(&h);
    return rc;
}

static lx_result handle(lx_release *r,const uint8_t *in,size_t n,uint8_t *out,size_t *len) {
    if (!in || !out || !len || !n || n>LX_MAX_READ || !r->ops.target) return LX_DATA;
    const uint8_t op=*in;
    if (r->selected) return LX_BUSY; // awaiting reboot
    lx_release_target t={0};
    lx_result e=describe(r,&t,out);
    if (e) return e;
    if (!op) {
        if (n!=1 || r->active) return LX_BUSY;
        *len=LX_RELEASE_INFO;
        return LX_OK;
    }
    if (op==1) {
        if (n!=LX_RELEASE_SIGNED+1) return LX_RANGE;
        if (r->active) return LX_BUSY;
        memcpy(r->manifest,in+1,LX_RELEASE_SIGNED);
        e=matches(r,&t,out);
        if (!e) e=authenticate(r,&t);
        if (e) return e;
        if (!digest(r->manifest,LX_RELEASE_HEADER,r->offer.id)) return LX_IO;
        r->offer.version=get(in+129);
        r->offer.size=get(in+133);
        memcpy(r->offer.digest,in+137,32);
        e=r->ops.allow(r->ops.ctx,&r->offer,false);
        if (e) return e;
        r->active=true;
        e=r->ops.begin(r->ops.ctx,&r->offer);
    } else {
        if (!r->active || n<33 || memcmp(in+1,r->offer.id,32)) return LX_STALE;
        e=matches(r,&t,out);
        if (e) return e;
        if (op!=2 && n!=33) return LX_RANGE;
        e=r->ops.allow(r->ops.ctx,&r->offer,false);
        if (e) return e;
        if (op==2) {
            if (r->sealed || n<=37 || get(in+33)!=r->written ||
                n-37>r->offer.size-r->written) return LX_RANGE;
            e=r->ops.write(r->ops.ctx,r->written,in+37,n-37);
            if (!e) r->written+=(uint32_t)(n-37);
        } else if (op==3) {
            if (r->sealed || r->written!=r->offer.size) return LX_RANGE;
            e=r->ops.finish(r->ops.ctx,&r->offer);
            if (!e) e=readback(r,out);
            if (!e) r->sealed=true;
        } else if (op==4) {
            if (!r->sealed) return LX_CONFLICT;
            e=authenticate(r,&t);
            if (!e) e=r->ops.allow(r->ops.ctx,&r->offer,true);
            if (!e) e=r->ops.select(r->ops.ctx,&r->offer);
            if (!e) { r->active=false; r->selected=true; }
        } else return LX_UNSUPPORTED;
    }
    if (e) return e;
    memcpy(out,r->offer.id,32);
    put(out+32,r->written);
    *len=36;
    return LX_OK;
}

lx_result lx_release_command(lx_release *r,const uint8_t *in,size_t n,uint8_t *out,size_t *len) {
    if (len) *len=0;
    if (!r) return LX_DATA;
    lx_result e=handle(r,in,n,out,len);
    if (e) lx_release_cancel(r);
    return e;
}
