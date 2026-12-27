// SPDX-License-Identifier: Apache-2.0
// One trusted local console. The radio supplies authentication to the source.
#include "starter.h"
#include "kit_runtime.h"
#include "nvs_flash.h"
#include "esp_timer.h"
#include <stdatomic.h>
#include <string.h>
#include <stdio.h>
#include "lx_console.h"
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#ifdef LX_CUSTOM_PROVIDER
#include "factory.h"
extern lx_source lx_file_source(const char *);
#else
static lx_tone tone;
#endif

static lx_source src;
static bool running,shown;
#if CONFIG_LX_INMP441 || CONFIG_LX_PDM
static bool studio;
#endif
static lx_panel_state seen;
static atomic_uint live_until;
static bool failed;

uint64_t kit_millis(void) { return (uint64_t)esp_timer_get_time()/1000; }
void wait_ms(unsigned ms) { vTaskDelay(pdMS_TO_TICKS(ms)+1); }

#if CONFIG_LX_LIVE
static bool allow_tone(void) {
    uint32_t until=atomic_exchange(&live_until,0);
    return until && (int32_t)(until-(uint32_t)kit_millis())>0;
}
#endif
static void hex(char out[65],const uint8_t in[32]) {
    for(int i=0;i<32;i++) snprintf(out+2*i,3,"%02x",in[i]);
}

static unsigned controllers(void) {
    unsigned n=0;
    for(unsigned i=0;i<LX_MAX_CONTROLLERS;i++) {
        uint8_t pin[32];
        uint32_t rights=0;
        if(lx_link_slot(i,pin,&rights) && (rights&LX_CAP_RECORD_READ)) n++;
    }
    return n;
}

static bool start(void) {
    shown=false;
    live_until=0;
    running=lx_link_begin(&src);
    if(!running) {failed=true;puts("LX unavailable. Keep storage. Inspect locally.");}
    return running;
}
static bool pause_link(void) {
    running=false;
    shown=false;
    live_until=0;
    if(lx_link_shutdown()) return true;
    failed=true;
    puts("LX shutdown failed. No further commands.");
    return false;
}

static void help(void) {
    puts("LX Device Kit | status | pair | pins | match | reject | controllers | forget <full phone pin> | pause | start");
#if CONFIG_LX_LIVE
    puts("LX tone = offer the synthetic live signal once, for 30 seconds");
#endif
#if CONFIG_LX_PDM || CONFIG_LX_INMP441
    if(studio) { puts("LX Voice | press GPIO6 to start/stop | reboot to return to bench");return; }
    else puts("LX studio (microSD) | stream (live only, no card) | hold GPIO6 at boot for studio");
    puts("LX meter | capture | clear (one authorized phone, hold the button, check the red light)");
#endif
#if CONFIG_LX_USB_EXERCISE
    puts("LX RAM only. Use test identities. Grants expire on pause or reset.");
#endif
}

static void operate(const char *line) {
    if(failed) return;
    if(!strcmp(line,"help")) { help();return; }
#if CONFIG_LX_INMP441 || CONFIG_LX_PDM
    if(studio && studio_busy() && strcmp(line,"status")) {puts("LX stop with GPIO6 first");return;}
#endif
    if(!running) {
        if(!strcmp(line,"start")) (void)start();
        else puts("LX paused");
        return;
    }
    lx_panel_state p;
    lx_link_panel(&p);
    if(!strcmp(line,"status")) {
        printf("LX Device Kit mode=%u caps=%lu controllers=%u serving=%u\n",
            (unsigned)p.mode,(unsigned long)src.caps,controllers(),lx_link_serving());
    } else if(!strcmp(line,"pair")) {
#if CONFIG_LX_INMP441 || CONFIG_LX_PDM
        if(studio && controllers()) { puts("LX Voice has an owner");return; }
        if(studio) puts("LX approval allows this phone to read recordings and follow live audio.");
#endif
        shown=false;
        puts(!local_busy() && lx_link_open(src.caps)?"LX pair 120s":"LX busy");
    } else if(!strcmp(line,"pins")) {
        shown=false;
        if(p.mode==LX_SHOW_PINS || p.mode==LX_CONFIRM) {
            char a[65],b[65];
            hex(a,p.device);hex(b,p.phone);
            printf("LX device %s\nLX phone %s\nLX compare BOTH pins. Confirm on phone first.\n",a,b);
            seen=p;shown=true;
        } else puts("LX no new controller");
    } else if(!strcmp(line,"match")) {
        if(shown && p.mode==LX_CONFIRM && !memcmp(p.device,seen.device,32) &&
           !memcmp(p.phone,seen.phone,32) && p.offered==src.caps) {
            lx_link_decide(true);puts("LX confirmation sent");
        } else puts("LX check pins and confirm on phone first");
        shown=false;
    } else if(!strcmp(line,"reject")) {
        lx_link_reject();shown=false;live_until=0;
        puts("LX closed");
    } else if(!strcmp(line,"controllers") || !strncmp(line,"forget ",7)) {
        bool list=line[0]=='c',found=false;
        for(unsigned i=0;i<LX_MAX_CONTROLLERS;i++) {
            uint8_t pin[32];uint32_t rights;
            if(!lx_link_slot(i,pin,&rights)) continue;
            char label[65];hex(label,pin);
            if(list) printf("LX phone %s rights=%lu\n",label,(unsigned long)rights);
            else if(!strcmp(line+7,label)) {
                found=lx_link_forget(pin);
                local_clear();live_until=0;
            }
        }
        if(!list) puts(found?"LX removed":"LX unchanged");
    } else if(!strcmp(line,"pause")) {
        if(pause_link()) { local_clear();puts("LX paused"); }
#if CONFIG_LX_LIVE
    } else if(!strcmp(line,"tone")) {
        if(p.mode!=LX_CONNECTED || !lx_link_permitted(LX_CAP_AUDIO_LIVE)) puts("LX connect first");
        else { live_until=(uint32_t)kit_millis()+30000u;puts("LX tone ready"); }
#endif
#if CONFIG_LX_PDM || CONFIG_LX_INMP441
    } else if(!strcmp(line,"studio") || !strcmp(line,"stream")) {
        if(studio || p.mode!=LX_IDLE || local_busy() || lx_link_serving()) {
            puts("LX disconnect first or restart");return;
        }
        if(!pause_link()) return;
        studio=true;
        if(!studio_init(&src,!strcmp(line,"studio"))) {
            failed=true;puts("LX check FAT32 card and wiring. No format. Restart.");return;
        }
        if(start()) help();
    } else if(!strcmp(line,"meter") || !strcmp(line,"capture")) {
        if(studio || p.mode!=LX_IDLE || controllers()!=1 || lx_link_serving() || local_busy()) {
            puts("LX use one paired phone, disconnect, clear any test file");
            return;
        }
        if(pause_link()) {
            local_capture(line[0]=='c');
            if(!start()) local_clear();
        }
    } else if(!strcmp(line,"clear")) {
        local_clear();
#endif
    } else puts("LX unknown command");
}

void lx_starter_setup(void) {
    if(!lx_console_begin()) {
        puts("LX no local console");failed=true;return;
    }
#ifndef LX_EPHEMERAL_EXAMPLE
    if(nvs_flash_init()!=ESP_OK) { puts("LX NVS error. No erase.");failed=true;return; }
#endif
    local_init();
#ifdef LX_CUSTOM_PROVIDER
    src=lx_file_source(LX_FACTORY_NAME);
    if(src.caps!=LX_CAP_RECORD_READ || src.authorize) {failed=true;return;}
#else
    uint32_t caps=LX_CAP_RECORD_READ;
#if CONFIG_LX_LIVE
    tone=(lx_tone){.millis=kit_millis,.wait_ms=wait_ms,.confirm_live=allow_tone,.indicator=local_light};
    caps|=LX_CAP_AUDIO_LIVE;
#endif
    src=lx_tone_source(&tone,CONFIG_LX_DEMO_NAME,caps);
#endif
    local_add_file(&src);
#if CONFIG_LX_INMP441 || CONFIG_LX_PDM
    if(local_boot_voice()) {
        studio=true;
        if(!studio_init(&src,true)) {
            failed=true;puts("LX check FAT32 card and wiring. No format. Restart.");return;
        }
    }
#endif
    if(start()) help();
}

void lx_starter_loop(void) {
    static char line[96];
    static size_t pos;
    static bool overflow;
    static int last=-1;
    if(failed) { wait_ms(100);return; }
    if(running) {
        lx_link_tick();
        lx_panel_state p;
        lx_link_panel(&p);
        if(p.mode!=LX_SHOW_PINS && p.mode!=LX_CONFIRM) shown=false;
        if(p.mode!=LX_CONNECTED) live_until=0;
        if((int)p.mode!=last) {
            last=p.mode;
            if(p.mode==LX_SHOW_PINS || p.mode==LX_CONFIRM) puts("LX type pins, compare on both devices");
            if(p.mode==LX_CONNECTED) puts("LX connected");
        }
        local_expire();
        if(local_busy() && controllers()!=1) local_clear();
#if CONFIG_LX_INMP441 || CONFIG_LX_PDM
        if(studio) {
            if(local_pressed() && (studio_busy() || p.mode==LX_IDLE || p.mode==LX_CONNECTED)) studio_toggle();
        } else
#endif
        if(!local_busy() && local_pressed() && p.mode==LX_IDLE) operate("pair");
    }
    char block[64];size_t n=lx_console_poll(block,sizeof block);
    for(size_t i=0;i<n;i++) {
        char c=block[i];
        if(c=='\r' || c=='\n') {
            line[pos]=0;
            if(!overflow && pos) operate(line);
            overflow=false;pos=0;
        } else if(c<32 || c>126 || pos+1>=sizeof line) overflow=true;
        else line[pos++]=c;
    }
    fflush(stdout);
    wait_ms(10);
}

#ifndef LX_ARDUINO_HOST
void app_main(void) {
    lx_starter_setup();
    for(;;) lx_starter_loop();
}
#endif
