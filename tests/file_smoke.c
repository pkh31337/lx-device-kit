// SPDX-License-Identifier: Apache-2.0
// A new file provider must reproduce the chosen asset at arbitrary read boundaries.
#include "lx_device.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "factory.h"
#include "sample.inc"

lx_source lx_file_source(const char *name);
static uint8_t reply[LX_MAX_MESSAGE];

int main(void) {
    lx_source src = lx_file_source(LX_FACTORY_NAME);
    lx_session session;
    lx_init(&session, &src);
    assert(lx_valid_name(src.name) && !strcmp(src.name,LX_FACTORY_NAME));
    assert(src.caps == LX_CAP_FILES && src.count && src.list && src.read && src.close);
    static const uint8_t open[] = {0x83,1,1,LX_OPEN};
    static const uint8_t info[] = {0x84,1,2,LX_INFO,0};
    static const uint8_t other[] = {0x83,1,3,LX_LIVE_START};
    static const uint8_t close[] = {0x83,1,4,LX_CLOSE};
    assert(lx_handle(&session,open,sizeof(open),reply)>4 && !reply[4]);
    assert(session.total>=1 && session.total<=LX_MAX_FILES);
    assert(lx_handle(&session,info,sizeof(info),reply)>4 && !reply[4]);
    assert(session.selected && session.record.format==LX_FORMAT_OGG);
    assert(session.record.bytes==sizeof(sample_file));
    assert(memcmp(session.record.sha256,sample_sha,32)==0);
    uint8_t out[LX_MAX_READ];
    static const unsigned limits[]={1,20,244,512,2048,39};
    unsigned index=0;
    for (uint32_t pos=0; pos<session.record.bytes;) {
        uint32_t n=limits[index++%(sizeof(limits)/sizeof(*limits))];
        if(n>session.record.bytes-pos) n=session.record.bytes-pos;
        memset(out,0xa5,sizeof(out));
        assert(src.read(src.ctx,&session.record,pos,out,n)==LX_OK);
        assert(memcmp(out,sample_file+pos,n)==0);
        if(n<sizeof(out)) assert(out[n]==0xa5);
        pos+=n;
    }
    assert(lx_handle(&session,other,sizeof(other),reply)==5 && reply[4]==LX_UNSUPPORTED);
    assert(lx_handle(&session,close,sizeof(close),reply)==5 && !reply[4]);
    assert(!session.selected);
    lx_end(&session);
    printf("ok  custom source: %lu bytes, %u reads, no radio\n",
           (unsigned long)sizeof(sample_file),index);
    return 0;
}
