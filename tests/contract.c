// SPDX-License-Identifier: Apache-2.0
// This is a body-level conformance test on synthetic data, never an endpoint.
#include "tone.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t ticks;
static bool permission;
static uint64_t now(void) { return ticks; }
static void wait_ms(unsigned ms) { ticks+=ms; }
static bool approved(void) { return permission; }
static void light(bool enabled) { (void)enabled; }
static lx_result revoke(void *ctx) { (void)ctx;return LX_OK; }
static uint8_t nibble(char c) {
    if(c>='0' && c<='9') return (uint8_t)(c-'0');
    if(c>='a' && c<='f') return (uint8_t)(c-'a'+10);
    exit(2);
}

int main(int argc, char *argv[]) {
    if(argc!=3) return 1;
    permission=!strcmp(argv[2],"yes");
    lx_tone state={.millis=now,.wait_ms=wait_ms,.confirm_live=approved,.indicator=light};
    lx_source src=lx_tone_source(&state,"Kit A",(uint8_t)atoi(argv[1]));
    src.revoke=revoke;
    lx_session s;
    lx_init(&s,&src);
    char line[2*LX_MAX_MESSAGE+3];
    while(fgets(line,sizeof(line),stdin)) {
        size_t len=strcspn(line,"\r\n");
        if(len%2 || len>2*LX_MAX_MESSAGE) return 2;
        uint8_t data[LX_MAX_MESSAGE], out[LX_MAX_MESSAGE];
        for(size_t i=0;i<len/2;++i) data[i]=(uint8_t)(nibble(line[i*2])*16+nibble(line[i*2+1]));
        size_t n=lx_handle(&s,data,len/2,out);
        if(!n) { puts("disconnect"); break; }
        for(size_t i=0;i<n;++i) printf("%02x",out[i]);
        putchar('\n');
    }
    lx_end(&s);
    return 0;
}
