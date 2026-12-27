// SPDX-License-Identifier: Apache-2.0
#include "lx_access.h"
#include <string.h>

static const uint8_t magic[8]={'L','X','P','2',1,LX_MAX_CONTROLLERS,0,0};
static const uint8_t zeros[32]={0};
static int find(const lx_access *a,const uint8_t *pin) {
    for (int i=8;i<LX_ACCESS_SIZE;i+=LX_GRANT_SIZE)
        if (memcmp(a->store+i,pin,32)==0) return i;
    return -1;
}
static uint32_t mask(const uint8_t *p) {
    return (uint32_t)p[32] | ((uint32_t)p[33]<<8) | ((uint32_t)p[34]<<16) | ((uint32_t)p[35]<<24);
}
static bool update(lx_access *a,int slot,const uint8_t *pin,uint32_t rights) {
    if (!a->save || slot<8) return false;
    uint8_t next[LX_ACCESS_SIZE];
    memcpy(next,a->store,sizeof next);
    if (a->one_time && rights) next[6]=1; // consume the factory enrollment and save the pin in one blob
    memcpy(next+slot,rights?pin:zeros,32);
    for (int j=0;j<4;++j) next[slot+32+j]=(uint8_t)(rights>>(8*j));
    if (!a->save(a->ctx,next,sizeof next)) return false;
    memcpy(a->store,next,sizeof next);
    return true;
}
bool lx_access_init(lx_access *a,uint32_t allowed,const uint8_t *data,size_t n,lx_save_grants save,void *ctx) {
    if (!a) return false;
    *a=(lx_access){0};
    if (!save || !allowed || (allowed & ~LX_KNOWN)) return false;
    if (!data && n==0) memcpy(a->store,magic,sizeof magic);
    else {
        if (!data || n!=LX_ACCESS_SIZE || memcmp(data,magic,6) || data[6]>1 || data[7]) return false;
        for (int i=8;i<LX_ACCESS_SIZE;i+=LX_GRANT_SIZE) {
            uint32_t rights=mask(data+i);
            bool empty=!memcmp(data+i,zeros,32);
            if ((rights & ~LX_KNOWN) || (!rights)!=empty) return false;
            for (int j=8;!empty && j<i;j+=LX_GRANT_SIZE) if (!memcmp(data+i,data+j,32)) return false;
        }
        memcpy(a->store,data,n);
    }
    a->allowed=allowed;
    a->save=save;
    a->ctx=ctx;
    return true;
}
void lx_access_close(lx_access *a) {
    if (!a) return;
    a->until=a->offered_until=a->offered_rights=0;
    a->one_time=false;
    memset(a->offered,0,sizeof a->offered);
    memset(a->target,0,sizeof a->target);
    memset(a->sponsor,0,sizeof a->sponsor);
}
bool lx_access_open(lx_access *a,uint64_t now,uint32_t duration,uint32_t rights) {
    lx_access_close(a);
    if (!a || !a->save || !rights || (rights & ~a->allowed) || !duration || duration>120000 ||
        now>UINT64_MAX-duration || find(a,zeros)<0) return false;
    a->until=now+duration;
    a->offered_rights=rights;
    return true;
}
uint32_t lx_access_rights(const lx_access *a,const uint8_t pin[32]) {
    if (!a || !a->save || !pin || !memcmp(pin,zeros,32)) return 0;
    int i=find(a,pin);
    return i<0?0:mask(a->store+i)&a->allowed;
}
bool lx_access_first(lx_access *a,uint64_t now,uint32_t rights) {
    if (!a || !a->save || a->store[6] || now<a->until) return false;
    for (int i=8;i<LX_ACCESS_SIZE;i+=LX_GRANT_SIZE) if (mask(a->store+i)) return false;
    if (!lx_access_open(a,now,120000,rights)) return false;
    a->one_time=true;
    return true;
}
bool lx_access_prepare(lx_access *a,const uint8_t target[32],uint64_t now,uint32_t rights) {
    if (!a || !a->save || !target || !memcmp(target,zeros,32) || find(a,target)>=0 ||
        now<a->until || !lx_access_open(a,now,120000,rights)) return false;
    memcpy(a->target,target,32);
    return true;
}
bool lx_access_invite(lx_access *a,const uint8_t sponsor[32],const uint8_t target[32],
                      uint64_t now,uint32_t rights) {
    uint32_t granted=lx_access_rights(a,sponsor);
    if (!(granted & LX_CAP_PEER_INVITE) || (rights & ~granted) ||
        (rights & (LX_CAP_PEER_INVITE|LX_CAP_FIRMWARE_UPDATE)) ||
        !lx_access_prepare(a,target,now,rights)) return false;
    memcpy(a->sponsor,sponsor,32);
    return true;
}
static bool bound(const lx_access *a,const uint8_t pin[32]) {
    if (memcmp(a->target,zeros,32) && memcmp(a->target,pin,32)) return false;
    if (!memcmp(a->sponsor,zeros,32)) return true;
    uint32_t granted=lx_access_rights(a,a->sponsor);
    return (granted & LX_CAP_PEER_INVITE) && !(a->offered_rights & ~granted);
}
bool lx_access_candidate(const lx_access *a,const uint8_t pin[32],uint64_t now) {
    if (!a || !a->save || !pin || !memcmp(pin,zeros,32)) return false;
    if (find(a,pin)>=0) return lx_access_rights(a,pin)!=0;
    return now<a->until && bound(a,pin) && find(a,zeros)>=0 && (!a->offered_until ||
          (now<a->offered_until && !memcmp(pin,a->offered,32)));
}
bool lx_access_admit(const lx_access *a,const uint8_t pin[32],uint64_t now) {
    if(!lx_access_candidate(a,pin,now)) return false;
    return now>=a->until || !memcmp(a->target,zeros,32) || !memcmp(a->target,pin,32);
}
bool lx_access_present(lx_access *a,const uint8_t pin[32],uint64_t now) {
    if (!lx_access_candidate(a,pin,now)) return false;
    if (find(a,pin)>=0) return true;
    if (!a->offered_until) {
        memcpy(a->offered,pin,32);
        a->offered_until=a->until-now>60000?now+60000:a->until;
    }
    return true;
}
bool lx_access_accept(lx_access *a,const uint8_t pin[32],uint64_t now) {
    if (!a || !a->save || !pin || !a->offered_until) return false;
    bool ok=now<a->offered_until && now<a->until && !memcmp(pin,a->offered,32) &&
            bound(a,pin) && find(a,pin)<0 && update(a,find(a,zeros),pin,a->offered_rights);
    lx_access_close(a);
    return ok;
}
bool lx_access_slot(const lx_access *a,unsigned slot,uint8_t pin[32],uint32_t *rights) {
    if (pin) memset(pin,0,32);
    if (rights) *rights=0;
    if (!a || !a->save || !pin || !rights || slot>=LX_MAX_CONTROLLERS) return false;
    const uint8_t *p=a->store+8+slot*LX_GRANT_SIZE;
    if (!mask(p)) return false;
    memcpy(pin,p,32);
    *rights=mask(p)&a->allowed;
    return true;
}
bool lx_access_restrict(lx_access *a,const uint8_t pin[32],uint32_t keep) {
    // Even a disabled role can be removed locally after a profile change.
    if (!a || !a->save || !pin || !memcmp(pin,zeros,32) || find(a,pin)<0 ||
        (keep & ~lx_access_rights(a,pin))) return false;
    lx_access_close(a);
    return update(a,find(a,pin),pin,keep);
}
