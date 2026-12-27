// SPDX-License-Identifier: Apache-2.0
#include "lx_recorder.h"

void lx_recorder_pause(lx_recorder *r) {
    if (!r || !r->opened) return;
    if (r->bulk) lx_bulk_cancel(r->bulk);
    lx_folder_invalidate(r->folder);
    r->opened=false;
    r->port.unmount(r->port.ctx);
}

static lx_result enter(lx_recorder *r,uint32_t mask) {
    lx_media_port *p=&r->port;
    p->lock(p->ctx);
    lx_result e=p->check(p->ctx,mask);
    if (!e && !r->opened) {
        e=p->mount(p->ctx);
        if (!e) {
            r->opened=true;
            // Mounting may include a long media probe.
            e=p->check(p->ctx,mask);
        }
    }
    if (e) {
        lx_recorder_pause(r);
        p->unlock(p->ctx);
    }
    return e;
}

static lx_result leave(lx_recorder *r,uint32_t mask,uint32_t op,lx_result e) {
    lx_media_port *p=&r->port;
    if (p->after) p->after(p->ctx,op,e);
    lx_result guard=p->check(p->ctx,mask);
    if (guard) e=guard;
    if (guard || e==LX_CANCELLED || e==LX_IO || e==LX_NO_MEDIA ||
        e==LX_RECORDING || e==LX_DENIED || e==LX_POWER) lx_recorder_pause(r);
    p->unlock(p->ctx);
    return e;
}

static lx_result snapshot(void *ctx,lx_snapshot *out) {
    lx_recorder *r=ctx;
    // OPEN can omit the file list for copy-only controllers. The session
    // already checked the exact grants and filters the returned snapshot.
    lx_result e=enter(r,0);
    if(e) return e;
    return leave(r,0,LX_OP_SNAPSHOT,lx_folder_snapshot(r->folder,out));
}
static lx_result list(void *ctx,uint64_t index,lx_record *row) {
    lx_recorder *r=ctx;
    lx_result e=enter(r,LX_CAP_RECORD_READ);
    if(e) return e;
    return leave(r,LX_CAP_RECORD_READ,LX_OP_INFO,lx_folder_list(r->folder,index,row));
}
static lx_result read_chunk(void *ctx,const lx_record *row,uint64_t offset,uint8_t *data,uint32_t n) {
    lx_recorder *r=ctx;
    lx_result e=enter(r,LX_CAP_RECORD_READ);
    if(e) return e;
    return leave(r,LX_CAP_RECORD_READ,LX_OP_READ,lx_folder_read(r->folder,row,offset,data,n));
}
static void release_file(void *ctx,const lx_record *row) {
    (void)row;
    lx_recorder *r=ctx;
    r->port.lock(r->port.ctx);
    if (r->opened) lx_folder_close(r->folder);
    r->port.unlock(r->port.ctx);
}
static lx_result remove_file(void *ctx,const lx_record *row) {
    lx_recorder *r=ctx;
    const uint32_t mask=LX_CAP_RECORD_DELETE|LX_CAP_RECORD_READ;
    lx_result e=enter(r,mask);
    if(e) return e;
    return leave(r,mask,LX_OP_DELETE,lx_folder_remove(r->folder,row));
}
static lx_result module(void *ctx,uint32_t op,const uint8_t *in,size_t n,uint8_t *out,size_t *used) {
    lx_recorder *r=ctx;
    if (!in || !n || !out || !used || n>LX_MAX_MESSAGE) return LX_DATA;
    const lx_request ask={.op=op,.blob=in,.size=n};
    uint32_t mask=lx_permission(&ask);
    if (mask==UINT32_MAX) return LX_DENIED;
    lx_result e=enter(r,mask);
    if(e) return e;
    return leave(r,mask,op,lx_folder_module(r->folder,op,in,n,out,used));
}
static lx_result wifi(void *ctx,const lx_record *row,const uint8_t *in,size_t n,uint8_t *out,size_t *used) {
    lx_recorder *r=ctx;
    // The session checks the exact direction and object, and the transport
    // rechecks permissions between chunks while this thread holds the lock.
    lx_result e=enter(r,LX_CAP_WIFI_BULK);
    if(e) return e;
    return leave(r,LX_CAP_WIFI_BULK,LX_OP_WIFI,lx_bulk_step(r->bulk,row,in,n,out,used));
}
static void cancel(void *ctx) {
    lx_recorder *r=ctx;
    r->port.lock(r->port.ctx);
    lx_recorder_pause(r);
    r->port.unlock(r->port.ctx);
    if (r->port.cancel_update) r->port.cancel_update(r->port.ctx);
}

bool lx_recorder_bind(lx_recorder *r,lx_source *s,const lx_media_port *p,lx_folder *folder,lx_bulk *bulk) {
    if (!r || !s || !p || !p->lock || !p->unlock || !p->check || !p->mount || !p->unmount ||
        !folder || !folder->root[0] || s->ctx || s->snapshot || s->list || s->read || s->close ||
        s->extension || s->remove || s->cancel || s->wifi ||
        ((s->caps&LX_CAP_WIFI_BULK) && (!bulk || !bulk->block)) ||
        ((s->caps&LX_CAP_FIRMWARE_UPDATE) && !p->cancel_update)) return false;
    if (folder->existing_only && (s->caps&(LX_CAP_RECORD_DELETE|LX_CAP_ANALYSIS_WRITE|
        LX_CAP_COPY_DELETE|LX_CAP_COPY_WRITE))) return false;
    *r=(lx_recorder){.port=*p,.folder=folder,.bulk=bulk};
    s->ctx=r;
    s->snapshot=snapshot;
    s->list=list;
    s->read=read_chunk;
    s->close=release_file;
    s->remove=remove_file;
    s->extension=module;
    s->wifi=(s->caps&LX_CAP_WIFI_BULK)?wifi:NULL;
    s->cancel=cancel;
    return true;
}
