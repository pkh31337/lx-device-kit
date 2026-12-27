// SPDX-License-Identifier: Apache-2.0
#include "lx_unit.h"
#include <string.h>

static bool start(lx_unit *u) {
    u->normal=lx_link_begin(&u->source);
    u->failed=!u->normal;
    return u->normal;
}
bool lx_unit_start(lx_unit *u,const lx_source *src,void (*target)(const uint8_t phone[32])) {
    if(!u || !src || u->normal || u->previous || u->failed) return false;
    u->source=*src;
    u->target=target;
    return start(u);
}
bool lx_unit_stop(lx_unit *u) {
    if(!u || u->failed) return false;
    bool stuck=u->previous;
#ifndef LX_UNIT_NO_PREVIOUS
    if(stuck) stuck=!lx_previous_end(NULL);
#endif
    if(stuck || (u->normal && !lx_link_shutdown())) {
        u->failed=true;
        return false;
    }
    u->previous=u->normal=false;
    return true;
}
static bool idle(void) {
    lx_panel_state p;
    lx_link_panel(&p);
    return p.mode==LX_IDLE && !lx_link_serving();
}

bool lx_unit_previous(lx_unit *u,const lx_previous_config *cfg) {
#ifdef LX_UNIT_NO_PREVIOUS
    (void)u;
    (void)cfg;
    return false;
#else
    if(!u || !cfg || !u->normal || u->failed || cfg->capabilities!=u->source.caps ||
       !cfg->rights || (cfg->rights&~cfg->capabilities) || !cfg->duration_ms ||
       cfg->duration_ms>120000 || !idle() || !lx_unit_stop(u)) return false;
    u->previous=lx_previous_start(cfg);
    // A failed host teardown is terminal until a local reboot.
    if(!u->previous) u->failed=true;
    return u->previous;
#endif
}
static bool prepare(lx_unit *u,const uint8_t *phone,uint32_t rights) {
    if(!rights || (rights&~u->source.caps) || !idle()) return false;
    // A phone whose receipt was interrupted is already registered. Never
    // silently upgrade it or consume a second slot when it retries locally.
    bool known=false;
    for(unsigned i=0;i<LX_MAX_CONTROLLERS;i++) {
        uint8_t key[32];
        uint32_t allowed=0;
        if(lx_link_slot(i,key,&allowed) && !memcmp(key,phone,32)) {
            if(allowed!=rights) return false;
            known=true;
            break;
        }
    }
    if(!known && !lx_link_prepare(phone,rights)) return false;
    if(u->target) u->target(phone);
    return true;
}
bool lx_unit_tick(lx_unit *u,bool cancel_previous) {
    if(!u || u->failed) return false;
    if(u->normal) {
        lx_link_tick();
        return true;
    }
#ifdef LX_UNIT_NO_PREVIOUS
    (void)cancel_previous;
    return false;
#else
    if(!u->previous) return false;
    if(!cancel_previous && lx_previous_tick()==LX_PREV_RUNNING) return true;
    lx_prepared offer={0};
    if(!lx_previous_end(cancel_previous?NULL:&offer)) {
        u->failed=true;
        return false;
    }
    u->previous=false;
    if(!start(u)) return false;
    if(offer.rights) (void)prepare(u,offer.phone,offer.rights);
    return true;
#endif
}
bool lx_unit_usb(lx_unit *u,const char *request,size_t n,uint32_t rights,
                 const uint8_t *image,char reply[LX_REPLY_ROOM]) {
    uint8_t phone[32];
    if(!reply) return false;
    reply[0]=0;
    if(!u || !u->normal || u->failed || !lx_phone_request(request,n,phone)) return false;
    lx_panel_state panel;
    lx_link_panel(&panel);
    // A USB console supplies the product ceiling, not the authority to
    // promote a caller. Return only the original slot's exact grants, so
    // an existing read-only phone can also confirm a local installation.
    for(unsigned i=0;i<LX_MAX_CONTROLLERS;i++) {
        uint8_t key[32]; uint32_t saved;
        if(lx_link_slot(i,key,&saved) && !memcmp(phone,key,32)) {
            if((saved&~rights) || (image && !(saved&LX_CAP_STATE_READ))) return false;
            rights=saved;
            break;
        }
    }
    if(!lx_device_reply(reply,phone,panel.device,rights,image)) return false;
    if(!prepare(u,phone,rights)) {
        reply[0]=0;
        return false;
    }
    return true;
}
bool lx_unit_accept(lx_unit *u,const lx_panel_state *p) {
    if(!u || u->failed || !u->normal || !p || p->mode!=LX_CONFIRM) return false;
    if(!lx_link_accept(p)) return false;
    if(u->target) u->target(p->phone);
    return true;
}
