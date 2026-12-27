// SPDX-License-Identifier: Apache-2.0
// Hardware-free tests of the handoff between two mutually exclusive hosts.
#include "lx_unit.h"
#include <assert.h>
#include <string.h>
static bool normal,old,accepted,blocked,known;
static uint8_t selected[32];
static lx_panel_state panel={.device={1}};
static lx_previous_state old_state;
static lx_prepared old_reply;
static uint32_t caps=LX_CAP_RECORD_READ|LX_CAP_STATE_READ;

bool lx_link_begin(const lx_source *s) {
    assert(!normal && !old && s && s->caps==caps);
    normal=true;
    return true;
}
void lx_link_panel(lx_panel_state *p) {assert(normal); *p=panel;}
void lx_link_tick(void) {assert(normal && !old);}
bool lx_link_serving(void) {return blocked;}
bool lx_link_shutdown(void) {assert(normal && !old);normal=false;return true;}
bool lx_link_accept(const lx_panel_state *p) {
    return accepted=normal && panel.mode==LX_CONFIRM && p->offered==panel.offered &&
        !memcmp(p->phone,panel.phone,32) && !memcmp(p->device,panel.device,32);
}
bool lx_link_slot(unsigned i,uint8_t out[32],uint32_t *rights) {
    if(i!=2 || !known) return false;
    memset(out,0,32);
    out[0]=2;
    *rights=caps;
    return true;
}
bool lx_link_prepare(const uint8_t pin[32],uint32_t rights) {
    if(known || !normal || !rights) return false;
    panel.mode=LX_WINDOW;
    memcpy(panel.phone,pin,32);
    panel.offered=rights;
    return true;
}
bool lx_previous_start(const lx_previous_config *cfg) {
    assert(!normal && !old && cfg->capabilities==caps);
    old=true;
    return true;
}
bool lx_previous_end(lx_prepared *out) {
    assert(!normal && old);
    if(blocked) return false;
    if(out) *out=old_reply;
    old=false;
    return true;
}
lx_previous_state lx_previous_tick(void) {assert(old && !normal);return old_state;}
static void target(const uint8_t pin[32]) {memcpy(selected,pin,32);}

int main(void) {
    lx_unit u={0};
    lx_source s={.caps=caps};
    lx_previous_config cfg={.rights=caps,.duration_ms=120000,.capabilities=caps};
    const char request[]="LX2:P:AgAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA";
    char reply[LX_REPLY_ROOM];
    uint8_t image[32]={3};
    assert(!lx_unit_tick(&u,false));
    assert(lx_unit_start(&u,&s,target) && !lx_unit_start(&u,&s,NULL));
    assert(!lx_unit_usb(&u,request,48,caps,NULL,reply) && !reply[0]);
    assert(!lx_unit_usb(&u,request,49,caps|LX_CAP_AUDIO_LIVE,image,reply) && !reply[0]);
    assert(lx_unit_usb(&u,request,49,caps,image,reply) && strlen(reply)==140 && selected[0]==2);
    assert(!lx_unit_previous(&u,&cfg) && !lx_unit_accept(&u,&panel));
    panel.mode=LX_CONFIRM;
    lx_panel_state stale=panel;
    stale.phone[0]=5;
    assert(!lx_unit_accept(&u,&stale) && !accepted);
    stale=panel;
    stale.offered^=1;
    assert(!lx_unit_accept(&u,&stale) && !accepted);
    assert(lx_unit_accept(&u,&panel) && accepted);
    panel.mode=LX_IDLE;
    selected[0]=0;
    known=true;
    assert(!lx_unit_usb(&u,request,49,LX_CAP_RECORD_READ,NULL,reply) && !selected[0]);
    assert(lx_unit_usb(&u,request,49,caps,NULL,reply) && strlen(reply)==97 && selected[0]==2);
    known=false;
    blocked=true;
    assert(!lx_unit_previous(&u,&cfg) && normal);
    blocked=false;
    cfg.duration_ms++;
    assert(!lx_unit_previous(&u,&cfg) && normal);
    cfg.duration_ms--;
    selected[0]=0;
#ifdef LX_UNIT_NO_PREVIOUS
    assert(!lx_unit_previous(&u,&cfg) && normal && lx_unit_tick(&u,false));
    assert(lx_unit_stop(&u) && !normal && !old);
    assert(!lx_unit_tick(&u,false));
#else
    assert(lx_unit_previous(&u,&cfg));
    assert(!lx_unit_usb(&u,request,49,caps,NULL,reply) && !normal);
    assert(lx_unit_tick(&u,false) && u.previous && !u.normal);
    old_reply=(lx_prepared){.phone={4},.rights=caps};
    assert(lx_unit_tick(&u,true) && normal && !selected[0]);
    assert(lx_unit_previous(&u,&cfg));
    old_state=LX_PREV_READY;
    assert(lx_unit_tick(&u,false) && normal && selected[0]==4 && panel.mode==LX_WINDOW);
    assert(lx_unit_stop(&u) && !normal && !old);
    panel.mode=LX_IDLE;
    assert(lx_unit_start(&u,&s,NULL) && lx_unit_previous(&u,&cfg));
    blocked=true;
    assert(!lx_unit_tick(&u,false) && u.failed);
    assert(!lx_unit_start(&u,&s,NULL) && !lx_unit_stop(&u));
#endif
    return 0;
}
