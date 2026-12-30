// SPDX-License-Identifier: Apache-2.0
#include "lx_take.h"
#include "analysis_store.h"
#include "record_names.h"
#include <time.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool allow(lx_take *t,lx_take_step step)
{
    return !t->hooks.allow || t->hooks.allow(step);
}

static bool stopped(lx_take *t)
{
    return t->hooks.stop && t->hooks.stop();
}

static bool space(lx_take *t)
{
    return t->hooks.available()>=LX_TAKE_RESERVE+65536;
}

static int present(const char *path)
{
    struct stat st;
#ifdef ESP_PLATFORM
    int rc=stat(path,&st);
#else
    int rc=lstat(path,&st);
#endif
    if (rc<0) return errno==ENOENT?0:-1;
    return S_ISREG(st.st_mode)?1:-1;
}

static FILE *exclusive(const char *path)
{
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0600);
    if (fd<0) return NULL;
    FILE *f=fdopen(fd,"wb");
    if (!f) close(fd);
    return f;
}

static uint32_t get32(const uint8_t *p)
{
    return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}

static void put32(uint8_t *p,uint32_t value)
{
    for (unsigned i=0;i<4;i++) p[i]=(uint8_t)(value>>(8*i));
}

static bool setup(lx_take *t,const char *root,lx_take_hooks hooks)
{
    if (!t || t->file || t->hashing || !hooks.available || !root || !*root ||
        strlen(root)>=120) return false;
    memset(t,0,sizeof *t);
    t->hooks=hooks;
    snprintf(t->journal,sizeof t->journal,"%s/.lx-take",root);
    return true;
}

static bool paths(lx_take *t,const char *root,bool flat,bool create)
{
    char prefix[16]="";
    if (t->hooks.start_utc) {
        time_t when=(time_t)t->hooks.start_utc;
        struct tm clock;
        if (!gmtime_r(&when,&clock) || clock.tm_year<100 || clock.tm_year>199 ||
            strftime(prefix,sizeof prefix,"%y%m%d_%H%M%S_",&clock)!=14) return false;
    }
    snprintf(t->name,sizeof t->name,"%sbadge_%09lu.opus",prefix,(unsigned long)t->number);
    if(flat) snprintf(t->final,sizeof t->final,"%s/%s",root,t->name);
    else {
        char relative[CARD_REL_ROOM],file[256];
        if(!card_relative(t->name,relative)) return false;
        snprintf(t->final,sizeof t->final,"%s/%s",root,relative);
        if(create && (analysis_audio_path(t->name,file,true) || strcmp(file,t->final))) return false;
    }
    if (!create) {
        char file[256];
        int e=analysis_recovery_path(t->name,file);
        if (e!=AS_MISSING && (e || strcmp(file,t->final))) return false;
    }
    size_t n=strlen(t->final);
    if (n+6>sizeof t->part) return false;
    memcpy(t->part,t->final,n);
    memcpy(t->part+n,".part",6);
    return true;
}

static bool sync_file(FILE *f)
{
    return !ferror(f) && fflush(f)==0 && fsync(fileno(f))==0;
}

// Make a private journal durable before creating the first audio
// byte. No pathname from the card is interpreted as a path.
static bool mark(lx_take *t)
{
    uint8_t data[68]={0};
    memcpy(data,"LXTAKE03",8);
    put32(data+8,t->number);
    put32(data+12,t->serial);
    memcpy(data+16,t->capture,16);
    put32(data+32,t->hooks.start_utc);
    as_hash(data,36,data+36);
    FILE *f=exclusive(t->journal);
    if (!f) return false;
    bool ok=fwrite(data,1,sizeof data,f)==sizeof data && sync_file(f);
    if (fclose(f)) ok=false;
    return ok;
}

static bool unmark(lx_take *t)
{
    if (!t->owned || unlink(t->journal)) return false;
    t->owned=false;
    return true;
}

// Remove only our own empty, unfinished take. If power is lost before
// unmark(), the journal and identity are still available to retry.
static lx_take_status empty_take(lx_take *t)
{
    if (!t->owned || present(t->final) ||
        analysis_capture_unfinished(t->name,t->capture)) return LX_TAKE_UNKNOWN;
    if (unlink(t->part) && errno != ENOENT) return LX_TAKE_IO;
    if (!unmark(t) || analysis_capture_abandon(t->name)) return LX_TAKE_IO;
    return LX_TAKE_EMPTY;
}

static int output(void *ctx,const void *p,size_t n)
{
    lx_take *t=ctx;
    if (t->result!=LX_TAKE_OK) return -1;
    if (t->bytes>INT32_MAX-n || !space(t)) t->result=LX_TAKE_FULL;
    else if (!allow(t,LX_WRITE) || fwrite(p,1,n,t->file)!=n) t->result=LX_TAKE_IO;
    if (t->result!=LX_TAKE_OK) return -1;
    as_update(&t->digest,p,n);
    t->bytes+=(uint32_t)n;
    return 0;
}

void lx_take_pause(lx_take *t)
{
    if (!t) return;
    if (t->file) { fclose(t->file);t->file=NULL; }
    if (t->hashing) {as_end(&t->digest,t->hash);t->hashing=false;}
    t->owned=false;
}

static lx_take_status begin(lx_take *t,const char *root,lx_take_hooks hooks,lx_pcm_map map,
                            lx_encoder encoder,uint32_t limit,const uint8_t *reserved)
{
    if (!setup(t,root,hooks)) return LX_TAKE_BAD;
    lx_pcm q;
    if (!lx_pcm_open(&q,map) || !encoder.encode || !limit || limit>LX_FILE_FRAMES)
        return LX_TAKE_BAD;
    if (present(t->journal)!=0) return LX_TAKE_BUSY;
    if (!space(t)) return LX_TAKE_FULL;
    // A random free number avoids a full directory walk on a large card.
    // Never reuse metadata or names withdrawn by an earlier deletion.
    for (unsigned attempt=0;;attempt++) {
        if (attempt==32) return LX_TAKE_BUSY;
        if (stopped(t)) return LX_TAKE_STOPPED;
        as_random(&t->number,4);
        t->number=1+t->number%999999999u;
        if (!paths(t,root,false,true)) continue;
        if (present(t->part)!=0 || present(t->final)!=0) continue;
        int e=analysis_capture_available(t->name);
        if (!e) break;
        if (e!=AS_CONFLICT) return LX_TAKE_IO;
    }
    as_random(&t->serial,4);
    if (reserved) memcpy(t->capture,reserved,16);
    else as_random(t->capture,16);
    if (!memcmp(t->capture,(uint8_t[16]){0},16)) return LX_TAKE_IO;
    if (analysis_capture_start(t->name,t->capture)) return LX_TAKE_IO;
    if (!mark(t)) return LX_TAKE_IO;
    t->owned=true;
    if (!allow(t,LX_BEFORE_AUDIO) || !(t->file=exclusive(t->part))) return LX_TAKE_IO;
    as_start(&t->digest);
    t->hashing=true;
    if (!lx_capture_begin(&t->audio,map,encoder,output,t,t->serial,limit) ||
        !allow(t,LX_SYNC) || !sync_file(t->file)) {
        lx_take_pause(t);
        return t->result?t->result:LX_TAKE_IO;
    }
    return LX_TAKE_OK;
}

lx_take_status lx_take_begin(lx_take *t,const char *root,lx_take_hooks hooks,lx_pcm_map map,
                             lx_encoder encoder,uint32_t limit)
{
    return begin(t,root,hooks,map,encoder,limit,NULL);
}

lx_take_status lx_take_begin_linked(lx_take *t,const char *root,lx_take_hooks hooks,lx_pcm_map map,
                                    lx_encoder encoder,uint32_t limit,const uint8_t capture[16])
{
    if (!capture || !memcmp(capture,(uint8_t[16]){0},16)) return LX_TAKE_BAD;
    uint8_t reserved[16];
    memcpy(reserved,capture,sizeof reserved);
    return begin(t,root,hooks,map,encoder,limit,reserved);
}

size_t lx_take_write(lx_take *t,const uint8_t *data,size_t n,unsigned lanes)
{
    if (!t || !t->file || !t->owned || t->result) return 0;
    unsigned pages=t->audio.ogg.seq;
    size_t consumed=lx_capture_write(&t->audio,data,n,lanes);
    if (t->audio.failed && !t->result) t->result=LX_TAKE_BAD;
    if (pages!=t->audio.ogg.seq && !t->result &&
        (!allow(t,LX_SYNC) || !sync_file(t->file))) t->result=LX_TAKE_IO;
    return consumed;
}

static bool publish(lx_take *t)
{
    return allow(t,LX_PUBLISH) && !present(t->final) && !rename(t->part,t->final);
}

lx_take_status lx_take_end(lx_take *t,bool lost)
{
    if (!t || !t->owned || !t->file) return LX_TAKE_BAD;
    bool closed=!t->result && lx_capture_end(&t->audio,lost);
    bool synced=allow(t,LX_SYNC) && sync_file(t->file);
    bool ok=fclose(t->file)==0 && synced && allow(t,LX_CLOSE);
    t->file=NULL;
    as_end(&t->digest,t->hash); t->hashing=false;
    if (t->result) return t->result;
    if (!ok) return LX_TAKE_IO;
    if (!closed) return t->audio.failed?LX_TAKE_BAD:empty_take(t);
    bool whole=!t->audio.discontinuity;
    if (!allow(t,LX_METADATA) || analysis_capture_finish(t->name,t->bytes,t->hash,
        0,t->audio.packets,t->audio.packets,whole)) return LX_TAKE_IO;
    if (!publish(t) || !allow(t,LX_FINISHED) || !unmark(t)) return LX_TAKE_IO;
    return whole?LX_TAKE_OK:LX_TAKE_PARTIAL;
}

static bool read_journal(lx_take *t, bool *flat)
{
    uint8_t raw[68],check[32];
    FILE *f=fopen(t->journal,"rb");
    if (!f) return false;
    size_t n=fread(raw,1,sizeof raw,f);
    bool ok=fgetc(f)==EOF && !ferror(f);
    if (fclose(f) || !ok) return false;
    *flat=n==64 && !memcmp(raw,"LXTAKE02",8);
    if (!*flat && (n!=68 || memcmp(raw,"LXTAKE03",8))) return false;
    as_hash(raw,n-32,check);
    if (memcmp(raw+n-32,check,32)) return false;
    t->hooks.start_utc=*flat?0:get32(raw+32);
    t->number=get32(raw+8);
    t->serial=get32(raw+12);
    memcpy(t->capture,raw+16,16);
    return t->number>0 && t->number<=999999999u;
}

typedef struct {
    uint32_t seq,frames,bytes,granule;
    bool eos;
} prefix;

static lx_take_status scan(lx_take *t,FILE *f,prefix *v)
{
    uint8_t h[282];
    uint8_t *body=t->audio.ogg.body;
    for (;;) {
        if (stopped(t)) return LX_TAKE_STOPPED;
        size_t header=fread(h,1,27,f);
        if (v->eos && header) return LX_TAKE_BAD;
        if (header<27) break;
        unsigned n=h[26];
        if (memcmp(h,"OggS",4) || h[4] || get32(h+14)!=t->serial || get32(h+18)!=v->seq ||
            (v->seq==0?h[5]!=2:v->seq==1?h[5]!=0:h[5]!=0 && h[5]!=4) ||
            get32(h+10)!=0 || n>50) return LX_TAKE_BAD;
        if (fread(h+27,1,n,f)!=n) break;
        unsigned bytes=0;
        for (unsigned i=0;i<n;i++) {
            unsigned len=h[27+i];
            if (!len || len>LX_PACKET_BYTES || bytes+len>OGG_BODY_MAX) return LX_TAKE_BAD;
            bytes+=len;
        }
        if (fread(body,1,bytes,f)!=bytes) break;
        if (t->hashing) {
            // Include the stored CRC before zeroing it for the page check.
            as_update(&t->digest,h,27+n);
            as_update(&t->digest,body,bytes);
        }
        uint32_t checksum=get32(h+22),granule=get32(h+6);
        put32(h+22,0);
        if (checksum!=ogg_crc(ogg_crc(0,h,27+n),body,bytes)) return LX_TAKE_BAD;
        if (v->seq<2) {
            if (granule || n!=1 || (!v->seq && (bytes!=19 || memcmp(body,"OpusHead",8) ||
                body[8]!=1 || body[9]!=1 || get32(body+12)!=LX_AUDIO_HZ ||
                (body[10]+256*body[11])!=3*LX_LOOKAHEAD)) ||
                (v->seq && (bytes<16 || memcmp(body,"OpusTags",8)))) return LX_TAKE_BAD;
        } else {
            for (unsigned i=0,at=0;i<n;i++) {
                if ((body[at]&4) || opus_packet_samples_48k(body+at,h[27+i])!=960)
                    return LX_TAKE_BAD;
                at+=h[27+i];
            }
            if (v->frames+n>LX_FILE_FRAMES+1u) return LX_TAKE_BAD;
            uint32_t full=(v->frames+n)*960;
            if ((!n && (h[5]!=4 || !v->frames || granule!=v->granule)) ||
                (n && (granule<=full-960 || granule>full ||
                       (h[5]!=4 && granule!=full) || granule<=3*LX_LOOKAHEAD))) return LX_TAKE_BAD;
            v->frames+=n;
            v->granule=granule;
        }
        v->bytes+=27+n+bytes;
        v->eos=(h[5]==4);
        v->seq++;
    }
    if (ferror(f) || !feof(f)) return LX_TAKE_IO;
    return v->frames?LX_TAKE_OK:LX_TAKE_EMPTY;
}

static bool finish_prefix(FILE *f,prefix *v,uint32_t serial)
{
    // The last fully verified page ends at v->bytes. Only an interrupted
    // tail in this writer's private work file can be removed. If power fails
    // during this append the same verified boundary is recovered next time.
    uint8_t h[27]={'O','g','g','S',0,4};
    put32(h+6,v->granule);
    put32(h+14,serial);
    put32(h+18,v->seq);
    put32(h+22,ogg_crc(0,h,sizeof h));
    if (fseek(f,(long)v->bytes,SEEK_SET) || ftruncate(fileno(f),v->bytes) ||
        fwrite(h,1,sizeof h,f)!=sizeof h || !sync_file(f)) return false;
    v->bytes+=sizeof h;
    return true;
}

lx_take_status lx_take_recover(lx_take *t,const char *root,lx_take_hooks hooks)
{
    if (!setup(t,root,hooks)) return LX_TAKE_BAD;
    int pending=present(t->journal);
    if (!pending) return LX_TAKE_OK;
    bool flat;
    if (pending<0 || !read_journal(t,&flat)) return LX_TAKE_UNKNOWN;
    if (stopped(t)) return LX_TAKE_STOPPED;
    if (!paths(t,root,flat,false)) return LX_TAKE_UNKNOWN;
    analysis_recovery_t expected;
    int deleted=analysis_prepare_take_recovery(t->name,t->capture,&expected);
    if (deleted && deleted!=AS_DELETED) return LX_TAKE_UNKNOWN;
    t->owned=true;
    if (deleted==AS_DELETED) return unmark(t)?LX_TAKE_DELETED:LX_TAKE_IO;
    int final=present(t->final),part=present(t->part);
    if (part<0 || final<0 || (part && final)) return LX_TAKE_UNKNOWN;
    if (!part && !final) return empty_take(t);
    FILE *f=fopen(part?t->part:t->final,part?"r+b":"rb");
    if (!f) return LX_TAKE_IO;
    prefix v={0};
    if (expected.bytes) { as_start(&t->digest); t->hashing=true; }
    lx_take_status result=scan(t,f,&v);
    if (t->hashing) { as_end(&t->digest,t->hash); t->hashing=false; }
    // A sealed take was synced with an EOS before publication. A torn
    // prefix here is damage, not an open recording we may truncate.
    if ((result==LX_TAKE_OK || result==LX_TAKE_EMPTY) && expected.finished &&
        (!v.eos || v.frames!=expected.frames ||
         (expected.bytes && (v.bytes!=expected.bytes || memcmp(expected.hash,t->hash,32)))))
        result=LX_TAKE_UNKNOWN;
    if (!result && !v.eos) {
        if (!part) result=LX_TAKE_BAD;
        else if (!finish_prefix(f,&v,t->serial)) result=LX_TAKE_IO;
    }
    // A truncated or unrelated prefix is not proof of an empty take.
    if (result==LX_TAKE_EMPTY && (!part || ftell(f)!=(long)v.bytes)) result=LX_TAKE_UNKNOWN;
    if (fclose(f)) return LX_TAKE_IO;
    if (result==LX_TAKE_EMPTY) return empty_take(t);
    if (result) return result;
    // Uncommitted at reset means uncertain completion, even with a valid EOS.
    if (analysis_capture_recovered(t->name,t->capture,v.frames) ||
        (part && !publish(t)) || !unmark(t)) return LX_TAKE_IO;
    t->bytes=v.bytes;
    t->audio.packets=v.frames;
    t->audio.samples=v.granule/3-LX_LOOKAHEAD;
    t->audio.discontinuity=true;
    return LX_TAKE_RECOVERED;
}
