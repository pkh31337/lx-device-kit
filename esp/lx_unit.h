// SPDX-License-Identifier: Apache-2.0
// Define LX_UNIT_NO_PREVIOUS on new products without a legacy bond
// service. No legacy transport or bond store is then needed at link time.
// One local UI task drives this product's single radio. Do not call from
// the BLE worker or while a card operation or local recording is running.
#pragma once
#include "lx_radio.h"
#include "lx_previous.h"
#include "lx_handoff.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    lx_source source;
    // Optional on products with a trial. Bind the measured boot to the
    // controller selected by USB, a previous bond, or local confirmation.
    void (*target)(const uint8_t phone[32]);
    bool normal, previous, failed;
} lx_unit;

bool lx_unit_start(lx_unit *,const lx_source *,void (*target)(const uint8_t phone[32]));
bool lx_unit_stop(lx_unit *);
// Call after a deliberate local action only. cfg must match this product.
// The temporary service carries only the one prepared controller.
bool lx_unit_previous(lx_unit *,const lx_previous_config *cfg);
bool lx_unit_tick(lx_unit *,bool cancel_previous);
// Successful preparation still needs the physical confirmation below.
// Echo only a successful reply at a trusted local terminal.
bool lx_unit_usb(lx_unit *,const char *request,size_t n,uint32_t rights,
                 const uint8_t *image,char reply[LX_REPLY_ROOM]);
// Compare both displayed identities and rights under the same radio lock.
bool lx_unit_accept(lx_unit *,const lx_panel_state *displayed);

#ifdef __cplusplus
}
#endif
