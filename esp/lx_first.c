// SPDX-License-Identifier: Apache-2.0
#include "lx_first.h"
#include <stdlib.h>
#include <string.h>
#include "mbedtls/platform_util.h"
#if !CONFIG_ESP_PROTOCOMM_SUPPORT_SECURITY_VERSION_2
#error "First-owner enrollment requires Protocomm Security 2"
#endif

enum { channel=1, binding_length=4+32+32+4, tag_size=16 };

static void finish(void *ctx) {
    lx_first_owner *p=ctx;
    if(p->session) {
        protocomm_security2.close_transport_session(p->session,channel);
        protocomm_security2.cleanup(p->session);
    }
    p->session=NULL;
    p->next=0;
}

static bool step(void *ctx,unsigned index,const uint8_t device[32],const uint8_t phone[32],
                 const uint8_t *data,size_t length,uint8_t *reply,size_t *used) {
    lx_first_owner *p=ctx;
    const protocomm_security_t *sc=&protocomm_security2;
    if(index>2 || index!=p->next || !length || length>LX_SETUP_LIMIT) return false;
    if(index==0 && (p->session || sc->init(&p->session)!=ESP_OK || !p->session ||
       sc->new_transport_session(p->session,channel)!=ESP_OK)) return false;
    if(!p->session) return false;
    uint8_t *out=NULL;
    ssize_t n=0;
    bool ok=false;
    if(index<2) {
        esp_err_t rc=sc->security_req_handler(p->session,&p->params,channel,data,(ssize_t)length,&out,&n,NULL);
        if(rc==ESP_OK && n>0 && n<=LX_SETUP_LIMIT && out) {
            memcpy(reply,out,(size_t)n);
            *used=(size_t)n;
            ok=true;
        }
    } else if(length==binding_length+tag_size) {
        // The approved rights and both current TLS certificates are covered
        // by the Security 2 session. There is no unsigned fallback.
        esp_err_t rc=sc->decrypt(p->session,channel,data,(ssize_t)length,&out,&n);
        if(rc==ESP_OK && out && n==binding_length && !memcmp(out,"LXQ2",4) &&
           !memcmp(out+4,device,32) && !memcmp(out+36,phone,32)) {
            uint32_t mask=0;
            for(unsigned i=68;i<binding_length;i++) mask=(mask<<8)|out[i];
            if(mask==p->rights) { reply[0]=1; *used=1; ok=true; }
        }
    }
    if(out) {
        if(n>0 && n<=LX_SETUP_LIMIT) mbedtls_platform_zeroize(out,(size_t)n);
        free(out);
    }
    if(ok) p->next++;
    return ok;
}

static bool present(const uint8_t *p,size_t n) {
    uint8_t any=0;
    for(size_t i=0;i<n;i++) any|=p[i];
    return any!=0;
}

bool lx_first_record_valid(const uint8_t *record,size_t n,const uint8_t device[32],uint32_t expected) {
    if(!record || n!=LX_FIRST_RECORD_SIZE || !device || !present(device,32) ||
       !expected || (expected&~LX_KNOWN) || memcmp(record,"LXQ2",4) ||
       memcmp(device,record+4,32)) return false;
    uint32_t mask=0;
    for(unsigned i=36;i<40;++i) mask=(mask<<8)|record[i];
    return mask==expected && present(record+40,16) && present(record+56,384);
}

bool lx_first_open_record(lx_first_owner *p,const uint8_t *record,size_t n,uint32_t expected) {
    lx_panel_state panel;
    lx_link_panel(&panel);
    if(!lx_first_record_valid(record,n,panel.device,expected)) return false;
    const protocomm_security2_params_t params={
        .salt=(const char *)record+40,.salt_len=16,
        .verifier=(const char *)record+56,.verifier_len=384
    };
    return lx_first_open(p,&params,expected);
}

bool lx_first_open(lx_first_owner *p,const protocomm_security2_params_t *params,uint32_t rights) {
    if(!p || p->session || !params || !params->salt || !params->verifier ||
       params->salt_len!=16 || params->verifier_len!=384 || !rights ||
       protocomm_security2.ver!=2 || protocomm_security2.patch_ver!=1) return false;
    // Local owner serializes window creation and keeps p/params stable.
    lx_proof proof={.ctx=p,.step=step,.finish=finish};
    lx_panel_state panel;
    lx_link_panel(&panel);
    if(panel.mode!=LX_IDLE || lx_link_serving()) return false;
    *p=(lx_first_owner){.params=*params,.rights=rights};
    return lx_link_first(&proof,rights);
}
