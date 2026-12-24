// SPDX-License-Identifier: Apache-2.0
// USB-UART is the trusted local console on this development board. No network
// command opens pairing, starts capture or approves a media request.
#include "sdkconfig.h"
#include "starter.h"
#include "kit_runtime.h"
#ifdef LX_CUSTOM_PROVIDER
#include "factory.h"
lx_source lx_file_source(const char *name);
#if !CONFIG_LX_FILES || CONFIG_LX_PDM || CONFIG_LX_LIVE
#error "The custom file example requires the base or button profile."
#endif
#else
#define LX_FACTORY_NAME CONFIG_LX_DEMO_NAME
#endif
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "driver/uart.h"
#include "esp_timer.h"
#include "bootloader_random.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "mbedtls/sha256.h"

#if !CONFIG_LX_FILES && !CONFIG_LX_LIVE
#error "Select a file or live example"
#endif

static lx_identity board;
static uint8_t device_pin[32], grant[32];
static nvs_handle_t prefs;
static SemaphoreHandle_t lock;
static uint64_t window;
static bool registered, allowed, denied, sampling;
static enum {NONE,ENROLL,PLAY} pending;
static char label[LX_NAME_BYTES+1]=LX_FACTORY_NAME;
static void enter(void) { xSemaphoreTake(lock,portMAX_DELAY); }
static void leave(void) { xSemaphoreGive(lock); }
uint64_t kit_millis(void) { return (uint64_t)esp_timer_get_time()/1000; }
void wait_ms(unsigned ms) { vTaskDelay(pdMS_TO_TICKS(ms)+1); }

static void show(const char *who,const uint8_t *pin) {
    char hex[65];
    for(unsigned i=0;i<32;i++) snprintf(hex+2*i,3,"%02x",pin[i]);
    printf("LX %s %s\n",who,hex);
}
static void init_identity(void) {
    // Never auto-erase an unrecognized store. Never replace an unreadable key.
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(nvs_open("lx_starter",NVS_READWRITE,&prefs));
    size_t n=sizeof(grant);
    esp_err_t err=nvs_get_blob(prefs,"client",grant,&n);
    if(err!=ESP_ERR_NVS_NOT_FOUND) {
        ESP_ERROR_CHECK(err);
        if(n!=sizeof(grant)) abort();
        registered=true;
    }
    n=sizeof(board);
    err=nvs_get_blob(prefs,"leaf",&board,&n);
    if(err==ESP_ERR_NVS_NOT_FOUND && !registered) {
        if(lx_make_identity(&board)) abort();
        ESP_ERROR_CHECK(nvs_set_blob(prefs,"leaf",&board,sizeof(board)));
        ESP_ERROR_CHECK(nvs_commit(prefs));
    } else {
        ESP_ERROR_CHECK(err);
        if(n!=sizeof(board) || !board.cert_size || board.cert_size>sizeof(board.cert)) abort();
    }
    if(mbedtls_sha256(board.cert,board.cert_size,device_pin,0)) abort();
    n=sizeof(label);
    err=nvs_get_str(prefs,"label",label,&n);
    if(err!=ESP_ERR_NVS_NOT_FOUND) ESP_ERROR_CHECK(err);
}

static bool known(const uint8_t *phone) {
    return registered && !memcmp(phone,grant,32);
}
static bool candidate(void *arg,const uint8_t *phone) {
    (void)arg;
    enter();
    bool pairable=!registered && kit_millis()<window;
    bool ok=!sampling && (known(phone) || pairable);
    if(ok && pairable) {
        show("board",device_pin);
        show("phone",phone);
        puts("LX compare BOTH fingerprints on the phone. Accept there first.");
    }
    leave();
    return ok;
}
static bool approved(int type) {
    // Entered with the mutex. No stale button press can approve a later request.
    allowed=denied=false;
    pending=type;
    const uint64_t until=kit_millis()+50000;
    while(!allowed && !denied && radio_active() && kit_millis()<until && (type!=ENROLL || kit_millis()<window)) {
        leave();
        wait_ms(50);
        enter();
    }
    pending=NONE;
    return allowed && !denied && radio_active() && kit_millis()<until && (type!=ENROLL || kit_millis()<window);
}
static bool approve(void *arg,const uint8_t *device,const uint8_t *phone) {
    (void)arg;
    enter();
    bool ok=known(phone) && !sampling;
    if(!registered && !sampling && kit_millis()<window && !memcmp(device,device_pin,32)) {
        show("board",device);
        show("phone",phone);
        puts("LX if both match type yes now. Type no to decline.");
        if(approved(ENROLL) && !registered && nvs_set_blob(prefs,"client",phone,32)==ESP_OK &&
           nvs_commit(prefs)==ESP_OK) {
            memcpy(grant,phone,32);
            registered=ok=true;
            puts("LX paired");
        }
        window=0;
    }
    leave();
    return ok;
}
static bool active(void *arg,const uint8_t *phone) {
    (void)arg;
    enter();
    bool ok=radio_active() && !sampling && known(phone);
    leave();
    return ok;
}
#ifndef LX_CUSTOM_PROVIDER
static bool confirm_live(void) {
    enter();
    puts("LX live synthetic tone for 10 seconds. Type yes or no.");
    bool ok=registered && approved(PLAY);
    leave();
    return ok;
}

#endif

static lx_result revoke(void *arg) {
    (void)arg;
    enter();
    pending=NONE;
    denied=true;
    window=0;
    lx_result res=LX_OK;
    if(registered && (nvs_erase_key(prefs,"client")!=ESP_OK || nvs_commit(prefs)!=ESP_OK)) res=LX_IO;
    if(res==LX_OK) {
        memset(grant,0,sizeof(grant));
        registered=false;
        puts("LX pairing removed");
    }
    leave();
    return res;
}
void serve(int (*receive)(void *,uint8_t *,size_t), int (*send)(void *,const uint8_t *,size_t)) {
#ifndef LX_CUSTOM_PROVIDER
    uint8_t caps=0;
#if CONFIG_LX_FILES
    caps|=LX_CAP_FILES;
#endif
#if CONFIG_LX_LIVE
    caps|=LX_CAP_LIVE;
#endif
    lx_tone t={.millis=kit_millis,.wait_ms=wait_ms,.confirm_live=confirm_live,.indicator=local_light};
#endif
    enter();
    if(sampling) { leave(); return; }
#ifdef LX_CUSTOM_PROVIDER
    lx_source source=lx_file_source(label);
    if(source.caps!=LX_CAP_FILES) { leave(); return; }
#else
    lx_source source=lx_tone_source(&t,label,caps);
#endif
    local_add_file(&source);
    leave();
    source.revoke=revoke;
    lx_io io={.rx=receive,.tx=send,.candidate=candidate,.approve=approve,.active=active};
    uint64_t started=kit_millis();
    int result=lx_serve(&board,&source,&io);
    enter();
    if(!registered) local_clear();
    else local_expire();
    printf("LX session result=%d elapsed_ms=%u\n",result,(unsigned)(kit_millis()-started));
    leave();
}

static void command(const char *line,bool button) {
    enter();
    if(button) printf("LX GPIO6 pressed\n");
    if(button) line=pending!=NONE?"yes":"pair";
    if(!strcmp(line,"yes")) {
        if(pending!=NONE) allowed=true;
        else puts("LX no pending request");
    } else if(!strcmp(line,"no")) {
        denied=true; window=0;
        radio_drop();
        puts("LX cancelled");
    } else if(!strcmp(line,"pair")) {
        if(registered) puts("LX already paired. Use forget locally to switch.");
        else if(radio_connected()) puts("LX disconnect first");
        else {
            window=kit_millis()+90000;
            show("board",device_pin);
            puts("LX pairing window open for 90 seconds");
        }
    } else if(!strcmp(line,"forget")) {
        denied=true;
        radio_drop();
        leave();
        if(revoke(NULL)!=LX_OK) puts("LX could not persist revocation");
        enter();
        if(!radio_serving()) local_clear();
    } else if(!strcmp(line,"status")) {
        show("board",device_pin);
        printf("LX name=%s paired=%d window=%d connected=%d\n",label,registered,kit_millis()<window,radio_connected());
    } else if(!strncmp(line,"name ",5)) {
        const char *s=line+5;
        if(!lx_valid_name(s) || radio_serving() || radio_connected())
            puts("LX disconnect, then use 1-64 UTF-8 bytes");
        else if(nvs_set_str(prefs,"label",s)==ESP_OK && nvs_commit(prefs)==ESP_OK) {
            strcpy(label,s);
            puts("LX name saved");
        }
    } else if(!strcmp(line,"meter") || !strcmp(line,"record")) {
        bool keep=!strcmp(line,"record");
        if(radio_connected() || radio_serving() || (keep && !registered)) {
            puts("LX pair first, then disconnect before capture");
        } else {
            sampling=true;
            leave();
            local_capture(keep);
            enter();
            sampling=false;
        }
    } else if(!strcmp(line,"clear") && !radio_serving()) {
        local_clear();
    } else puts("LX status | name My Device | pair | yes | no | forget | meter | record | clear");
    leave();
}
void lx_starter_setup(void) {
    lock=xSemaphoreCreateMutex();
    if(!lock) abort();
    bootloader_random_enable();
    init_identity();
    bootloader_random_disable();
    local_init();
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0,512,0,0,NULL,0));
    radio_init();
    command("status",false);
    puts("LX enter pair, then connect in the app. Help = ?");
}

void lx_starter_loop(void) {
    static char line[80];
    static size_t n;
    static bool overflow;
    enter();
    if(!radio_serving()) local_expire();
    leave();
    radio_tick();
    if(local_pressed()) command("",true);
    uint8_t c;
    if(uart_read_bytes(UART_NUM_0,&c,1,pdMS_TO_TICKS(30))!=1) return;
    if(c=='\r' || c=='\n') {
        if(n && !overflow) {
            line[n]=0;
            command(line,false);
        }
        n=0; overflow=false;
    } else if(c==8 || c==127) {
        if(n) {
            --n;
            while(n && (((unsigned char)line[n]&0xc0)==0x80)) --n;
        }
    } else if(n<sizeof(line)-1 && c>=32 && c!=127) line[n++]=(char)c;
    else overflow=true;
}

#ifndef LX_ARDUINO_HOST
void app_main(void) {
    lx_starter_setup();
    for(;;) lx_starter_loop();
}
#endif
