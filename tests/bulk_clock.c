// SPDX-License-Identifier: Apache-2.0
// Advance a fake monotonic clock through the real bulk transport. No sockets,
// device, real credentials, files, or wall-clock waits are needed.
#include "lx_bulk.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    uint64_t now, stored;
    unsigned blocked, polls, opens, closes, stops;
    bool no_join, stalled;
} time_case;

static lx_result start(void *ctx,wifi_info_t *offer) {
    (void)ctx;
    *offer=(wifi_info_t){.ssid="lx-000001",.bssid={2,0,0,0,0,1},
                       .ip={127,0,0,1},.port=1,.token={1}};
    wifi_make_pass(offer->pass,(uint8_t[10]){0});
    return LX_OK;
}
static uint64_t tick(void *ctx) {return ((time_case *)ctx)->now;}
static lx_result permission(void *ctx,uint32_t mask) {
    (void)ctx;
    assert(mask==(LX_CAP_WIFI_BULK|LX_CAP_COPY_WRITE));
    return LX_OK;
}
static int join(void *ctx) {
    time_case *test=ctx;
    if(!test->no_join) return 1;
    test->now+=80;
    return 0;
}
static int get(void *ctx,uint8_t *p,size_t n) {
    time_case *test=ctx;
    if(!test->opens) {
        const uint8_t hello[4+WIFI_TOKEN_LEN]={'L','X','B',LX_WIRE,1};
        assert(n==sizeof hello);
        memcpy(p,hello,n);
    } else if(test->closes) {
        assert(n==1);
        *p=0x5a;
    } else if(test->stalled || test->polls++<test->blocked) {
        test->now+=test->stalled?80:78;
        return 0;
    } else {
        test->polls=0;
        assert(n==65536);
        // No payload is needed by the in-memory byte counter.
    }
    return (int)n;
}
static int put(void *ctx,const uint8_t *p,size_t n) {
    time_case *test=ctx;
    assert(n==1 && *p==(test->closes?0xa5:LX_PUT));
    return 1;
}
static void end(void *ctx) {((time_case *)ctx)->stops++;}
static lx_result open_file(void *ctx,const lx_object *o,const lx_record *r) {
    time_case *test=ctx;
    assert(!r && o->direction==LX_PUT && o->offset==test->stored);
    test->opens++;
    return LX_OK;
}
static lx_result count(void *ctx,const lx_object *o,const lx_record *r,
                       uint64_t at,uint8_t *data,uint32_t n) {
    time_case *test=ctx;
    assert(!r && data && n==65536 && test->stored==at && at+n<=o->bytes);
    test->stored+=n;
    return LX_OK;
}
static lx_result close_file(void *ctx,const lx_object *o,uint64_t at) {
    time_case *test=ctx;
    assert(test->stored==at && at<=o->bytes);
    test->closes++;
    return LX_OK;
}
static void simulate(time_case *test,lx_result expected) {
    const uint64_t size=200u<<20;
    static uint8_t scratch[65536];
    uint8_t buffer[LX_MAX_READ],request[LX_BULK_OFFER]={LX_PUT,1,[17]=2,[33]=3};
    for(unsigned i=0;i<8;i++) {
        request[65+i]=(uint8_t)(size>>(8*i));
        request[73+i]=(uint8_t)(test->stored>>(8*i));
    }
    lx_network net={.ctx=test,.begin=start,.millis=tick,.check=permission,.accept=join,
                    .recv=get,.send=put,.end=end};
    lx_storage card={.ctx=test,.open=open_file,.chunk=count,.close=close_file};
    lx_bulk bulk;
    size_t used;
    assert(lx_bulk_init(&bulk,&net,&card,scratch,sizeof scratch));
    assert(lx_bulk_step(&bulk,NULL,request,sizeof request,buffer,&used)==LX_OK && used);
    uint8_t run=LX_PUT|LX_BULK_RUN;
    lx_result result=lx_bulk_step(&bulk,NULL,&run,1,buffer,&used);
    if(result!=expected) fprintf(stderr,"At %llu ms with %llu bytes: expected %u, got %u\n",
        (unsigned long long)test->now,(unsigned long long)test->stored,(unsigned)expected,(unsigned)result);
    assert(result==expected);
    assert(!bulk.pending && test->stops==1 && test->opens==!test->no_join && test->closes==test->opens);
    assert(test->stored<=size);
    if(expected==LX_OK) assert(used==8 && test->stored==size && !memcmp(buffer,request+65,8));
    else assert(!used && test->stored<size);
}

int main(void) {
    // 64 KiB every 546 ms, about 117 KiB/s. Steady progress over a slow card.
    time_case slow={.blocked=7};
    simulate(&slow,LX_OK);
    assert(slow.now==3200u*546);
    time_case quiet={.stalled=true},waiting={.no_join=true};
    simulate(&quiet,LX_CANCELLED);
    simulate(&waiting,LX_CANCELLED);
    assert(quiet.now==12000 && !quiet.stored && waiting.now==60000 && !waiting.opens);
    // Progress is not a renewable lease. Set the limit using remaining bytes.
    time_case too_slow={.blocked=15}, resumed={.blocked=100,.stored=178u<<20};
    simulate(&too_slow,LX_CANCELLED);
    simulate(&resumed,LX_CANCELLED);
    assert(too_slow.now>=3260000 && too_slow.now<3260080);
    assert(resumed.now>=600000 && resumed.now<600080);
    return 0;
}
