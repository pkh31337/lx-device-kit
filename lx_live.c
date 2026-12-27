// SPDX-License-Identifier: Apache-2.0
#include "lx_live.h"
#include <string.h>

static bool valid(const uint8_t *id) { return id && memcmp(id,(uint8_t[16]){0},16); }

bool lx_live_init(lx_live *s,lx_frame *slots,size_t n,const uint8_t id[16]) {
    if(!s || !slots || !n || n>SIZE_MAX/sizeof(*slots) || !valid(id)) return false;
    *s=(lx_live){.slots=slots,.capacity=n};
    memcpy(s->id,id,16);
    return true;
}
bool lx_live_begin(lx_live *s,uint8_t id[16]) {
    if(!s || !s->slots || s->local || !id) return false;
    memcpy(id,s->id,16);
    s->local=true;
    s->next=0;
    return true;
}
bool lx_live_packet(lx_live *s,uint64_t frame,const uint8_t *p,size_t n) {
    if(!s || !s->local || frame<s->next || frame>=LX_MAX_INTEGER || !p || !n || n>LX_MAX_PACKET) return false;
    s->next=frame+1;
    if(!s->following || s->ended) return true;
    // Prefer a gap to blocking capture. Frame numbers preserve its exact size.
    if(s->count==s->capacity) return false;
    lx_frame *f=s->slots+(s->first+s->count)%s->capacity;
    f->index=frame;
    f->size=(uint8_t)n;
    memcpy(f->bytes,p,n);
    ++s->count;
    return true;
}
bool lx_live_end(lx_live *s,const uint8_t id[16]) {
    if(!s || !s->local || !valid(id) || !memcmp(s->id,id,16)) return false;
    if(s->following && !s->ended) { s->ended=true;s->end=s->next; }
    memcpy(s->id,id,16);
    s->local=false;
    s->next=0;
    return true;
}
lx_result lx_live_start(lx_live *s,uint8_t id[16],uint64_t *first) {
    if(!s || !s->slots || !id || !first) return LX_DATA;
    if(s->following) return LX_BUSY;
    memcpy(id,s->id,16);
    *first=s->next;
    s->following=true;
    s->ended=false;
    s->first=s->count=0;
    return LX_OK;
}
lx_result lx_live_pull(lx_live *s,lx_audio *a) {
    if(!s || !a || !s->following) return LX_DENIED;
    *a=(lx_audio){0};
    const uint64_t end=s->ended?s->end:s->next;
    a->first=s->count?s->slots[s->first].index:end;
    while(s->count && a->count<LX_MAX_PACKETS) {
        lx_frame *f=s->slots+s->first;
        if(f->index!=a->first+a->count) break;
        memcpy(a->data[a->count],f->bytes,f->size);
        a->lengths[a->count++]=f->size;
        s->first=(s->first+1)%s->capacity;
        --s->count;
    }
    a->last=s->ended && !s->count && end==a->first+a->count;
    return LX_OK;
}
void lx_live_stop(lx_live *s) {
    if(!s) return;
    s->first=s->count=0;
    s->following=s->ended=false;
}
