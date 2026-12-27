// SPDX-License-Identifier: Apache-2.0
#include "lx_bulk.h"
#include <string.h>

static uint64_t number(const uint8_t *p) {
    uint64_t v=0;
    for(unsigned i=0;i<8;++i) v|=(uint64_t)p[i]<<(8*i);
    return v;
}

static bool present(const uint8_t *p,size_t n) {
    while(n--) if(*p++) return true;
    return false;
}

bool lx_bulk_init(lx_bulk *b,const lx_network *n,const lx_storage *s,uint8_t *scratch,uint32_t room) {
    if(!b || !n || !s || !scratch || !room || room>65536 || !n->begin || !n->millis || !n->check ||
       !n->accept || !n->recv || !n->send || !n->end || !s->open || !s->chunk || !s->close) return false;
    *b=(lx_bulk){.net=*n,.media=*s,.block=scratch,.room=room};
    return true;
}

void lx_bulk_cancel(lx_bulk *b) {
    if(!b || !b->pending) return;
    b->pending=false;
    b->net.end(b->net.ctx);
    memset(b->token,0,sizeof b->token);
    memset(b->block,0,b->room);
    b->target=(lx_object){0};
    b->required=0;
}

static lx_result check(lx_bulk *b,bool joining) {
    const lx_network *n=&b->net;
    uint64_t now=n->millis(n->ctx);
    const uint32_t limit=1000u*lx_bulk_seconds(b->target.bytes-b->target.offset);
    const uint32_t idle=1000u*(joining?LX_BULK_JOIN_SECONDS:LX_BULK_QUIET_SECONDS);
    if(now<b->last || now-b->started>=limit || now-b->last>=idle)
        return LX_CANCELLED;
    return n->check(n->ctx,b->required);
}

static lx_result stream(lx_bulk *b,bool writing,uint8_t *p,size_t count) {
    const lx_network *n=&b->net;
    while(count) {
        lx_result e=check(b,false);
        if(e) return e;
        int got=writing?n->send(n->ctx,p,count):n->recv(n->ctx,p,count);
        if(got<0 || (size_t)got>count) return LX_IO;
        if(!got) continue;
        b->last=n->millis(n->ctx);
        p+=got;
        count-=(size_t)got;
    }
    return LX_OK;
}

static lx_result validate(const lx_object *o,const lx_record *r) {
    if(!present(o->id,16) || !present(o->medium,16) || !present(o->hash,32) || !o->bytes ||
       o->offset>=o->bytes || o->bytes>LX_MAX_INTEGER || o->track>LX_MAX_INTEGER ||
       o->revision>LX_MAX_INTEGER) return LX_RANGE;
    if(o->direction==LX_RAW) {
        if(!r || !o->revision || r->track!=o->track || r->revision!=o->revision ||
           r->bytes!=o->bytes || memcmp(o->id,r->id,16) || memcmp(o->hash,r->sha256,32)) return LX_STALE;
    } else if(r || o->track || o->revision || (o->direction!=LX_GET && o->direction!=LX_PUT))
        return LX_DATA;
    return LX_OK;
}

static lx_result offer(lx_bulk *b,const lx_record *r,const uint8_t *q,uint8_t *out,size_t *used) {
    lx_object o={.direction=q[0],.bytes=number(q+65),.offset=number(q+73),
                 .track=number(q+81),.revision=number(q+89)};
    memcpy(o.medium,q+1,16); memcpy(o.id,q+17,16); memcpy(o.hash,q+33,32);
    lx_result e=validate(&o,r);
    if(e) return e;
    uint32_t mask=LX_CAP_WIFI_BULK | (o.direction==LX_RAW?LX_CAP_RECORD_READ:
                     o.direction==LX_GET?LX_CAP_COPY_READ:LX_CAP_COPY_WRITE);
    if(o.track) mask|=LX_CAP_TRACK_READ;
    const lx_network *net=&b->net;
    if((e=net->check(net->ctx,mask))) return e;
    b->required=mask;
    b->target=o;
    b->pending=true;
    b->last=b->started=net->millis(net->ctx);
    wifi_info_t details={0};
    e=net->begin(net->ctx,&details);
    if(!e && (details.ssid[WIFI_SSID_MAX] || details.pass[WIFI_PASS_LEN] ||
       !details.port || !present(details.token,sizeof details.token) ||
       !present(details.ip,4) || !present(details.bssid,6))) e=LX_DATA;
    if(!e) {
        *used=wifi_pack_info(out,LX_MAX_READ,&details);
        if(!*used) e=LX_DATA;
        else memcpy(b->token,details.token,sizeof b->token);
    }
    memset(&details,0,sizeof details);
    return e?e:check(b,true);
}

static lx_result run(lx_bulk *b,const lx_record *r,uint8_t *out,size_t *used) {
    const lx_object *o=&b->target;
    const lx_network *n=&b->net;
    const lx_storage *m=&b->media;
    lx_result e=validate(o,r);
    if(e) return e;
    for(;;) {
        if((e=check(b,true))) return e;
        int a=n->accept(n->ctx);
        if(a<0) return LX_IO;
        if(a) break;
    }
    b->last=n->millis(n->ctx);
    uint8_t hello[4+WIFI_TOKEN_LEN];
    if((e=stream(b,false,hello,sizeof hello))) return e;
    const uint8_t hello_id[]={'L','X','B',LX_WIRE};
    uint8_t diff=0;
    for(unsigned i=0;i<WIFI_TOKEN_LEN;++i) diff|=hello[4+i]^b->token[i];
    memset(b->token,0,sizeof b->token);
    if(diff || memcmp(hello,hello_id,4)) return LX_DENIED;
    if((e=check(b,false)) || (e=m->open(m->ctx,o,r))) return e;
    const bool put=o->direction==LX_PUT;
    uint64_t at=o->offset;
    uint8_t marker=o->direction;
    e=stream(b,true,&marker,1);
    while(!e && at<o->bytes) {
        uint32_t count=o->bytes-at>b->room?b->room:(uint32_t)(o->bytes-at);
        if(put && (e=stream(b,false,b->block,count))) break;
        if((e=check(b,false))) break;
        if((e=m->chunk(m->ctx,o,r,at,b->block,count))) break;
        if(!put && (e=stream(b,true,b->block,count))) break;
        at+=count;
    }
    lx_result closed=m->close(m->ctx,o,at);
    if(e || closed) return e?e:closed;
    // Flush the final TCP segment and wait for consumption before disabling
    // the AP. A receipt confirms bytes only. Uploads still require DP_COMMIT.
    marker=0xa5;
    if((e=stream(b,true,&marker,1)) || (e=stream(b,false,&marker,1))) return e;
    if(marker!=0x5a) return LX_DATA;
    if((e=check(b,false))) return e;
    for(unsigned i=0;i<8;++i) out[i]=(uint8_t)(at>>(8*i));
    *used=8;
    return LX_OK;
}

lx_result lx_bulk_step(lx_bulk *b,const lx_record *r,const uint8_t *q,size_t len,
                       uint8_t out[LX_MAX_READ],size_t *used) {
    if(!b || !b->block || !used || !out || !q || !len) {
        lx_bulk_cancel(b);
        return LX_DATA;
    }
    *used=0;
    if(!b->pending && len==LX_BULK_OFFER) {
        lx_result e=offer(b,r,q,out,used);
        if(e) lx_bulk_cancel(b);
        return e;
    }
    lx_result e=b->pending && len==1 && q[0]==(b->target.direction|LX_BULK_RUN)
                  ?run(b,r,out,used):LX_CANCELLED;
    lx_bulk_cancel(b);
    return e;
}
