// SPDX-License-Identifier: Apache-2.0
#include "lx_radio.h"
#include "lx_access.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <string.h>
#include <stdatomic.h>
#include "mbedtls/platform_util.h"

static lx_access access_table;
static lx_source source;
#ifndef LX_EPHEMERAL_EXAMPLE
static nvs_handle_t kv;
#elif !CONFIG_LX_USB_EXERCISE || CONFIG_LX_PDM || CONFIG_LX_BUTTON
#error "Volatile credentials are only for the synthetic USB example"
#endif
static SemaphoreHandle_t lock;
static lx_identity identity;
static lx_panel_state panel;
static lx_proof bootstrap;
static int choice;
static atomic_bool initialized;
static uint8_t approved[32];

extern bool lx_nimble_init(bool (*provision)(uint8_t address[6]));
extern bool lx_nimble_end(void);
extern void lx_nimble_tick(void);
static void take(void) { xSemaphoreTake(lock,portMAX_DELAY); }
static void give(void) { xSemaphoreGive(lock); }
static uint64_t now(void) { return (uint64_t)esp_timer_get_time()/1000u; }

#ifdef LX_EPHEMERAL_EXAMPLE
// Synthetic unsigned lab data only. A restart always requires new local
// consent and a new device identity. The access table is retained in RAM.
static bool temporary(void *unused,const uint8_t *table,size_t n) {
    (void)unused;
    return table && n==LX_ACCESS_SIZE;
}
static bool provision(uint8_t address[6]) {
    if(source.caps!=(LX_CAP_RECORD_READ|LX_CAP_AUDIO_LIVE) ||
       lx_make_identity(&identity) || !lx_access_init(&access_table,source.caps,NULL,0,temporary,NULL))
        return false;
    esp_fill_random(address,6);
    address[5]|=0xc0;
    return !lx_fingerprint(&identity,panel.device);
}
static void close_store(void) {}
#else
static void close_store(void) {
    if(kv) { nvs_close(kv); kv=0; }
}
static bool save(void *unused,const uint8_t *table,size_t n) {
    (void)unused;
    uint8_t verify[LX_ACCESS_SIZE];
    size_t size=sizeof verify;
    return n==size && nvs_set_blob(kv,"grants",table,n)==ESP_OK && nvs_commit(kv)==ESP_OK &&
           nvs_get_blob(kv,"grants",verify,&size)==ESP_OK && size==n && !memcmp(table,verify,n);
}

static bool provision(uint8_t address[6]) {
    const char *store="lx_open2";
#ifdef LX_VOICE_EXAMPLE
    extern const char *studio_store(void);
    store=studio_store();
#endif
    if (nvs_open(store,NVS_READWRITE,&kv)!=ESP_OK) return false;
    size_t n=sizeof identity;
    esp_err_t rc=nvs_get_blob(kv,"identity",&identity,&n);
    uint8_t saved[LX_ACCESS_SIZE];
    size_t len=sizeof saved;
    esp_err_t access_rc=nvs_get_blob(kv,"grants",saved,&len);
    size_t addr=6;
    esp_err_t addr_rc=nvs_get_blob(kv,"addr",address,&addr);
    if(rc==ESP_ERR_NVS_NOT_FOUND && access_rc==ESP_ERR_NVS_NOT_FOUND && addr_rc==ESP_ERR_NVS_NOT_FOUND) {
        // An interrupted provisioning attempt leaves the link locked for local service.
        if(lx_make_identity(&identity) || !lx_access_init(&access_table,source.caps,NULL,0,save,NULL)) return false;
        esp_fill_random(address,6);
        address[5]|=0xc0;
        if(nvs_set_blob(kv,"identity",&identity,sizeof identity)!=ESP_OK ||
           nvs_set_blob(kv,"addr",address,6)!=ESP_OK ||
           !save(NULL,access_table.store,LX_ACCESS_SIZE)) return false;
    } else if (rc!=ESP_OK || n!=sizeof identity || access_rc!=ESP_OK || addr_rc!=ESP_OK || addr!=6 ||
               (address[5]&0xc0)!=0xc0 || !lx_access_init(&access_table,source.caps,saved,len,save,NULL)) return false;
    return !lx_fingerprint(&identity,panel.device);
}

#endif

// Read or initialize the same local identity before a separate, temporary
// GATT service starts. The RF entropy source must already be running.
bool lx_pair_public(uint32_t caps,uint8_t fingerprint[32]) {
#ifdef LX_EPHEMERAL_EXAMPLE
    (void)caps;(void)fingerprint;
    return false;
#else
    if(initialized || lock || !caps || (caps&~LX_KNOWN) || !fingerprint) return false;
    source=(lx_source){.caps=caps};
    uint8_t address[6];
    bool ok=provision(address);
    if(ok) memcpy(fingerprint,panel.device,32);
    close_store();
    mbedtls_platform_zeroize(&identity,sizeof identity);
    mbedtls_platform_zeroize(&access_table,sizeof access_table);
    memset(&source,0,sizeof source);
    memset(&panel,0,sizeof panel);
    return ok;
#endif
}

static void clear_offer(void) {
    lx_access_close(&access_table);
    choice=0;
    panel.mode=LX_IDLE;
    panel.offered=0;
    bootstrap=(lx_proof){0};
    memset(panel.phone,0,32);
}
static bool candidate(void *unused,const uint8_t *phone) {
    (void)unused;
    take();
    bool ok=lx_access_admit(&access_table,phone,now());
    give();
    return ok;
}

static bool show(void *unused,const uint8_t *device,const uint8_t *phone) {
    (void)unused;
    take();
    bool ok=!memcmp(panel.device,device,32) && lx_access_admit(&access_table,phone,now()) &&
            lx_access_present(&access_table,phone,now());
    if(ok && !lx_access_rights(&access_table,phone)) {
        memcpy(panel.phone,phone,32);
        panel.mode=LX_SHOW_PINS;
        choice=0;
    }
    give();
    return ok;
}

static bool approve(void *unused,const uint8_t *device,const uint8_t *phone) {
    (void)unused;
    take();
    bool ok=false;
    if(memcmp(panel.device,device,32)==0) {
        ok=lx_access_rights(&access_table,phone)!=0;
        if(!ok && panel.mode==LX_SHOW_PINS && !memcmp(panel.phone,phone,32)) {
            panel.mode=LX_CONFIRM;
            choice=0;
            while(!choice && panel.mode==LX_CONFIRM && now()<access_table.offered_until && lx_link_active()) {
                give();
                vTaskDelay(pdMS_TO_TICKS(30)+1);
                take();
            }
            if(choice==1 && panel.mode==LX_CONFIRM && lx_link_active())
                ok=lx_access_accept(&access_table,phone,now());
        }
    }
    clear_offer();
    if(ok) {
        memcpy(approved,phone,32);
        memcpy(panel.phone,phone,32);
        panel.mode=LX_CONNECTED;
    }
    give();
    return ok;
}

static bool active(void *unused,const uint8_t *phone) {
    (void)unused;
    take();
    bool ok=lx_link_active() && panel.mode==LX_CONNECTED &&
        !memcmp(approved,phone,32) && lx_access_rights(&access_table,phone);
    give();
    return ok;
}
static bool authorize(void *unused,uint32_t *grants) {
    (void)unused;
    take();
    *grants=(lx_link_active() && panel.mode==LX_CONNECTED)?lx_access_rights(&access_table,approved):0;
    give();
    return *grants!=0;
}
bool lx_link_permitted(uint32_t mask) {
    uint32_t grants=0;
    return initialized && authorize(NULL,&grants) && (mask&grants)==mask;
}

static lx_result revoke(void *unused) {
    (void)unused;
    take();
    bool ok=panel.mode==LX_CONNECTED && lx_access_restrict(&access_table,approved,0);
    if(ok) clear_offer();
    give();
    return ok?LX_OK:LX_IO;
}

void lx_radio_serve(int (*rx)(void *,uint8_t *,size_t),int (*tx)(void *,const uint8_t *,size_t)) {
    lx_io io={.rx=rx,.tx=tx,.candidate=candidate,.present=show,.approve=approve,.active=active};
    take();
    lx_proof proof=bootstrap;
    if(access_table.one_time) io.proof=&proof;
    give();
    (void)lx_serve(&identity,&source,&io);
    take();
    bool pending=panel.mode==LX_CONNECTED && access_table.until>now() &&
                 !memcmp(access_table.sponsor,approved,32) && access_table.offered_rights;
    memset(approved,0,sizeof approved);
    if(pending) {
        panel.mode=LX_WINDOW;
        panel.offered=access_table.offered_rights;
        memset(panel.phone,0,sizeof panel.phone);
        choice=0;
    } else if(panel.mode!=LX_WINDOW) clear_offer();
    give();
}

bool lx_link_begin(const lx_source *src) {
    if(!src || initialized || lock) return false;
    lock=xSemaphoreCreateMutex();
    if(!lock) return false;
    source=*src;
    source.authorize=authorize;
    source.revoke=revoke;
    if(!lx_nimble_init(provision)) {
        close_store();
        mbedtls_platform_zeroize(&identity,sizeof identity);
        return false;
    }
    initialized=true;
    return true;
}
bool lx_link_shutdown(void) {
    if(!initialized) return false;
    lx_link_reject();
    if(!lx_nimble_end()) return false;
    initialized=false;
    close_store();
    mbedtls_platform_zeroize(&identity,sizeof identity);
    mbedtls_platform_zeroize(&access_table,sizeof access_table);
    memset(&source,0,sizeof source);
    memset(&panel,0,sizeof panel);
    memset(approved,0,sizeof approved);
    vSemaphoreDelete(lock);
    lock=NULL;
    return true;
}
bool lx_link_open(uint32_t rights) {
    if(!initialized || lx_link_serving()) return false;
    take();
    bool ok=panel.mode==LX_IDLE && lx_access_open(&access_table,now(),120000,rights);
    if(ok) {
        panel.mode=LX_WINDOW;
        panel.offered=rights;
    }
    give();
    return ok;
}
bool lx_link_first(const lx_proof *proof,uint32_t rights) {
    if(!initialized || lx_link_serving() || !proof || !proof->step || !proof->finish) return false;
    take();
    bool ok=!lx_link_serving() && panel.mode==LX_IDLE && lx_access_first(&access_table,now(),rights);
    if(ok) {
        panel.mode=LX_WINDOW;
        panel.offered=rights;
        bootstrap=*proof;
        choice=0;
    }
    give();
    return ok;
}
bool lx_link_prepare(const uint8_t phone[32],uint32_t rights) {
    if(!initialized || lx_link_serving()) return false;
    take();
    bool ok=panel.mode==LX_IDLE && lx_access_prepare(&access_table,phone,now(),rights);
    if(ok) {
        panel.mode=LX_WINDOW;
        panel.offered=rights;
        choice=0;
    }
    give();
    return ok;
}
lx_result lx_link_invite(void *ctx,const uint8_t phone[32],uint32_t rights,uint32_t *lifetime) {
    (void)ctx;
    if(!initialized || !lifetime) return LX_DENIED;
    take();
    bool ok=panel.mode==LX_CONNECTED && lx_link_active() &&
            lx_access_invite(&access_table,approved,phone,now(),rights);
    *lifetime=ok?120000:0;
    give();
    return ok?LX_OK:LX_DENIED;
}
bool lx_link_current(uint8_t phone[32]) {
    if(!phone) return false;
    memset(phone,0,32);
    if(!initialized) return false;
    take();
    bool ok=panel.mode==LX_CONNECTED && lx_link_active() && lx_access_rights(&access_table,approved);
    if(ok) memcpy(phone,approved,32);
    give();
    return ok;
}
void lx_link_panel(lx_panel_state *p) {
    if(!p) return;
    if(!initialized) {*p=(lx_panel_state){.mode=LX_LOCKED};return;}
    take();
    *p=panel;
    give();
}
void lx_link_tick(void) {
    if(!initialized) return;
    bool drop=false;
    take();
    if((panel.mode==LX_WINDOW && now()>=access_table.until) ||
       ((panel.mode==LX_SHOW_PINS || panel.mode==LX_CONFIRM) && now()>=access_table.offered_until)) {
        clear_offer();drop=true;
    }
    give();
    if(drop) lx_link_drop();
    lx_nimble_tick();
}
bool lx_link_accept(const lx_panel_state *p) {
    if(!p || p->mode!=LX_CONFIRM || !initialized) return false;
    take();
    bool ok=panel.mode==LX_CONFIRM && !choice && now()<access_table.offered_until &&
            p->offered==panel.offered && !memcmp(p->device,panel.device,32) &&
            !memcmp(p->phone,panel.phone,32) && lx_link_active();
    if(ok) choice=1;
    give();
    return ok;
}
void lx_link_decide(bool accept) {
    if(!initialized) return;
    take();
    if(panel.mode==LX_CONFIRM && !choice) choice=accept?1:-1;
    give();
}
void lx_link_reject(void) {
    if(!initialized) return;
    take();
    clear_offer();
    give();
    lx_link_drop();
}
bool lx_link_slot(unsigned slot,uint8_t phone[32],uint32_t *rights) {
    if(!initialized) return lx_access_slot(NULL,slot,phone,rights);
    take();
    bool ok=lx_access_slot(&access_table,slot,phone,rights);
    give();
    return ok;
}
bool lx_link_forget(const uint8_t phone[32]) {
    if(!initialized) return false;
    take();
    bool ok=lx_access_restrict(&access_table,phone,0);
    bool drop=ok && !memcmp(phone,approved,32);
    if(drop) clear_offer();
    give();
    if(drop) lx_link_drop();
    return ok;
}
