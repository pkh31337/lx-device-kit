// SPDX-License-Identifier: Apache-2.0
#include "lx_previous.h"
#include "lx_ble.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/ble_store.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include <stdatomic.h>
#include <string.h>

#if !CONFIG_BT_NIMBLE_NVS_PERSIST || CONFIG_BT_NIMBLE_MAX_CONNECTIONS != 1
#error "Migration requires the existing persistent bond store and one connection"
#endif
extern void ble_store_config_init(void);
extern bool lx_pair_public(uint32_t capabilities,uint8_t fingerprint[32]);
static const ble_uuid128_t service=BLE_UUID128_INIT(LX_UUID_LE(LX_PREVIOUS));
static const ble_uuid128_t control=BLE_UUID128_INIT(LX_UUID_LE(LX_HANDOFF));
static lx_previous_config cfg;
static lx_migration exchange;
static uint8_t device[32],own;
static ble_addr_t peer;
static bool running;
static uint64_t deadline;
static atomic_uint handle=BLE_HS_CONN_HANDLE_NONE,joined;
static atomic_bool synced,protected_link,finished,closing,stopped,error,no_peers;
static uint64_t now(void) { return (uint64_t)esp_timer_get_time()/1000; }

static bool allowed(const ble_addr_t *a) {
    if(cfg.owner && !cfg.owner(a->type,a->val)) return false;
    struct ble_store_key_sec key={.peer_addr=*a};
    struct ble_store_value_sec value;
    return ble_store_read_peer_sec(&key,&value)==0;
}
static bool restored(uint16_t h) {
    struct ble_gap_conn_desc d;
    return h!=BLE_HS_CONN_HANDLE_NONE && h==handle && !closing && !finished && now()<deadline &&
           !ble_gap_conn_find(h,&d) && !ble_addr_cmp(&d.peer_id_addr,&peer) &&
           d.sec_state.bonded && d.sec_state.encrypted && d.sec_state.key_size==16 && allowed(&peer);
}
static void drop(uint16_t h) {
    if(h!=BLE_HS_CONN_HANDLE_NONE) (void)ble_gap_terminate(h,BLE_ERR_REM_USER_CONN_TERM);
}
static int access_control(uint16_t h,uint16_t attr,struct ble_gatt_access_ctxt *c,void *arg) {
    (void)attr;(void)arg;
    if(!protected_link || !restored(h)) return BLE_ATT_ERR_INSUFFICIENT_AUTHOR;
    if(c->op==BLE_GATT_ACCESS_OP_READ_CHR) {
        uint8_t data[LX_MIGRATION_OFFER];
        if(lx_migration_read(&exchange,true,now(),data))
            return os_mbuf_append(c->om,data,sizeof data)?BLE_ATT_ERR_INSUFFICIENT_RES:0;
    } else if(c->op==BLE_GATT_ACCESS_OP_WRITE_CHR) {
        uint8_t data[20];
        uint16_t n=OS_MBUF_PKTLEN(c->om);
        if(n<=sizeof data && !os_mbuf_copydata(c->om,0,n,data) &&
           lx_migration_write(&exchange,true,now(),data,n)) return 0;
    }
    protected_link=false;
    lx_migration_clear(&exchange);
    drop(h);
    return BLE_ATT_ERR_UNLIKELY;
}
static const struct ble_gatt_svc_def services[]={
    {.type=BLE_GATT_SVC_TYPE_PRIMARY,.uuid=&service.u,
     .characteristics=(struct ble_gatt_chr_def[]){
        {.uuid=&control.u,.access_cb=access_control,.flags=BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_WRITE|
           BLE_GATT_CHR_F_READ_ENC|BLE_GATT_CHR_F_WRITE_ENC,.min_key_size=16},{0}}},
    {0}
};
static int gap(struct ble_gap_event *e,void *arg) {
    (void)arg;
    switch(e->type) {
    case BLE_GAP_EVENT_CONNECT: {
        if(e->connect.status) break;
        uint16_t h=e->connect.conn_handle;
        struct ble_gap_conn_desc d;
        if(closing || now()>=deadline || handle!=BLE_HS_CONN_HANDLE_NONE ||
           ble_gap_conn_find(h,&d) || !allowed(&d.peer_id_addr)) { drop(h);break; }
        peer=d.peer_id_addr;
        protected_link=false;
        joined=(unsigned)now();
        handle=h;
        if(ble_gap_security_initiate(h)) drop(h);
        break;
    }
    case BLE_GAP_EVENT_ENC_CHANGE: {
        uint16_t h=e->enc_change.conn_handle;
        if(e->enc_change.status || !restored(h) || protected_link) { drop(h);break; }
        uint64_t t=now();
        uint8_t nonce[16],blank[32]={0};
        esp_fill_random(nonce,sizeof nonce);
        if(t>=deadline || !lx_migration_start(&exchange,true,t,(uint32_t)(deadline-t),nonce,device,
              cfg.rights,memcmp(blank,cfg.image,32)?cfg.image:NULL)) {drop(h);break;}
        protected_link=true;
        break;
    }
    case BLE_GAP_EVENT_DISCONNECT:
        if(e->disconnect.conn.conn_handle==handle) {
            if(protected_link && exchange.committed && now()<deadline) finished=true;
            else lx_migration_clear(&exchange);
            protected_link=false;
            handle=BLE_HS_CONN_HANDLE_NONE;
        }
        break;
    case BLE_GAP_EVENT_REPEAT_PAIRING:
        drop(e->repeat_pairing.conn_handle);
        return BLE_GAP_REPEAT_PAIRING_IGNORE;
    case BLE_GAP_EVENT_PASSKEY_ACTION:
        drop(e->passkey.conn_handle);
        break;
    default:break;
    }
    return 0;
}
static void sync_host(void) {
    if(cfg.random_address) {
        own=BLE_OWN_ADDR_RANDOM;
        if(ble_hs_id_set_rnd(cfg.address)) {error=true;return;}
    } else if(ble_hs_util_ensure_addr(0) || ble_hs_id_infer_auto(0,&own)) {error=true;return;}
    int n=0;
    if(ble_store_util_count(BLE_STORE_OBJ_TYPE_PEER_SEC,&n)) {error=true;return;}
    no_peers=n==0;
    if(n) ble_svc_gatt_changed(1,UINT16_MAX);
    synced=true;
}
static void reset_host(int reason) {(void)reason;error=true;}
static void host(void *unused) {
    (void)unused;
    nimble_port_run();
    stopped=true;
    vTaskSuspend(NULL);
}

bool lx_previous_start(const lx_previous_config *p) {
    if(!p || running || !p->rights || !p->duration_ms || p->duration_ms>120000 ||
       (p->rights&~p->capabilities) || (p->capabilities&~LX_KNOWN) ||
       (p->random_address && (p->address[5]&0xc0)!=0xc0)) return false;
    cfg=*p;
    synced=protected_link=finished=closing=stopped=error=no_peers=false;
    handle=BLE_HS_CONN_HANDLE_NONE;
    lx_migration_clear(&exchange);
    if(nimble_port_init()!=ESP_OK) return false;
    if(!lx_pair_public(cfg.capabilities,device)) goto fail;
    ble_hs_cfg.sync_cb=sync_host;
    ble_hs_cfg.reset_cb=reset_host;
    ble_hs_cfg.sm_bonding=0;
    ble_hs_cfg.sm_sc=1;
    ble_hs_cfg.sm_io_cap=BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_hs_cfg.sm_our_key_dist=ble_hs_cfg.sm_their_key_dist=0;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    ble_store_config_init();
    if(ble_svc_gap_device_name_set("LX Move") || ble_gatts_count_cfg(services) ||
       ble_gatts_add_svcs(services)) goto fail;
    deadline=now()+p->duration_ms;
    if(esp_nimble_enable(host)!=ESP_OK) goto fail;
    running=true;
    return true;
fail:
    (void)nimble_port_deinit();
    return false;
}
lx_previous_state lx_previous_tick(void) {
    if(!running || closing || error) return LX_PREV_ERROR;
    if(finished) return LX_PREV_READY;
    if(no_peers || now()>=deadline) return LX_PREV_DONE;
    if(!synced) return LX_PREV_RUNNING;
    uint16_t h=(uint16_t)handle;
    if(h!=BLE_HS_CONN_HANDLE_NONE) {
        if(!protected_link && (unsigned)now()-joined>12000) drop(h);
    } else if(!ble_gap_adv_active() && !finished) {
        struct ble_hs_adv_fields ad={0};
        ad.flags=BLE_HS_ADV_F_DISC_GEN|BLE_HS_ADV_F_BREDR_UNSUP;
        ad.uuids128=(ble_uuid128_t *)&service;
        ad.num_uuids128=ad.uuids128_is_complete=1;
        ad.name=(const uint8_t *)"LX Move";ad.name_len=7;ad.name_is_complete=1;
        struct ble_gap_adv_params params={.conn_mode=BLE_GAP_CONN_MODE_UND,.disc_mode=BLE_GAP_DISC_MODE_GEN};
        if(!ble_gap_adv_set_fields(&ad)) (void)ble_gap_adv_start(own,NULL,BLE_HS_FOREVER,&params,gap,NULL);
    }
    return LX_PREV_RUNNING;
}
bool lx_previous_end(lx_prepared *out) {
    if(out) memset(out,0,sizeof *out);
    if(!running || closing) return false;
    closing=true;
    if(synced && ble_gap_adv_active()) (void)ble_gap_adv_stop();
    drop((uint16_t)handle);
    if(nimble_port_stop()) return false;
    uint64_t until=now()+1500;
    while(!stopped && now()<until) vTaskDelay(1);
    if(!stopped || esp_nimble_disable()!=ESP_OK || nimble_port_deinit()!=ESP_OK) return false;
    if(finished && !error && out) (void)lx_migration_take(&exchange,now(),out);
    lx_migration_clear(&exchange);
    memset(&peer,0,sizeof peer);
    memset(&cfg,0,sizeof cfg);
    memset(device,0,sizeof device);
    running=false;
    return true;
}
