// SPDX-License-Identifier: Apache-2.0
// Binary stdin/stdout harness. Fault injection is local to this executable.
#include "lx_catalog.h"
#include "analysis_crypto.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    lx_snapshot view;
    lx_catalog catalog;
    uint32_t grants;
    const char *fault;
    FILE *sample;
    uint64_t size, setting[11], time, tick;
    uint8_t sha[32];
    bool active, authorized;
    unsigned cancels, released;
} fixture;

static bool test(fixture *p, const char *s) { return strcmp(p->fault,s)==0; }
static bool auth(void *ctx,uint32_t *grants) {
    fixture *p=ctx;
    *grants=p->grants;
    return p->authorized;
}
static lx_result snap(void *ctx,lx_snapshot *s) {
    fixture *p=ctx;
    *s=p->view;
    return LX_OK;
}
static lx_result item(void *ctx,uint64_t pos,lx_record *r) {
    fixture *p=ctx;
    lx_result e=lx_catalog_get(&p->catalog,pos,r);
    if (test(p,"change")) ++p->view.generation;
    if (test(p,"track") || test(p,"lose-track")) r->track=1;
    if (test(p,"lose-track")) p->grants &= ~LX_CAP_TRACK_READ;
    if (test(p,"invalid-row")) memset(r->title,'X',sizeof r->title);
    return e;
}
static lx_result chunk(void *ctx,const lx_record *r,uint64_t at,uint8_t *buf,uint32_t n) {
    fixture *p=ctx;
    assert(at<r->bytes && n && n<=r->bytes-at);
    if (test(p,"switch")) p->view.medium[8]++;
    if (test(p,"lost")) p->authorized=false;
    if (test(p,"recording")) return LX_RECORDING;
    if (test(p,"power")) return LX_POWER;
    if (test(p,"removed")) return LX_NO_MEDIA;
    if (test(p,"wide")) {
        for (uint32_t i=0;i<n;++i) buf[i]=(uint8_t)((at+i)^((at+i)>>32));
    } else if (fseek(p->sample,(long)at,SEEK_SET) || fread(buf,1,n,p->sample)!=n) return LX_IO;
    return LX_OK;
}
static void release(void *ctx,const lx_record *r) {
    assert(r->bytes>0);
    ++((fixture *)ctx)->released;
}
static lx_result start(void *ctx,uint8_t id[16],uint64_t *first) {
    fixture *p=ctx;
    assert(!p->active);
    p->active=true; p->tick=21;
    id[1]=11; *first=p->tick;
    return LX_OK;
}
static lx_result pull(void *ctx,lx_audio *a) {
    fixture *p=ctx;
    assert(p->active);
    a->first=test(p,"backwards")?0:p->tick++;
    a->count=1; a->last=p->tick==24;
    a->lengths[0]=3;
    a->data[0][0]=test(p,"stereo")?0xfc:0xf8;
    a->data[0][1]=a->data[0][2]=0xff;
    return LX_OK;
}
static void stop(void *ctx) {
    fixture *p=ctx;
    assert(p->active); p->active=false;
}
static lx_result state(void *ctx,lx_state *s) {
    fixture *p=ctx;
    s->flags=p->active?LX_F_RECORDING:0;
    s->capacity=UINT64_C(1)<<37; s->free_bytes=s->capacity-1;
    s->percent=80; s->millivolts=3910; s->utc_ms=p->time;
    return LX_OK;
}
static lx_result invite(void *ctx,const uint8_t peer[32],uint32_t rights,uint32_t *ttl) {
    (void)ctx;
    if (peer[0]!=42 || rights!=1) return LX_DENIED;
    *ttl=120000;
    return LX_OK;
}
static lx_result trial(void *ctx,const uint8_t hash[32]) {
    (void)ctx;
    return hash[0]==70?LX_OK:LX_CONFLICT;
}
static lx_result catalog(void *ctx,lx_card_report *a) {
    fixture *p=ctx;
    *a=(lx_card_report){.layout=LX_RECORDER, .state=p->active?LX_CARD_RECORDING:LX_CARD_READY,
        .count=100000, .capacity=UINT64_C(1)<<37, .free_bytes=UINT64_C(1)<<32,
        .recordings=UINT64_C(1)<<36, .current=p->active?100001:0, .newest=100000};
    memcpy(a->medium,p->view.medium,16);
    if(test(p,"bad-catalog")) a->current=8;
    return LX_OK;
}
static lx_result local_clock(void *ctx,uint64_t when,int minutes) {
    if (minutes!=540 && minutes!=-840 && minutes!=840) return LX_RANGE;
    ((fixture *)ctx)->time=when;
    return LX_OK;
}
static lx_result activity(void *ctx,lx_activity *a) {
    fixture *p=ctx;
    a->change=p->view.generation;
    a->available=LX_KNOWN;
    if (p->active || test(p,"local-capture")) {
        a->flags=LX_F_RECORDING;
        a->capture[1]=11;
        a->frames=p->active?p->tick:72;
        a->available&=LX_CAP_STATE_READ|LX_CAP_AUDIO_LIVE;
    }
    if (test(p,"bad-activity")) a->frames=8;
    return LX_OK;
}
static lx_result setting(void *ctx,unsigned key,bool write,uint64_t *v) {
    fixture *p=ctx;
    assert(key && key<=10);
    if (write) p->setting[key]=*v;
    *v=p->setting[key];
    return LX_OK;
}
static lx_result settime(void *ctx,uint64_t t) { ((fixture *)ctx)->time=t; return LX_OK; }
static lx_result del(void *ctx,const lx_record *r) {
    fixture *p=ctx;
    assert(p->view.count==1 && !memcmp(r->sha256,p->sha,32));
    p->view.count=0; ++p->view.generation;
    return LX_OK;
}
static lx_result wifi(void *ctx,const lx_record *record,const uint8_t *in,size_t n,uint8_t *out,size_t *used) {
    (void)ctx; (void)record; (void)in; (void)n; (void)out; (void)used;
    return LX_UNSUPPORTED;
}
static lx_result install(void *ctx,const uint8_t *in,size_t n,uint8_t *out,size_t *used) {
    (void)ctx; memcpy(out,in,n); *used=n;
    return LX_OK;
}
static lx_result echo(void *ctx,uint32_t op,const uint8_t *in,size_t n,uint8_t *out,size_t *used) {
    (void)ctx; (void)op; memcpy(out,in,n); *used=n;
    return LX_OK;
}
static void cancel(void *ctx) { ++((fixture *)ctx)->cancels; }
static lx_result revoke(void *ctx) { ((fixture *)ctx)->authorized=false; return LX_OK; }

static void index_rows(fixture *p) {
    FILE *f=tmpfile();
    assert(f);
    lx_catalog c;
    assert(lx_catalog_begin(&c,f,&p->view)==LX_OK);
    lx_record r={.revision=UINT64_C(1)<<39,.bytes=p->size,.format=1,
                 .utc_ms=1766631012123,.frames=500};
    memcpy(r.sha256,p->sha,32);
    if (p->view.count) assert(lx_catalog_seal(&c)==LX_RANGE);
    for (uint64_t i=0;i<p->view.count;++i) {
        for (unsigned j=0;j<8;++j) r.id[j]=(uint8_t)((i+1)>>(8*j));
        r.capture[0]=101;
        snprintf(r.title,sizeof r.title,"신호 %llu",(unsigned long long)i);
        assert(lx_catalog_append(&c,&r)==LX_OK);
    }
    assert(lx_catalog_append(&c,&r)==LX_RANGE);
    if (test(p,"torn")) {
        assert(!fflush(f));
        assert(lx_catalog_open(&p->catalog,f,&p->view)==LX_INTEGRITY);
        fclose(f); return;
    }
    assert(lx_catalog_seal(&c)==LX_OK);
    assert(lx_catalog_begin(&p->catalog,f,&p->view)==LX_CONFLICT);
    ++p->view.generation;
    assert(lx_catalog_open(&p->catalog,f,&p->view)==LX_STALE);
    --p->view.generation;
    if (test(p,"flip")) {
        assert(!fseek(f,269,SEEK_SET) && fputc(8,f)!=EOF);
    }
    if (test(p,"swap")) {
        uint8_t b[256];
        assert(!fseek(f,512,SEEK_SET) && fread(b,1,256,f)==256);
        assert(!fseek(f,256,SEEK_SET) && fwrite(b,1,256,f)==256);
    }
    assert(lx_catalog_open(&p->catalog,f,&p->view)==LX_OK);
    assert(lx_catalog_get(&p->catalog,p->view.count,&r)==LX_RANGE);
}

int main(int argc,char **argv) {
    if (argc!=5) return 1;
    fixture p={.view={.medium={1},.generation=37,.max_object=LX_MAX_INTEGER},
               .fault=argv[2],.authorized=true};
    p.view.count=strtoull(argv[1],NULL,10);
    p.grants=(uint32_t)strtoul(argv[3],NULL,10);
    p.setting[2]=1;
    p.sample=fopen(argv[4],"rb");
    if (!p.sample) return 2;
    uint8_t buf[LX_MAX_MESSAGE],reply[LX_MAX_MESSAGE],h[2];
    as_sha hash; as_start(&hash);
    size_t n;
    while ((n=fread(buf,1,sizeof buf,p.sample))) {
        p.size+=n; as_update(&hash,buf,n);
    }
    as_end(&hash,p.sha);
    if (test(&p,"wide")) p.size=LX_MAX_INTEGER;
    index_rows(&p);
    if (test(&p,"torn")) { fclose(p.sample); return 0; }
    lx_source src={.ctx=&p,.name="Signal",.caps=LX_KNOWN,.settings=1023,
        .snapshot=snap,.list=item,.read=chunk,.close=release,.start=start,.pull=pull,.stop=stop,
        .state=state,.setting=setting,.clock=settime,.remove=del,.wifi=wifi,.extension=echo,.cancel=cancel,.revoke=revoke};
    lx_session s;
    assert(!lx_init(&s,&src));
    src.authorize=auth;
    src.caps|=65536;
    assert(!lx_init(&s,&src));
    src.caps=LX_KNOWN;
    src.cancel=NULL;
    assert(!lx_init(&s,&src));
    src.cancel=cancel;
    assert(!lx_init(&s,&src));
    src.install=install;
    assert(!lx_init(&s,&src));
    src.invite=invite;
    src.trial_ack=trial;
    lx_descriptor descriptor={.model="Signal",.board="R1",.firmware="2.0",.suffix={0x11,0x22},.suffix_size=2,
        .enrollment=LX_ENROLL_PANEL|LX_ENROLL_USB,.controllers=4,.wake=LX_WAKE_LOCAL|LX_WAKE_LEASE,
        .updates=LX_PATH_PUBLISHER};
    src.descriptor=&descriptor;
    descriptor.ranges[1]=(lx_interval){1,100,5};
    assert(!lx_init(&s,&src));
    descriptor.ranges[1]=(lx_interval){0,105,5};
    assert(!lx_init(&s,&src));
    descriptor.ranges[1]=(lx_interval){0,100,5};
    static const uint16_t levels[]={1,15,30,45,60,75,90,100};
    static const uint16_t invalid[]={80,60},duplicate[]={10,10},wide[]={101};
    descriptor.ranges[7]=(lx_interval){1,100,1};
    descriptor.writable[7]=(lx_choices){NULL,1}; assert(!lx_init(&s,&src));
    descriptor.writable[7]=(lx_choices){levels,33}; assert(!lx_init(&s,&src));
    descriptor.writable[7]=(lx_choices){invalid,2}; assert(!lx_init(&s,&src));
    descriptor.writable[7]=(lx_choices){duplicate,2}; assert(!lx_init(&s,&src));
    descriptor.writable[7]=(lx_choices){wide,1}; assert(!lx_init(&s,&src));
    descriptor.writable[7]=(lx_choices){levels,8};
    p.setting[7]=10;
    descriptor.updates=LX_PATH_USB;
    assert(!lx_init(&s,&src));
    descriptor.updates=LX_PATH_PUBLISHER;
    if (test(&p,"minimal")) src.descriptor=NULL;
    else { src.activity=activity; src.catalog=catalog; src.local_clock=local_clock; }
    assert(lx_init(&s,&src));
    while (fread(h,1,2,stdin)==2) {
        n=h[0]*256u+h[1];
        if (n>sizeof buf || fread(buf,1,n,stdin)!=n) return 3;
        n=lx_handle(&s,buf,n,reply);
        assert(n<=sizeof reply);
        h[0]=(uint8_t)(n>>8); h[1]=(uint8_t)n;
        if (fwrite(h,1,2,stdout)!=2 || fwrite(reply,1,n,stdout)!=n || fflush(stdout)) return 4;
    }
    lx_end(&s);
    lx_end(&s);
    assert(!p.active);
    fclose(p.catalog.file);
    fclose(p.sample);
    return 0;
}
