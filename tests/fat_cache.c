// SPDX-License-Identifier: Apache-2.0
// Exercise the IDF adapter against a volatile, byte-addressable fake disk.
// No device, disk image, or filesystem driver is accessed.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LX_FAT_CACHE 1
#define FF_FS_TINY 0
#define FF_VOLUMES 2
#define FF_MIN_SS 512
#define FF_MAX_SS 4096
enum { MALLOC_CAP_SPIRAM=1, MALLOC_CAP_8BIT=2, MALLOC_CAP_DMA=4, MALLOC_CAP_INTERNAL=8,
       FR_OK=0, RES_OK=0, CTRL_SYNC=0, CTRL_TRIM=4, BLOCKS=8192 };
typedef uint8_t BYTE;
typedef unsigned UINT, DRESULT;
typedef uint32_t LBA_t;
typedef struct {
    BYTE pdrv;
    UINT csize, n_fatent, database, ssize;
    BYTE win[512];
} FATFS;
typedef struct { struct { FATFS *fs; } obj; } FF_DIR;

static FATFS volume={.csize=8,.n_fatent=1002,.database=32,.ssize=512};
static int f_opendir(FF_DIR *d,const char *drive) {
    if(strcmp(drive,"0:")) return 1;
    d->obj.fs=&volume;
    return 0;
}
static int f_closedir(FF_DIR *d) { (void)d;return 0; }
static unsigned room=5000000, dma=50000, fail_alloc;
static size_t heap_caps_get_free_size(unsigned caps) {
    return (caps&MALLOC_CAP_DMA) ? dma : room;
}
static void *heap_caps_malloc(size_t n,unsigned caps) {
    return (fail_alloc & caps)?NULL:malloc(n);
}

static unsigned reads, writes, failure, maximum, sector_seen;
static BYTE disk[BLOCKS][512];
DRESULT __real_ff_disk_read(BYTE drive, BYTE *out,LBA_t sector,UINT count) {
    assert(count && sector < BLOCKS && count <= BLOCKS-sector);
    reads++;
    maximum = count;
    sector_seen=sector;
    if(count>1) {
        assert(sector>=volume.database && sector+count<=volume.database+volume.csize*(volume.n_fatent-2));
        assert((sector-volume.database)%volume.csize+count<=volume.csize);
    }
    if(failure && --failure==0) return 1;
    if(drive) memset(out,0x58,512*count);
    else memcpy(out,disk[sector],count*512);
    return RES_OK;
}
DRESULT __real_ff_disk_write(BYTE drive,const BYTE *in,LBA_t sector,UINT count) {
    assert(!drive && count && sector < BLOCKS && count <= BLOCKS-sector);
    writes++;
    memcpy(disk[sector],in,count*512);
    return failure?1:RES_OK;
}
DRESULT __real_ff_disk_ioctl(BYTE drive,BYTE cmd,void *arg) {
    assert(!drive && !arg);
    if(cmd==CTRL_TRIM) memset(disk,0,sizeof disk);
    return failure?1:RES_OK;
}
#include "../esp/lx_fat_cache.c"

static void check(unsigned sector) {
    assert(__wrap_ff_disk_read(0,volume.win,sector,1)==RES_OK);
    assert(!memcmp(volume.win,disk[sector],512));
}

int main(void) {
    for(unsigned i=0;i<BLOCKS;i++) memset(disk[i],i%251,512);
    check(32);check(32);assert(reads==2);
    lx_fat_cache_start(0);
    check(32);check(32);assert(reads==3);
    check(33);assert(maximum==4 && sector_seen==33);
    check(34);check(35);check(36);assert(reads==4);
    check(37);assert(maximum==3);
    check(38);check(39);assert(reads==5);
    check(40);assert(maximum==4);
    check(16);check(16);assert(reads==8); // outside the data area
    check(8032);check(8032);assert(reads==10);
    BYTE temp[4096];
    assert(!__wrap_ff_disk_read(0,temp,32,1));
    assert(!__wrap_ff_disk_read(0,temp,32,1) && reads==12);
    assert(!__wrap_ff_disk_read(1,volume.win,32,1) && volume.win[0]==0x58);
    check(32);assert(reads==13);
    memset(temp,0xc5,sizeof temp);
    assert(!__wrap_ff_disk_write(0,temp,32,8) && writes==1);
    check(32);check(38);assert(reads==15);
    failure=1;
    memset(temp,0x3a,sizeof temp);
    assert(__wrap_ff_disk_write(0,temp,32,1));
    failure=0;check(32);check(38);assert(reads==17);
    failure=1;assert(__wrap_ff_disk_read(0,temp,73,1));
    check(32);assert(reads==19);
    failure=1;check(33);assert(reads==21 && maximum==1);
    check(34);assert(reads==22);
    failure=1;assert(__wrap_ff_disk_ioctl(0,CTRL_SYNC,NULL));
    failure=0;check(34);assert(reads==23);
    assert(!__wrap_ff_disk_ioctl(0,CTRL_TRIM,NULL));
    check(34);assert(reads==24);
    // A fragmented month directory can occupy clusters an exact number
    // of table widths apart. Its working set still fits. No more disk
    // reads are needed on the second lookup, including distant aliases.
    drop();
    for(unsigned i=0;i<14;i++) for(unsigned j=0;j<8;j++) check(64+512*i+j);
    unsigned cold=reads;
    for(unsigned i=0;i<14;i++) for(unsigned j=0;j<8;j++) check(64+512*i+j);
    assert(reads==cold);
    for(unsigned i=0;i<14;i+=2) {
        memset(temp,93+i,sizeof temp);
        assert(!__wrap_ff_disk_write(0,temp,64+512*i,8));
    }
    for(unsigned i=0;i<14;i++) for(unsigned j=0;j<8;j++) check(64+512*i+j);
    // A remount of another medium at the same drive never reuses sectors.
    lx_fat_cache_stop();
    memset(disk[34],0xaa,512);
    lx_fat_cache_start(0);
    check(34);
    unsigned rng=1;
    for(unsigned i=0;i<80000;i++) {
        rng=rng*1664525u+1013904223u;
        unsigned sector=(rng>>8)%8000+32;
        if((rng&15u)==0) {
            memset(temp,rng>>24,sizeof temp);
            assert(!__wrap_ff_disk_write(0,temp,sector,1+(rng>>16)%8));
        }
        check(sector);
    }
    lx_fat_cache_stop();
    // On a 32 KiB cluster, start small and extend a sequential walk.
    // Cross neither the end of the cluster nor the available DMA budget.
    volume.csize=64;volume.n_fatent=127;
    dma=70000;lx_fat_cache_start(0);
    for(unsigned i=32;i<37;++i) check(i);
    assert(maximum==4);
    check(37);assert(maximum==16 && sector_seen==37);
    for(unsigned i=38;i<85;++i) check(i);
    check(85);assert(maximum==11 && sector_seen==85);
    for(unsigned i=86;i<96;++i) check(i);
    dma=50000;
    check(96);assert(maximum==4 && sector_seen==96);
    dma=0;
    for(unsigned i=97;i<100;++i) check(i);
    check(100);assert(maximum==1);
    dma=70000;fail_alloc=MALLOC_CAP_DMA;
    check(101);assert(maximum==1);
    fail_alloc=0;failure=1;
    check(102);assert(maximum==1);
    check(103);assert(maximum==1);
    check(104);assert(maximum==4);
    lx_fat_cache_stop();
    volume.ssize=4096;
    lx_fat_cache_start(0);assert(!cache.lines);
    volume.ssize=512;
    room=0;lx_fat_cache_start(0);assert(!cache.lines);
    room=5000000;fail_alloc=MALLOC_CAP_SPIRAM;
    lx_fat_cache_start(0);assert(!cache.lines);
    fail_alloc=0;dma=0;
    lx_fat_cache_start(0);assert(cache.lines);
    check(32);check(33);assert(maximum==1);
    lx_fat_cache_stop();
    puts("OK FAT directory cache, 80000 checks, bypass, prefetch, write faults and card swap");
}
