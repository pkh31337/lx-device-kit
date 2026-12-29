// SPDX-License-Identifier: Apache-2.0
// The read-only product view must never initialize, repair, stage or erase files.
#include "lx_folder.h"
#include "analysis_store.h"
#include "analysis_crypto.h"
#include <assert.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool stop;
static bool cancel(void) { return stop; }
static uint64_t room(void) { return 800000000; }
static bool exists(const char *p) { struct stat st; return !stat(p,&st); }

int main(int argc,char **argv) {
    assert(argc==2 && !chdir(argv[1]) && exists(".synthetic") && !exists("LX"));
    lx_folder f;
    lx_snapshot s;
    assert(lx_folder_existing(&f,".",cancel,room));
    assert(lx_folder_snapshot(&f,&s)!=LX_OK && !exists("LX"));
    lx_folder_invalidate(&f);
    assert(lx_folder_init(&f,".",cancel,room));
    static const char name[]="badge_000002.opus";
    static const uint8_t cap[16]={1,2,3},data[4]={1,9,4,8};
    uint8_t hash[32];
    as_sha h;
    as_start(&h);as_update(&h,data,4);as_end(&h,hash);
    assert(!analysis_capture_start(name,cap));
    FILE *out=fopen(name,"wbx");
    assert(out && fwrite(data,1,4,out)==4 && !fclose(out));
    assert(!analysis_capture_finish(name,4,hash,0,1,1,true));
    assert(lx_folder_snapshot(&f,&s)==LX_OK && s.count==1);
    assert(f.original_bytes==4 && f.newest==2);
    lx_record before;
    assert(!lx_folder_list(&f,0,&before));
    lx_folder_invalidate(&f);
    assert(!f.original_bytes && !f.newest && !f.view.generation);
    char key[160];
    as_start(&h);as_update(&h,name,strlen(name));as_end(&h,hash);
    int base=snprintf(key,sizeof key,"LX/r2/%02x/",hash[0]);
    for(int i=0;i<32;++i) snprintf(key+base+2*i,3,"%02x",hash[i]);
    strcat(key,".b");
    assert(!unlink(key) && !unlink("LX/storage.a"));
    assert(lx_folder_existing(&f,".",cancel,room));
    assert(!lx_folder_snapshot(&f,&s) && s.count==1);
    assert(f.original_bytes==sizeof data && f.newest==2);
    lx_record r;
    assert(!lx_folder_list(&f,0,&r) && !memcmp(before.id,r.id,16) && !memcmp(cap,r.capture,16));
    uint8_t block[LX_MAX_READ];
    assert(!lx_folder_read(&f,&r,1,block,3) && !memcmp(block,data+1,3));
    assert(lx_folder_remove(&f,&r)==LX_DENIED);
    size_t size;
    assert(lx_folder_module(&f,LX_OP_ANALYSIS,(uint8_t[]){AS_INFO},1,block,&size)==LX_DENIED);
    assert(!exists(key) && !exists("LX/storage.a"));
    stop=true;
    assert(lx_folder_read(&f,&r,0,block,2)==LX_CANCELLED);
    stop=false;
    lx_folder_invalidate(&f);
    key[strlen(key)-1]='a';
    assert(!unlink(key));
    assert(!lx_folder_snapshot(&f,&s));
    assert(lx_folder_list(&f,0,&r)!=LX_OK && !exists(key) && exists(name));
    lx_folder_invalidate(&f);
    assert(!unlink("LX/storage.b"));
    assert(lx_folder_snapshot(&f,&s)!=LX_OK && !exists("LX/storage.a") && !exists("LX/storage.b"));
    puts("sealed view: no writes on blank, degraded, complete, cancelled and damaged cards");
}
