// SPDX-License-Identifier: Apache-2.0
// Local test ONLY. Caller supplies an isolated temporary working directory.
// Use a fresh directory: the only file to be created is the supplied test signal.
#include "lx_recorder.h"
#include "analysis_store.h"
#include "analysis_crypto.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char name[]="261225_120001_badge_000123.opus";
static const uint8_t capture[16]={7,4,1};
static uint8_t snapshot[LX_CAPTURE_PROOF_SIZE];
static int test_snapshot(const uint8_t source[68], uint8_t out[LX_CAPTURE_PROOF_SIZE]) {
    if (memcmp(snapshot+8,source,68)) return AS_MISSING;
    memcpy(out,snapshot,sizeof snapshot);
    return 0;
}
static lx_folder folder;
static uint32_t grants;
static bool recording,media=true,connected=true;
#include "loop_net.h"
static uint64_t free_bytes(void) {return UINT64_C(1)<<33;}
static bool stop(void) {return !connected||recording;}
static bool allow(void *ctx,uint32_t *out){(void)ctx;*out=grants;return connected;}
static bool locked,mounted;
static void lock(void *ctx) {(void)ctx;assert(!locked);locked=true;}
static void unlock(void *ctx) {(void)ctx;assert(locked);locked=false;}
static lx_result ready(void *ctx,uint32_t mask) {
    (void)ctx;
    assert(locked);
    if(!connected || (mask&~grants)) return LX_DENIED;
    return recording?LX_RECORDING:!media?LX_NO_MEDIA:LX_OK;
}
static lx_result mount_card(void *ctx) {
    (void)ctx;
    assert(locked && !mounted);
    mounted=true;
    return LX_OK;
}
static void unmount_card(void *ctx) {
    (void)ctx;
    assert(locked && mounted && !folder.view.generation && !folder.dir && !folder.file);
    mounted=false;
}
static lx_result state(void *ctx,lx_state *s){
    (void)ctx;
    s->flags=(recording?LX_F_RECORDING:0)|(media?0:LX_F_NO_CARD);
    s->free_bytes=free_bytes();s->capacity=free_bytes()*2;
    return LX_OK;
}

int main(int argc,char **argv){
    assert(lx_bulk_seconds(0)==600 && lx_bulk_seconds(22u<<20)==600);
    assert(lx_bulk_seconds(540u<<16)==600 && lx_bulk_seconds((540u<<16)+1)==601);
    assert(lx_bulk_seconds(200u<<20)==3260);
    assert(lx_bulk_seconds(3539u<<16)==3599 && lx_bulk_seconds((3539u<<16)+1)==3600);
    assert(lx_bulk_seconds(LX_MAX_INTEGER)==3600);
    if(argc!=5||strcmp(argv[1],"--synthetic"))return 1;
    FILE *sample=fopen(argv[2],"rb");
    if(!sample||chdir(argv[3])||access(".test-volume",F_OK))return 2;
    grants=LX_CAP_WIFI_BULK|LX_CAP_RECORD_READ|LX_CAP_RECORD_DELETE|LX_CAP_ANALYSIS_READ|LX_CAP_ANALYSIS_WRITE|
        LX_CAP_COPY_READ|LX_CAP_COPY_WRITE|LX_CAP_COPY_DELETE|LX_CAP_STATE_READ;
    bool fresh=!strcmp(argv[4],"create");
    if(!fresh && strcmp(argv[4],"resume") && strcmp(argv[4],"recording")&&strcmp(argv[4],"absent")&&strcmp(argv[4],"local")
       &&strcmp(argv[4],"interrupt")&&strcmp(argv[4],"flat")&&strcmp(argv[4],"remove")
       &&strcmp(argv[4],"lost")&&strcmp(argv[4],"revoke"))return 3;
    recording=!strcmp(argv[4],"recording"); media=strcmp(argv[4],"absent")!=0;
    assert(lx_folder_init(&folder,".",stop,free_bytes));
    setup_loop(&folder,argv[4]);
    folder.names_are_utc=strcmp(argv[4],"local")!=0;
    uint8_t q[LX_MAX_MESSAGE],out[LX_MAX_MESSAGE],prefix[2];
    if(fresh){
        assert(!analysis_capture_start(name,capture));
        FILE *f=fopen(name,"wbx");assert(f);
        size_t n;
        uint32_t len=0;
        as_sha sha;as_start(&sha);
        while((n=fread(q,1,sizeof q,sample))){
            assert(fwrite(q,1,n,f)==n);
            as_update(&sha,q,n);len+=(uint32_t)n;
        }
        assert(!ferror(sample) && !fclose(f));
        uint8_t h[32];as_end(&sha,h);
        assert(!analysis_capture_finish(name,len,h,0,500,500,true));
        uint8_t original[68], frames[32];
        uint32_t size;
        assert(!analysis_existing_volume(original));
        assert(!analysis_existing_record(name,original+16,original+36,&size,frames));
        for(int i=0;i<4;i++) original[32+i]=(uint8_t)(size>>(8*i));
        assert(!analysis_capture_build(original,1,1700000000,NULL,NULL,snapshot));
        analysis_capture_provider(test_snapshot);
    }
    fclose(sample);
    lx_source source={.name="Sample recorder",.caps=grants,.authorize=allow,.state=state};
    const lx_media_port port={.lock=lock,.unlock=unlock,.check=ready,.mount=mount_card,.unmount=unmount_card};
    lx_recorder recorder;
    assert(lx_recorder_bind(&recorder,&source,&port,&folder,&tunnel));
    lx_session s;
    assert(lx_init(&s,&source));
    while(fread(prefix,1,2,stdin)==2){
        size_t n=prefix[0]*256+prefix[1];
        if(n>sizeof q || fread(q,1,n,stdin)!=n)return 4;
        n=lx_handle(&s,q,n,out);
        prefix[0]=(uint8_t)(n>>8);prefix[1]=(uint8_t)n;
        if(fwrite(prefix,1,2,stdout)!=2||fwrite(out,1,n,stdout)!=n||fflush(stdout))return 5;
    }
    lx_end(&s);
    assert(!locked && !mounted && !recorder.opened);
    lx_folder_invalidate(&folder);
    return 0;
}
