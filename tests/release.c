// SPDX-License-Identifier: Apache-2.0
// Host-only volatile slots. One ephemeral signer, no credentials on disk.
// No production code may accept keys, board identity or grants from a peer.
#include "release_fixture.h"
static uint8_t slot[IMAGE];
static lx_release r;
static uint32_t grant=LX_CAP_FIRMWARE_UPDATE;
static bool permit=true,owner=true,locked,selected,armed;
static unsigned fault,writes,aborts;
static lx_result provenance(void *p,lx_release_target *t) {
    (void)p;
    if (fault==1) return LX_DENIED;
    *t=local;
    return LX_OK;
}
static lx_result allow(void *p,const lx_release_offer *item,bool final) {
    (void)p;
    assert(item->version==12 && item->size==IMAGE && !memcmp(item->id,rid,32));
    if (!owner || (final && !permit)) return LX_DENIED;
    if (fault==2) return LX_POWER;
    if (fault==3) return LX_RECORDING;
    return LX_OK;
}
static lx_result begin(void *p,const lx_release_offer *item) {
    (void)p;(void)item;
    assert(!selected && !locked && !armed);
    armed=true;
    memset(slot,0xff,sizeof slot);
    return fault==4 ? LX_IO : LX_OK;
}
static lx_result wr(void *p,uint32_t at,const uint8_t *data,size_t n) {
    (void)p;
    assert(armed && !locked && !selected && n && at<=IMAGE && n<=IMAGE-at);
    writes++;
    memcpy(slot+at,data,n);
    return fault==5 ? LX_IO : LX_OK;
}
static lx_result finish(void *p,const lx_release_offer *item) {
    (void)p;(void)item;
    assert(armed && !locked && !selected);
    locked=true;
    if (fault==6) return LX_INTEGRITY;
    if (fault==7) slot[101]^=1;
    return LX_OK;
}
static lx_result rd(void *p,uint32_t at,uint8_t *out,size_t n) {
    (void)p;
    assert(locked && !selected && at<=IMAGE && n<=IMAGE-at);
    memcpy(out,slot+at,n);
    return fault==8 ? LX_IO : LX_OK;
}
static lx_result stage(void *p,const lx_release_offer *item) {
    assert(armed && locked && !selected && !memcmp(slot,image,IMAGE));
    if (allow(p,item,true) || fault==9) return LX_DENIED;
    selected=true;
    return LX_OK;
}
static void abort_trial(void *p) {
    (void)p;
    assert(!selected);
    armed=locked=false;
    aborts++;
}
static const lx_release_ops ops={
    .target=provenance,.allow=allow,.begin=begin,.write=wr,.finish=finish,
    .read=rd,.select=stage,.abort=abort_trial
};

static uint8_t in[LX_MAX_MESSAGE],out[LX_MAX_MESSAGE];
static lx_result issue(size_t n) {
    size_t used=17;
    lx_result e=lx_release_command(&r,in,n,out,&used);
    if (e) assert(!used && !armed && !locked && !selected);
    else assert(used==36 && !memcmp(out,rid,32));
    return e;
}
static lx_result offer(void) {
    in[0]=1;
    memcpy(in+1,manifest,sizeof manifest);
    return issue(1+sizeof manifest);
}
static lx_result request(uint8_t cmd) {
    in[0]=cmd;
    memcpy(in+1,rid,32);
    return issue(33);
}
static lx_result write_all(void) {
    for (unsigned at=0;at<IMAGE;) {
        size_t n=IMAGE-at;
        if (n>LX_MAX_READ-37) n=LX_MAX_READ-37;
        in[0]=2;memcpy(in+1,rid,32);
        le(in+33,at);memcpy(in+37,image+at,n);
        lx_result e=issue(n+37);
        if (e) return e;
        at+=(unsigned)n;
    }
    return LX_OK;
}

static void negative(void) {
    lx_release_target saved=local;
    for (size_t i=0;i<sizeof manifest;i++) {
        manifest[i]^=1;
        assert(offer()!=LX_OK);
        manifest[i]^=1;
    }
    assert(!writes && !aborts);
    local.boot=LX_BOOT_TRIAL; assert(offer()==LX_BUSY);
    local=saved;local.release=12;assert(offer()==LX_STALE);
    local=saved;local.capacity=IMAGE-1;assert(offer()==LX_SPACE);
    local=saved;local.project[31]=3;assert(offer()==LX_DENIED);
    local=saved;local.boot_api=3;assert(offer()==LX_DENIED);
    local=saved;assert(offer()==LX_OK);
    assert(request(4)==LX_CONFLICT);
    assert(offer()==LX_OK);
    assert(request(3)==LX_RANGE);
    assert(offer()==LX_OK);
    in[0]=2;memcpy(in+1,rid,32);le(in+33,1);in[37]=6;
    assert(issue(38)==LX_RANGE);
    assert(offer()==LX_OK);in[0]=3;memcpy(in+1,rid,32);in[1]^=1;
    assert(issue(33)==LX_STALE);
    assert(offer()==LX_OK);
    lx_release_cancel(&r);
    lx_release_cancel(&r);
    assert(!armed && request(4)==LX_STALE);
    for (fault=1;fault<=9;fault++) {
        lx_result e=offer();
        if (!e) e=write_all();
        if (!e) e=request(3);
        if (!e) e=request(4);
        assert(e && !selected && !r.active && !armed && !locked);
    }
    fault=0;
    assert(offer()==LX_OK);
    owner=false;assert(write_all()==LX_DENIED);owner=true;
    assert(offer()==LX_OK && write_all()==LX_OK && request(3)==LX_OK);
    local.public_key[1]^=1;assert(request(4)==LX_DENIED);local=saved;
    assert(offer()==LX_OK && write_all()==LX_OK && request(3)==LX_OK);
    permit=false;assert(request(4)==LX_DENIED);permit=true;
    assert(offer()==LX_OK && write_all()==LX_OK && request(3)==LX_OK);
    assert(request(4)==LX_OK && selected);
    lx_release_cancel(&r);
    assert(selected && armed && locked);
    selected=armed=locked=false;
    assert(lx_release_init(&r,&ops));
}
static lx_result install(void *p,const uint8_t *q,size_t n,uint8_t *reply,size_t *size) {
    return lx_release_command(p,q,n,reply,size);
}
static bool auth(void *p,uint32_t *grants) {(void)p;*grants=grant;return true;}
static void close_trial(void *p) {lx_release_cancel(p);}

// This stream is a host fixture. A zero-sized frame simulates a new
// authenticated connection after the board ran its independent checks.
int main(int argc,char **argv) {
    lx_release_ops invalid=ops;invalid.select=NULL;
    assert(!lx_release_init(&r,&invalid));
    assert(lx_release_init(&r,&ops));
    make();
    negative();
    if (argc==1) {puts("signed manifest, 232 alterations, 9 faults, consent and trial selection verified");return 0;}
    if (!strcmp(argv[1],"no")) permit=false;
    if (!strcmp(argv[1],"power")) fault=2;
    if (!strcmp(argv[1],"legacy")) grant=0;
    lx_source src={.ctx=&r,.name="Synthetic",.caps=LX_CAP_FIRMWARE_UPDATE,
                   .authorize=auth,.install=install,.cancel=close_trial};
    lx_session s;
    assert(lx_init(&s,&src));
    assert(fwrite(local.public_key,1,65,stdout)==65);
    assert(fwrite(manifest,1,sizeof manifest,stdout)==sizeof manifest);
    assert(fwrite(image,1,sizeof image,stdout)==sizeof image && !fflush(stdout));
    uint8_t prefix[2];
    while(fread(prefix,1,2,stdin)==2) {
        size_t n=prefix[0]*256+prefix[1];
        if (!n) {
            assert(selected);
            lx_end(&s);
            if (!strcmp(argv[1],"revert")) local.boot=LX_BOOT_REVERTED;
            else {
                local.boot=!strcmp(argv[1],"trial")?LX_BOOT_TRIAL:LX_BOOT_HEALTHY;
                local.release=12;local.running_size=IMAGE;
                hash(slot,IMAGE,local.running_hash);
            }
            assert(lx_release_init(&r,&ops));
            assert(lx_init(&s,&src));
            continue;
        }
        if (n>sizeof in || fread(in,1,n,stdin)!=n) return 3;
        n=lx_handle(&s,in,n,out);
        prefix[0]=(uint8_t)(n>>8);prefix[1]=(uint8_t)n;
        if (fwrite(prefix,1,2,stdout)!=2 || fwrite(out,1,n,stdout)!=n || fflush(stdout))return 4;
    }
    lx_end(&s);
    assert(selected || (!armed && !locked));
    return 0;
}
