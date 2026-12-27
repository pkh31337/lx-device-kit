// SPDX-License-Identifier: Apache-2.0
#include "lx_live.h"
#include <assert.h>
#include <string.h>
int main(void) {
    lx_live s={0};
    lx_frame q[3];
    lx_audio a;
    uint64_t first;
    uint8_t id[16],local[16];
    const uint8_t next[16]={2},last[16]={3},packet[]={0xf8,0xff,0xff};
    assert(lx_live_init(&s,q,3,(uint8_t[16]){1}));
    assert(lx_live_start(&s,id,&first)==LX_OK && !s.local);
    assert(lx_live_pull(&s,&a)==LX_OK && !a.count && !a.last);
    assert(lx_live_begin(&s,local) && !memcmp(id,local,16));
    for(unsigned i=0;i<3;i++) assert(lx_live_packet(&s,i,packet,3));
    assert(!lx_live_packet(&s,3,packet,3));
    assert(lx_live_pull(&s,&a)==LX_OK && a.first==0 && a.count==3);
    assert(lx_live_packet(&s,4,packet,3));
    assert(lx_live_packet(&s,6,packet,3));
    assert(!lx_live_packet(&s,6,packet,3));
    assert(lx_live_end(&s,next));
    assert(lx_live_begin(&s,local) && !memcmp(next,local,16));
    assert(lx_live_packet(&s,0,packet,3));
    assert(lx_live_pull(&s,&a)==LX_OK && a.first==4 && a.count==1 && !a.last);
    assert(lx_live_pull(&s,&a)==LX_OK && a.first==6 && a.count==1 && a.last);
    lx_live_stop(&s);
    assert(s.local && lx_live_start(&s,id,&first)==LX_OK && first==1 && id[0]==2);
    for(unsigned i=1;i<4;i++) assert(lx_live_packet(&s,i,packet,3));
    assert(!lx_live_packet(&s,4,packet,3));
    assert(lx_live_end(&s,last));
    assert(lx_live_pull(&s,&a)==LX_OK && a.first==1 && a.count==3 && !a.last);
    assert(lx_live_pull(&s,&a)==LX_OK && a.first==5 && !a.count && a.last);
    lx_live_stop(&s);
    assert(lx_live_pull(&s,&a)==LX_DENIED);
    return 0;
}
