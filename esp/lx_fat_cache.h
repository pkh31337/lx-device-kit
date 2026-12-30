// SPDX-License-Identifier: Apache-2.0
#pragma once

// Optional IDF accelerator. Only one serialized SD mount may opt in.
// Start after mounting a 512-byte sector volume and stop before unmount.
// Do not modify the volume out of band. No allocation is required to record.
#ifdef LX_FAT_CACHE
void lx_fat_cache_start(unsigned drive);
void lx_fat_cache_stop(void);
#else
static inline void lx_fat_cache_start(unsigned drive) { (void)drive; }
static inline void lx_fat_cache_stop(void) {}
#endif
