// SPDX-License-Identifier: Apache-2.0
#include "lx_capture.h"
#include <string.h>

bool lx_capture_begin(lx_capture *c,lx_pcm_map map,lx_encoder encoder,ogg_write_fn write,
                      void *ctx,uint32_t serial,uint32_t frames)
{
    if (!c) return false;
    memset(c,0,sizeof *c);
    c->encoder=encoder;c->frame_limit=frames;c->failed=true;
    if (!encoder.encode || !write || !frames || frames>LX_FILE_FRAMES ||
        !lx_pcm_open(&c->input,map)) return false;
    agc_init(&c->gain,AGC_START_DB);
    c->failed=ogg_opus_begin(&c->ogg,write,ctx,serial,3*LX_LOOKAHEAD,LX_AUDIO_HZ,50)!=0;
    return !c->failed;
}

static bool encode(lx_capture *c,unsigned valid,bool last)
{
    // The high-pass and AGC operate only on observed samples. Anything
    // following the last real sample is encoder padding, never extra audio.
    int32_t *sum=c->input.sum;
    for (unsigned i=0;i<valid;i++) {
        int32_t x=sum[i];
        c->py=x-c->px+(int32_t)(((int64_t)31996*c->py+(1<<14))>>15);
        c->px=x;sum[i]=c->py;
    }
    if (valid) c->clipped+=agc_process(&c->gain,sum,c->mono,valid,&c->peak);
    memset(c->mono+valid,0,(LX_SAMPLES-valid)*sizeof *c->mono);
    int n=c->encoder.encode(c->encoder.ctx,c->mono,c->packet,sizeof c->packet);
    if (n<1 || n>LX_PACKET_BYTES || (c->packet[0]&4) ||
        opus_packet_samples_48k(c->packet,(size_t)n)!=960) return false;
    if (last) {
        uint32_t end=(c->samples+valid+LX_LOOKAHEAD)*3u;
        uint32_t encoded=(c->packets+1u)*960u;
        if (end>encoded || ogg_opus_last(&c->ogg,c->packet,(size_t)n,encoded-end)) return false;
    } else if (ogg_opus_write(&c->ogg,c->packet,(size_t)n)) return false;
    if (c->encoder.packet) c->encoder.packet(c->encoder.ctx,c->packets,c->packet,(size_t)n);
    c->samples+=valid;
    ++c->packets;
    return true;
}

bool lx_capture_full(const lx_capture *c)
{
    return c && c->frame_limit && c->samples>=c->frame_limit*LX_SAMPLES;
}

size_t lx_capture_write(lx_capture *c,const uint8_t *data,size_t bytes,unsigned lanes)
{
    if (!c || c->failed || c->ended || !c->input.active || c->discontinuity) return 0;
    if (c->input.map.channels!=lanes || (!data && bytes)) {
        c->discontinuity=true;
        return 0;
    }
    size_t consumed=0;
    while (consumed<bytes && !lx_capture_full(c)) {
        size_t used=lx_pcm_take(&c->input,data+consumed,bytes-consumed);
        consumed+=used;
        if (!used || (lx_pcm_ready(&c->input) &&
            (!encode(c,LX_SAMPLES,false) || !lx_pcm_release(&c->input)))) {
            c->failed=true;
            break;
        }
    }
    return consumed;
}

bool lx_capture_end(lx_capture *c,bool lost)
{
    if (!c || c->ended || c->failed || !c->input.active) return false;
    c->ended=true;
    lx_pcm_close(&c->input,c->discontinuity || lost);
    c->discontinuity=c->input.discontinuity;
    unsigned n=(unsigned)c->input.valid;
    if (!n && !c->samples) return false;
    if (n+LX_LOOKAHEAD>LX_SAMPLES) {
        if (!encode(c,n,false)) {c->failed=true;return false;}
        n=0;
    }
    c->failed=!encode(c,n,true);
    return !c->failed;
}
