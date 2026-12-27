// SPDX-License-Identifier: Apache-2.0
#include "lx_catalog.h"
#include "analysis_crypto.h"
#include <limits.h>
#include <string.h>

// Little endian, fixed offsets. The digest associates each row with an
// ordinal, generation and volume. This detects torn, mixed or shuffled
// pages. Authorization and real file verification are the source's job.
enum { BODY = LX_CATALOG_STRIDE - 32 };
static const uint8_t MAGIC[] = {'L','X','I','2', 1,0,0,0};

static void put(uint8_t *d, uint64_t n) {
    for (unsigned j=0; j<8; ++j) d[j]=(uint8_t)(n >> (8*j));
}
static uint64_t get(const uint8_t *p) {
    uint64_t n=0;
    for (unsigned j=0; j<8; ++j) n |= (uint64_t)p[j] << (8*j);
    return n;
}
static void key(uint8_t *b, const lx_snapshot *s) {
    memcpy(b,MAGIC,8);
    memcpy(b+8,s->medium,16);
    put(b+24,s->generation);
    put(b+32,s->count);
    put(b+40,s->max_object);
}
static void digest(uint8_t *b, const lx_snapshot *s, uint64_t i, uint8_t *out) {
    uint8_t prefix[56];
    key(prefix,s);
    put(prefix+48,i);
    as_sha h;
    as_start(&h);
    as_update(&h,prefix,sizeof prefix);
    as_update(&h,b,BODY);
    as_end(&h,out);
}
static bool valid_view(const lx_snapshot *s) {
    return s && s->generation && s->generation<=LX_MAX_INTEGER && s->max_object &&
           s->max_object<=LX_MAX_INTEGER && s->count < (uint64_t)LONG_MAX/LX_CATALOG_STRIDE &&
           memcmp(s->medium,(uint8_t[16]){0},16)!=0;
}
static bool valid_row(const lx_snapshot *s, const lx_record *r) {
    return r && r->bytes && r->bytes<=s->max_object && r->revision && r->revision<=LX_MAX_INTEGER &&
           r->track<=LX_MAX_INTEGER && r->part<=LX_MAX_INTEGER && r->utc_ms<=LX_MAX_INTEGER &&
           r->frames<=LX_MAX_INTEGER && r->flags<=LX_MAX_INTEGER && lx_valid_name(r->title) &&
           r->format>=LX_FORMAT_OGG && r->format<=LX_FORMAT_TRACK &&
           (r->track || r->format!=LX_FORMAT_TRACK) &&
           memcmp(r->id,(uint8_t[16]){0},16) && memcmp(r->sha256,(uint8_t[32]){0},32);
}
static lx_result abandon(lx_catalog *c) {
    memset(c,0,sizeof *c);
    return LX_IO;
}

lx_result lx_catalog_begin(lx_catalog *c, FILE *f, const lx_snapshot *view) {
    if (!c) return LX_RANGE;
    *c=(lx_catalog){0};
    if (!f || !valid_view(view)) return LX_RANGE;
    if (fseek(f,0,SEEK_END) || ftell(f)!=0) return LX_CONFLICT;
    uint8_t b[LX_CATALOG_STRIDE]={0};
    if (fwrite(b,1,sizeof b,f)!=sizeof b) return LX_IO;
    *c=(lx_catalog){.file=f,.snapshot=*view,.writing=true};
    return LX_OK;
}
lx_result lx_catalog_append(lx_catalog *c, const lx_record *r) {
    if (!c || !c->file || !c->writing || c->next>=c->snapshot.count) return LX_RANGE;
    if (!valid_row(&c->snapshot,r)) return LX_DATA;
    uint8_t b[LX_CATALOG_STRIDE]={0};
    memcpy(b,r->id,16);
    memcpy(b+16,r->capture,16);
    memcpy(b+32,r->sha256,32);
    put(b+64,r->track); put(b+72,r->revision); put(b+80,r->bytes);
    put(b+88,r->part); put(b+96,r->utc_ms); put(b+104,r->frames); put(b+112,r->flags);
    b[120]=r->format;
    memcpy(b+121,r->title,strlen(r->title));
    digest(b,&c->snapshot,c->next,b+BODY);
    if (fwrite(b,1,sizeof b,c->file)!=sizeof b) return abandon(c);
    ++c->next;
    return LX_OK;
}
lx_result lx_catalog_seal(lx_catalog *c) {
    if (!c || !c->file || !c->writing || c->next!=c->snapshot.count) return LX_RANGE;
    uint8_t b[LX_CATALOG_STRIDE]={0};
    key(b,&c->snapshot);
    as_hash(b,BODY,b+BODY);
    if (fflush(c->file) || fseek(c->file,0,SEEK_SET) ||
        fwrite(b,1,sizeof b,c->file)!=sizeof b || fflush(c->file)) return abandon(c);
    c->writing=false;
    c->next=0;
    return LX_OK;
}
lx_result lx_catalog_open(lx_catalog *c, FILE *f, const lx_snapshot *view) {
    if (!c) return LX_RANGE;
    *c=(lx_catalog){0};
    if (!f || !valid_view(view)) return LX_RANGE;
    uint8_t b[LX_CATALOG_STRIDE], k[48], sha[32];
    if (fseek(f,0,SEEK_END)) return LX_IO;
    if (ftell(f)!=(long)((view->count+1)*sizeof b)) return LX_STALE;
    if (fseek(f,0,SEEK_SET) || fread(b,1,sizeof b,f)!=sizeof b) return LX_IO;
    as_hash(b,BODY,sha);
    if (memcmp(b+BODY,sha,32)) return LX_INTEGRITY;
    key(k,view);
    if (memcmp(b,k,sizeof k)) return LX_STALE;
    *c=(lx_catalog){.file=f,.snapshot=*view};
    return LX_OK;
}
lx_result lx_catalog_get(void *ctx, uint64_t pos, lx_record *r) {
    lx_catalog *c=ctx;
    if (!c || !c->file || c->writing || !r || pos>=c->snapshot.count) return LX_RANGE;
    uint8_t b[LX_CATALOG_STRIDE], sha[32];
    if ((pos!=c->next && fseek(c->file,(long)((pos+1)*sizeof b),SEEK_SET)) ||
        fread(b,1,sizeof b,c->file)!=sizeof b) return abandon(c);
    c->next=pos+1;
    digest(b,&c->snapshot,pos,sha);
    if (memcmp(b+BODY,sha,32)) return LX_INTEGRITY;
    *r=(lx_record){.track=get(b+64), .revision=get(b+72), .bytes=get(b+80),
                   .part=get(b+88), .utc_ms=get(b+96), .frames=get(b+104),
                   .flags=get(b+112), .format=b[120]};
    memcpy(r->id,b,16);
    memcpy(r->capture,b+16,16);
    memcpy(r->sha256,b+32,32);
    memcpy(r->title,b+121,LX_MAX_LABEL+1);
    return valid_row(&c->snapshot,r) ? LX_OK : LX_DATA;
}
