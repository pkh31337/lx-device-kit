// SPDX-License-Identifier: Apache-2.0
#include "lx_ota.h"
#include "esp_image_format.h"
#include <string.h>

#if !CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
#error "Enable rollback in the actual bootloader before provisioning an update port"
#endif

static bool partition(const lx_ota_plan *plan,const esp_partition_t *p,unsigned which)
{
    return p && p->type==ESP_PARTITION_TYPE_APP && p->subtype==ESP_PARTITION_SUBTYPE_APP_OTA_0+which &&
        p->address==plan->app[which] && p->size==plan->capacity &&
        esp_partition_verify(p)==p;
}

static bool layout(void *ctx,bool trial)
{
    lx_ota_writer *b=ctx;
    const esp_partition_t *data=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                                         ESP_PARTITION_SUBTYPE_DATA_OTA,NULL);
    esp_ota_img_states_t state;
    return b->running && b->spare && b->running!=b->spare &&
        ((partition(&b->plan,b->running,0) && partition(&b->plan,b->spare,1)) ||
         (partition(&b->plan,b->running,1) && partition(&b->plan,b->spare,0))) &&
        data && data->address==b->plan.metadata && data->size==0x2000 &&
        esp_ota_get_running_partition()==b->running && esp_ota_get_boot_partition()==b->running &&
        esp_ota_get_next_update_partition(b->running)==b->spare &&
        esp_ota_get_state_partition(b->running,&state)==ESP_OK &&
        (trial ?
            state==ESP_OTA_IMG_PENDING_VERIFY && esp_ota_check_rollback_is_possible() :
            state==ESP_OTA_IMG_VALID);
}

static lx_result ready(void *ctx,const lx_slot_grant *g)
{
    lx_ota_writer *w=ctx;
    return w->plan.ready(w->plan.ctx,g);
}

static const esp_partition_t *region(lx_ota_writer *w,uint32_t address)
{
    if (address==w->running->address) return w->running;
    return address==w->spare->address ? w->spare : NULL;
}

static bool native(void *ctx,uint32_t address,const lx_slot_grant *g,
                   const char expected[32],uint32_t size)
{
    const esp_partition_t *p=region(ctx,address);
    if (!p) return false;
    esp_image_metadata_t meta;
    esp_app_desc_t desc;
    const esp_partition_pos_t pos={.offset=p->address,.size=p->size};
    if (size<1024 || size>p->size ||
        esp_image_verify(ESP_IMAGE_VERIFY_SILENT,&pos,&meta)!=ESP_OK ||
        meta.start_addr!=p->address || meta.image_len!=size ||
        esp_ota_get_partition_description(p,&desc)!=ESP_OK ||
        memcmp(desc.project_name,g->current.project,32) ||
        memcmp(desc.version,expected,32)) return false;
    return true;
}

static bool read_region(void *ctx,uint32_t address,uint32_t at,uint8_t *bytes,size_t n)
{
    const esp_partition_t *p=region(ctx,address);
    return p && esp_partition_read(p,at,bytes,n)==ESP_OK;
}
static bool begin(void *ctx)
{
    lx_ota_writer *b=ctx;
    return esp_ota_begin(b->spare,OTA_WITH_SEQUENTIAL_WRITES,&b->handle)==ESP_OK;
}
static bool write_part(void *ctx,uint32_t at,const uint8_t *bytes,size_t n)
{
    (void)at;
    return esp_ota_write(((lx_ota_writer *)ctx)->handle,bytes,n)==ESP_OK;
}
static bool finish(void *ctx) {return esp_ota_end(((lx_ota_writer *)ctx)->handle)==ESP_OK;}
static void abort_write(void *ctx) {(void)esp_ota_abort(((lx_ota_writer *)ctx)->handle);}
static bool select_trial(void *ctx)
{
    lx_ota_writer *b=ctx;
    esp_ota_img_states_t state;
    if (esp_ota_set_boot_partition(b->spare)!=ESP_OK ||
        esp_ota_get_boot_partition()!=b->spare ||
        esp_ota_get_state_partition(b->spare,&state)!=ESP_OK ||
        state!=ESP_OTA_IMG_NEW) return false;
    return true;
}
static bool reboot_ready(void *ctx)
{
    lx_ota_writer *b=ctx;
    esp_ota_img_states_t state;
    return esp_ota_get_running_partition()==b->running &&
        esp_ota_get_boot_partition()==b->spare &&
        esp_ota_get_state_partition(b->spare,&state)==ESP_OK && state==ESP_OTA_IMG_NEW &&
        b->plan.idle(b->plan.ctx);
}

bool lx_ota_port(lx_slot_port *out,lx_ota_writer *w,const lx_ota_plan *plan,const lx_slot_grant *g)
{
    if (!out || !w || !plan || !g || !plan->ready || !plan->idle || !plan->project[0] ||
        memcmp(plan->project,g->current.project,32) || g->current.capacity!=plan->capacity ||
        !plan->metadata || plan->metadata>UINT32_MAX-0x2000) return false;
    for (unsigned i=0;i<2;i++) {
        uint32_t a=plan->app[i];
        if (!a || plan->capacity>UINT32_MAX-a ||
            (a+plan->capacity>plan->metadata && plan->metadata+0x2000>a)) return false;
    }
    w->plan=*plan;
    w->running=esp_ota_get_running_partition();
    if (!w->running || !(w->spare=esp_ota_get_next_update_partition(w->running))) return false;
    const lx_slot_port port={w,w->running->address,w->spare->address,plan->capacity,
        layout,ready,native,read_region,begin,write_part,finish,select_trial,abort_write,reboot_ready};
    if (!lx_slot_valid(&port) ||
        !((partition(plan,w->running,0) && partition(plan,w->spare,1)) ||
          (partition(plan,w->running,1) && partition(plan,w->spare,0)))) return false;
    *out=port;
    return true;
}
