// SPDX-License-Identifier: Apache-2.0
#include "lx_migrate.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

static const uint8_t nonce[16]={42},board[32]={12},image[32]={46},phone[32]={3};
static bool piece(lx_migration *m,unsigned i,uint8_t *payload) {
    uint8_t data[19]={'M',(uint8_t)i};
    unsigned n=i<4?17:16;
    memcpy(data+2,i==5?payload:payload+i*17,n);
    return lx_migration_write(m,true,4,data,n+2);
}
static void start(lx_migration *m) {
    uint8_t out[88];
    assert(lx_migration_start(m,true,0,120000,nonce,board,5,image));
    assert(lx_migration_read(m,true,1,out));
    assert(!memcmp(out,"LXM2",4) && out[7]==5 && !memcmp(out+8,board,32) &&
           !memcmp(out+40,image,32) && !memcmp(out+72,nonce,16));
}
int main(int argc,char **argv) {
    (void)argv;
    lx_migration m;
    lx_prepared got;
    uint8_t body[84]={0},out[88],buf[20];
    memcpy(body,nonce,16);memcpy(body+16,board,32);memcpy(body+48,phone,32);body[83]=5;
    if(argc>1) {
        // Host pipe for an independent client.
        assert(lx_migration_start(&m,true,0,120000,nonce,board,5,image));
        for(int c;(c=getchar())!=EOF;) {
            if(!c) {
                if(!lx_migration_read(&m,true,1,out)) return 2;
                if(fwrite(out,1,88,stdout)!=88) return 3;
            } else {
                if(c>20 || fread(buf,1,(size_t)c,stdin)!=(size_t)c) return 4;
                putchar(lx_migration_write(&m,true,2,buf,(size_t)c)?1:0);
            }
            fflush(stdout);
        }
        return lx_migration_take(&m,3,&got) && got.rights==5 && !memcmp(got.phone,phone,32)?0:5;
    }
    assert(!lx_migration_start(&m,false,0,1,nonce,board,1,NULL));
    assert(!lx_migration_start(&m,true,0,120001,nonce,board,5,image));
    assert(!lx_migration_start(&m,true,UINT64_MAX,1,nonce,board,5,image));
    for(unsigned k=0;k<6;k++) {
        start(&m);
        for(unsigned i=0;i<k;i++) assert(piece(&m,i,body));
        assert(!lx_migration_take(&m,5,&got) && !got.rights);
    }
    for(unsigned k=0;k<84;k++) {
        if(k>=48 && k<80) continue;
        start(&m);
        body[k]^=128;
        for(unsigned i=0;i<4;i++) assert(piece(&m,i,body));
        assert(!piece(&m,4,body));
        assert(!lx_migration_take(&m,5,&got));
        body[k]^=128;
    }
    start(&m);
    assert(!piece(&m,1,body));
    start(&m);
    assert(!lx_migration_read(&m,false,2,out) && !out[0]);
    start(&m);
    assert(!lx_migration_read(&m,true,120000,out));
    start(&m);
    assert(!lx_migration_write(&m,false,3,body,19));
    start(&m);
    for(unsigned i=0;i<5;i++) assert(piece(&m,i,body));
    assert(!piece(&m,5,body));
    start(&m);
    for(unsigned i=0;i<5;i++) assert(piece(&m,i,body));
    assert(lx_migration_read(&m,true,4,out) && !memcmp(out,"LXR2",4) && !memcmp(out+40,phone,32));
    assert(piece(&m,5,body) && lx_migration_take(&m,5,&got) && got.rights==5);
    assert(!memcmp(phone,got.phone,32));
    assert(!lx_migration_take(&m,5,&got) && !got.rights);
    return 0;
}
