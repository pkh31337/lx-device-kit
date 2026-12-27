// SPDX-License-Identifier: Apache-2.0
#include "lx_slot.h"
#include "psa/crypto.h"
#include <string.h>

enum { MIN_IMAGE=1024 };

static bool nonzero(const uint8_t *p,size_t n)
{
    while (n) if (p[--n]) return true;
    return false;
}

static bool version(const char text[32])
{
    // A full, zero-padded version, not a prefix match.
    size_t end=0;
    while (end<32 && text[end]) ++end;
    return end && end<32 && !nonzero((const uint8_t *)text+end,32-end);
}

bool lx_slot_valid(const lx_slot_port *p)
{
    if (!p || !p->running || !p->spare || p->capacity<MIN_IMAGE ||
        p->capacity>UINT32_MAX-p->running || p->capacity>UINT32_MAX-p->spare ||
        (p->running+p->capacity>p->spare && p->spare+p->capacity>p->running)) return false;
    return p->layout && p->ready && p->native && p->read && p->begin && p->write &&
        p->finish && p->select && p->abort && p->reboot_ready;
}

static bool layout(const lx_slot *b)
{
    return b->port.layout(b->port.ctx,b->grant.current.boot==LX_BOOT_TRIAL);
}

static lx_result ready(const lx_slot *b)
{
    if (!b || !b->open || b->spent || !b->authority.current(b->authority.ctx,&b->grant))
        return LX_DENIED;
    return b->port.ready(b->port.ctx,&b->grant);
}

static lx_result verify_region(const lx_slot *b,uint32_t p,
                               uint32_t size,const uint8_t digest[32])
{
    psa_hash_operation_t hash=PSA_HASH_OPERATION_INIT;
    if (psa_hash_setup(&hash,PSA_ALG_SHA_256)!=PSA_SUCCESS) return LX_IO;
    size_t used=0;
    uint8_t bytes[512],actual[32];
    lx_result rc=LX_OK;
    for (uint32_t at=0;at<size;at+=size-at<sizeof bytes?size-at:sizeof bytes) {
        const size_t n=size-at<sizeof bytes?size-at:sizeof bytes;
        if (!(at%16384) && (rc=ready(b))!=LX_OK) break;
        if (!b->port.read(b->port.ctx,p,at,bytes,n) ||
            psa_hash_update(&hash,bytes,n)!=PSA_SUCCESS) {rc=LX_IO;break;}
    }
    if (!rc && (psa_hash_finish(&hash,actual,sizeof actual,&used)!=PSA_SUCCESS ||
                used!=sizeof actual)) rc=LX_IO;
    psa_hash_abort(&hash);
    if (!rc && memcmp(actual,digest,sizeof actual)) rc=LX_INTEGRITY;
    return rc;
}

static lx_result native_image(const lx_slot *b,uint32_t p,const char expected[32],
                              uint32_t size,const uint8_t digest[32])
{
    if (size<MIN_IMAGE || size>b->port.capacity ||
        !b->port.native(b->port.ctx,p,&b->grant,expected,size)) return LX_INTEGRITY;
    return verify_region(b,p,size,digest);
}

static lx_result target(void *ctx,lx_release_target *out)
{
    lx_slot *b=ctx;
    lx_result rc=ready(b);
    if (!rc) *out=b->grant.current;
    return rc;
}

static lx_result allow(void *ctx,const lx_release_offer *offer,bool confirm)
{
    lx_slot *b=ctx;
    lx_result rc=ready(b);
    if (rc) return rc;
    if (!b->grant.offered_release || memcmp(offer->id,b->grant.header,32) || offer->version!=b->grant.offered_release ||
        offer->size<MIN_IMAGE || offer->size>b->port.capacity) return LX_DENIED;
    if (confirm) {
        if (!b->authority.confirmed(b->authority.ctx,&b->grant,offer)) return LX_DENIED;
        return ready(b);
    }
    return LX_OK;
}

static lx_result begin(void *ctx,const lx_release_offer *offer)
{
    lx_slot *b=ctx;
    if (b->writing || b->sealed || !layout(b)) return LX_CONFLICT;
    lx_result rc=allow(b,offer,false);
    if (rc) return rc;
    // A platform may invalidate inactive boot metadata on begin.
    // A different retired image must stop us before even calling that API.
    if (b->grant.retire_address!=b->port.spare) return LX_DENIED;
    rc=verify_region(b,b->port.spare,b->port.capacity,b->grant.retire_digest);
    if (rc) return rc;
    if (!layout(b)) return LX_CONFLICT;
    // Require the current physical approval before the port can retire the spare.
    rc=allow(b,offer,true);
    if (rc) return rc;
    if (!b->port.begin(b->port.ctx)) return LX_IO;
    b->writing=true;
    return LX_OK;
}

static lx_result write_part(void *ctx,uint32_t at,const uint8_t *bytes,size_t count)
{
    lx_slot *b=ctx;
    if (!b->writing || b->written!=at || at>b->port.capacity || count>b->port.capacity-at) return LX_RANGE;
    lx_result rc=ready(b);
    if (rc) return rc;
    if (!b->port.write(b->port.ctx,at,bytes,count)) return LX_IO;
    b->written+=(uint32_t)count;
    return LX_OK;
}

static lx_result finish(void *ctx,const lx_release_offer *offer)
{
    lx_slot *b=ctx;
    if (!b->writing || b->written!=offer->size || !layout(b)) return LX_CONFLICT;
    lx_result rc=allow(b,offer,false);
    if (rc) return rc;
    b->writing=false; // End always consumes the handle, even on failure.
    if (!b->port.finish(b->port.ctx)) return LX_IO;
    rc=native_image(b,b->port.spare,b->grant.offered_version,offer->size,offer->digest);
    b->sealed=rc==LX_OK;
    return rc;
}

static lx_result read_part(void *ctx,uint32_t at,uint8_t *bytes,size_t count)
{
    lx_slot *b=ctx;
    if (!b->sealed || at>b->written || count>b->written-at) return LX_RANGE;
    return b->port.read(b->port.ctx,b->port.spare,at,bytes,count) ? LX_OK : LX_IO;
}

static bool checkpoint(const lx_slot *b,const lx_release_offer *offer)
{
    lx_slot_intent intent={.release=offer->version,.size=offer->size,.address=b->port.spare};
    memcpy(intent.device,b->grant.device,32);
    memcpy(intent.phone,b->grant.phone,32);
    memcpy(intent.header,offer->id,32);
    memcpy(intent.before,b->grant.current.running_hash,32);
    memcpy(intent.after,offer->digest,32);
    lx_slot_intent saved={0};
    return b->authority.persist(b->authority.ctx,&intent) &&
        b->authority.load(b->authority.ctx,&saved) &&
        saved.release==intent.release && saved.size==intent.size && saved.address==intent.address &&
        !memcmp(saved.device,intent.device,32) && !memcmp(saved.phone,intent.phone,32) &&
        !memcmp(saved.header,intent.header,32) && !memcmp(saved.before,intent.before,32) &&
        !memcmp(saved.after,intent.after,32);
}

static lx_result select_trial(void *ctx,const lx_release_offer *offer)
{
    lx_slot *b=ctx;
    if (!b->sealed || !layout(b)) return LX_CONFLICT;
    lx_result rc=native_image(b,b->port.spare,b->grant.offered_version,offer->size,offer->digest);
    if (!rc) rc=allow(b,offer,true);
    if (rc) return rc;
    // A failed journal acknowledgement or an uncertain boot write cannot
    // justify retrying the selection or overwriting either slot in this boot.
    if (!checkpoint(b,offer)) return LX_IO;
    if (!layout(b)) return LX_CONFLICT;
    // The journal itself required flash traffic. Never select a different
    // image if that traffic disturbed the staged bytes.
    rc=native_image(b,b->port.spare,b->grant.offered_version,offer->size,offer->digest);
    if (rc) return rc;
    rc=allow(b,offer,true);
    if (rc) return rc;
    b->spent=true;
    if (!b->port.select(b->port.ctx)) return LX_IO;
    b->selected=true;
    return LX_OK;
}

static void abort_write(void *ctx)
{
    lx_slot *b=ctx;
    b->spent=true;
    if (b->writing) {
        b->writing=false;
        b->port.abort(b->port.ctx);
    }
}

bool lx_slot_open(lx_slot *b,const lx_slot_grant *grant,const lx_slot_authority *auth,
                  const lx_slot_port *port,uint8_t scratch[LX_MAX_READ])
{
    if (!b || b->open || b->spent || !grant || !scratch || !auth || !auth->current ||
        !nonzero(grant->phone,32) || !nonzero(grant->device,32) ||
        !version(grant->running_version) || !lx_slot_valid(port) ||
        grant->current.capacity!=port->capacity)
        return false;
    if (grant->offered_release) {
        if (!auth->confirmed || !auth->persist || !auth->load || !nonzero(grant->header,32) ||
            !grant->retire_address || !nonzero(grant->retire_digest,32) ||
            !version(grant->offered_version) || grant->current.boot==LX_BOOT_TRIAL ||
            !memcmp(grant->running_version,grant->offered_version,32) ||
            grant->offered_release<=grant->current.release) return false;
    } else if (nonzero(grant->header,32) || nonzero((const uint8_t *)grant->offered_version,32) ||
               grant->retire_address || nonzero(grant->retire_digest,32)) {
        return false;
    }
    *b=(lx_slot){.open=true,.grant=*grant,.authority=*auth,.port=*port};
    const lx_release_ops ops={.ctx=b,.target=target,.allow=allow,.begin=begin,.write=write_part,
        .finish=finish,.read=read_part,.select=select_trial,.abort=abort_write};
    uint8_t command=0;
    size_t n=0;
    if (!layout(b) || ready(b)!=LX_OK || !lx_release_init(&b->engine,&ops) ||
        lx_release_command(&b->engine,&command,1,scratch,&n)!=LX_OK || n!=LX_RELEASE_INFO ||
        native_image(b,b->port.running,grant->running_version,grant->current.running_size,
                     grant->current.running_hash)!=LX_OK || ready(b)!=LX_OK) {
        b->open=false;
        b->spent=true;
        return false;
    }
    return true;
}

void lx_slot_cancel(lx_slot *b)
{
    if (!b || !b->open || b->spent) return;
    lx_release_cancel(&b->engine);
    b->spent=true;
}

lx_result lx_slot_command(lx_slot *b,const uint8_t *input,size_t count,uint8_t *out,size_t *size)
{
    if (size) *size=0;
    if (!b || !b->open || b->spent) return LX_DENIED;
    lx_result rc=lx_release_command(&b->engine,input,count,out,size);
    if (rc) lx_slot_cancel(b);
    return rc;
}

bool lx_slot_reboot_ready(const lx_slot *b)
{
    return b && b->selected && b->port.reboot_ready(b->port.ctx);
}
