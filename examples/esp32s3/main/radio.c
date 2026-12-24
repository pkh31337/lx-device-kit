// SPDX-License-Identifier: Apache-2.0
// Exactly one connection. No re-advertising until the previous TLS task has
// stopped touching its buffers, even if the controller recycles a handle.
#include "starter.h"
#include "lx_ble.h"
#include <stdatomic.h>
#include <string.h>
#include <stdio.h>
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/stream_buffer.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

static const ble_uuid128_t service = BLE_UUID128_INIT(LX_UUID_LE(LX_SERVICE));
static const ble_uuid128_t boot = BLE_UUID128_INIT(LX_UUID_LE(LX_BOOTSTRAP));
static const ble_uuid128_t rx = BLE_UUID128_INIT(LX_UUID_LE(LX_RX));
static const ble_uuid128_t tx = BLE_UUID128_INIT(LX_UUID_LE(LX_TX));
static uint16_t tx_handle, rx_handle;
static uint8_t own_type;
static atomic_uint conn = BLE_HS_CONN_HANDLE_NONE;
static atomic_bool synced, up, busy;
static atomic_uint connected_at;
static StreamBufferHandle_t inbound;
static SemaphoreHandle_t ack;
static SemaphoreHandle_t task;

bool radio_active(void) { return up; }
bool radio_serving(void) { return busy; }
bool radio_connected(void) { return conn!=BLE_HS_CONN_HANDLE_NONE; }
void radio_drop(void) {
    up=false;
    uint16_t handle=conn;
    if (handle!=BLE_HS_CONN_HANDLE_NONE) ble_gap_terminate(handle,BLE_ERR_REM_USER_CONN_TERM);
}

static int access_data(uint16_t handle,uint16_t attr,struct ble_gatt_access_ctxt *ctx,void *unused) {
    (void)unused;
    if (handle!=conn) return BLE_ATT_ERR_UNLIKELY;
    if (ctx->op==BLE_GATT_ACCESS_OP_READ_CHR && !ble_uuid_cmp(ctx->chr->uuid,&boot.u)) {
        static const uint8_t hello[]={LX_BOOT_BYTES};
        return os_mbuf_append(ctx->om,hello,sizeof(hello)) ? BLE_ATT_ERR_INSUFFICIENT_RES : 0;
    }
    if (attr!=rx_handle || ctx->op!=BLE_GATT_ACCESS_OP_WRITE_CHR) return BLE_ATT_ERR_UNLIKELY;
    if (!up) return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
    uint8_t bytes[512];
    uint16_t n=0;
    if (OS_MBUF_PKTLEN(ctx->om)>sizeof(bytes) ||
        ble_hs_mbuf_to_flat(ctx->om,bytes,sizeof(bytes),&n) || !n) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    if (xStreamBufferSpacesAvailable(inbound)<n || xStreamBufferSend(inbound,bytes,n,0)!=n) {
        up=false;
        return BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    return 0;
}
static const struct ble_gatt_svc_def services[]={
    {.type=BLE_GATT_SVC_TYPE_PRIMARY,.uuid=&service.u,
     .characteristics=(struct ble_gatt_chr_def[]){
        {.uuid=&boot.u,.access_cb=access_data,.flags=BLE_GATT_CHR_F_READ},
        {.uuid=&rx.u,.access_cb=access_data,.flags=BLE_GATT_CHR_F_WRITE,.val_handle=&rx_handle},
        {.uuid=&tx.u,.access_cb=access_data,.flags=BLE_GATT_CHR_F_INDICATE,.val_handle=&tx_handle},
        {0}}},
    {0}
};

static int receive(void *unused, uint8_t *data, size_t length) {
    (void)unused;
    const uint64_t until=kit_millis()+90000;
    while (up && kit_millis()<until) {
        // Only the worker owns the sample during a session. Even a silent
        // client cannot keep a volatile microphone file alive indefinitely.
        local_expire();
        size_t n=xStreamBufferReceive(inbound,data,length,pdMS_TO_TICKS(100));
        if(n) return up ? (int)n : -1;
    }
    return -1;
}

static int transmit(void *unused,const uint8_t *data,size_t length) {
    (void)unused;
    uint16_t handle=conn;
    if(!up || !length || handle==BLE_HS_CONN_HANDLE_NONE) return -1;
    uint16_t mtu=ble_att_mtu(handle);
    if(mtu<23) return -1;
    if(length>(size_t)mtu-3) length=mtu-3;
    if(length>512) length=512;
    struct os_mbuf *om=ble_hs_mbuf_from_flat(data,length);
    if(!om) return -1;
    (void)xSemaphoreTake(ack,0);
    // NimBLE consumes the mbuf even on failure. Only EDONE acknowledges receipt.
    if(ble_gatts_indicate_custom(handle,tx_handle,om)) return -1;
    const uint64_t until=kit_millis()+10000;
    while(up && kit_millis()<until){
        local_expire();
        if(xSemaphoreTake(ack,pdMS_TO_TICKS(100))==pdTRUE) return up ? (int)length : -1;
    }
    return -1;
}

static void worker(void *arg) {
    (void)arg;
    for(;;) {
        // Use a semaphore distinct from the stream buffer's own task notifications.
        if (xSemaphoreTake(task,portMAX_DELAY)!=pdTRUE) continue;
        if (up) serve(receive,transmit);
        radio_drop();
        printf("LX end heap=%u largest=%u stack=%u\n",
            (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
            (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
            (unsigned)uxTaskGetStackHighWaterMark(NULL));
        busy=false;
    }
}

static int gap(struct ble_gap_event *event,void *arg) {
    (void)arg;
    switch(event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if(!event->connect.status){
            connected_at=(unsigned)kit_millis();
            conn=event->connect.conn_handle;
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        if(event->disconnect.conn.conn_handle==conn) {
            up=false;
            conn=BLE_HS_CONN_HANDLE_NONE;
        }
        break;
    case BLE_GAP_EVENT_SUBSCRIBE:
        if(event->subscribe.conn_handle==conn && event->subscribe.attr_handle==tx_handle) {
            if(!event->subscribe.cur_indicate) {
                if(up) radio_drop();
            } else if(!busy) {
                busy=true;
                xStreamBufferReset(inbound);
                up=true;
                xSemaphoreGive(task);
            }
        }
        break;
    case BLE_GAP_EVENT_NOTIFY_TX:
        if(event->notify_tx.conn_handle==conn && event->notify_tx.indication &&
           event->notify_tx.attr_handle==tx_handle) {
            if(event->notify_tx.status==BLE_HS_EDONE) xSemaphoreGive(ack);
            else if(event->notify_tx.status) up=false;
        }
        break;
    case BLE_GAP_EVENT_PASSKEY_ACTION:
        radio_drop();
        break;
    default: break;
    }
    return 0;
}
static void on_sync(void) {
    synced=!ble_hs_util_ensure_addr(0) && !ble_hs_id_infer_auto(0,&own_type);
}
static void on_reset(int reason) {
    (void)reason;
    synced=false;
    up=false;
    conn=BLE_HS_CONN_HANDLE_NONE;
}
void radio_tick(void) {
    if(!synced || busy) return;
    if(radio_connected()) {
        if((unsigned)kit_millis()-connected_at>15000) radio_drop();
        return;
    }
    if(ble_gap_adv_active()) return;
    struct ble_hs_adv_fields ad={0};
    ad.flags=BLE_HS_ADV_F_DISC_GEN|BLE_HS_ADV_F_BREDR_UNSUP;
    ad.uuids128=(ble_uuid128_t *)&service;
    ad.num_uuids128=1;
    ad.uuids128_is_complete=1;
    ad.name=(const uint8_t *)"LX Kit";
    ad.name_len=6;
    ad.name_is_complete=1;
    struct ble_gap_adv_params params={0};
    params.conn_mode=BLE_GAP_CONN_MODE_UND;
    params.disc_mode=BLE_GAP_DISC_MODE_GEN;
    if(!ble_gap_adv_set_fields(&ad)) (void)ble_gap_adv_start(own_type,NULL,BLE_HS_FOREVER,&params,gap,NULL);
}
static void host(void *arg) {
    (void)arg;
    nimble_port_run();
    nimble_port_freertos_deinit();
}
void radio_init(void) {
    inbound=xStreamBufferCreate(8192,1);
    ack=xSemaphoreCreateBinary();
    task=xSemaphoreCreateBinary();
    if(!inbound || !ack || !task ||
       xTaskCreate(worker,"lx-tls",16384,NULL,5,NULL)!=pdPASS) abort();
    ESP_ERROR_CHECK(nimble_port_init());
    ble_hs_cfg.sync_cb=on_sync;
    ble_hs_cfg.reset_cb=on_reset;
    ble_hs_cfg.sm_bonding=0;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    if(ble_svc_gap_device_name_set("LX Kit") || ble_gatts_count_cfg(services) ||
       ble_gatts_add_svcs(services)) abort();
    nimble_port_freertos_init(host);
}
