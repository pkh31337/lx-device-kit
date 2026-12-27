// SPDX-License-Identifier: Apache-2.0
// The first port. Replace these callbacks with a flash region or file reader.
// sample.inc is generated at build time. A link supplies its own authorization.
#include <string.h>
#include "lx_device.h"
#include "sample.inc"

static lx_result view(void *ctx,lx_snapshot *out)
{
    (void)ctx;
    *out=(lx_snapshot){.generation=1,.count=1,.max_object=sizeof sample_file};
    // Only the immutable demonstration may use a content-derived medium.
    memcpy(out->medium,sample_sha+16,16);
    return LX_OK;
}

static lx_result list(void *ctx,uint64_t index,lx_record *out)
{
    (void)ctx;
    if(index!=0) return LX_RANGE;
    *out=(lx_record){.revision=1,.bytes=sizeof sample_file,.format=LX_FORMAT_OGG,
                     .title="Sample 01",.flags=LX_R_TIME_UNCERTAIN,.frames=LX_SAMPLE_PACKETS};
    memcpy(out->id,sample_sha,16);
    memcpy(out->sha256,sample_sha,32);
    return LX_OK;
}

static lx_result read_file(void *ctx,const lx_record *item,uint64_t offset,uint8_t *out,uint32_t n)
{
    (void)ctx;
    if(item->revision!=1 || item->track || memcmp(item->id,sample_sha,16) ||
       memcmp(item->sha256,sample_sha,32)) return LX_STALE;
    if(!n || offset>=sizeof sample_file || n>sizeof sample_file-offset) return LX_RANGE;
    memcpy(out,sample_file+offset,n);
    return LX_OK;
}

static void close_file(void *ctx,const lx_record *item)
{
    (void)ctx;
    (void)item; // Release the open file here when using a filesystem.
}

lx_source lx_file_source(const char *name)
{
    return (lx_source){.name=name,.caps=LX_CAP_RECORD_READ,.required=LX_CAP_RECORD_READ,
        .snapshot=view,.list=list,.read=read_file,.close=close_file};
}
