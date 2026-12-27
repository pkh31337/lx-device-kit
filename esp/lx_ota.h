// SPDX-License-Identifier: Apache-2.0
// Optional ESP-IDF adapter for exactly two dedicated, replaceable OTA slots.
// Never declare a stock, factory or reserved fallback partition as a slot.
#pragma once
#include "lx_slot.h"
#include "esp_ota_ops.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t app[2], capacity, metadata;
    char project[32];
    void *ctx;
    // The board must check protected regions, power and live access here.
    lx_result (*ready)(void *,const lx_slot_grant *);
    bool (*idle)(void *);
} lx_ota_plan;

typedef struct {
    lx_ota_plan plan;
    const esp_partition_t *running, *spare;
    esp_ota_handle_t handle;
} lx_ota_writer;

// Use a single persistent writer under the board service lock.
bool lx_ota_port(lx_slot_port *,lx_ota_writer *,const lx_ota_plan *,const lx_slot_grant *);
#ifdef __cplusplus
}
#endif
