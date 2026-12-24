// SPDX-License-Identifier: Apache-2.0
#include "tone.h"
#include "lx_ble.h"
#include "sample.inc"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint64_t ticks;
static unsigned lit, ended, closed;
static bool allowed;
static uint64_t ms(void) { return ticks; }
static void wait_ms(unsigned n) { ticks+=n; }
static bool consent(void) { return allowed; }
static void light(bool on) { if (on) lit++; else ended++; }
static void done(void *ctx,const lx_record *f) { (void)ctx; (void)f; closed++; }
static lx_result broken(void *ctx,lx_audio *a) { (void)ctx; a->count=9; return LX_OK; }
static lx_result bad_file(void *ctx,uint32_t i,lx_record *f) {
    (void)ctx; (void)i; f->bytes=LX_MAX_OBJECT+1u; return LX_OK;
}
static lx_result revoke(void *ctx) { (void)ctx; return LX_OK; }
static lx_tone t = {.millis=ms,.wait_ms=wait_ms,.confirm_live=consent,.indicator=light};
static lx_source src;
static lx_session state;
static uint8_t out[LX_MAX_MESSAGE];
static const uint8_t hello[]={0x83,1,1,LX_OPEN};
static size_t call(const uint8_t *req, size_t n, lx_result want) {
    size_t len=lx_handle(&state,req,n,out);
    assert(len>=5 && len<=sizeof(out) && out[1]==1 && out[2]==req[2] && out[3]==req[3] && out[4]==want);
    if (want!=LX_OK) assert(len==5 && out[0]==0x84);
    return len;
}
static void op(unsigned seq, unsigned what, lx_result want) {
    uint8_t r[]={0x83,1,(uint8_t)seq,(uint8_t)what};
    call(r,sizeof(r),want);
}
static void file_info(unsigned seq, unsigned index, lx_result want) {
    uint8_t req[]={0x84,1,(uint8_t)seq,LX_INFO,(uint8_t)index};
    call(req,sizeof(req),want);
}
static void setup(unsigned caps) {
    lx_end(&state);
    src=lx_tone_source(&t,"My Device",caps);
    src.close=done;
    lx_init(&state,&src);
}
static void files(void) {
    setup(LX_CAP_FILES);
    const uint8_t expected[]={0x88,1,1,0,0,0x69,'M','y',' ','D','e','v','i','c','e',1,0x19,8,0,1};
    assert(call(hello,sizeof(hello),LX_OK)==sizeof(expected) && !memcmp(expected,out,sizeof(expected)));
    assert(!lx_handle(&state,hello,sizeof(hello),out));
    file_info(2,1,LX_BAD_RANGE);
    file_info(3,0,LX_OK);
    assert(!memcmp(state.record.sha256,sample_sha,32) && state.record.bytes==sizeof(sample_file));
    uint8_t req[26]={0x87,1,4,2,0x50};
    memcpy(req+5,sample_sha,16);
    req[21]=1;
    req[22]=0;
    req[23]=0x19;
    req[24]=8;
    req[25]=0;
    assert(call(req,sizeof(req),LX_OK)==2048+9 && !memcmp(out+9,sample_file,2048));
    req[2]++; req[21]=2; call(req,sizeof(req),LX_STALE);
    req[2]++; req[21]=1; req[25]=1; call(req,sizeof(req),LX_BAD_RANGE);
    req[2]++; req[23]=0; call(req,24,LX_BAD_RANGE);
    req[2]++; req[22]=0x19; req[23]=(uint8_t)(sizeof(sample_file)>>8);
    req[24]=(uint8_t)sizeof(sample_file); req[25]=2;
    call(req,sizeof(req),LX_BAD_RANGE);
    req[2]++; req[24]--;
    size_t end=call(req,sizeof(req),LX_OK);
    assert(out[end-1]==sample_file[sizeof(sample_file)-1] && out[end-2]==0x41);
    op(10,LX_CLOSE,LX_OK);
    op(11,LX_CLOSE,LX_OK);
    req[2]=12;
    call(req,sizeof(req),LX_STALE);
    op(13,LX_LIVE_START,LX_UNSUPPORTED);
    op(14,15,LX_UNSUPPORTED);
    op(15,LX_REVOKE,LX_UNSUPPORTED);
    src.list=bad_file;
    file_info(16,0,LX_BAD_DATA);
    assert(closed==2);
    src.revoke=revoke;
    op(17,LX_REVOKE,LX_OK);
    assert(state.finished && !lx_handle(&state,hello,sizeof(hello),out));
}
static void live(void) {
    setup(LX_CAP_LIVE);
    op(1,LX_OPEN,LX_OK);
    file_info(2,0,LX_UNSUPPORTED);
    op(3,LX_LIVE_START,LX_DENIED);
    op(4,LX_LIVE_PULL,LX_DENIED);
    allowed=true;
    op(5,LX_LIVE_START,LX_OK);
    op(6,LX_LIVE_START,LX_BUSY);
    op(7,LX_LIVE_PULL,LX_OK);
    assert(ticks==160 && state.next_frame==8 && lit==1);
    src.pull=broken;
    op(8,LX_LIVE_PULL,LX_BAD_DATA);
    op(9,LX_LIVE_STOP,LX_OK);
    assert(ended==1);
    setup(3);
    op(1,LX_OPEN,LX_OK);
    file_info(2,0,LX_OK);
    op(3,LX_LIVE_START,LX_OK);
    assert(closed==3);
    file_info(4,0,LX_BUSY);
    lx_end(&state);
    lx_end(&state);
    assert(ended==2);
}
static void malformed(void) {
    setup(3);
    const uint8_t invalid[][8]={{0x83,1,0,0},{0x83,2,1,0},{0x83,1,2,0},{0x83,1,1,0,0},
        {0x83,1,0x18,1,0},{0x9f,1,1,0,0xff},{0x83,1,1,0xf4},{0x83,1,1,7,0},{0x83,1,1,4,0}};
    for(size_t i=0;i<sizeof(invalid)/sizeof(*invalid);i++){
        assert(!lx_handle(&state,invalid[i],i<3?4:5,out) && state.next_request==1);
    }
    for (size_t n=0;n<sizeof(hello);n++) assert(!lx_handle(&state,hello,n,out));
    assert(!lx_handle(&state,hello,LX_MAX_MESSAGE+1,out));
    op(1,LX_LIVE_START,LX_DENIED);
    assert(lit==2);
    const char *bad[]={""," ","line\n","\xf0\x80\x80\xaf","\xed\xa0\x80","\xe2\x80\xae","\xff","\xc3"};
    for (size_t i=0;i<sizeof(bad)/sizeof(*bad);i++) {
        setup(1);
        src.name=bad[i];
        op(1,LX_OPEN,LX_BAD_DATA);
    }
    setup(1); src.name="시험 기기"; op(1,LX_OPEN,LX_OK);
    setup(4); op(1,LX_OPEN,LX_BAD_DATA);
    lx_end(&state);
}
int main(void) {
    assert(lx_valid_name("내 보드 7"));
    assert(!lx_valid_name("\xe3\x80\x80") && !lx_valid_name("\xe2\x80\xab" "a"));
    assert(!lx_valid_name("\xc3") && !lx_valid_name("name\nno"));
    char long_name[LX_NAME_BYTES+2];
    memset(long_name,'x',sizeof(long_name));
    long_name[LX_NAME_BYTES+1]=0;
    assert(!lx_valid_name(long_name));
    long_name[LX_NAME_BYTES]=0;
    assert(lx_valid_name(long_name));

    const uint8_t b[]={LX_BOOT_BYTES};
    assert(sizeof(b)==6 && b[2]==LX_WIRE && sizeof(sample_file)==20935);
    files(); live(); malformed();
    printf("ok  C11 core: capabilities, bounds, revocation, 20 ms frames, teardown. Session %zu B\n",sizeof(state));
    return 0;
}
