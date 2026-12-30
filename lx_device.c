// SPDX-License-Identifier: Apache-2.0
#include "lx_device.h"
#include <string.h>

static bool nonzero(const uint8_t *p, size_t len) {
    while (len--) if (*p++) return true;
    return false;
}

static void deselect(lx_session *s) {
    if (s->selected && s->src->close) s->src->close(s->src->ctx, &s->record);
    s->selected = false;
    memset(&s->record,0,sizeof(s->record));
}

static void stop(lx_session *s) {
    if (s->streaming) s->src->stop(s->src->ctx);
    s->streaming = false;
    s->next_frame = 0;
}

static void cancel(lx_session *s) {
    s->offered=0;
    s->updating=false;
    stop(s);
    deselect(s);
    if (s->opened && s->src->publisher) s->src->publisher->disconnect(s->src->publisher->ctx);
    if (s->opened && s->src->cancel) s->src->cancel(s->src->ctx);
}

void lx_end(lx_session *s) {
    if (!s) return;
    if (s->src) cancel(s);
    memset(s,0,sizeof(*s));
    s->finished = true;
}

static lx_interval limits(const lx_descriptor *d, unsigned key) {
    static const uint16_t maxima[] = {0,100,8,100,1,2,3600,100,100,1,3};
    if (d && d->ranges[key].step) return d->ranges[key];
    return (lx_interval){key == LX_SETTING_GAIN ? 1 : 0,maxima[key],1};
}

static bool fits(lx_interval span, uint64_t value) {
    return value>=span.low && value<=span.high && span.step && (value-span.low)%span.step==0;
}

static bool selectable(const lx_descriptor *d, unsigned key, uint64_t value) {
    if (!fits(limits(d,key),value)) return false;
    if (!d || !d->writable[key].count) return true;
    lx_choices a=d->writable[key];
    if (!a.values || a.count>LX_MAX_CHOICES) return false;
    for (unsigned i=0; i<a.count; ++i) if (value==a.values[i]) return true;
    return false;
}

static bool descriptor_valid(const lx_source *src) {
    const lx_descriptor *d=src->descriptor;
    if (!d) return true;
    if (!(src->caps&LX_CAP_STATE_READ) || !lx_valid_name(d->model) || !lx_valid_name(d->board) ||
        !lx_valid_name(d->firmware) || d->suffix_size>sizeof d->suffix || !d->enrollment ||
        d->enrollment>31 || !d->controllers || d->wake>15 || d->updates>LX_PATH_PUBLISHER ||
        ((d->updates==LX_PATH_PUBLISHER)!=((src->caps&LX_CAP_FIRMWARE_UPDATE)!=0)) ||
        ((d->wake&LX_WAKE_LEASE) && !(src->settings&(1u<<(LX_SETTING_AWAKE_SECONDS-1))))) return false;
    for (unsigned key=0;key<=LX_SETTING_IDLE_MOTION;key++) {
        const lx_choices a=d->writable[key];
        if (a.count || a.values) {
            if (!key || !(src->settings&(1u<<(key-1))) || !a.values ||
                !a.count || a.count>LX_MAX_CHOICES) return false;
            for (unsigned i=0;i<a.count;i++) {
                if (!fits(limits(d,key),a.values[i]) || (i && a.values[i-1]>=a.values[i]))
                    return false;
            }
        }
        const lx_interval v=d->ranges[key];
        if (!(v.step||v.low||v.high)) continue;
        if (!key || !v.step || !(src->settings&(1u<<(key-1))) || !fits(v,v.high) ||
            !fits(limits(NULL,key),v.low) || !fits(limits(NULL,key),v.high)) return false;
    }
    return true;
}

bool lx_init(lx_session *s, const lx_source *src) {
    if (!s) return false;
    memset(s,0,sizeof(*s));
    s->finished = true;
    if (!src || !src->authorize || !lx_valid_name(src->name) ||
        !src->caps || (src->caps & ~LX_KNOWN) || (src->required & ~src->caps) ||
        src->block > LX_MAX_READ || (src->settings & ~1023u)) return false;
    if (!descriptor_valid(src) || (src->activity && !(src->caps&LX_CAP_STATE_READ))) return false;
    const uint32_t c = src->caps;
    if ((c & LX_CAP_PEER_INVITE) && (!src->invite || !(c & LX_CAP_STATE_READ))) return false;
    if ((c & LX_CAP_RECORD_READ) && (!src->snapshot || !src->list || !src->read)) return false;
    if ((c & (LX_CAP_RECORD_DELETE|LX_CAP_TRACK_READ)) && !(c & LX_CAP_RECORD_READ)) return false;
    if ((c & LX_CAP_RECORD_DELETE) && !src->remove) return false;
    if ((c & LX_CAP_AUDIO_LIVE) && (!src->start || !src->pull || !src->stop)) return false;
    if ((c & LX_CAP_STATE_READ) && !src->state) return false;
    if ((c & (LX_CAP_SETTINGS_READ|LX_CAP_SETTINGS_WRITE)) && (!src->setting || !src->settings)) return false;
    if ((c & LX_CAP_CLOCK_SET) && !src->clock) return false;
    if ((c & (LX_CAP_ANALYSIS_READ|LX_CAP_ANALYSIS_WRITE|LX_CAP_COPY_READ|LX_CAP_COPY_WRITE|
              LX_CAP_COPY_DELETE)) && (!src->extension || !src->cancel))
        return false;
    const lx_update_provider *provider=src->publisher;
    if (provider) {
        if (src->install || !(c & LX_CAP_FIRMWARE_UPDATE) || !(c & LX_CAP_STATE_READ) ||
            !src->descriptor || !src->activity || !provider->command || !provider->disconnect ||
            !provider->admit || !provider->ack || !provider->admit(provider->ctx)) return false;
    } else if ((c & LX_CAP_FIRMWARE_UPDATE) && (!src->install || !src->cancel)) return false;
    if ((c & (LX_CAP_COPY_READ|LX_CAP_COPY_WRITE|LX_CAP_COPY_DELETE|LX_CAP_ANALYSIS_READ|
              LX_CAP_ANALYSIS_WRITE)) && !src->snapshot) return false;
    if ((c & LX_CAP_WIFI_BULK) && (!src->wifi || !src->cancel)) return false;
    s->src = src;
    s->finished = false;
    s->next_request = 1;
    return true;
}

uint32_t lx_permission(const lx_request *q) {
    if (!q) return UINT32_MAX;
    switch (q->op) {
    case LX_OP_OPEN: case LX_OP_REVOKE_SELF: case LX_OP_CANCEL:
    case LX_OP_CLOSE: case LX_OP_LIVE_STOP: return 0;
    case LX_OP_INFO: case LX_OP_PAGE: case LX_OP_SNAPSHOT: case LX_OP_READ:
        return LX_CAP_RECORD_READ;
    case LX_OP_LIVE_START: case LX_OP_LIVE_PULL: return LX_CAP_AUDIO_LIVE;
    case LX_OP_INVITE: return LX_CAP_PEER_INVITE;
    case LX_OP_TRIAL_ACK: case LX_OP_DESCRIBE: case LX_OP_ACTIVITY: case LX_OP_STATE: return LX_CAP_STATE_READ;
    case LX_OP_SETTING_GET: return LX_CAP_SETTINGS_READ;
    case LX_OP_SETTING_SET: return LX_CAP_SETTINGS_WRITE;
    case LX_OP_CATALOG: return LX_CAP_STATE_READ|LX_CAP_RECORD_READ;
    case LX_OP_LOCAL_CLOCK: case LX_OP_CLOCK_SET: return LX_CAP_CLOCK_SET;
    case LX_OP_DELETE: return LX_CAP_RECORD_READ|LX_CAP_RECORD_DELETE;
    default: break;
    }
    if (!q->blob || !q->size) return UINT32_MAX;
    uint8_t sub = q->blob[0];
    switch (q->op) {
    case LX_OP_ANALYSIS:
        // Verified recording deletion is available only via the typed DELETE operation.
        switch (sub) {
        case 0x89: case 0x8b: // Paged document and related-record responses.
            return q->size==45 ? LX_CAP_ANALYSIS_READ : UINT32_MAX;
        case 13:
            if(q->size!=122 || q->blob[1]>2) return UINT32_MAX;
            return q->blob[1]?LX_CAP_ANALYSIS_WRITE:LX_CAP_ANALYSIS_READ;
        case 18: return q->size==109 ? LX_CAP_ANALYSIS_READ : UINT32_MAX;
        case 22: return q->size==33 ? LX_CAP_RECORD_READ|LX_CAP_ANALYSIS_READ : UINT32_MAX;
        case 21: return q->size==17 ? LX_CAP_RECORD_READ|LX_CAP_ANALYSIS_READ : UINT32_MAX;
        case 1: case 2: case 7: case 9: case 10: case 11: case 12: case 14: case 16:
            return LX_CAP_ANALYSIS_READ;
        case 3: case 4: case 5: case 6: case 8: case 17: return LX_CAP_ANALYSIS_WRITE;
        default: return UINT32_MAX;
        }
    case LX_OP_COPY:
        switch (sub) {
        case 0x60: case 0x64: case 0x65: return LX_CAP_COPY_READ;
        case 0x61: case 0x62: case 0x63: return LX_CAP_COPY_WRITE;
        case 0x66: return q->size == 49 ? LX_CAP_COPY_DELETE : UINT32_MAX;
        case 0x67: return q->size == 53 ? LX_CAP_COPY_DELETE : UINT32_MAX;
        default: return UINT32_MAX;
        }
    case LX_OP_WIFI:
        switch (sub) {
        case 0: return LX_CAP_WIFI_BULK;
        case 1: case 129: return LX_CAP_WIFI_BULK|LX_CAP_RECORD_READ;
        case 2: case 130: return LX_CAP_WIFI_BULK|LX_CAP_COPY_READ;
        case 3: case 131: return LX_CAP_WIFI_BULK|LX_CAP_COPY_WRITE;
        default: return UINT32_MAX;
        }
    case LX_OP_UPDATE: return sub <= 4 ? LX_CAP_FIRMWARE_UPDATE : UINT32_MAX;
    default: return UINT32_MAX;
    }
}

static lx_result authorize(lx_session *s, uint32_t required) {
    uint32_t permitted = 0;
    if (!s->src->authorize(s->src->ctx,&permitted)) {
        s->finished = true;
        return LX_DENIED;
    }
    const bool lost = s->opened && (s->grants & ~permitted);
    s->grants = permitted & s->src->caps;
    // Do not emit a response computed for an older (possibly wider) view.
    if (lost) return LX_DENIED;
    if (required & ~s->src->caps) return LX_UNSUPPORTED;
    if (required & ~s->grants) return LX_DENIED;
    return LX_OK;
}

static lx_result snapshot(lx_session *s, bool update) {
    lx_snapshot current = {.generation = 1, .max_object = LX_MAX_INTEGER};
    const bool files=(s->grants&LX_CAP_RECORD_READ)!=0;
    const bool copies=(s->grants&(LX_CAP_COPY_READ|LX_CAP_COPY_WRITE|LX_CAP_COPY_DELETE|
                                 LX_CAP_ANALYSIS_READ|LX_CAP_ANALYSIS_WRITE))!=0;
    if (files || (copies && s->src->snapshot)) {
        lx_result e = s->src->snapshot(s->src->ctx,&current);
        if (e) return e;
        if (!current.generation || current.generation > LX_MAX_INTEGER || current.count > LX_MAX_INTEGER ||
            !current.max_object || current.max_object > LX_MAX_INTEGER ||
            (current.count && !nonzero(current.medium,16))) return LX_DATA;
        if(!files) current.count=0;
    }
    if (update) {
        s->snapshot = current;
        return LX_OK;
    }
    if (current.generation != s->snapshot.generation || current.count != s->snapshot.count ||
        current.max_object != s->snapshot.max_object || memcmp(current.medium,s->snapshot.medium,16))
        return LX_STALE;
    return LX_OK;
}

static void write_snapshot(lx_writer *w, const lx_snapshot *p) {
    lx_uint(w,p->count);
    lx_bytes(w,p->medium,16);
    lx_uint(w,p->generation);
    lx_uint(w,p->max_object);
}

static lx_result one(lx_session *s, uint64_t i, lx_writer *w, bool select) {
    lx_record item = {0};
    lx_result e = s->src->list(s->src->ctx,i,&item);
    if (e) return e;
    if (!nonzero(item.id,16) || !item.revision || !item.bytes || item.bytes > s->snapshot.max_object ||
        !nonzero(item.sha256,32) || item.revision>LX_MAX_INTEGER || item.track>LX_MAX_INTEGER ||
        item.part>LX_MAX_INTEGER || item.utc_ms>LX_MAX_INTEGER || item.frames>LX_MAX_INTEGER || item.flags>LX_MAX_INTEGER ||
        !lx_valid_name(item.title) || item.format < 1 || item.format > 3 ||
        (!item.track && item.format == LX_FORMAT_TRACK)) return LX_DATA;
    if (item.track && !(s->grants & LX_CAP_TRACK_READ)) return LX_DENIED;
    lx_array(w,12);
    lx_bytes(w,item.id,16);
    lx_uint(w,item.track);
    lx_uint(w,item.revision);
    lx_uint(w,item.bytes);
    lx_bytes(w,item.sha256,32);
    lx_text(w,item.title);
    lx_uint(w,item.format);
    lx_bytes(w,item.capture,16);
    lx_uint(w,item.part);
    lx_uint(w,item.utc_ms);
    lx_uint(w,item.frames);
    lx_uint(w,item.flags);
    if (select) {
        s->record = item;
        s->selected = true;
    }
    return LX_OK;
}

static bool same(const lx_session *s, const lx_request *q) {
    return s->selected && !memcmp(q->id,s->record.id,16) &&
        q->arg[1]==s->record.track && q->arg[2]==s->record.revision;
}

static uint32_t block(const lx_session *s) {
    return s->src->block ? s->src->block : LX_MAX_READ;
}

static bool mono(const uint8_t *p, unsigned n) {
    if (!n || n>LX_MAX_PACKET || (p[0]&4)) return false;
    unsigned config = p[0]>>3, mode = p[0]&3;
    static const unsigned silk[] = {480,960,1920,2880}, celt[] = {120,240,480,960};
    unsigned per = config<12 ? silk[config%4] : config<16 ? silk[config%2] : celt[config%4];
    unsigned count = mode==0 ? 1 : mode==3 ? (n>1 ? p[1]&63 : 0) : 2;
    return per*count==960;
}

static void begin(lx_writer *w, const lx_request *q, lx_result result, unsigned fields) {
    w->used = 0;
    w->failed = false;
    lx_array(w,4+fields);
    lx_uint(w,LX_WIRE);
    lx_uint(w,q->seq);
    lx_uint(w,q->op);
    lx_uint(w,result);
}

static lx_result dispatch(lx_session *s, const lx_request *q, lx_writer *w) {
    const lx_source *p = s->src;
    const uint64_t *u = q->arg;
    lx_result e;
    if (s->updating && q->op!=LX_OP_UPDATE && q->op!=LX_OP_CANCEL && q->op!=LX_OP_REVOKE_SELF)
        return LX_BUSY;
    if (s->offered && q->op!=LX_OP_WIFI && q->op!=LX_OP_CANCEL && q->op!=LX_OP_REVOKE_SELF)
        return LX_CANCELLED;
    if (s->streaming && q->op!=LX_OP_LIVE_PULL && q->op!=LX_OP_LIVE_STOP &&
        q->op!=LX_OP_STATE && q->op!=LX_OP_CATALOG && q->op!=LX_OP_ACTIVITY && q->op!=LX_OP_CANCEL && q->op!=LX_OP_REVOKE_SELF)
        return LX_BUSY;
    switch (q->op) {
    case LX_OP_OPEN:
        if (s->opened) return LX_DENIED;
        e=snapshot(s,true);
        if (e) {
            // A state-capable recorder must still accept live subscriptions
            // during capture, or report a missing card without leaking an old view.
            if (!(s->grants&LX_CAP_STATE_READ) ||
                (e!=LX_NO_MEDIA && e!=LX_RECORDING && e!=LX_BUSY && e!=LX_POWER)) return e;
            s->snapshot=(lx_snapshot){.generation=1,.max_object=LX_MAX_INTEGER};
        }
        begin(w,q,LX_OK,10);
        lx_text(w,p->name);
        lx_uint(w,p->caps);
        lx_uint(w,p->required);
        lx_uint(w,s->grants);
        lx_uint(w,block(s));
        write_snapshot(w,&s->snapshot);
        lx_uint(w,p->settings);
        s->opened = true;
        break;
    case LX_OP_SNAPSHOT:
        deselect(s);
        if ((e = snapshot(s,true))) return e;
        begin(w,q,LX_OK,4);
        write_snapshot(w,&s->snapshot);
        break;
    case LX_OP_INFO:
    case LX_OP_PAGE: {
        deselect(s);
        if (u[0] != s->snapshot.generation) return LX_STALE;
        if ((e = snapshot(s,false))) return e;
        if (q->op==LX_OP_INFO) {
            if (u[1] >= s->snapshot.count) return LX_RANGE;
            begin(w,q,LX_OK,1);
            e = one(s,u[1],w,true);
            if (e) return e;
        } else {
            if (u[1]>s->snapshot.count || !u[2] || u[2]>LX_MAX_PAGE) return LX_RANGE;
            uint64_t n = s->snapshot.count - u[1];
            if (n>u[2]) n=u[2];
            begin(w,q,LX_OK,4);
            lx_uint(w,u[0]);
            lx_uint(w,u[1]);
            lx_uint(w,u[1]+n);
            lx_array(w,(unsigned)n);
            for (uint64_t i=0;i<n;i++) {
                e=one(s,u[1]+i,w,false);
                if (e) return e;
            }
        }
        return snapshot(s,false);
    }
    case LX_OP_READ: {
        if (!same(s,q)) return LX_STALE;
        if ((e = snapshot(s,false))) return e;
        if (!u[4] || u[4]>block(s) || u[3]>=s->record.bytes) return LX_RANGE;
        uint64_t n = s->record.bytes-u[3];
        if (n>u[4]) n=u[4];
        e = p->read(p->ctx,&s->record,u[3],s->buffer.file,(uint32_t)n);
        if (e) return e;
        if ((e = snapshot(s,false))) return e;
        begin(w,q,LX_OK,2);
        lx_uint(w,u[3]);
        lx_bytes(w,s->buffer.file,(size_t)n);
        break;
    }
    case LX_OP_CLOSE:
        deselect(s);
        begin(w,q,LX_OK,0);
        break;
    case LX_OP_LIVE_START: {
        uint8_t capture[16]={0};
        deselect(s);
        s->next_frame=0;
        e=p->start(p->ctx,capture,&s->next_frame);
        if (e) return e;
        s->streaming=true;
        if (!nonzero(capture,16) || s->next_frame>LX_MAX_INTEGER) return LX_DATA;
        begin(w,q,LX_OK,4);
        lx_uint(w,16000);
        lx_uint(w,320);
        lx_bytes(w,capture,16);
        lx_uint(w,s->next_frame);
        break;
    }
    case LX_OP_LIVE_PULL: {
        if (!s->streaming) return LX_DENIED;
        lx_audio *a=&s->buffer.batch;
        memset(a,0,sizeof(*a));
        e=p->pull(p->ctx,a);
        if (e) return e;
        if (a->first<s->next_frame || a->count>LX_MAX_PACKETS || a->first>LX_MAX_INTEGER-a->count)
            return LX_DATA;
        begin(w,q,LX_OK,3);
        lx_uint(w,a->first);
        lx_uint(w,a->last ? 1:0);
        lx_array(w,a->count);
        for (unsigned i=0;i<a->count;++i) {
            if (!mono(a->data[i],a->lengths[i])) return LX_DATA;
            lx_bytes(w,a->data[i],a->lengths[i]);
        }
        s->next_frame=a->first+a->count;
        if (a->last) stop(s);
        break;
    }
    case LX_OP_LIVE_STOP:
        stop(s);
        begin(w,q,LX_OK,0);
        break;
    case LX_OP_CANCEL:
        cancel(s);
        begin(w,q,LX_OK,0);
        break;
    case LX_OP_REVOKE_SELF:
        if (!p->revoke) return LX_UNSUPPORTED;
        cancel(s);
        e=p->revoke(p->ctx);
        if (e) return e;
        s->finished=true;
        s->opened=false;
        begin(w,q,LX_OK,0);
        break;
    case LX_OP_INVITE: {
        if (!q->blob || q->size!=32 || !nonzero(q->blob,32) || !u[1] || u[1]>UINT32_MAX)
            return LX_RANGE;
        const uint32_t rights=(uint32_t)u[1];
        if ((rights & ~s->grants) || (rights & (LX_CAP_PEER_INVITE|LX_CAP_FIRMWARE_UPDATE)))
            return LX_DENIED;
        uint32_t lifetime=0;
        if ((e=p->invite(p->ctx,q->blob,rights,&lifetime))) return e;
        if (!lifetime || lifetime>120000) return LX_DATA;
        begin(w,q,LX_OK,3);
        lx_bytes(w,q->blob,32); lx_uint(w,rights); lx_uint(w,lifetime);
        break;
    }
    case LX_OP_TRIAL_ACK: {
        if (!p->publisher && !p->trial_ack) return LX_UNSUPPORTED;
        if (!q->blob || q->size!=32 || !nonzero(q->blob,32)) return LX_RANGE;
        if (p->publisher) {
            if (!(s->grants & LX_CAP_FIRMWARE_UPDATE)) return LX_DENIED;
            e=p->publisher->ack(p->publisher->ctx,q->blob);
        } else e=p->trial_ack(p->ctx,q->blob);
        if (e) return e;
        begin(w,q,LX_OK,1); lx_bytes(w,q->blob,32);
        break;
    }
    case LX_OP_DESCRIBE: {
        const lx_descriptor *d=p->descriptor;
        if (!d) return LX_UNSUPPORTED;
        if (!descriptor_valid(p)) return LX_DATA;
        begin(w,q,LX_OK,9);
        lx_text(w,d->model); lx_text(w,d->board); lx_text(w,d->firmware);
        lx_bytes(w,d->suffix,d->suffix_size);
        lx_uint(w,d->enrollment); lx_uint(w,d->controllers); lx_uint(w,d->wake); lx_uint(w,d->updates);
        unsigned n=0;
        for (unsigned bits=p->settings;bits;bits>>=1) n+=bits&1u;
        lx_array(w,n);
        for (unsigned k=1;k<=LX_SETTING_IDLE_MOTION;k++) {
            if (!(p->settings & (1u<<(k-1)))) continue;
            lx_interval v=limits(d,k);
            const lx_choices a=d->writable[k];
            lx_array(w,a.count?5:4); lx_uint(w,k); lx_uint(w,v.low); lx_uint(w,v.high); lx_uint(w,v.step);
            if (a.count) {
                uint8_t values[2*LX_MAX_CHOICES];
                for (unsigned i=0;i<a.count;i++) {
                    values[2*i]=(uint8_t)a.values[i];
                    values[2*i+1]=(uint8_t)(a.values[i]>>8);
                }
                lx_bytes(w,values,2*a.count);
            }
        }
        break;
    }
    case LX_OP_CATALOG: {
        if (!p->catalog) return LX_UNSUPPORTED;
        lx_card_report a={0};
        if ((e=p->catalog(p->ctx,&a))) return e;
        if (a.layout>LX_RECORDER || a.state>LX_CARD_FAULT ||
            a.count>LX_MAX_INTEGER || a.capacity>LX_MAX_INTEGER ||
            a.free_bytes>a.capacity || a.recordings>a.capacity ||
            (a.current && a.state!=LX_CARD_RECORDING) ||
            (a.layout!=LX_RECORDER && (a.current || a.newest)) ||
            (a.state==LX_CARD_MISSING && (a.count || a.capacity || a.newest || nonzero(a.medium,16)))) return LX_DATA;
        begin(w,q,LX_OK,9);
        lx_uint(w,a.layout); lx_uint(w,a.state); lx_uint(w,a.count);
        lx_uint(w,a.capacity); lx_uint(w,a.free_bytes); lx_uint(w,a.recordings);
        lx_uint(w,a.current); lx_uint(w,a.newest); lx_bytes(w,a.medium,16);
        break;
    }
    case LX_OP_LOCAL_CLOCK:
        if (!p->local_clock) return LX_UNSUPPORTED;
        if (!u[0] || u[0]>253402300799999ULL || u[1]>1680) return LX_RANGE;
        if ((e=p->local_clock(p->ctx,u[0],(int)u[1]-840))) return e;
        begin(w,q,LX_OK,2);
        lx_uint(w,u[0]); lx_uint(w,u[1]);
        break;
    case LX_OP_ACTIVITY: {
        if (!p->activity) return LX_UNSUPPORTED;
        lx_activity a={0};
        if ((e=p->activity(p->ctx,&a))) return e;
        if (a.change>LX_MAX_INTEGER || a.frames>LX_MAX_INTEGER || a.lease>3600 ||
            (a.available & ~p->caps) ||
            (!(a.flags&LX_F_RECORDING) && (a.frames || nonzero(a.capture,16))) ||
            (a.frames && !nonzero(a.capture,16))) return LX_DATA;
        if (!(s->grants&(LX_CAP_AUDIO_LIVE|LX_CAP_RECORD_READ))) {
            memset(a.capture,0,sizeof a.capture);
            a.frames=0;
        }
        begin(w,q,LX_OK,7);
        lx_uint(w,a.flags); lx_uint(w,a.change); lx_bytes(w,a.capture,16);
        lx_uint(w,a.frames); lx_uint(w,a.lease); lx_uint(w,a.available&s->grants); lx_uint(w,a.trial);
        break;
    }
    case LX_OP_STATE: {
        lx_state state={.percent=101};
        if ((e=p->state(p->ctx,&state))) return e;
        if (state.free_bytes>state.capacity || state.percent>101) return LX_DATA;
        begin(w,q,LX_OK,7);
        lx_uint(w,state.flags); lx_uint(w,state.free_bytes); lx_uint(w,state.capacity);
        lx_uint(w,state.millivolts); lx_uint(w,state.percent); lx_uint(w,state.utc_ms); lx_uint(w,s->grants);
        break;
    }
    case LX_OP_SETTING_GET:
    case LX_OP_SETTING_SET: {
        if (!u[0] || u[0]>10 || !(p->settings & (1u << (u[0]-1)))) return LX_UNSUPPORTED;
        bool write=q->op==LX_OP_SETTING_SET;
        uint64_t value=u[1];
        lx_interval range=limits(p->descriptor,(unsigned)u[0]);
        if (write && !selectable(p->descriptor,(unsigned)u[0],value)) return LX_RANGE;
        e=p->setting(p->ctx,(unsigned)u[0],write,&value);
        if (e) return e;
        if (!fits(range,value) || (write && value!=u[1])) return LX_DATA;
        begin(w,q,LX_OK,2);
        lx_uint(w,u[0]); lx_uint(w,value);
        break;
    }
    case LX_OP_CLOCK_SET:
        if (!u[0] || u[0]>253402300799999ULL) return LX_RANGE;
        if ((e=p->clock(p->ctx,u[0]))) return e;
        begin(w,q,LX_OK,1);
        lx_uint(w,u[0]);
        break;
    case LX_OP_DELETE:
        if (!same(s,q) || memcmp(q->blob,s->record.sha256,32)) return LX_STALE;
        if ((e=snapshot(s,false))) return e;
        e=p->remove(p->ctx,&s->record);
        deselect(s);
        if (e) return e;
        begin(w,q,LX_OK,0);
        break;
    case LX_OP_WIFI: {
        uint8_t sub=q->blob[0], dir=sub&127;
        bool run=(sub&128)!=0;
        if (!dir) {
            if (q->size!=1) return LX_DATA;
            cancel(s);
            begin(w,q,LX_OK,1);
            lx_bytes(w,s->buffer.file,0);
            break;
        }
        if ((run && dir!=s->offered) || (!run && s->offered)) return LX_CANCELLED;
        if (q->size!=(run ? 1u:97u)) return LX_DATA;
        if ((e=snapshot(s,false))) return e;
        if (!run && memcmp(s->snapshot.medium,q->blob+1,16))
            return LX_STALE;
        if (dir==1) {
            if (!s->selected || (!run && (memcmp(q->blob+17,s->record.id,16) ||
                memcmp(q->blob+33,s->record.sha256,32)))) return LX_STALE;
            if (s->record.track && !(s->grants&LX_CAP_TRACK_READ)) return LX_DENIED;
        }
        size_t n=0;
        e=p->wifi(p->ctx,dir==1?&s->record:NULL,q->blob,q->size,s->buffer.file,&n);
        if (e) return e;
        s->offered=run ? 0:dir;
        if (!n || n>LX_MAX_READ) return LX_DATA;
        if (run && (e=snapshot(s,false))) return e;
        begin(w,q,LX_OK,1);
        lx_bytes(w,s->buffer.file,n);
        break;
    }
    case LX_OP_UPDATE: {
        if (s->selected) return LX_BUSY;
        size_t n=0;
        if (p->publisher) e=p->publisher->command(p->publisher->ctx,q->blob,q->size,s->buffer.file,&n);
        else e=p->install(p->ctx,q->blob,q->size,s->buffer.file,&n);
        if (e) return e;
        if (!n || n>LX_MAX_READ) return LX_DATA;
        if (q->blob[0]) s->updating=true;
        begin(w,q,LX_OK,1);
        lx_bytes(w,s->buffer.file,n);
        break;
    }
    case LX_OP_ANALYSIS: case LX_OP_COPY: {
        if ((e=snapshot(s,false))) return e;
        size_t n=0;
        e=p->extension(p->ctx,(uint32_t)q->op,q->blob,q->size,s->buffer.file,&n);
        if (e) return e;
        if (n>LX_MAX_READ) return LX_DATA;
        begin(w,q,LX_OK,1);
        lx_bytes(w,s->buffer.file,n);
        break;
    }
    default: return LX_UNSUPPORTED;
    }
    return LX_OK;
}

size_t lx_handle(lx_session *s, const uint8_t *data, size_t n, uint8_t reply[LX_MAX_MESSAGE]) {
    lx_request q;
    if (!s || s->finished || !s->src || !reply ||
        !lx_decode(&q,data,n,s->next_request) || (s->next_request>1 && !s->opened)) {
        lx_end(s);
        return 0;
    }
    ++s->next_request;
    lx_writer w={reply,0,false};
    uint32_t permission=lx_permission(&q);
    lx_result result=authorize(s,permission);
    if (!result) {
        result=dispatch(s,&q,&w);
        if (!result && !s->finished) result=authorize(s,permission);
    }
    if (result<0 || result>LX_POWER || w.failed) result=LX_DATA;
    if (result) {
        if (s->offered || s->updating || q.op==LX_OP_UPDATE || result==LX_STALE || result==LX_DATA || result==LX_RECORDING || result==LX_NO_MEDIA ||
            result==LX_IO || result==LX_INTEGRITY ||
            result==LX_CANCELLED || result==LX_POWER || result==LX_DENIED) cancel(s);
        if (!s->opened) s->finished=true;
        begin(&w,&q,result,0);
    }
    if (s->next_request>LX_MAX_SEQUENCE) s->finished=true;
    return w.failed ? 0 : w.used;
}
