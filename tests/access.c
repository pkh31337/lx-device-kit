// SPDX-License-Identifier: Apache-2.0
#include "lx_access.h"
#include <assert.h>
#include <string.h>

typedef struct { bool failed; uint8_t data[LX_ACCESS_SIZE]; } store;
static bool save(void *ctx,const uint8_t *p,size_t n) {
    store *s=ctx;
    assert(n==sizeof s->data);
    if (s->failed) return false;
    memcpy(s->data,p,n);
    return true;
}
static void handoff(void) {
    store disk={0};
    lx_access a,b;
    const uint8_t old[32]={3}, next[32]={4}, intruder[32]={5}, empty[32]={0};
    const uint32_t owner=LX_CAP_RECORD_READ|LX_CAP_STATE_READ|LX_CAP_PEER_INVITE|LX_CAP_FIRMWARE_UPDATE;
    assert(lx_access_init(&a,LX_KNOWN,NULL,0,save,&disk));
    assert(!lx_access_prepare(&a,empty,0,owner));
    assert(!lx_access_prepare(&a,old,UINT64_MAX-10,owner));
    assert(!lx_access_invite(&a,old,next,0,1));
    assert(lx_access_prepare(&a,old,0,owner));
    assert(!lx_access_prepare(&a,next,1,1));
    assert(!lx_access_present(&a,next,2));
    assert(!lx_access_candidate(&a,old,120000));
    assert(lx_access_prepare(&a,old,120001,owner));
    assert(lx_access_present(&a,old,120002));
    assert(!lx_access_accept(&a,old,180002));
    assert(!lx_access_rights(&a,old));
    assert(lx_access_prepare(&a,old,200000,owner));
    assert(lx_access_present(&a,old,200001));
    assert(lx_access_accept(&a,old,200002));
    assert(!lx_access_prepare(&a,old,200003,1));
    assert(!lx_access_invite(&a,old,next,200004,LX_CAP_FIRMWARE_UPDATE));
    assert(!lx_access_invite(&a,old,next,200004,LX_CAP_PEER_INVITE));
    assert(!lx_access_invite(&a,old,next,200004,LX_CAP_RECORD_DELETE));
    assert(lx_access_invite(&a,old,next,200005,1));
    assert(!lx_access_candidate(&a,intruder,200006));
    assert(!lx_access_accept(&a,next,200006));
    assert(lx_access_candidate(&a,old,200007));
    assert(!lx_access_admit(&a,old,200007) && lx_access_rights(&a,old)==owner);
    assert(lx_access_admit(&a,next,200007) && !lx_access_admit(&a,intruder,200007));
    assert(lx_access_admit(&a,old,320005) && !lx_access_admit(&a,next,320005));
    assert(lx_access_present(&a,next,200008));
    assert(!lx_access_rights(&a,next));
    assert(lx_access_init(&b,LX_KNOWN,disk.data,sizeof disk.data,save,&disk));
    assert(!lx_access_candidate(&b,next,0) && lx_access_rights(&b,old)==owner);
    disk.failed=true;
    assert(!lx_access_accept(&a,next,200009));
    assert(lx_access_rights(&a,old)==owner && !lx_access_rights(&a,next));
    disk.failed=false;
    assert(lx_access_invite(&a,old,next,300000,1));
    assert(lx_access_present(&a,next,300001));
    assert(lx_access_restrict(&a,old,1));
    assert(!lx_access_accept(&a,next,300002));
    assert(!lx_access_invite(&a,old,next,300003,1));
    assert(lx_access_prepare(&a,next,300004,1));
    assert(lx_access_present(&a,next,300005));
    assert(lx_access_accept(&a,next,300006));
    assert(lx_access_init(&b,LX_KNOWN,disk.data,sizeof disk.data,save,&disk));
    assert(lx_access_rights(&b,old)==1 && lx_access_rights(&b,next)==1);
    assert(!lx_access_candidate(&b,intruder,1));
}
static void first_owner(void) {
    store disk={0};
    lx_access a;
    const uint8_t pin[32]={1};
    assert(lx_access_init(&a,5,NULL,0,save,&disk));
    assert(lx_access_first(&a,1,5) && lx_access_present(&a,pin,2));
    lx_access_close(&a);
    disk.failed=true;
    assert(lx_access_first(&a,3,5) && lx_access_present(&a,pin,4));
    assert(!lx_access_accept(&a,pin,5) && !a.store[6]);
    disk.failed=false;
    assert(lx_access_first(&a,6,5) && lx_access_present(&a,pin,7));
    assert(lx_access_accept(&a,pin,8) && a.store[6]);
    assert(lx_access_init(&a,5,disk.data,sizeof disk.data,save,&disk));
    assert(!lx_access_first(&a,9,5));
    assert(lx_access_restrict(&a,pin,0));
    assert(lx_access_init(&a,5,disk.data,sizeof disk.data,save,&disk));
    assert(!lx_access_first(&a,10,5));
    assert(lx_access_prepare(&a,pin,11,1));
    disk.data[6]=2;
    assert(!lx_access_init(&a,5,disk.data,sizeof disk.data,save,&disk));
}
int main(void) {
    handoff();
    first_owner();
    store s={0};
    lx_access a,b;
    const uint8_t zero[32]={0},pin[32]={1},other[32]={2};
    uint8_t seen[32];
    uint32_t grants;
    assert(!lx_access_init(&a,3,s.data,sizeof s.data,save,&s));
    assert(!lx_access_slot(&a,0,seen,&grants));
    assert(!lx_access_candidate(&a,pin,0));
    assert(lx_access_init(&a,3,NULL,0,save,&s));
    assert(!lx_access_candidate(&a,pin,0));
    assert(!lx_access_open(&a,0,120001,3));
    assert(!lx_access_open(&a,0,120000,4));
    assert(!lx_access_open(&a,UINT64_MAX,1,1));
    assert(lx_access_open(&a,50,120000,3));
    assert(!lx_access_candidate(&a,zero,51));
    assert(!lx_access_accept(&a,pin,51));
    assert(lx_access_present(&a,pin,52));
    assert(!lx_access_present(&a,other,52));
    assert(!lx_access_accept(&a,pin,60052));
    assert(!lx_access_candidate(&a,pin,60053));
    assert(lx_access_open(&a,100,2000,3));
    assert(lx_access_present(&a,pin,105));
    assert(!lx_access_accept(&a,other,109));
    s.failed=true;
    assert(lx_access_open(&a,0,2000,3) && lx_access_present(&a,pin,1));
    assert(!lx_access_accept(&a,pin,2) && !lx_access_rights(&a,pin));
    s.failed=false;
    for (int i=1;i<=LX_MAX_CONTROLLERS;i++) {
        uint8_t next[32]={(uint8_t)i};
        assert(lx_access_open(&a,10,2000,3));
        assert(lx_access_present(&a,next,12));
        assert(lx_access_accept(&a,next,13));
        assert(!lx_access_accept(&a,next,14));
        assert(lx_access_rights(&a,next)==3);
        assert(lx_access_slot(&a,i-1,seen,&grants) && grants==3 && !memcmp(seen,next,32));
    }
    assert(!lx_access_slot(&a,LX_MAX_CONTROLLERS,seen,&grants));
    assert(!memcmp(seen,zero,32) && !grants);
    assert(!lx_access_restrict(&a,zero,0));
    assert(!lx_access_open(&a,0,1000,1));
    assert(lx_access_init(&b,1,s.data,sizeof s.data,save,&s));
    assert(lx_access_rights(&b,other)==1);
    assert(lx_access_restrict(&a,pin,1));
    assert(!lx_access_restrict(&a,pin,3));
    s.failed=true;
    assert(!lx_access_restrict(&a,pin,0));
    assert(lx_access_rights(&a,pin)==1);
    s.failed=false;
    assert(lx_access_restrict(&a,pin,0));
    assert(lx_access_init(&b,3,s.data,sizeof s.data,save,&s));
    assert(!lx_access_rights(&b,pin) && lx_access_rights(&b,other)==3);
    assert(!lx_access_candidate(&b,pin,90));
    assert(!lx_access_slot(&b,0,seen,&grants));
    assert(lx_access_slot(&b,1,seen,&grants) && !memcmp(seen,other,32));
    store disabled=s;
    assert(lx_access_init(&b,4,disabled.data,sizeof disabled.data,save,&disabled));
    assert(lx_access_slot(&b,1,seen,&grants) && !grants);
    assert(!lx_access_restrict(&b,other,4));
    assert(lx_access_restrict(&b,other,0) && !lx_access_slot(&b,1,seen,&grants));
    memcpy(s.data+8,s.data+8+LX_GRANT_SIZE,LX_GRANT_SIZE);
    assert(!lx_access_init(&b,3,s.data,sizeof s.data,save,&s));
    assert(!lx_access_candidate(&b,other,98));
    return 0;
}
