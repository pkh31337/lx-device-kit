// SPDX-License-Identifier: Apache-2.0
#include "lx_folder.h"
#include "analysis_store.h"
#include "analysis_crypto.h"
#include "deposit_store.h"
#include "record_names.h"
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <sys/stat.h>

typedef struct {
    uint8_t *out;
    size_t room, used;
    uint32_t cursor, total, received;
    uint8_t status;
    bool called, bad;
} response;
static uint32_t get32(const uint8_t *p) {
    return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static void put32(uint8_t *p,uint32_t v) {
    for(unsigned j=0;j<4;++j) p[j]=(uint8_t)(v>>(j*8));
}

static bool collect(void *ctx,uint8_t status,uint32_t offset,uint32_t total,const void *data,size_t n) {
    response *r=ctx;
    r->called=true;
    if(status) {
        r->status=status;
        r->used=r->total=r->received=0;
        return false;
    }
    if(offset!=r->received || total<offset || n>total-offset || (offset && r->total!=total) || (n && !data)){
        r->bad=true;
        return false;
    }
    r->total=total;
    r->received+=(uint32_t)n;
    if (r->cursor>=r->received) return true;
    size_t skip=r->cursor>offset?r->cursor-offset:0;
    n-=skip;
    if(n>r->room-r->used) n=r->room-r->used;
    if(n) memcpy(r->out+r->used,(const uint8_t *)data+skip,n);
    r->used+=n;
    return true;
}

static lx_result map(uint8_t status) {
    switch(status) {
    case AS_OK: return LX_OK;
    case AS_RECORDING: return LX_RECORDING;
    case AS_NO_CARD: return LX_NO_MEDIA;
    case AS_BUSY: return LX_BUSY;
    case AS_STOPPED: return LX_CANCELLED;
    case AS_CONFLICT: return LX_CONFLICT;
    case AS_LIMIT: return LX_RANGE;
    case AS_DELETED: case AS_VOLUME: case AS_MISSING: return LX_STALE;
    case AS_CORRUPT: return LX_INTEGRITY;
    case AS_SPACE: return LX_SPACE;
    case AS_UNSUPPORTED: return LX_UNSUPPORTED;
    case AS_FORMAT: return LX_DATA;
    default: return LX_IO;
    }
}

static lx_result ask(const uint8_t *q,size_t len,uint8_t *out,size_t expected,uint8_t *status) {
    response r={.out=out,.room=expected};
    analysis_handle(q,len,collect,&r);
    if(status) *status=r.status;
    if(!r.called || r.bad) return LX_IO;
    if(r.status) return map(r.status);
    return r.total==expected && r.used==expected ? LX_OK:LX_DATA;
}

bool lx_folder_init(lx_folder *s,const char *root,bool (*stop)(void),uint64_t (*free_bytes)(void)) {
    return lx_folder_indexed(s,root,stop,free_bytes,NULL);
}
bool lx_folder_indexed(lx_folder *s,const char *root,bool (*stop)(void),uint64_t (*free_bytes)(void),
                       bool (*source_removed)(const char *)) {
    if(!s || !root || !root[0] || strlen(root)>=sizeof(s->root) || !free_bytes) return false;
    *s=(lx_folder){.stop=stop,.free_bytes=free_bytes};
    strcpy(s->root,root);
    analysis_hooks_t a={.stop=stop,.free_bytes=free_bytes,.source_removed=source_removed};
    deposit_hooks_t d={.stop=stop,.free_bytes=free_bytes};
    analysis_init(root,&a);
    deposit_init(root,&d);
    return true;
}
bool lx_folder_existing(lx_folder *s,const char *root,bool (*stop)(void),uint64_t (*free_bytes)(void)) {
    if(!lx_folder_init(s,root,stop,free_bytes)) return false;
    s->existing_only=true;
    return true;
}
void lx_folder_close(lx_folder *s) {
    if(s->file) fclose(s->file);
    s->file=NULL;
    s->offset=0;
    memset(s->id,0,16);
    memset(s->hash,0,32);
}
static void close_dir(lx_folder *s) {
    if(s->dir) closedir(s->dir);
    if(s->months) closedir(s->months);
    s->dir=s->months=NULL;
    s->month[0]=0;
    s->next=0;
}
void lx_folder_invalidate(lx_folder *s) {
    if(!s) return;
    lx_folder_close(s);
    close_dir(s);
    s->view=(lx_snapshot){0};
    s->original_bytes=0;
    s->newest=0;
    s->upload_size=0;
    deposit_pause();
    analysis_pause();
}
static bool stop_now(lx_folder *s) { return s->stop && s->stop(); }
static bool eligible(const char *name) {
    return name && strlen(name) < CARD_NAME_ROOM && card_number_width(name);
}
static int disk_stat(const char *path,struct stat *st) {
#ifdef ESP_PLATFORM
    return stat(path,st);
#else
    return lstat(path,st);
#endif
}
// Exactly two levels are recognized. No arbitrary subtrees or host symlinks.
static lx_result next_entry(lx_folder *s,char name[CARD_NAME_ROOM],uint64_t *bytes) {
    name[0]=0;
    for(;;) {
        if(stop_now(s)) return LX_CANCELLED;
        char path[196];
        struct stat st;
        if(!s->dir) {
            if(!s->months) {
                snprintf(path,sizeof path,"%s/" CARD_RECORDINGS,s->root);
                if(disk_stat(path,&st)) return errno==ENOENT?LX_OK:LX_IO;
                if(!S_ISDIR(st.st_mode) || !(s->months=opendir(path))) return LX_IO;
            }
            errno=0;
            struct dirent *child=readdir(s->months);
            if(!child) return errno?LX_IO:LX_OK;
            if(!card_month_valid(child->d_name)) continue;
            memcpy(s->month,child->d_name,8);
            snprintf(path,sizeof path,"%s/" CARD_RECORDINGS "/%s",s->root,s->month);
            if(disk_stat(path,&st) || !S_ISDIR(st.st_mode) || !(s->dir=opendir(path))) return LX_IO;
        }
        errno=0;
        struct dirent *e=readdir(s->dir);
        if(!e) {
            if(errno) return LX_IO;
            closedir(s->dir);
            s->dir=NULL;
            continue;
        }
        if(!eligible(e->d_name)) continue;
        if(s->months) {
            char month[8];
            if(!card_month(e->d_name,month) || strcmp(month,s->month)) continue;
            snprintf(path,sizeof path,"%s/" CARD_RECORDINGS "/%s/%.*s",s->root,month,CARD_NAME_ROOM-1,e->d_name);
        } else snprintf(path,sizeof path,"%s/%.*s",s->root,CARD_NAME_ROOM-1,e->d_name);
        if(disk_stat(path,&st)) return LX_IO;
        if(!S_ISREG(st.st_mode) || st.st_size==0) continue;
        if(st.st_size<0 || (uint64_t)st.st_size>s->view.max_object) return LX_RANGE;
        if(bytes) *bytes=(uint64_t)st.st_size;
        strcpy(name,e->d_name);
        return LX_OK;
    }
}

lx_result lx_folder_snapshot(lx_folder *s,lx_snapshot *out) {
    if(!s || !s->root[0] || !out) return LX_DATA;
    if(s->view.generation) { *out=s->view;return LX_OK; }
    const uint8_t q[]={AS_INFO};
    uint8_t answer[28];
    lx_result e=s->existing_only?map(analysis_existing_volume(answer)):ask(q,sizeof q,answer,28,NULL);
    if(e) return e;
    memcpy(s->view.medium,answer,16);
    s->view.max_object=LONG_MAX<UINT32_MAX?(uint64_t)LONG_MAX:UINT32_MAX;
    s->dir=opendir(s->root);
    if(!s->dir) return LX_NO_MEDIA;
    s->view.count=0;
    uint64_t total=0;
    uint32_t newest=0;
    for(;;) {
        char name[CARD_NAME_ROOM];
        if((s->view.count%32)==0 && stop_now(s)) { e=LX_CANCELLED; break; }
        uint64_t bytes=0;
        e=next_entry(s,name,&bytes);
        if(e || !name[0]) break;
        long number=card_file_number(name);
        if(s->view.count==LX_MAX_INTEGER || bytes>LX_MAX_INTEGER-total ||
           number<=0 || (uint64_t)number>UINT32_MAX) { e=LX_RANGE;break; }
        total+=bytes;
        if((uint32_t)number>newest) newest=(uint32_t)number;
        s->view.count++;
    }
    close_dir(s);
    if(e) return e;
    s->original_bytes=total;
    s->newest=newest;
    as_random(&s->view.generation,sizeof s->view.generation);
    s->view.generation=(s->view.generation&LX_MAX_INTEGER)|1;
    *out=s->view;
    return LX_OK;
}

static uint64_t entry_time(const char *name) {
    uint16_t date=0,time=0;
    unsigned kind=(unsigned)card_name_time(name,&date,&time);
    if((kind&~CARD_TIME_ODD)!=CARD_TIME_START) return 0;
    unsigned year=1980+(date>>9),month=(date>>5)&15,day=date&31;
    static const unsigned days[]={0,31,59,90,120,151,181,212,243,273,304,334};
    if(year<2000 || year>2099 || !month || month>12 || !day) return 0;
    uint64_t d=10957+(year-2000)*365+(year-1997)/4+days[month-1]+day-1;
    if(month>2 && year%4==0) ++d;
    return (d*86400+(time>>11)*3600+((time>>5)&63)*60+(time&31)*2+!!(kind&CARD_TIME_ODD))*1000;
}

static lx_result resolve(lx_folder *s,const char *name,lx_record *row) {
    if(!eligible(name)) return LX_DATA;
    uint8_t q[41]={AS_HEAD},head[ANALYSIS_HEAD_SIZE],source[32],status=0;
    strcpy((char *)q+1,name);
    lx_result e;
    // The sealed pair suffices for a recorder row. Do not inspect every
    // transcript, open document bundles or repair mirrors during enumeration.
    uint32_t bytes=0;
    e=map(analysis_existing_volume(head));
    if(e) return e;
    int metadata=analysis_existing_record(name,head+16,head+36,&bytes,source);
    if(!metadata) put32(head+32,bytes);
    else if(s->existing_only || metadata!=AS_MISSING) return map(metadata);
    else e=ask(q,sizeof q,head,sizeof head,NULL);
    if(e) return e;
    if(memcmp(s->view.medium,head,16)) return LX_STALE;
    *row=(lx_record){.revision=1,.format=LX_FORMAT_OGG,.bytes=get32(head+32),.utc_ms=s->names_are_utc?entry_time(name):0};
    if(!row->utc_ms) row->flags|=LX_R_TIME_UNCERTAIN;
    memcpy(row->id,head+16,16);
    memcpy(row->sha256,head+36,32);
    strcpy(row->title,name);
    q[0]=AS_SOURCE;
    if(metadata) e=ask(q,sizeof q,source,32,&status);
    if(e && status!=AS_MISSING) return e;
    if(!e) {
        memcpy(row->capture,source,16);
        row->frames=get32(source+24);
        if(!get32(source+28)) row->flags|=LX_R_RECOVERED|LX_R_INCOMPLETE;
    }
    return LX_OK;
}

lx_result lx_folder_list(lx_folder *s,uint64_t pos,lx_record *row) {
    if(!s || !s->view.generation || !row) return LX_STALE;
    if(pos>=s->view.count) return LX_RANGE;
    if(pos<s->next) close_dir(s);
    if(!s->dir && !(s->dir=opendir(s->root))) return LX_NO_MEDIA;
    char name[CARD_NAME_ROOM];
    while(s->next<=pos) {
        if((s->next%32)==0 && stop_now(s)) return LX_CANCELLED;
        lx_result e=next_entry(s,name,NULL);
        if(e || !name[0]) { close_dir(s); return e?e:LX_STALE; }
        ++s->next;
    }
    if(s->next==s->view.count) close_dir(s);
    return resolve(s,name,row);
}

lx_result lx_folder_read(lx_folder *s,const lx_record *r,uint64_t offset,uint8_t *out,uint32_t n) {
    if(!s || !r || !out || !s->view.generation || r->track || r->revision!=1 || !eligible(r->title)) return LX_STALE;
    if(!n || r->bytes>s->view.max_object || offset>=r->bytes || n>r->bytes-offset) return LX_RANGE;
    if(stop_now(s)) return LX_CANCELLED;
    if(!s->file) {
        lx_record current;
        lx_result e=resolve(s,r->title,&current);
        if(e) return e;
        if(memcmp(current.id,r->id,16)||memcmp(current.sha256,r->sha256,32)||current.bytes!=r->bytes) return LX_STALE;
        char path[256];
        if(analysis_audio_path(current.title,path,false)) return LX_STALE;
        s->file=fopen(path,"rb");
        if(!s->file) return LX_IO;
        memcpy(s->id,r->id,16);
        memcpy(s->hash,r->sha256,32);
        s->offset=0;
    }
    if(memcmp(s->id,r->id,16)||memcmp(s->hash,r->sha256,32)) return LX_STALE;
    if((s->offset!=offset && fseek(s->file,(long)offset,SEEK_SET)) || fread(out,1,n,s->file)!=n) {
        lx_folder_close(s);
        return LX_IO;
    }
    s->offset=offset+n;
    return LX_OK;
}

lx_result lx_folder_remove(lx_folder *s,const lx_record *r) {
    if(s && s->existing_only) return LX_DENIED;
    if(!s || !r || !s->view.generation || r->track || r->revision!=1 || !eligible(r->title) ||
       !r->bytes || r->bytes>s->view.max_object) return LX_STALE;
    if(stop_now(s)) return LX_CANCELLED;
    lx_folder_close(s);
    close_dir(s);
    uint8_t q[109]={AS_DELETE_VERIFIED};
    strcpy((char *)q+1,r->title);
    memcpy(q+41,s->view.medium,16);
    memcpy(q+57,r->id,16);
    put32(q+73,(uint32_t)r->bytes);
    memcpy(q+77,r->sha256,32);
    lx_result e=ask(q,sizeof q,NULL,0,NULL);
    lx_folder_invalidate(s);
    return e;
}

lx_result lx_folder_module(lx_folder *s,uint32_t op,const uint8_t *q,size_t len,
                           uint8_t out[LX_MAX_READ],size_t *used) {
    if(!s || !s->root[0] || !out || !used || !q || !len || len>LX_MAX_READ) return LX_RANGE;
    *used=0;
    if(s->existing_only) return LX_DENIED;
    if(stop_now(s)) return LX_CANCELLED;
    lx_request req={.op=op,.blob=q,.size=len};
    if(lx_permission(&req)==UINT32_MAX) return LX_UNSUPPORTED;
    response r={.out=out+LX_STORAGE_HEADER,.room=LX_STORAGE_PAYLOAD};
    if(op==LX_OP_ANALYSIS) {
        if(q[0]==AS_READ && (len!=81 || get32(q+77)>LX_STORAGE_PAYLOAD)) return LX_RANGE;
        if(q[0]&0x80) {
            uint8_t plain[41];
            if(len!=sizeof plain+4) return LX_RANGE;
            r.cursor=get32(q+1);
            plain[0]=(uint8_t)(q[0]&0x7f);
            memcpy(plain+1,q+5,40);
            analysis_handle(plain,sizeof plain,collect,&r);
        } else {
            analysis_handle(q,len,collect,&r);
        }
    } else if(op==LX_OP_COPY) {
        if(q[0]==DP_READ && (len!=25 || get32(q+21)>LX_STORAGE_PAYLOAD)) return LX_RANGE;
        if(q[0]==DP_BEGIN) {
            s->upload_size=0;
            if(len<58 || q[57]>DEPOSIT_LABEL_MAX) return LX_DATA;
            const size_t base=58u+q[57];
            if(len!=base && len!=base+32) return LX_DATA;
            uint8_t id=0,hash=0;
            for(size_t i=0;i<16;++i) id|=q[1+i];
            for(size_t i=0;i<32;++i) hash|=q[25+i];
            if(!id || !hash) return LX_DATA;
            int status=deposit_guard(q+1,q+25,get32(q+17),len==base?NULL:q+base);
            if(status) collect(&r,(uint8_t)status,0,0,NULL,0);
            else deposit_handle(q,base,collect,&r);
            if(!r.status && !r.bad && r.called && r.used==9) {
                memcpy(s->upload_id,q+1,16);
                memcpy(s->upload_sum,q+25,32);
                s->upload_size=get32(q+17);
            }
        } else {
            // Reconnect through BEGIN for the exact digest first, including
            // when the previous COMMIT reply may have been lost.
            if((q[0]==DP_WRITE || q[0]==DP_COMMIT) &&
               (len<17 || !s->upload_size || memcmp(q+1,s->upload_id,16))) return LX_CONFLICT;
            deposit_handle(q,len,collect,&r);
            if(!r.status && (q[0]==DP_DISCARD || q[0]==DP_DELETE) &&
               len>=17 && !memcmp(q+1,s->upload_id,16)) s->upload_size=0;
        }
    } else return LX_UNSUPPORTED;
    if(r.bad || !r.called || r.total!=r.received) return LX_IO;
    if(!r.status && r.cursor>r.total) return LX_RANGE;
    out[0]=r.status;
    put32(out+1,r.status?0:r.cursor);
    put32(out+5,r.total);
    *used=r.used+LX_STORAGE_HEADER;
    return LX_OK;
}
