// SPDX-License-Identifier: Apache-2.0
#include "lx_migrate.h"
#include <string.h>

static bool present(const uint8_t *p,size_t n) {
    if(p) while(n--) if(*p++) return true;
    return false;
}
static uint32_t mask(const uint8_t *p) {
    return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];
}
void lx_migration_clear(lx_migration *m) { if(m) memset(m,0,sizeof *m); }
bool lx_migration_start(lx_migration *m,bool trusted,uint64_t now,uint32_t duration,
                        const uint8_t nonce[16],const uint8_t device[32],uint32_t allowed,
                        const uint8_t image[32]) {
    lx_migration_clear(m);
    if(!m || !trusted || !duration || duration>120000 || now>UINT64_MAX-duration ||
       !present(nonce,16) || !present(device,32) || !allowed || (allowed&~LX_KNOWN) ||
       (image && !present(image,32))) return false;
    memcpy(m->offer,"LXM2",4);
    for(unsigned i=0;i<4;i++) m->offer[4+i]=(uint8_t)(allowed>>(24-8*i));
    memcpy(m->offer+8,device,32);
    if(image) memcpy(m->offer+40,image,32);
    memcpy(m->offer+72,nonce,16);
    m->until=now+duration;
    return true;
}
bool lx_migration_read(lx_migration *m,bool trusted,uint64_t now,uint8_t out[LX_MIGRATION_OFFER]) {
    if(out) memset(out,0,LX_MIGRATION_OFFER);
    if(!m || !trusted || !out || now>=m->until || m->committed) {
        lx_migration_clear(m);
        return false;
    }
    memcpy(out,m->offer,sizeof m->offer);
    if(m->next==5) {
        out[2]='R';
        memcpy(out+4,m->reply+80,4);
        memcpy(out+40,m->reply+48,32);
        m->checked=true;
    }
    m->read=true;
    return true;
}
bool lx_migration_write(lx_migration *m,bool trusted,uint64_t now,const uint8_t *data,size_t n) {
    if(!m || !trusted || !data || now>=m->until || !m->read || m->committed || n<3 ||
       data[0]!='M' || data[1]!=m->next || m->next>5) goto refuse;
    if(m->next==5) {
        if(!m->checked || n!=18 || memcmp(data+2,m->offer+72,16)) goto refuse;
        m->committed=true;
        return true;
    }
    size_t offset=m->next*LX_MIGRATION_PIECE;
    size_t expected=sizeof(m->reply)-offset;
    if(expected>LX_MIGRATION_PIECE) expected=LX_MIGRATION_PIECE;
    if(n!=expected+2) goto refuse;
    memcpy(m->reply+offset,data+2,expected);
    if(++m->next==5) {
        uint32_t rights=mask(m->reply+80);
        if(memcmp(m->reply,m->offer+72,16) || memcmp(m->reply+16,m->offer+8,32) ||
           !present(m->reply+48,32) || !memcmp(m->reply+48,m->offer+8,32) ||
           !rights || (rights&~mask(m->offer+4))) goto refuse;
    }
    return true;
refuse:
    lx_migration_clear(m);
    return false;
}
bool lx_migration_take(lx_migration *m,uint64_t now,lx_prepared *out) {
    if(out) memset(out,0,sizeof *out);
    bool ok=m && out && m->committed && now<m->until;
    if(ok) {
        memcpy(out->phone,m->reply+48,32);
        out->rights=mask(m->reply+80);
    }
    lx_migration_clear(m);
    return ok;
}
