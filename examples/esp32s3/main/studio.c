// SPDX-License-Identifier: Apache-2.0
// ESP32-S3-DevKitC-1 v1.1. The physical switch owns the mic, never BLE.
#include "starter.h"
#include "lx_live.h"
#include "ogg_opus.h"
#include "driver/spi_master.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "esp_random.h"
#include "bootloader_random.h"
#include "esp_heap_caps.h"
#include "mbedtls/sha256.h"
#include "encoder/impl/esp_opus_enc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <inttypes.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

#define DIR "/card/LXVOICE"
#define CAPS (LX_CAP_RECORD_READ|LX_CAP_AUDIO_LIVE|LX_CAP_STATE_READ)
#define FRAMES (8u*3600*50)
static SemaphoreHandle_t mutex;
static lx_live live;
static lx_card_report card;
static bool on_card, initialized;
// Never grant a bench peer or a stream-only peer access to stored files.
const char *studio_store(void) {
    return !initialized?"lx_open2":(on_card?"lx_voice":"lx_stream");
}
static atomic_bool busy, stop;
static uint64_t change=1;
static lx_descriptor descriptor={.model="LX Voice",.board="S3 SD",
    .firmware="0.6.0",.enrollment=LX_ENROLL_USB,.controllers=1};
static void lock(void) { xSemaphoreTake(mutex,portMAX_DELAY); }
static void unlock(void) { xSemaphoreGive(mutex); }
static lx_result snapshot(void *p,lx_snapshot *out) {
    lock();
    *out=(lx_snapshot){.generation=card.count+1,.count=card.count,.max_object=512u<<20};
    memcpy(out->medium,card.medium,16);
    unlock();
    return LX_OK;
}
static lx_result state(void *p,lx_state *out) {
    lock();
    *out=(lx_state){.flags=(live.local?LX_F_RECORDING:0)|(!on_card?LX_F_NO_CARD:0),
        .capacity=card.capacity,.free_bytes=card.free_bytes,.percent=101};
    unlock();
    return LX_OK;
}
static lx_result catalog(void *p,lx_card_report *out) {
    lock(); *out=card; unlock(); return LX_OK;
}
static lx_result activity(void *p,lx_activity *a) {
    lock();
    *a=(lx_activity){.change=change,.available=CAPS,.flags=(!on_card?LX_F_NO_CARD:0)};
    if(live.local && !live.ended) {
        a->flags|=LX_F_RECORDING;
        a->frames=live.next;
        memcpy(a->capture,live.id,16);
    }
    unlock();
    return LX_OK;
}
static lx_result follow(void *p,uint8_t id[16],uint64_t *first) {
    lock(); lx_result r=live.local?lx_live_start(&live,id,first):LX_BUSY; unlock(); return r;
}
static lx_result pull(void *p,lx_audio *a) {
    lock();
    bool draining=live.ended;
    lx_result r=lx_live_pull(&live,a);
    if(draining && !r && a->last) ++change;
    unlock();
    return r;
}
static void unfollow(void *p) { lock(); lx_live_stop(&live); unlock(); }

// Only publish finalized Ogg files. A power loss can leave an orphan, never
// reuse it. A row names an opaque file within this directory, not a path.
typedef struct {
    uint8_t medium[16], id[16], capture[16], sha[32];
    uint32_t frames, bytes, number;
} row;
static void audio_path(char *path,const uint8_t *id) {
    snprintf(path,48,DIR "/%02X%02X%02X%02X.OGG",id[0],id[1],id[2],id[3]);
}
static void index_path(char *path,unsigned n,const char *ext) {
    snprintf(path,48,DIR "/%08u.%s",n,ext);
}
static FILE *create(const char *name) {
    int fd=open(name,O_CREAT|O_EXCL|O_WRONLY,0600);
    if(fd<0) return NULL;
    FILE *f=fdopen(fd,"wb");
    if(!f) close(fd);
    return f;
}
static bool finish(FILE *f) {
    bool ok=!fflush(f) && !fsync(fileno(f));
    return fclose(f)==0 && ok;
}
static bool save(const char *path,const void *data,size_t n) {
    FILE *f=create(path);
    if(!f) return false;
    bool ok=fwrite(data,1,n,f)==n;
    return finish(f) && ok;
}
static bool load(const char *path,void *data,size_t n) {
    FILE *f=fopen(path,"rb");
    if(!f) return false;
    bool ok=fread(data,1,n,f)==n && fgetc(f)==EOF && !ferror(f);
    return !fclose(f) && ok;
}
static bool read_row(unsigned n,row *r) {
    char path[48]; struct stat buf;
    index_path(path,n,"IDX");
    if(!load(path,r,sizeof(*r)) || r->number!=n || !r->bytes || r->bytes>(512u<<20) ||
       !r->frames || r->frames>FRAMES || memcmp(r->medium,card.medium,16)) return false;
    audio_path(path,r->id);
    return !stat(path,&buf) && buf.st_size==r->bytes;
}
static lx_result list(void *p,uint64_t at,lx_record *rec) {
    lock(); bool valid=at<card.count; unlock();
    if(!valid || busy) return LX_BUSY;
    row r;
    if(!read_row((unsigned)at+1,&r)) return LX_IO;
    *rec=(lx_record){.revision=1,.format=LX_FORMAT_OGG,.frames=r.frames,
                     .bytes=r.bytes,.flags=LX_R_TIME_UNCERTAIN};
    memcpy(rec->id,r.id,16); memcpy(rec->capture,r.capture,16); memcpy(rec->sha256,r.sha,32);
    snprintf(rec->title,sizeof(rec->title),"badge_%09u.opus",(unsigned)r.number);
    return LX_OK;
}
static lx_result read_audio(void *p,const lx_record *r,uint64_t at,uint8_t *buf,uint32_t len) {
    if(busy) return LX_BUSY;
    if(at>=r->bytes || len>r->bytes-at) return LX_RANGE;
    char path[48]; audio_path(path,r->id);
    FILE *f=fopen(path,"rb");
    if(!f) return LX_IO;
    bool ok=!fseek(f,(long)at,SEEK_SET) && fread(buf,1,len,f)==len;
    return !fclose(f) && ok?LX_OK:LX_IO;
}
static bool space(void) {
    uint64_t total,free_bytes;
    if(esp_vfs_fat_info("/card",&total,&free_bytes)!=ESP_OK) return false;
    lock();card.capacity=total;card.free_bytes=free_bytes;unlock();
    return free_bytes>16*1024*1024;
}
static bool mount_card(void) {
    sdmmc_host_t host=SDSPI_HOST_DEFAULT();
    host.max_freq_khz=10000;
    spi_bus_config_t bus={.mosi_io_num=11,.miso_io_num=13,.sclk_io_num=12,
        .quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=4096};
    sdspi_device_config_t dev=SDSPI_DEVICE_CONFIG_DEFAULT();
    dev.host_id=host.slot;dev.gpio_cs=10;
    esp_vfs_fat_sdmmc_mount_config_t cfg={.max_files=5,.format_if_mount_failed=false};
    sdmmc_card_t *sd;
    if(spi_bus_initialize(host.slot,&bus,SPI_DMA_CH_AUTO)!=ESP_OK ||
       esp_vfs_fat_sdspi_mount("/card",&host,&dev,&cfg,&sd)!=ESP_OK) return false;
    if(!mkdir(DIR,0700)) {
        esp_fill_random(card.medium,16);
        if(!save(DIR "/VOLUME.ID",card.medium,16)) return false;
    } else if(errno!=EEXIST || !load(DIR "/VOLUME.ID",card.medium,16)) return false;
    for(unsigned n=1;n<=99999999;n++) {
        char path[48]; row r; struct stat st;
        index_path(path,n,"IDX");
        if(stat(path,&st)) {
            if(errno!=ENOENT) return false;
            break;
        }
        if(!read_row(n,&r)) return false;
        card.count=card.newest=n; card.recordings+=r.bytes;
        if(!(n%32)) wait_ms(1);
    }
    return space() && card.recordings<=card.capacity;
}

typedef struct {
    ogg_opus_t ogg;
    mbedtls_sha256_context hash;
    FILE *file;
    void *encoder;
    row r;
} writer;
static int emit(void *ctx,const void *data,size_t len) {
    writer *w=ctx;
    if(fwrite(data,1,len,w->file)!=len || mbedtls_sha256_update(&w->hash,data,len)) return -1;
    w->r.bytes+=len;
    return 0;
}
static bool begin(writer *w) {
    memset(&w->r,0,sizeof(w->r));
    esp_fill_random(w->r.id,16);
    if(esp_opus_enc_reset(w->encoder)!=ESP_AUDIO_ERR_OK) return false;
    if(on_card) {
        if(!space() || card.count>=99999999) return false;
        w->r.number=card.count+1;
        memcpy(w->r.medium,card.medium,16);
        char path[48]; audio_path(path,w->r.id);
        w->file=create(path);
        if(!w->file || mbedtls_sha256_starts(&w->hash,0) ||
           ogg_opus_begin(&w->ogg,emit,w,esp_random(),312,16000,50)) return false;
    }
    lock();
    bool ok=lx_live_begin(&live,w->r.capture);
    if(ok) {
        card.state=LX_CARD_RECORDING;card.current=w->r.number;
        ++change;
    }
    unlock();
    return ok;
}
static bool encode(writer *w,int16_t *samples,bool last) {
    uint8_t packet[1500];
    esp_audio_enc_in_frame_t in={.buffer=(uint8_t *)samples,.len=640};
    esp_audio_enc_out_frame_t out={.buffer=packet,.len=sizeof(packet)};
    if(esp_opus_enc_process(w->encoder,&in,&out)!=ESP_AUDIO_ERR_OK ||
       !out.encoded_bytes || out.encoded_bytes>LX_MAX_PACKET) return false;
    if(last) return !on_card || !ogg_opus_last(&w->ogg,packet,out.encoded_bytes,648);
    lock(); (void)lx_live_packet(&live,w->r.frames,packet,out.encoded_bytes); unlock();
    w->r.frames++;
    if(!on_card) return true;
    if(ogg_opus_write(&w->ogg,packet,out.encoded_bytes)) return false;
    return w->r.frames%250 || (!fflush(w->file) && !fsync(fileno(w->file)) && space());
}
static bool seal(writer *w) {
    if(!w->r.frames) return false;
    if(!on_card) return true;
    int16_t silence[320]={0};
    if(!encode(w,silence,true) || mbedtls_sha256_finish(&w->hash,w->r.sha)) return false;
    bool ok=finish(w->file); w->file=NULL;
    if(!ok) return false;
    char path[48],tmp[48];
    index_path(path,w->r.number,"IDX");
    snprintf(tmp,sizeof tmp,DIR "/%02X%02X%02X%02X.NEW",
             w->r.id[0],w->r.id[1],w->r.id[2],w->r.id[3]);
    struct stat st;
    if(!stat(path,&st) || errno!=ENOENT || !save(tmp,&w->r,sizeof(w->r)) || rename(tmp,path)) return false;
    lock();
    card.newest=w->r.number; card.count++;card.recordings+=w->r.bytes;
    unlock();
    return true;
}
static void end_stream(bool ok) {
    uint8_t next[16];esp_fill_random(next,sizeof next);
    lock();
    if(live.local) lx_live_end(&live,next);
    card.current=0;
    card.state=on_card?(ok?LX_CARD_READY:LX_CARD_FAULT):LX_CARD_MISSING;
    ++change;
    unlock();
}
static bool consume(void *ctx,int16_t *block) {
    writer *w=ctx;
    if(w->r.frames==FRAMES) {
        bool ok=seal(w); end_stream(ok);
        if(!ok || !begin(w)) return false;
    }
    return encode(w,block,false);
}
static void work(void *unused) {
    writer *w=heap_caps_calloc(1,sizeof(writer),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    esp_opus_enc_config_t c=ESP_OPUS_ENC_CONFIG_DEFAULT();
    c.sample_rate=16000;c.channel=ESP_AUDIO_MONO;c.bits_per_sample=ESP_AUDIO_BIT16;
    c.frame_duration=ESP_OPUS_ENC_FRAME_DURATION_20_MS;c.application_mode=ESP_OPUS_ENC_APPLICATION_VOIP;
    c.bitrate=24000;c.complexity=3;c.enable_dtx=false;c.enable_fec=false;c.enable_vbr=false;
    bool ok=false;
    if(w) {
        mbedtls_sha256_init(&w->hash);
        if(esp_opus_enc_open(&c,sizeof c,&w->encoder)==ESP_AUDIO_ERR_OK) {
            int input=0,output=0;
            ok=esp_opus_enc_get_frame_size(w->encoder,&input,&output)==ESP_AUDIO_ERR_OK &&
                input==640 && output>0 && output<=1500 && begin(w) && local_audio(consume,w,&stop) && seal(w);
            esp_opus_enc_close(w->encoder);
        }
        if(w->file) fclose(w->file);
        mbedtls_sha256_free(&w->hash);
        free(w);
    }
    end_stream(ok);
    local_light(false);
    puts(ok?(on_card?"LX saved":"LX stream ended, no local file"):"LX stopped early. Check card and input. No final file for this segment.");
    busy=false;
    vTaskDelete(NULL);
}
void studio_toggle(void) {
    if(busy) { stop=true;return; }
    stop=false;busy=true;
    local_light(true);
    if(xTaskCreatePinnedToCore(work,"voice",32768,NULL,5,NULL,1)!=pdPASS) {
        busy=false;local_light(false);puts("LX insufficient memory");
    } else puts("LX recording requested. Press again to stop.");
}
bool studio_busy(void) { return busy; }
static bool setup(lx_source *src,bool disk) {
    mutex=xSemaphoreCreateMutex();
    lx_frame *slots=heap_caps_calloc(128,sizeof(lx_frame),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    uint8_t id[16];esp_fill_random(id,sizeof id);
    if(!mutex || !lx_live_init(&live,slots,128,id)) return false;
    on_card=disk;
    if(!disk) descriptor.board="S3 Stream";
    if(on_card && !mount_card()) return false;
    card.layout=LX_RECORDER;card.state=on_card?LX_CARD_READY:LX_CARD_MISSING;
    *src=(lx_source){.name=disk?"LX Voice SD":"LX Voice Stream",.caps=CAPS,.descriptor=&descriptor,
        .snapshot=snapshot,.list=list,.read=read_audio,.state=state,.catalog=catalog,.activity=activity,
        .start=follow,.pull=pull,.stop=unfollow};
    return true;
}

bool studio_init(lx_source *src,bool disk) {
    // Both the radio and I2S are off during initial setup.
    bootloader_random_enable();
    bool ok=setup(src,disk);
    bootloader_random_disable();
    initialized=ok;
    return ok;
}
