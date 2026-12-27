// SPDX-License-Identifier: Apache-2.0
// Desktop test runner only. No network, microphone, real registration or
// caller-supplied storage path. All synthetic originals are disposable.
#if !defined(LX_PRACTICE_HOST) || defined(ESP_PLATFORM) || defined(ARDUINO)
#error "Host-only exercise"
#endif
#include "lx_access.h"
#include "lx_device.h"
#include "analysis_store.h"
#include "factory.h"
#include "sample.inc"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

extern bool practice_source(lx_source *, const char *);
static const uint32_t reading=LX_CAP_STATE_READ | LX_CAP_RECORD_READ |
                              LX_CAP_ANALYSIS_READ | LX_CAP_COPY_READ;
static const uint8_t reader[32]={1}; // local placeholder, never a credential
static lx_access controls;
static uint8_t store[LX_ACCESS_SIZE];
static uint32_t requested;

static bool save(void *ctx, const uint8_t *bytes, size_t n) {
    (void)ctx;
    if (n!=sizeof store) return false;
    memcpy(store,bytes,n);
    return true;
}

bool practice_rights(uint32_t *rights) {
    *rights=lx_access_rights(&controls,reader) & requested;
    return *rights!=0;
}

// The host supplies the simulated user choices separately from the wire.
// Verify that the controller decision survives reopening the local table.
static bool approve(uint32_t caps, const char *mode) {
    bool both=!strcmp(mode,"both") || !strcmp(mode,"withdraw");
    bool device=both || !strcmp(mode,"device");
    bool phone=both || !strcmp(mode,"phone");
    if (!device && !phone && strcmp(mode,"read")) return false;
    requested=phone ? caps : reading;
    if (!lx_access_init(&controls,caps,NULL,0,save,NULL) ||
        !lx_access_open(&controls,10,30000,device ? caps : reading) ||
        !lx_access_present(&controls,reader,11) ||
        !lx_access_accept(&controls,reader,12)) return false;
    return lx_access_init(&controls,caps,store,sizeof store,save,NULL);
}

static bool seed(void) {
    for (unsigned i=1; i<=13; i++) {
        char name[40];
        uint8_t capture[16]={(uint8_t)i};
        int n=snprintf(name,sizeof name,"260101_1200%02u_badge_%06u.opus",i,i);
        if (n<=0 || (size_t)n>=sizeof name || analysis_capture_start(name,capture)) return false;
        FILE *f=fopen(name,"wbx");
        if (!f) return false;
        size_t done=fwrite(sample_file,1,sizeof sample_file,f);
        if (fclose(f) || done!=sizeof sample_file ||
            analysis_capture_finish(name,sizeof sample_file,sample_sha,0,
                                    LX_SAMPLE_PACKETS,LX_SAMPLE_PACKETS,true)) return false;
    }
    return true;
}

int main(int argc, char **argv) {
    char temp[]="practice-XXXXXX";
    if (argc!=3 || strcmp(argv[1],"--practice") || !mkdtemp(temp) || chdir(temp)) return 2;
    lx_source source;
    lx_session session;
    if (!practice_source(&source,LX_FACTORY_NAME) || !approve(source.caps,argv[2]) ||
        !seed() || !lx_init(&session,&source)) return 3;
    bool withdraw=!strcmp(argv[2],"withdraw");
    uint8_t h[2],in[LX_MAX_MESSAGE],out[LX_MAX_MESSAGE];
    int result=0;
    while (fread(h,1,2,stdin)==2) {
        size_t n=h[0]*256+h[1];
        if (!n || n>sizeof in || fread(in,1,n,stdin)!=n) { result=4; break; }
        size_t size=lx_handle(&session,in,n,out);
        if (!size) { result=5; break; }
        if (withdraw) {
            // Remove management immediately after the initial OPEN.
            if (!lx_access_restrict(&controls,reader,reading)) { result=6; break; }
            withdraw=false;
        }
        h[0]=(uint8_t)(size>>8);
        h[1]=(uint8_t)size;
        if (fwrite(h,1,2,stdout)!=2 || fwrite(out,1,size,stdout)!=size || fflush(stdout)) {
            result=7;
            break;
        }
    }
    lx_end(&session);
    return ferror(stdin)?8:result;
}
