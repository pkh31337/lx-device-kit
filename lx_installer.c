// SPDX-License-Identifier: Apache-2.0
#include "lx_installer.h"
#include "psa/crypto.h"
#include <string.h>

static uint32_t word(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static void put(uint8_t *p,uint32_t v)
{
    for (unsigned i=0;i<4;i++) p[i]=(uint8_t)(v>>(8*i));
}
static bool present(const uint8_t *v)
{
    for (unsigned i=0;i<32;i++) if (v[i]) return true;
    return false;
}
static bool checksum(const uint8_t *p,uint8_t digest[32])
{
    size_t used;
    return psa_hash_compute(PSA_ALG_SHA_256,p,LX_INSTALL_JOURNAL-32,digest,32,&used)==PSA_SUCCESS && used==32;
}

// The checksum detects a torn or malformed local record. It does not confer
// authority. Only the board writes it, after native and signature checks.
static lx_install_read journal(lx_installer *p,lx_slot_intent *i)
{
    uint8_t a[LX_INSTALL_JOURNAL], hash[32];
    lx_install_read result=p->store.read(p->store.ctx,a);
    if (result!=LX_INSTALL_STORED) return result;
    if (memcmp(a,p->store.magic,4) || !checksum(a,hash) || memcmp(hash,a+176,32)) return LX_INSTALL_UNCERTAIN;
    memcpy(i->device,a+4,32);
    memcpy(i->phone,a+36,32);
    memcpy(i->header,a+68,32);
    memcpy(i->before,a+100,32);
    memcpy(i->after,a+132,32);
    i->release=word(a+164); i->size=word(a+168); i->address=word(a+172);
    if (!present(i->device) || !present(i->phone) || !present(i->header) ||
        !present(i->before) || !present(i->after) || !memcmp(i->before,i->after,32) ||
        !i->release || i->size<1024 || i->size>p->port.capacity ||
        (i->address!=p->port.running && i->address!=p->port.spare)) return LX_INSTALL_UNCERTAIN;
    return LX_INSTALL_STORED;
}
static bool persist(void *ctx,const lx_slot_intent *i)
{
    lx_installer *p=ctx;
    if (p->dirty || !p->armed || !p->store.safe(p->store.ctx)) return false;
    p->dirty=true; // A lost write result also consumes this boot's approval.
    uint8_t a[LX_INSTALL_JOURNAL];
    memcpy(a,p->store.magic,4);
    memcpy(a+4,i->device,32);
    memcpy(a+36,i->phone,32);
    memcpy(a+68,i->header,32);
    memcpy(a+100,i->before,32);
    memcpy(a+132,i->after,32);
    put(a+164,i->release); put(a+168,i->size); put(a+172,i->address);
    return checksum(a,a+176) && p->store.write(p->store.ctx,a);
}
static bool load(void *ctx,lx_slot_intent *i)
{
    return journal(ctx,i)==LX_INSTALL_STORED;
}

// A stale invalid flag can refer to an unrelated attempt. A rollback is
// reported only when the rejected bytes also match the durable intent.
static bool returned(const lx_installer *p)
{
    const lx_slot_intent *i=&p->previous;
    psa_hash_operation_t op=PSA_HASH_OPERATION_INIT;
    uint8_t bytes[512],hash[32];
    size_t used=0;
    bool ok=i->address==p->port.spare && psa_hash_setup(&op,PSA_ALG_SHA_256)==PSA_SUCCESS;
    for (uint32_t at=0;ok && at<i->size;) {
        size_t n=i->size-at;
        if (n>sizeof bytes) n=sizeof bytes;
        ok=p->port.read(p->port.ctx,i->address,at,bytes,n) && psa_hash_update(&op,bytes,n)==PSA_SUCCESS;
        at+=(uint32_t)n;
    }
    ok=ok && psa_hash_finish(&op,hash,sizeof hash,&used)==PSA_SUCCESS && used==32 &&
        !memcmp(i->after,hash,32);
    psa_hash_abort(&op);
    return ok;
}

bool lx_installer_start(lx_installer *p,const lx_slot_grant *local,const lx_install_store *s,
                       const lx_slot_port *port,bool reverted,bool bridge)
{
    if (!p) return false;
    memset(p,0,sizeof *p);
    if (!local || !s || !s->read || !s->write || !s->safe || !s->now || !s->peer ||
        !word(s->magic) || !lx_slot_valid(port) || local->current.capacity!=port->capacity ||
        !local->current.release || !present(local->current.running_hash) ||
        local->offered_release || local->current.boot==LX_BOOT_REVERTED ||
        psa_crypto_init()!=PSA_SUCCESS) return false;
    p->port=*port;
    p->local=*local;
    p->store=*s;
    const lx_release_target *t=&local->current;
    lx_slot_intent *i=&p->previous;
    lx_install_read result=journal(p,i);
    if (result==LX_INSTALL_EMPTY) {
        // An initial guarded USB bridge is the sole exception. A signed
        // update must never fall back to the old USB confirmation path.
        if (!bridge || reverted) return false;
    } else if (result!=LX_INSTALL_STORED) return false;
    else if (i->address==port->running) {
        if (reverted || i->release!=t->release || i->size!=t->running_size ||
            memcmp(i->after,t->running_hash,32)) return false;
        p->signed_trial=t->boot==LX_BOOT_TRIAL;
    } else {
        if (i->release<=t->release || t->boot==LX_BOOT_TRIAL ||
            memcmp(i->before,t->running_hash,32)) return false;
        // An intent alone does not prove that selection took effect.
        if (reverted && !returned(p)) return false;
        if (reverted) p->local.current.boot=LX_BOOT_REVERTED;
        else p->unresolved=true;
    }
    p->available=true;
    return true;
}

static bool connected(lx_installer *p,uint8_t device[32],uint8_t phone[32])
{
    return p->store.peer(p->store.ctx,device,phone) && present(device) && present(phone) &&
        (!present(p->previous.device) || !memcmp(device,p->previous.device,32)) &&
        (!p->signed_trial || !memcmp(phone,p->previous.phone,32));
}

static int64_t deadline(lx_installer *p,int64_t duration)
{
    int64_t now=p->store.now(p->store.ctx);
    return now<0 || now>INT64_MAX-duration ? 0 : now+duration;
}

bool lx_installer_owner(lx_installer *p,const uint8_t phone[32])
{
    uint8_t device[32],peer[32];
    return p && phone && p->available && p->signed_trial &&
        p->store.safe(p->store.ctx) && connected(p,device,peer) && !memcmp(peer,phone,32);
}

bool lx_installer_healthy(lx_installer *p)
{
    if (!p || !p->available || p->local.current.boot!=LX_BOOT_TRIAL ||
        !p->port.layout(p->port.ctx,false)) return false;
    p->signed_trial=false;
    p->local.current.boot=LX_BOOT_HEALTHY;
    return true;
}

static bool applicable(void *ctx,const lx_slot_grant *g)
{
    lx_installer *p=ctx;
    uint8_t device[32],phone[32];
    int64_t now=p->store.now(p->store.ctx);
    return p->available && now>=0 && now<g->expires_us && p->store.safe(p->store.ctx) &&
        connected(p,device,phone) && !memcmp(g->device,device,32) && !memcmp(g->phone,phone,32) &&
        (!g->offered_release || (p->armed && g->expires_us==p->local.expires_us &&
         !memcmp(g->header,p->local.header,32)));
}
static bool approved(void *ctx,const lx_slot_grant *g,const lx_release_offer *o)
{
    return applicable(ctx,g) && g->offered_release==o->version && !memcmp(g->header,o->id,32);
}
void lx_installer_stop(lx_installer *p)
{
    if (!p) return;
    lx_slot_cancel(&p->slot);
    p->armed=false;
    p->local.offered_release=p->local.retire_address=0;
    memset(p->local.header,0,32);
    memset(p->local.offered_version,0,32);
    memset(p->local.retire_digest,0,32);
}
static int digit(char c)
{
    if (c>='0' && c<='9') return c-'0';
    if (c>='a' && c<='f') return c-'a'+10;
    return -1;
}
bool lx_installer_arm(lx_installer *p,const char *hex,bool resume)
{
    if (!p || !p->available || p->armed || p->dirty || !p->store.safe(p->store.ctx) ||
        p->local.current.boot==LX_BOOT_TRIAL || !hex || strlen(hex)!=2*LX_INSTALL_APPROVAL) return false;
    uint8_t a[LX_INSTALL_APPROVAL];
    for (size_t i=0;i<sizeof a;i++) {
        int hi=digit(hex[2*i]),lo=digit(hex[2*i+1]);
        if (hi<0 || lo<0) return false;
        a[i]=(uint8_t)(16*hi+lo);
    }
    lx_slot_grant *g=&p->local;
    if (!connected(p,g->device,g->phone) || memcmp(a,g->device,32) || memcmp(a+32,g->phone,32) ||
        memcmp(a+64,g->current.running_hash,32) || !present(a+96) || !present(a+128) ||
        !a[160] || a[191] || word(a+192)!=p->port.spare ||
        word(a+196)<=g->current.release) return false;
    // Interrupted between durable intent and boot selection. A previously
    // reviewed command is not sufficient. Only after a reboot, an explicit
    // recovery and a new full spare snapshot may the same pair retry.
    const lx_slot_intent *i=&p->previous;
    if (resume!=p->unresolved || (resume &&
        (i->release!=word(a+196) || i->address!=word(a+192) ||
         memcmp(i->phone,g->phone,32) || memcmp(i->header,a+96,32)))) return false;
    g->expires_us=deadline(p,900000000LL);
    if (!g->expires_us) return false;
    memcpy(g->header,a+96,32);
    memcpy(g->retire_digest,a+128,32);
    memcpy(g->offered_version,a+160,32);
    g->retire_address=word(a+192);
    g->offered_release=word(a+196);
    p->armed=true;
    return true;
}

lx_result lx_installer_call(lx_installer *p,const uint8_t *in,size_t n,uint8_t *out,size_t *size)
{
    if (size) *size=0;
    if (!p || !p->available || p->slot.selected) return LX_DENIED;
    if (!size || !n || !in || !out) {
        lx_installer_stop(p);
        return LX_DENIED;
    }
    if (!p->slot.open || p->slot.spent || !p->slot.engine.active) {
        bool query=in[0]==0 && n==1;
        if (!query && (!p->armed || p->dirty || in[0]!=1)) {
            lx_installer_stop(p);
            return LX_DENIED;
        }
        lx_slot_grant g=p->local;
        if (query && !p->armed) {
            if (!connected(p,g.device,g.phone)) return LX_DENIED;
            g.expires_us=deadline(p,10000000);
        }
        memset(&p->slot,0,sizeof p->slot);
        const lx_slot_authority a={p,applicable,approved,persist,load};
        if (!lx_slot_open(&p->slot,&g,&a,&p->port,out)) {
            lx_installer_stop(p);
            return LX_DENIED;
        }
    }
    lx_result rc=lx_slot_command(&p->slot,in,n,out,size);
    if (rc!=LX_OK || p->slot.selected) lx_installer_stop(p);
    return rc;
}
