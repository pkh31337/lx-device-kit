// SPDX-License-Identifier: Apache-2.0
// Synthetic non-ESP board. No files, flash, radio, persistent keys or credentials.
#include "lx_installer.h"
#include "lx_updates.h"
#include "lx_trial.h"
#include "release_fixture.h"
#include <stdio.h>

enum { CAP=IMAGE+42, FIRST=0x2000, SECOND=0xa000 };
static uint8_t before[CAP],after[CAP],record[LX_INSTALL_JOURNAL],in[LX_MAX_MESSAGE],out[LX_MAX_MESSAGE];
static lx_installer service;
static lx_trial receipt;
static unsigned writes,swaps,confirmations;
static bool saved,trial,live=true,safe=true,protected_slot;
static int64_t clock_us=123;
static lx_install_read fetch(void *ctx,uint8_t *v) {
    (void)ctx;
    memcpy(v,record,sizeof record);
    return saved?LX_INSTALL_STORED:LX_INSTALL_EMPTY;
}
static bool save(void *ctx,const uint8_t *v) {
    (void)ctx;memcpy(record,v,sizeof record);saved=true;return true;
}
static bool idle(void *ctx) {(void)ctx;return safe;}
static bool admit(void *ctx) {(void)ctx;return !protected_slot && service.available;}
static bool peer(void *ctx,uint8_t d[32],uint8_t p[32]) {
    (void)ctx;memset(d,1,32);memset(p,2,32);return live;
}
static int64_t now(void *ctx) {(void)ctx;return clock_us;}
static bool layout(void *ctx,bool pending) {(void)ctx;return !protected_slot && trial==pending;}
static lx_result ready(void *ctx,const lx_slot_grant *g) {
    (void)ctx;(void)g;return !protected_slot && safe?LX_OK:LX_DENIED;
}
static bool native(void *ctx,uint32_t address,const lx_slot_grant *g,const char v[32],uint32_t n) {
    (void)ctx;
    return !memcmp(g->current.project,local.project,32) &&
        (address==FIRST ? !strcmp(v,"old") && n==IMAGE-12 : !strcmp(v,"new") && n==IMAGE);
}
static bool read_region(void *ctx,uint32_t address,uint32_t at,uint8_t *v,size_t n) {
    (void)ctx;assert(at<=CAP && n<=CAP-at && (address==FIRST || address==SECOND));
    memcpy(v,(address==FIRST?before:after)+at,n);return true;
}
static bool begin(void *ctx) {(void)ctx;writes++;memset(after,255,CAP);return true;}
static bool write_region(void *ctx,uint32_t at,const uint8_t *v,size_t n) {
    (void)ctx;assert(at<=CAP && n<=CAP-at);memcpy(after+at,v,n);return true;
}
static bool choose(void *ctx) {(void)ctx;assert(saved && !memcmp(after,image,IMAGE));swaps++;return true;}
static void cancel(void *ctx) {(void)ctx;}
static const lx_install_store store={NULL,{'L','X','J','1'},fetch,save,idle,now,peer};
static lx_slot_port port={NULL,FIRST,SECOND,CAP,layout,ready,native,read_region,begin,write_region,
                          idle,choose,cancel,idle};
static lx_slot_grant runtime;
static char ticket[2*LX_INSTALL_APPROVAL+1];
static void prepare(void) {
    uint8_t a[LX_INSTALL_APPROVAL]={0};
    assert(peer(NULL,a,a+32));
    memcpy(a+64,local.running_hash,32);
    memcpy(a+96,rid,32);
    hash(after,CAP,a+128);
    memcpy(a+160,"new",3);
    le(a+192,SECOND);le(a+196,12);
    for (unsigned i=0;i<sizeof a;i++) snprintf(ticket+2*i,3,"%02x",a[i]);
}
static lx_result command(void *ctx,const uint8_t *data,size_t n,uint8_t *reply,size_t *used) {
    return lx_installer_call(ctx,data,n,reply,used);
}
static void disconnect(void *ctx) {
    lx_installer_stop(ctx);lx_trial_observe(&receipt,NULL,LX_OP_CANCEL);
}
static lx_trial_slot boot(void *ctx) {(void)ctx;return trial?LX_SLOT_TRIAL:LX_SLOT_VALID;}
static lx_result confirm(void *ctx,const uint8_t phone[32]) {
    if (!lx_installer_owner(ctx,phone)) return LX_DENIED;
    trial=false;confirmations++;return LX_OK;
}
static lx_result ack(void *ctx,const uint8_t id[32]) {
    uint8_t device[32],phone[32];
    const lx_trial_port trusted={ctx,boot,confirm};
    if (!peer(NULL,device,phone) || !lx_installer_owner(ctx,phone)) return LX_DENIED;
    lx_result rc=lx_trial_commit(&receipt,&trusted,phone,id,safe,false);
    if (!rc && !lx_installer_healthy(ctx)) return LX_IO;
    return rc;
}
static lx_result state(void *ctx,lx_state *s) {
    (void)ctx;*s=(lx_state){.flags=LX_F_USB,.millivolts=4100,.percent=83};
    lx_trial_observe(&receipt,service.previous.phone,LX_OP_STATE);return LX_OK;
}
static lx_result activity(void *ctx,lx_activity *a) {
    (void)ctx;*a=(lx_activity){.trial=trial,.available=LX_CAP_STATE_READ};
    lx_trial_observe(&receipt,service.previous.phone,LX_OP_ACTIVITY);return LX_OK;
}
static bool auth(void *ctx,uint32_t *rights) {
    (void)ctx;*rights=LX_CAP_STATE_READ|LX_CAP_FIRMWARE_UPDATE;return live;
}
static lx_result start(void) {
    size_t n=0;
    in[0]=1;memcpy(in+1,manifest,sizeof manifest);
    return command(&service,in,1+sizeof manifest,out,&n);
}
static void restart(bool pending) {
    if (!trial && pending) {
        trial=true;
        port.running=SECOND;port.spare=FIRST;
        runtime.current.release=12;
        runtime.current.running_size=IMAGE;
        hash(after,IMAGE,runtime.current.running_hash);
        strcpy(runtime.running_version,"new");
        runtime.current.boot=LX_BOOT_TRIAL;
    }
    runtime.current.boot=trial ? LX_BOOT_TRIAL : LX_BOOT_HEALTHY;
    assert(lx_installer_start(&service,&runtime,&store,&port,false,false));
    assert(lx_trial_begin(&receipt,runtime.current.running_hash,trial));
    if (trial) assert(lx_trial_bind(&receipt,service.previous.phone));
}
int main(int argc,char **argv) {
    assert(psa_crypto_init()==PSA_SUCCESS);
    make();
    hash(before,IMAGE-12,local.running_hash);
    runtime=(lx_slot_grant){.current=local,.running_version="old"};
    lx_slot_port bad=port;
    bad.spare=FIRST+1;
    assert(!lx_installer_start(&service,&runtime,&store,&bad,false,true));
    bad.spare=UINT32_MAX;
    assert(!lx_slot_valid(&bad));
    assert(!lx_installer_start(&service,&runtime,&store,&port,false,false));
    assert(lx_installer_start(&service,&runtime,&store,&port,false,true));
    lx_descriptor d={.model="Demo",.board="Board X",.firmware="old",.controllers=2,
                     .enrollment=LX_ENROLL_USB,.updates=LX_PATH_USB};
    lx_source src={.name="Synthetic",.descriptor=&d,.authorize=auth,.caps=LX_CAP_STATE_READ,
                   .state=state,.activity=activity};
    const lx_update_provider provider={admit,command,disconnect,ack,&service};
    assert(lx_updates_bind(&src,&d,NULL) && d.updates==LX_PATH_USB);
    protected_slot=true;
    assert(!lx_updates_bind(&src,&d,&provider) && !src.publisher && d.updates==LX_PATH_USB);
    protected_slot=false;
    assert(lx_updates_bind(&src,&d,&provider) && d.updates==LX_PATH_PUBLISHER);
    assert(!lx_updates_bind(&src,&d,&provider));
    prepare();
    assert(start()==LX_DENIED);
    safe=false;
    assert(!lx_installer_arm(&service,ticket,false));
    safe=true;clock_us=INT64_MAX;
    assert(!lx_installer_arm(&service,ticket,false));
    clock_us=1;
    assert(lx_installer_arm(&service,ticket,false));
    clock_us+=900000000;
    assert(start()==LX_DENIED);
    assert(lx_installer_arm(&service,ticket,false));
    live=false;
    assert(start()==LX_DENIED);
    live=true;
    assert(lx_installer_arm(&service,ticket,false));
    manifest[180]^=1;
    assert(start()!=LX_OK);
    manifest[180]^=1;
    assert(lx_installer_arm(&service,ticket,false));
    after[CAP-1]^=1;
    assert(start()==LX_INTEGRITY && !writes && !swaps);
    prepare();
    assert(lx_installer_arm(&service,ticket,false));
    lx_session session;
    assert(lx_init(&session,&src));
    if (argc>1) {
        assert(!strcmp(argv[1],"portable"));
        assert(fwrite(local.public_key,1,65,stdout)==65);
        assert(fwrite(manifest,1,sizeof manifest,stdout)==sizeof manifest);
        assert(fwrite(image,1,IMAGE,stdout)==IMAGE && !fflush(stdout));
        uint8_t prefix[2];
        while (fread(prefix,1,2,stdin)==2) {
            size_t n=prefix[0]*256+prefix[1];
            if (!n) {
                lx_end(&session);
                assert(swaps==1);
                restart(!confirmations);
                assert(lx_init(&session,&src));
                continue;
            }
            assert(n<=sizeof in && fread(in,1,n,stdin)==n);
            n=lx_handle(&session,in,n,out);
            prefix[0]=(uint8_t)(n>>8);prefix[1]=(uint8_t)n;
            if (fwrite(prefix,1,2,stdout)!=2 || fwrite(out,1,n,stdout)!=n || fflush(stdout)) return 4;
        }
        lx_end(&session);
        return 0;
    }
    assert(!start());
    size_t used;
    memcpy(in+1,rid,32);
    for (unsigned at=0;at<IMAGE;) {
        size_t n=IMAGE-at;
        if (n>LX_MAX_READ-37) n=LX_MAX_READ-37;
        in[0]=2;le(in+33,at);memcpy(in+37,image+at,n);
        assert(!command(&service,in,37+n,out,&used));
        at+=(unsigned)n;
    }
    in[0]=3;assert(!command(&service,in,33,out,&used));
    in[0]=4;assert(!command(&service,in,33,out,&used));
    assert(writes==1 && swaps==1 && lx_slot_reboot_ready(&service.slot));
    after[5]^=1;
    assert(!lx_installer_start(&service,&runtime,&store,&port,true,false));
    after[5]^=1;
    assert(lx_installer_start(&service,&runtime,&store,&port,true,false));
    assert(service.local.current.boot==LX_BOOT_REVERTED);
    record[90]^=1;
    assert(!lx_installer_start(&service,&runtime,&store,&port,false,false));
    record[90]^=1;
    restart(true);
    assert(ack(&service,runtime.current.running_hash)==LX_DENIED);
    assert(!state(NULL,&(lx_state){0}) && !activity(NULL,&(lx_activity){0}));
    assert(!ack(&service,runtime.current.running_hash) && confirmations==1 && !trial);
    assert(!memcmp(before,(uint8_t[CAP]){0},CAP));
    puts("Portable installer: authorization, isolation, readback, receipt and rollback OK");
    return 0;
}
