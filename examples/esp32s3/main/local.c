// SPDX-License-Identifier: Apache-2.0
// ESP32-S3-DevKitC-1 v1.1 only. No production board pin assumptions.
#include "starter.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "driver/gpio.h"
#include "driver/rmt_tx.h"
#include "driver/rmt_encoder.h"
#include "esp_err.h"
#if CONFIG_LX_PDM
#include "driver/i2s_pdm.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "mbedtls/platform_util.h"
#include "mbedtls/sha256.h"
#endif

#define BUTTON GPIO_NUM_6
#define PIXEL GPIO_NUM_38
static rmt_channel_handle_t led;
static rmt_encoder_handle_t copy;

void local_light(bool on) {
    // WS2812, GRB, 10 MHz clock. One pixel, bright red during the local exercise.
    rmt_symbol_word_t symbols[24];
    for(unsigned i=0;i<24;i++) {
        bool one=on && (i==9 || i==10);
        symbols[i]=(rmt_symbol_word_t){.level0=1,.duration0=one?8:4,.level1=0,.duration1=one?5:9};
    }
    rmt_transmit_config_t tx={.loop_count=0};
    ESP_ERROR_CHECK(rmt_transmit(led,copy,symbols,sizeof(symbols),&tx));
    ESP_ERROR_CHECK(rmt_tx_wait_all_done(led,100));
    wait_ms(1);
}

void local_init(void) {
#if CONFIG_LX_BUTTON
    gpio_config_t in={.pin_bit_mask=1ULL<<BUTTON,.mode=GPIO_MODE_INPUT,.pull_up_en=GPIO_PULLUP_ENABLE};
    ESP_ERROR_CHECK(gpio_config(&in));
#endif
    rmt_tx_channel_config_t out={.gpio_num=PIXEL,.clk_src=RMT_CLK_SRC_DEFAULT,
        .resolution_hz=10000000,.mem_block_symbols=64,.trans_queue_depth=1};
    rmt_copy_encoder_config_t encoder={};
    ESP_ERROR_CHECK(rmt_new_tx_channel(&out,&led));
    ESP_ERROR_CHECK(rmt_new_copy_encoder(&encoder,&copy));
    ESP_ERROR_CHECK(rmt_enable(led));
    local_light(false);
}
bool local_pressed(void) {
#if CONFIG_LX_BUTTON
    static bool ready;
    if(gpio_get_level(BUTTON)) { ready=true; return false; }
    if(!ready) return false;
    wait_ms(35);
    if(gpio_get_level(BUTTON)) return false;
    ready=false;
    return true;
#else
    return false;
#endif
}

#if CONFIG_LX_PDM
enum { BLOCK=320, BLOCKS=150, DATA_BYTES=BLOCK*BLOCKS*2, TOTAL=44+DATA_BYTES };
static uint8_t *wav;
static lx_record entry;
static uint64_t expires;
static bool meter_ok;
static bool one_shot;

void local_clear(void) {
    if(wav) {
        mbedtls_platform_zeroize(wav,TOTAL);
        free(wav);
        wav=NULL;
        memset(&entry,0,sizeof(entry));
        puts("LX volatile test file cleared");
    }
}
static void put32(uint8_t *p,unsigned n) {
    for(unsigned i=0;i<4;i++) p[i]=(uint8_t)(n>>(8*i));
}
static bool capture(i2s_chan_handle_t channel,bool keep) {
    i2s_pdm_rx_config_t config={
        .clk_cfg=I2S_PDM_RX_CLK_DEFAULT_CONFIG(16000),
        .slot_cfg=I2S_PDM_RX_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_MONO),
        .gpio_cfg={.clk=GPIO_NUM_4,.din=GPIO_NUM_5}
    };
    config.clk_cfg.dn_sample_mode=I2S_PDM_DSR_16S;
    config.slot_cfg.slot_mask=I2S_PDM_SLOT_LEFT;
    if(i2s_channel_init_pdm_rx_mode(channel,&config)!=ESP_OK ||
       i2s_channel_enable(channel)!=ESP_OK) return false;
    int16_t samples[BLOCK];
    unsigned done=0, peak=0, overall=0;
    for(;done<BLOCKS && !gpio_get_level(BUTTON);done++) {
        size_t got=0;
        if(i2s_channel_read(channel,samples,sizeof(samples),&got,200)!=ESP_OK ||
           got!=sizeof(samples)) break;
        if(keep) memcpy(wav+44+done*sizeof(samples),samples,sizeof(samples));
        for(unsigned j=0;j<BLOCK;j++) {
            unsigned magnitude=(unsigned)abs((int)samples[j]);
            if(magnitude>peak) peak=magnitude;
        }
        if(done%10==9) {
            printf("LX level %u / 32768\n",peak);
            if(peak>overall) overall=peak;
            peak=0;
        }
    }
    i2s_channel_disable(channel);
    mbedtls_platform_zeroize(samples,sizeof(samples));
    return done==BLOCKS && overall>0;
}
void local_capture(bool keep) {
    if(keep && !meter_ok) { puts("LX run meter first"); return; }
    if(wav) { puts("LX transfer first or type clear"); return; }
    puts("LX check red LED. With consent hold GPIO6 for 3 seconds. Release cancels.");
    const uint64_t released_by=kit_millis()+2000;
    while(!gpio_get_level(BUTTON) && kit_millis()<released_by) wait_ms(20);
    if(!gpio_get_level(BUTTON)) { puts("LX release button first"); return; }
    local_light(true);
    uint64_t until=kit_millis()+15000;
    while(kit_millis()<until && !local_pressed()) wait_ms(15);
    bool ok=false;
    if(kit_millis()<until) {
        if(keep) wav=heap_caps_calloc(1,TOTAL,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        i2s_chan_handle_t channel=NULL;
        i2s_chan_config_t common=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);
        common.dma_frame_num=BLOCK;
        if((!keep || wav) && i2s_new_channel(&common,NULL,&channel)==ESP_OK) {
            ok=capture(channel,keep);
            i2s_del_channel(channel);
        }
    }
    local_light(false);
    if(!keep) meter_ok=ok;
    if(!ok) { local_clear(); puts("LX cancelled or no signal"); return; }
    if(!keep) { puts("LX meter done, nothing saved"); return; }
    memcpy(wav,"RIFF",4);
    put32(wav+4,TOTAL-8);
    memcpy(wav+8,"WAVEfmt ",8);
    put32(wav+16,16);
    wav[20]=1; wav[22]=1;
    put32(wav+24,16000); put32(wav+28,32000);
    wav[32]=2; wav[34]=16;
    memcpy(wav+36,"data",4); put32(wav+40,DATA_BYTES);
    esp_fill_random(entry.id,sizeof(entry.id));
    entry.bytes=TOTAL;
    entry.revision=1;
    entry.format=LX_FORMAT_WAV;
    strcpy(entry.title,"Button test");
    if(mbedtls_sha256(wav,TOTAL,entry.sha256,0)) {local_clear();return;}
    expires=kit_millis()+300000;
    puts("LX RAM WAV 3 s. Connect with the paired app within 5 minutes.");
}

static lx_result (*base_list)(void *,uint32_t,lx_record *);
static lx_result (*base_read)(void *,const lx_record *,uint32_t,uint8_t *,uint32_t);
static size_t count(void *ctx) { (void)ctx; return wav?2:1; }
static lx_result list(void *ctx,uint32_t i,lx_record *out) {
    if(i==0) return base_list(ctx,0,out);
    if(i!=1 || !wav || kit_millis()>=expires) return LX_STALE;
    *out=entry;
    return LX_OK;
}
static lx_result read_file(void *ctx,const lx_record *file,uint32_t off,uint8_t *p,uint32_t n) {
    if(file->format!=LX_FORMAT_WAV) return base_read(ctx,file,off,p,n);
    if(!wav || memcmp(entry.id,file->id,16) || kit_millis()>=expires) return LX_STALE;
    if(off>TOTAL || n>TOTAL-off) return LX_BAD_RANGE;
    one_shot=true;
    memcpy(p,wav+off,n);
    return LX_OK;
}
static void close_file(void *ctx,const lx_record *file) {
    (void)ctx;
    if(file->format==LX_FORMAT_WAV && one_shot) local_clear();
}
void local_add_file(lx_source *s) {
    if(wav && kit_millis()>=expires) local_clear();
    one_shot=false;
    base_list=s->list; base_read=s->read;
    s->count=count; s->list=list; s->read=read_file; s->close=close_file;
}
void local_expire(void) { if(wav && kit_millis()>=expires) local_clear(); }
#else
void local_expire(void) {}
void local_add_file(lx_source *s) { (void)s; }
void local_clear(void) {}
void local_capture(bool keep) { (void)keep; puts("LX no microphone in this image"); }
#endif
