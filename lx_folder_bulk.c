// SPDX-License-Identifier: Apache-2.0
#include "lx_folder_bulk.h"
#include "deposit_store.h"
#include "analysis_store.h"
#include <string.h>

static lx_result open_media(void *ctx,const lx_object *o,const lx_record *r) {
    lx_folder *s=ctx;
    lx_snapshot active;
    lx_result e=lx_folder_snapshot(s,&active);
    if(e) return e;
    if(memcmp(active.medium,o->medium,16)) return LX_STALE;
    lx_folder_close(s);
    if(o->direction==LX_RAW) return r ? LX_OK:LX_STALE;
    if(o->bytes>DEPOSIT_MAX_BYTES || o->offset>=o->bytes) return LX_RANGE;
    if(o->direction==LX_PUT && (s->upload_size!=o->bytes ||
        memcmp(s->upload_id,o->id,16) || memcmp(s->upload_sum,o->hash,32))) return LX_CONFLICT;
    int rc=deposit_match(o->id,o->hash,(uint32_t)o->bytes,(uint32_t)o->offset,o->direction==LX_PUT);
    if(rc) return rc==AS_CONFLICT?LX_CONFLICT:rc==AS_MISSING?LX_STALE:LX_IO;
    uint32_t bytes=0,at=0;
    if(o->direction==LX_PUT) {
        if(deposit_put_open(o->id,&bytes,&at)!=AS_OK) return LX_IO;
        if(bytes!=o->bytes || at!=o->offset) {deposit_put_close();return LX_CONFLICT;}
    } else {
        if(deposit_get_open(o->id,(uint32_t)o->offset,&bytes)!=AS_OK) return LX_IO;
        if(bytes!=o->bytes) {deposit_get_close();return LX_CONFLICT;}
    }
    return LX_OK;
}

static lx_result chunk(void *ctx,const lx_object *o,const lx_record *r,uint64_t at,uint8_t *data,uint32_t n) {
    if(o->direction==LX_RAW) return lx_folder_read(ctx,r,at,data,n);
    return (o->direction==LX_PUT?deposit_put_write(data,n):deposit_get_read(data,n))==n?LX_OK:LX_IO;
}

static lx_result close_media(void *ctx,const lx_object *o,uint64_t at) {
    if(o->direction==LX_RAW) lx_folder_close(ctx);
    else if(o->direction==LX_GET) deposit_get_close();
    else if(deposit_put_close()!=at) return LX_IO;
    return LX_OK;
}

lx_storage lx_folder_bulk(lx_folder *s) {
    return (lx_storage){.ctx=s,.open=open_media,.chunk=chunk,.close=close_media};
}
