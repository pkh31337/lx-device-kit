// SPDX-License-Identifier: Apache-2.0
// Read-through cache for the directory sectors repeatedly visited during
// long-name lookup and FAT short-alias selection. Writes are never queued.
// This module owns no card, disk driver or mount. All operations, including
// detach and format, are serialized by the application's SD owner.
#include "lx_fat_cache.h"
#include "ff.h"
#include "diskio.h"
#include "esp_heap_caps.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if FF_FS_TINY || defined(CONFIG_FATFS_USE_DYN_BUFFERS)
#error "Directory caching requires separate, fixed FatFs windows"
#endif

DRESULT __real_ff_disk_read(BYTE, BYTE *, LBA_t, UINT);
DRESULT __real_ff_disk_write(BYTE, const BYTE *, LBA_t, UINT);
DRESULT __real_ff_disk_ioctl(BYTE, BYTE, void *);

enum { SECTOR = 512, MAX_SLOTS = 2048, SHORT_RUN = 4, LONG_RUN = 16 };
typedef struct {
    LBA_t sector;
    uint16_t next;
    BYTE recent;
    BYTE data[SECTOR];
} line;

static struct {
    line *lines;
    uint16_t *buckets;
    BYTE *window;
    BYTE drive;
    unsigned slots, cluster, hand, sequential;
    LBA_t base, previous;
    uint64_t sectors;
} cache;

static void drop(void) {
    if (!cache.lines) return;
    memset(cache.buckets, 0, cache.slots * sizeof(uint16_t));
    for (unsigned i = 0; i < cache.slots; ++i) cache.lines[i].sector = 0;
    cache.previous = 0;
    cache.sequential = 0;
    cache.hand = 0;
}

void lx_fat_cache_stop(void) {
    free(cache.lines);
    memset(&cache, 0, sizeof cache);
}

void lx_fat_cache_start(unsigned drive) {
    lx_fat_cache_stop();
    if (drive >= FF_VOLUMES || drive > 9) return;
    char name[3] = {(char)('0' + drive), ':', 0};
    FF_DIR dir;
    if (f_opendir(&dir, name) != FR_OK) return;
    FATFS *fs = dir.obj.fs;
    if (f_closedir(&dir) != FR_OK || !fs || fs->pdrv != drive ||
        !fs->csize || fs->n_fatent <= 2 || !fs->database) return;
#if FF_MAX_SS != FF_MIN_SS
    if (fs->ssize != SECTOR) return;
#elif FF_MAX_SS != 512
    return;
#endif
    // Recording FIFO and radio buffers take precedence. A small or
    // fragmented heap must leave the stock implementation available.
    unsigned caps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    size_t room = heap_caps_get_free_size(caps);
    for (unsigned n = MAX_SLOTS; n >= 128; n >>= 1) {
        size_t bytes = n * (sizeof(line) + sizeof(uint16_t));
        if (room < bytes + 1024 * 1024) continue;
        cache.lines = heap_caps_malloc(bytes, caps);
        if (cache.lines) {
            cache.slots = n;
            cache.buckets = (uint16_t *)(cache.lines + n);
            break;
        }
    }
    if (!cache.lines) return;
    cache.drive = fs->pdrv;
    cache.window = fs->win;
    cache.cluster = fs->csize;
    cache.base = fs->database;
    cache.sectors = (uint64_t)(fs->n_fatent - 2) * fs->csize;
    drop();
}

// Directory clusters can be many allocation units apart. Use the whole
// pool even when hundreds of those sectors map to the same bucket.
// Links are one-based. A zero sector cannot occur in the data area.
static uint16_t *bucket(LBA_t sector) {
    uint32_t hash = (uint32_t)sector ^ (uint32_t)(sector >> 11);
    return cache.buckets + (hash & (cache.slots - 1u));
}

static uint16_t *link_for(LBA_t sector) {
    uint16_t *link = bucket(sector);
    while (*link) {
        line *entry = cache.lines + (*link - 1);
        if (entry->sector == sector) break;
        link = &entry->next;
    }
    return link;
}

static void invalidate(LBA_t sector) {
    uint16_t *link = link_for(sector);
    if (!*link) return;
    line *entry = cache.lines + (*link - 1);
    *link = entry->next;
    entry->sector = 0;
}

static line *insert(LBA_t sector) {
    // Read-ahead can overlap an existing entry. Never create an alias
    // that would remain valid after the next write.
    uint16_t index = *link_for(sector);
    if (index) return cache.lines + (index - 1);
    line *entry;
    // Second chance. At worst one revolution clears all reference bits.
    for (;;) {
        index = cache.hand + 1;
        entry = cache.lines + cache.hand;
        cache.hand = index & (cache.slots - 1u);
        if (!entry->sector || !entry->recent) break;
        entry->recent = 0;
    }
    if (entry->sector) invalidate(entry->sector);
    uint16_t *head = bucket(sector);
    entry->next = *head;
    *head = index;
    entry->sector = sector;
    return entry;
}

DRESULT __wrap_ff_disk_read(BYTE drive, BYTE *dst, LBA_t sector, UINT count) {
    if (!cache.lines || drive != cache.drive)
        return __real_ff_disk_read(drive, dst, sector, count);
    if (count != 1 || dst != cache.window || sector < cache.base ||
        sector - cache.base >= cache.sectors) {
        // File data, including the audio and sealed identities, always
        // reaches the driver. Never treat the FAT or FSInfo as a directory.
        DRESULT e = __real_ff_disk_read(drive, dst, sector, count);
        if (e != RES_OK) drop();
        return e;
    }
    const uint16_t index = *link_for(sector);
    if (!cache.previous || cache.previous != sector - 1) cache.sequential = 0;
    else if (cache.sequential <= SHORT_RUN) ++cache.sequential;
    cache.previous = sector;
    if (index) {
        line *entry = cache.lines + (index - 1);
        memcpy(dst, entry->data, SECTOR);
        entry->recent = 1;
        return RES_OK;
    }
    // Start small for short directories. Extend a continuous walk only
    // after the first four sectors were actually used. Keep all reads
    // within this cluster and give DMA memory back before Wi-Fi can start.
    unsigned n = 1;
    BYTE *buf = dst;
    if (cache.sequential) {
        unsigned dma = MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL;
        size_t room = heap_caps_get_free_size(dma);
        unsigned left = cache.cluster - (unsigned)((sector - cache.base) % cache.cluster);
        unsigned ahead = cache.sequential > SHORT_RUN && room >= 57344 ? LONG_RUN : SHORT_RUN;
        if (room >= 49152 && left > 1) {
            unsigned span = left < ahead ? left : ahead;
            if ((LBA_t)(sector + span - 1) >= sector) {
                BYTE *scratch = heap_caps_malloc(span * SECTOR, dma);
                if (scratch) { buf = scratch; n = span; }
            }
        }
    }
    DRESULT e = __real_ff_disk_read(drive, buf, sector, n);
    if (e != RES_OK) {
        if (n > 1) free(buf);
        drop();
        return n == 1 ? e : __real_ff_disk_read(drive, dst, sector, 1);
    }
    if (n > 1) memcpy(dst, buf, SECTOR);
    for (unsigned i = 0; i < n; ++i) {
        line *entry = insert(sector + i);
        entry->recent = 1;
        memcpy(entry->data, buf + SECTOR * i, SECTOR);
    }
    if (n > 1) free(buf);
    return RES_OK;
}

DRESULT __wrap_ff_disk_write(BYTE drive, const BYTE *src, LBA_t sector, UINT count) {
    if (!cache.lines || drive != cache.drive)
        return __real_ff_disk_write(drive, src, sector, count);
    // Invalidate before submitting even a partial or ultimately failed write.
    if (count >= cache.slots) drop();
    else for (UINT i = 0; i < count; ++i) {
        invalidate(sector + i);
    }
    DRESULT e = __real_ff_disk_write(drive, src, sector, count);
    if (e != RES_OK) drop();
    return e;
}

DRESULT __wrap_ff_disk_ioctl(BYTE drive, BYTE cmd, void *arg) {
    DRESULT e = __real_ff_disk_ioctl(drive, cmd, arg);
    if (cache.lines && drive == cache.drive && (cmd == CTRL_TRIM || e != RES_OK)) drop();
    return e;
}
