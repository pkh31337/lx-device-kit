// SPDX-License-Identifier: Apache-2.0
// Local pipes only. Never deploy this scripted authorization to a device.
#include <stdio.h>
#include <string.h>
#include "lx_device.h"
#include "factory.h"

extern lx_source lx_file_source(const char *);
static bool allow(void *ctx,uint32_t *grants)
{
    (void)ctx;
    *grants=LX_CAP_RECORD_READ;
    return true;
}

int main(int argc,char **argv)
{
    if(argc!=2 || strcmp(argv[1],"--test")) return 2;
    lx_source source=lx_file_source(LX_FACTORY_NAME);
    if(source.caps!=LX_CAP_RECORD_READ || source.authorize) return 3;
    source.authorize=allow;
    lx_session session;
    if(!lx_init(&session,&source)) return 4;
    uint8_t h[2],q[LX_MAX_MESSAGE],r[LX_MAX_MESSAGE];
    while(fread(h,1,2,stdin)==2) {
        size_t n=h[0]*256+h[1];
        if(!n || n>sizeof q || fread(q,1,n,stdin)!=n) return 5;
        size_t size=lx_handle(&session,q,n,r);
        if(!size) return 6;
        h[0]=(uint8_t)(size>>8);h[1]=(uint8_t)size;
        if(fwrite(h,1,2,stdout)!=2 || fwrite(r,1,size,stdout)!=size || fflush(stdout)) return 7;
    }
    lx_end(&session);
    return ferror(stdin)?8:0;
}
