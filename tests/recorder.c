// SPDX-License-Identifier: Apache-2.0
// The caller supplies a new, empty scratch directory.
#include "lx_recorder.h"
#include "lx_handoff.h"
#include "lx_trial.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

static bool locked,mounted,remove_media;
static unsigned opens,closes,checked,finished,aborts,fail_at;
static uint32_t denied;
static lx_folder files;
static uint64_t free_bytes(void) {return 256*1024*1024;}
static void lock(void *ctx) {assert(ctx==&files && !locked);locked=true;}
static void unlock(void *ctx) {assert(ctx==&files && locked);locked=false;}
static lx_result check(void *ctx,uint32_t mask) {
    assert(ctx==&files && locked);
    if (++checked==fail_at) return LX_RECORDING;
    return (denied&mask)?LX_DENIED:LX_OK;
}
static lx_result mount_card(void *ctx) {
    assert(ctx==&files && locked && !mounted);
    if(remove_media) return LX_NO_MEDIA;
    mounted=true;
    ++opens;
    return LX_OK;
}
static void unmount_card(void *ctx) {
    assert(ctx==&files && locked && mounted);
    assert(!files.view.generation && !files.dir && !files.file && !files.upload_size);
    mounted=false;
    ++closes;
}
static void result(void *ctx,uint32_t op,lx_result rc) {
    assert(ctx==&files && locked && mounted && op==LX_OP_SNAPSHOT && rc==LX_OK);
    ++finished;
}
static void abort_image(void *ctx) {assert(ctx==&files && !locked);++aborts;}
static void handoff(void) {
    const char *text="LX2:P:AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8";
    assert(strlen(text)==LX_REQUEST_TEXT);
    uint8_t phone[32],unknown[32]={0},device[32]={65},image[32]={70};
    char reply[LX_REPLY_ROOM];
    for(unsigned n=0;n<=LX_REQUEST_TEXT+1;n++) {
        assert(lx_phone_request(text,n,phone)==(n==LX_REQUEST_TEXT));
        if(n!=LX_REQUEST_TEXT) assert(!memcmp(phone,unknown,32));
    }
    char invalid[LX_REQUEST_TEXT+1];
    for(unsigned i=0;i<LX_REQUEST_TEXT;i++) {
        memcpy(invalid,text,sizeof invalid);
        invalid[i]=(i&1)?'=':0;
        assert(!lx_phone_request(invalid,LX_REQUEST_TEXT,phone));
    }
    assert(!lx_phone_request("LX2:P:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",49,phone));
    assert(!lx_phone_request("LX2:P:AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh9",49,phone));
    assert(!lx_phone_request(NULL,49,phone));
    assert(!lx_phone_request(text,49,NULL));
    assert(lx_phone_request(text,49,phone));
    for(unsigned i=0;i<32;i++) assert(phone[i]==i);
    assert(!lx_device_reply(reply,phone,phone,1,NULL));
    assert(!lx_device_reply(reply,phone,unknown,1,NULL));
    assert(!lx_device_reply(reply,phone,device,0,NULL));
    assert(!lx_device_reply(reply,phone,device,65536,NULL));
    assert(!lx_device_reply(reply,phone,device,5,unknown));
    assert(lx_device_reply(reply,phone,device,5,NULL) && strlen(reply)==97);
    puts(reply);
    assert(lx_device_reply(reply,phone,device,65535,image) && strlen(reply)==140);
    puts(reply);
}
// The simulated store can commit and then lose either acknowledgment.
// Only a matching, authenticated request can explain the new boot state.
typedef struct {
    lx_trial_slot state;
    lx_result result;
    unsigned reads, writes;
    bool drop, persist;
} slot_store;

static lx_trial_slot boot_read(void *ctx) {
    slot_store *s=ctx;
    if (++s->reads==2 && s->drop) return LX_SLOT_UNKNOWN;
    return s->state;
}
static lx_result boot_write(void *ctx,const uint8_t phone[32]) {
    slot_store *s=ctx;
    assert(phone[0]==1 && s->state==LX_SLOT_TRIAL);
    s->writes++;
    if (s->persist) s->state=LX_SLOT_VALID;
    return s->result;
}

static void trial_port(void) {
    uint8_t phone[32]={1},image[32]={2},foreign[32]={3};
    lx_trial t;
    slot_store store={.state=LX_SLOT_TRIAL,.result=LX_OK,.drop=true,.persist=true};
    lx_trial_port port={&store,boot_read,boot_write};
    assert(lx_trial_begin(&t,image,true) && lx_trial_bind(&t,phone));
    lx_trial_observe(&t,phone,LX_OP_STATE);
    assert(lx_trial_commit(&t,&port,phone,image,true,false)==LX_DENIED);
    lx_trial_observe(&t,phone,LX_OP_ACTIVITY);
    assert(lx_trial_commit(&t,&port,phone,image,true,true)==LX_BUSY);
    assert(lx_trial_commit(&t,&port,foreign,image,true,false)==LX_DENIED);
    assert(lx_trial_commit(&t,&port,phone,image,false,false)==LX_DENIED);
    assert(lx_trial_commit(&t,NULL,phone,image,true,false)==LX_IO);
    assert(lx_trial_expire(&t,&port,true,true)==LX_TRIAL_WAIT);
    assert(lx_trial_expire(&t,&port,false,false)==LX_TRIAL_WAIT);
    assert(!store.writes && !store.reads);
    assert(lx_trial_commit(&t,&port,phone,image,true,false)==LX_IO);
    assert(t.pending && store.writes==1 && t.attempted);
    lx_trial_observe(&t,NULL,LX_OP_CANCEL);
    assert(lx_trial_commit(&t,&port,phone,image,true,false)==LX_DENIED);
    assert(lx_trial_expire(&t,&port,true,false)==LX_TRIAL_KEEP);
    assert(lx_trial_commit(&t,&port,phone,image,true,false)==LX_OK);
    assert(lx_trial_commit(&t,&port,phone,foreign,true,false)==LX_DENIED);
    assert(!t.pending && store.writes==1 && store.reads==3);

    assert(lx_trial_begin(&t,image,true) && lx_trial_bind(&t,phone));
    lx_trial_observe(&t,phone,LX_OP_STATE);
    lx_trial_observe(&t,phone,LX_OP_ACTIVITY);
    assert(!t.attempted && lx_trial_commit(&t,&port,phone,image,true,false)==LX_IO);
    assert(lx_trial_expire(&t,&port,true,false)==LX_TRIAL_RECHECK);
    store=(slot_store){.state=LX_SLOT_UNKNOWN};
    assert(lx_trial_commit(&t,&port,phone,image,true,false)==LX_IO);
    assert(lx_trial_expire(&t,&port,true,false)==LX_TRIAL_RECHECK);
    store.state=LX_SLOT_TRIAL;
    store.result=LX_BUSY;
    assert(lx_trial_commit(&t,&port,phone,image,true,false)==LX_BUSY && !t.attempted);
    assert(lx_trial_expire(&t,&port,true,false)==LX_TRIAL_RETURN);
    store.result=LX_IO;
    assert(lx_trial_commit(&t,&port,phone,image,true,false)==LX_IO && t.attempted);
    assert(lx_trial_expire(&t,&port,true,false)==LX_TRIAL_RECHECK);
    store.state=LX_SLOT_VALID;
    assert(lx_trial_commit(&t,&port,phone,image,true,false)==LX_OK);
    assert(store.writes==2 && !t.pending);
}

static void receipts(void) {
    lx_trial t;
    uint8_t first[32]={1}, other[32]={2}, image[32]={3}, wrong[32]={4}, blank[32]={0};
    assert(lx_trial_allows(0) && lx_trial_allows(LX_CAP_RECORD_READ|LX_CAP_COPY_READ));
    assert(!lx_trial_allows(LX_CAP_RECORD_READ|LX_CAP_RECORD_DELETE));
    assert(!lx_trial_allows(LX_CAP_COPY_WRITE) && !lx_trial_allows(LX_CAP_WIFI_BULK));
    assert(!lx_trial_allows(LX_CAP_ANALYSIS_WRITE) && !lx_trial_allows(LX_CAP_SETTINGS_WRITE));
    assert(!lx_trial_allows(LX_CAP_PEER_INVITE) && !lx_trial_allows(LX_CAP_FIRMWARE_UPDATE));
    assert(!lx_trial_begin(&t,blank,true) && !lx_trial_bind(&t,first));
    assert(lx_trial_begin(&t,image,true) && !lx_trial_bind(&t,blank));
    assert(lx_trial_check(&t,first,image,true,false)==LX_DENIED);
    assert(lx_trial_bind(&t,first));
    lx_trial_observe(&t,first,LX_OP_ACTIVITY);
    assert(lx_trial_check(&t,first,image,true,false)==LX_DENIED);
    lx_trial_observe(&t,first,LX_OP_STATE);
    assert(lx_trial_check(&t,other,image,true,false)==LX_DENIED);
    assert(lx_trial_check(&t,first,wrong,true,false)==LX_DENIED);
    assert(lx_trial_check(&t,first,image,false,false)==LX_DENIED);
    assert(lx_trial_check(&t,first,image,true,true)==LX_BUSY);
    assert(lx_trial_check(&t,first,image,true,false)==LX_OK);
    lx_trial_observe(&t,NULL,LX_OP_CANCEL);
    assert(lx_trial_check(&t,first,image,true,false)==LX_DENIED);
    lx_trial_observe(&t,first,LX_OP_STATE);
    lx_trial_observe(&t,first,LX_OP_ACTIVITY);
    assert(lx_trial_bind(&t,other));
    assert(lx_trial_check(&t,other,image,true,false)==LX_DENIED);
    assert(lx_trial_begin(&t,image,false));
    assert(lx_trial_check(&t,other,image,true,false)==LX_OK);
    assert(lx_trial_check(&t,first,wrong,true,false)==LX_DENIED);
    assert(lx_trial_check(&t,blank,image,true,false)==LX_DENIED);
}
int main(int argc,char **argv) {
    receipts();
    trial_port();
    if (argc!=2) return 1;
    handoff();
    lx_source src={.caps=LX_CAP_RECORD_READ|LX_CAP_RECORD_DELETE};
    lx_recorder r={0};
    lx_media_port port={.ctx=&files,.lock=lock,.unlock=unlock,.check=check,.mount=mount_card,
                        .unmount=unmount_card,.after=result,.cancel_update=abort_image};
    assert(!lx_recorder_bind(&r,&src,&port,&files,NULL));
    assert(lx_folder_existing(&files,argv[1],NULL,free_bytes));
    assert(!lx_recorder_bind(&r,&src,&port,&files,NULL));
    assert(lx_folder_indexed(&files,argv[1],NULL,free_bytes,NULL));
    src.caps|=LX_CAP_WIFI_BULK;
    assert(!lx_recorder_bind(&r,&src,&port,&files,NULL));
    src.caps&=~LX_CAP_WIFI_BULK;
    assert(lx_recorder_bind(&r,&src,&port,&files,NULL));
    assert(!lx_recorder_bind(&r,&src,&port,&files,NULL));
    lx_snapshot view;
    fail_at=1;
    assert(src.snapshot(src.ctx,&view)==LX_RECORDING && !locked && !opens);
    remove_media=true;
    assert(src.snapshot(src.ctx,&view)==LX_NO_MEDIA && !locked && !opens);
    remove_media=false;
    fail_at=checked+2; // switch moved during mount
    assert(src.snapshot(src.ctx,&view)==LX_RECORDING && !locked && opens==1 && closes==1 && !finished);
    fail_at=checked+3; // switch moved during filesystem work
    assert(src.snapshot(src.ctx,&view)==LX_RECORDING && opens==2 && closes==2 && finished==1);
    assert(!src.snapshot(src.ctx,&view) && opens==3 && mounted && view.generation);
    uint64_t gen=view.generation;
    assert(!src.snapshot(src.ctx,&view) && opens==3 && view.generation==gen);
    src.close(src.ctx,NULL);
    assert(mounted && !locked);
    denied=LX_CAP_RECORD_DELETE;
    assert(src.remove(src.ctx,NULL)==LX_DENIED && closes==3 && !mounted);
    assert(!src.snapshot(src.ctx,&view));
    lock(&files);
    lx_recorder_pause(&r);
    lx_recorder_pause(&r);
    unlock(&files);
    assert(!mounted && closes==4);
    src.cancel(src.ctx);
    assert(!locked && !mounted && closes==4 && aborts==1);
    assert(!src.snapshot(src.ctx,&view));
    src.cancel(src.ctx);
    assert(!locked && !mounted && opens==5 && closes==5 && aborts==2);
    return 0;
}
