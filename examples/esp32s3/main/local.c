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
#if CONFIG_LX_PDM || CONFIG_LX_INMP441
#if CONFIG_LX_INMP441
#include "driver/i2s_std.h"
#include "inmp441.h"
#else
#include "driver/i2s_pdm.h"
#endif
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "mbedtls/platform_util.h"
#include "mbedtls/sha256.h"
#include "bootloader_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
static SemaphoreHandle_t gate;
#endif

#if CONFIG_LX_BUTTON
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
#if CONFIG_LX_PDM || CONFIG_LX_INMP441
    gate=xSemaphoreCreateMutex();
    if(!gate) abort();
#endif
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

#else
void local_init(void) {}
bool local_pressed(void) { return false; }
void local_light(bool on) { printf("LX synthetic stream %s\n",on?"on":"off"); }
#endif

#if CONFIG_LX_PDM || CONFIG_LX_INMP441
enum { BLOCK=320, BLOCKS=150, DATA_BYTES=BLOCK*BLOCKS*2, TOTAL=44+DATA_BYTES };
static uint8_t *wav;
static lx_record entry;
static uint64_t expires;
static bool meter_ok;
static bool one_shot;

static void wipe(void) {
    if(wav) {
        mbedtls_platform_zeroize(wav,TOTAL);
        free(wav);
        wav=NULL;
        memset(&entry,0,sizeof(entry));
        puts("LX volatile test file cleared");
    }
}
static void enter(void) { xSemaphoreTake(gate,portMAX_DELAY); }
static void leave(void) { xSemaphoreGive(gate); }
void local_clear(void) { enter();wipe();leave(); }
bool local_busy(void) { enter();bool busy=wav!=NULL;leave();return busy; }
void local_expire(void) { enter();if(wav && kit_millis()>=expires) wipe();leave(); }
static void put32(uint8_t *p,unsigned n) {
    for(unsigned i=0;i<4;i++) p[i]=(uint8_t)(n>>(8*i));
}
bool local_boot_voice(void) {
    if(gpio_get_level(BUTTON)) return false;
    wait_ms(500);
    return !gpio_get_level(BUTTON);
}
static atomic_bool overrun;
static bool dropped(i2s_chan_handle_t channel,i2s_event_data_t *e,void *ctx) {
    overrun=true;
    return false;
}
bool local_audio(bool (*consume)(void *,int16_t *),void *ctx,atomic_bool *stop) {
    i2s_chan_handle_t channel=NULL;
    i2s_chan_config_t common=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);
    common.dma_frame_num=BLOCK;
    common.dma_desc_num=12;
    if(i2s_new_channel(&common,NULL,&channel)!=ESP_OK) return false;
    bool ok=false;
    overrun=false;
    i2s_event_callbacks_t callbacks={.on_recv_q_ovf=dropped};
    if(i2s_channel_register_event_callback(channel,&callbacks,NULL)!=ESP_OK) goto done;
#if CONFIG_LX_INMP441
    // Philips I2S, 64 SCK pulses per frame. L/R is tied low.
    i2s_std_config_t config={
        .clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(16000),
        .slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,I2S_SLOT_MODE_STEREO),
        .gpio_cfg={.mclk=I2S_GPIO_UNUSED,.bclk=GPIO_NUM_4,.ws=GPIO_NUM_7,
                   .dout=I2S_GPIO_UNUSED,.din=GPIO_NUM_5}
    };
    if(i2s_channel_init_std_mode(channel,&config)!=ESP_OK ||
       i2s_channel_enable(channel)!=ESP_OK) goto done;
    uint32_t slots[2*BLOCK];
    unsigned warmup=15; // 300 ms at 16 kHz covers the initial 2^18 clocks.
#else
    i2s_pdm_rx_config_t config={
        .clk_cfg=I2S_PDM_RX_CLK_DEFAULT_CONFIG(16000),
        .slot_cfg=I2S_PDM_RX_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_MONO),
        .gpio_cfg={.clk=GPIO_NUM_4,.din=GPIO_NUM_5}
    };
    config.clk_cfg.dn_sample_mode=I2S_PDM_DSR_16S;
    config.slot_cfg.slot_mask=I2S_PDM_SLOT_LEFT;
    if(i2s_channel_init_pdm_rx_mode(channel,&config)!=ESP_OK ||
       i2s_channel_enable(channel)!=ESP_OK) goto done;
#endif
    int16_t samples[BLOCK];
    while(!*stop && !overrun) {
        size_t got=0;
#if CONFIG_LX_INMP441
        if(i2s_channel_read(channel,slots,sizeof(slots),&got,300)!=ESP_OK || got!=sizeof(slots)) break;
        if(warmup) { warmup--;continue; }
        lx_inmp441_left(slots,samples,BLOCK);
#else
        if(i2s_channel_read(channel,samples,sizeof(samples),&got,300)!=ESP_OK || got!=sizeof(samples)) break;
#endif
        if(!consume(ctx,samples)) goto disable;
    }
    ok=*stop && !overrun;
disable:
    i2s_channel_disable(channel);
    mbedtls_platform_zeroize(samples,sizeof samples);
done:
    i2s_del_channel(channel);
    return ok;
}
static bool capture(i2s_chan_handle_t channel,bool keep) {
#if CONFIG_LX_INMP441
    // Philips I2S, 64 SCK pulses per frame. L/R is tied low.
    i2s_std_config_t config={
        .clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(16000),
        .slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,I2S_SLOT_MODE_STEREO),
        .gpio_cfg={.mclk=I2S_GPIO_UNUSED,.bclk=GPIO_NUM_4,.ws=GPIO_NUM_7,
                   .dout=I2S_GPIO_UNUSED,.din=GPIO_NUM_5}
    };
    if(i2s_channel_init_std_mode(channel,&config)!=ESP_OK ||
       i2s_channel_enable(channel)!=ESP_OK) return false;
    uint32_t slots[2*BLOCK];
    unsigned warmup=15; // 300 ms at 16 kHz covers the initial 2^18 clocks.
#else
    i2s_pdm_rx_config_t config={
        .clk_cfg=I2S_PDM_RX_CLK_DEFAULT_CONFIG(16000),
        .slot_cfg=I2S_PDM_RX_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_MONO),
        .gpio_cfg={.clk=GPIO_NUM_4,.din=GPIO_NUM_5}
    };
    config.clk_cfg.dn_sample_mode=I2S_PDM_DSR_16S;
    config.slot_cfg.slot_mask=I2S_PDM_SLOT_LEFT;
    if(i2s_channel_init_pdm_rx_mode(channel,&config)!=ESP_OK ||
       i2s_channel_enable(channel)!=ESP_OK) return false;
#endif
    int16_t samples[BLOCK];
    unsigned done=0, peak=0, overall=0;
    while(done<BLOCKS && !gpio_get_level(BUTTON)) {
        size_t got=0;
#if CONFIG_LX_INMP441
        if(i2s_channel_read(channel,slots,sizeof(slots),&got,200)!=ESP_OK ||
           got!=sizeof(slots) || gpio_get_level(BUTTON)) break;
        if(warmup) { warmup--; continue; }
        lx_inmp441_left(slots,samples,BLOCK);
#else
        if(i2s_channel_read(channel,samples,sizeof(samples),&got,200)!=ESP_OK ||
           got!=sizeof(samples) || gpio_get_level(BUTTON)) break;
#endif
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
        done++;
    }
    i2s_channel_disable(channel);
#if CONFIG_LX_INMP441
    mbedtls_platform_zeroize(slots,sizeof(slots));
#endif
    mbedtls_platform_zeroize(samples,sizeof(samples));
    return done==BLOCKS && overall>0;
}
void local_capture(bool keep) {
    if(keep && !meter_ok) { puts("LX run meter first"); return; }
    if(wav) { puts("LX transfer first or type clear"); return; }
    puts("LX check red LED. With consent hold GPIO6 until the light goes out. Release cancels.");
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
    // The radio and I2S channel have both stopped.
    bootloader_random_enable();
    esp_fill_random(entry.id,sizeof(entry.id));
    bootloader_random_disable();
    entry.flags=LX_R_TIME_UNCERTAIN;
    one_shot=false;
    entry.bytes=TOTAL;
    entry.revision=1;
    entry.format=LX_FORMAT_WAV;
    strcpy(entry.title,"Button test");
    if(mbedtls_sha256(wav,TOTAL,entry.sha256,0)) {local_clear();return;}
    expires=kit_millis()+300000;
    puts("LX RAM WAV 3 s. Connect with the paired app within 5 minutes.");
}

static lx_result (*base_snapshot)(void *,lx_snapshot *);
static lx_result (*base_list)(void *,uint64_t,lx_record *);
static lx_result (*base_read)(void *,const lx_record *,uint64_t,uint8_t *,uint32_t);

static lx_result snapshot(void *ctx,lx_snapshot *out) {
    lx_result rc=base_snapshot(ctx,out);
    if(rc) return rc;
    enter();
    if(wav && kit_millis()<expires) {
        out->count=2;
        out->max_object=TOTAL;
        uint64_t stamp=0;
        memcpy(&stamp,entry.id,8);
        out->generation=(stamp&LX_MAX_INTEGER)|2;
    }
    leave();
    return LX_OK;
}
static lx_result list(void *ctx,uint64_t i,lx_record *out) {
    if(!i) return base_list(ctx,0,out);
    enter();
    bool ok=i==1 && wav && kit_millis()<expires;
    if(ok) *out=entry;
    leave();
    return ok?LX_OK:LX_STALE;
}
static lx_result read_file(void *ctx,const lx_record *file,uint64_t off,uint8_t *p,uint32_t n) {
    if(file->format!=LX_FORMAT_WAV) return base_read(ctx,file,off,p,n);
    if(off>=TOTAL || !n || n>TOTAL-off) return LX_RANGE;
    enter();
    bool ok=wav && !memcmp(entry.id,file->id,16) && kit_millis()<expires;
    if(ok) {
        memcpy(p,wav+off,n);
        one_shot=true;
    }
    leave();
    return ok?LX_OK:LX_STALE;
}
static void close_file(void *ctx,const lx_record *file) {
    (void)ctx;
    enter();
    if(file->format==LX_FORMAT_WAV && one_shot) wipe();
    leave();
}
void local_add_file(lx_source *s) {
    base_snapshot=s->snapshot;base_list=s->list;base_read=s->read;
    s->snapshot=snapshot;s->list=list;s->read=read_file;s->close=close_file;
}
#else
bool local_busy(void) { return false; }
void local_expire(void) {}
void local_add_file(lx_source *s) { (void)s; }
void local_clear(void) {}
void local_capture(bool keep) { (void)keep; puts("LX no microphone in this image"); }
#endif
