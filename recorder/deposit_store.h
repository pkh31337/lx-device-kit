// SPDX-License-Identifier: Apache-2.0
// Copies sent by a phone. The device keeps the sealed archive separately.
//
// A record that exists only on a phone (made with the phone's microphone, imported, or whose
// recording was deleted from the card) is kept on the device's card as one file, so that another
// phone registered with the device can take it. The file is the phone app's own archive of a
// record; the device does not look inside. It knows the size and the SHA-256 the phone said, and
// keeps the file only once all of it has come and the checksum is right.
//
//   LX/phone/<id>.part   what has come so far
//   LX/phone/<id>.new    what it is to be: size, time, checksum, a line of text for lists
//   LX/phone/<id>.lxz    the record, kept
//   LX/phone/<id>.head   what the kept record is (the .new it came with)
//
// (<id>: 16 bytes the phone chose for the record, as 32 hex digits.) These files are apart from
// what the device recorded itself (the *badge_*.opus files at the top of the card and their
// SHA256SUMS): a record from a phone is not a recording the device can vouch for.
//
// The caller checks the authenticated grant before dispatch. The first byte of a
// request identifies an operation. The status in an answer is one of the AS_ codes
// in analysis_store.h. Files use DP_WRITE / DP_READ or the byte-range functions
// below. The storage contract is the same for both transports. See lx_folder.c
// and lx_folder_bulk.c for adapters. Keep each operation serialized.
//
// Portable C, independent of the RTOS and Bluetooth stack. See tests/volume.c
// for the file-based implementation and its recovery tests.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DEPOSIT_ID_LEN     16
#define DEPOSIT_SUM_LEN    32
#define DEPOSIT_LABEL_MAX  160
#ifndef DEPOSIT_MAX_BYTES
#define DEPOSIT_MAX_BYTES  (200u * 1024u * 1024u)        // one record (eight hours of audio are 87 MB)
#endif
#ifndef DEPOSIT_KEEP_FREE
#define DEPOSIT_KEEP_FREE  (64ull * 1024ull * 1024ull)   // left on the card for recordings
#endif
#ifndef DEPOSIT_MAX_COUNT
#define DEPOSIT_MAX_COUNT  200
#endif
// Legacy copy commands carry u32 lengths and reserve 0xffff as the end cursor.
// Independent of the 64-bit recording catalogue.
#if DEPOSIT_MAX_BYTES < 1 || DEPOSIT_MAX_BYTES > 4294967295ULL || DEPOSIT_MAX_COUNT < 1 || DEPOSIT_MAX_COUNT > 65534
#error "Copy policy cannot be represented by the legacy storage adapter"
#endif
#define DEPOSIT_READ_MAX   32768                         // the most one answer carries
#define DEPOSIT_LIST_ROOM  3000                          // entries in one answer, in bytes

// Requests. All numbers little endian.
//   DP_INFO                                          -> version (1), u32 most bytes of one record,
//                                                       u16 records kept, u32 room left in kB
//   DP_BEGIN   id, u32 size, u32 time, sum, n, label -> u32 bytes there, u32 size, kept (1 byte)
//   DP_WRITE   id, u32 offset, bytes                 -> u32 bytes there (unchanged when the offset
//                                                       is not where the file ends)
//   DP_COMMIT  id                                    -> u32 size
//   DP_LIST    u16 from                              -> u16 records kept, u16 next (0xFFFF: none),
//                                                       then entries: id, u32 size, u32 time, n, label
//   DP_READ    id, u32 offset, u32 length            -> the bytes (fewer at the end of the file)
//   DP_DELETE  id [, sum]                            -> nothing (with sum: kept copy only)
// Optional fourth DP_LIST byte: 1 adds the expected SHA-256 to
// each kept entry, 2 lists unfinished uploads with SHA-256 and u32 bytes received.
//   DP_DISCARD id, sum, u32 received                 -> drop just that unfinished upload
enum { DP_INFO = 0x60, DP_BEGIN, DP_WRITE, DP_COMMIT, DP_LIST, DP_READ, DP_DELETE, DP_DISCARD };

typedef bool (*deposit_reply_fn)(void *ctx, uint8_t status, uint32_t offset, uint32_t total,
                                 const void *data, size_t size);
typedef struct {
    // Asked between blocks of a long job (a checksum over the whole file): true ends it.
    bool     (*stop)(void);
    uint64_t (*free_bytes)(void);
} deposit_hooks_t;

void deposit_init(const char *root, const deposit_hooks_t *hooks);

// True when [q] is one of the requests above (and not one about analysis results).
bool deposit_is_request(const uint8_t *q, size_t n);
void deposit_handle(const uint8_t *q, size_t n, deposit_reply_fn reply, void *ctx);

// The bytes of a record straight to and from the card, for the Wi-Fi path. One at a time.
// 0, or an AS_ code. put: goes on from where the file ends, which is [there]; [size] is what
// the record is to be. get: [size] is the whole file's.
// Validate an existing copy or upload before bulk I/O. The caller holds
// the same volume lock through open, transfer and close.
// Used by the shared profile before BEGIN under the media lock. Replacing
// a sealed copy needs its prior digest. Unrelated partial data is retained.
int deposit_guard(const uint8_t id[DEPOSIT_ID_LEN],const uint8_t sum[DEPOSIT_SUM_LEN],
                  uint32_t size,const uint8_t *prior);
int deposit_match(const uint8_t id[DEPOSIT_ID_LEN], const uint8_t sum[DEPOSIT_SUM_LEN],
                  uint32_t size, uint32_t offset, bool upload);
int    deposit_put_open(const uint8_t id[DEPOSIT_ID_LEN], uint32_t *size, uint32_t *there);
size_t deposit_put_write(const uint8_t *data, size_t n);     // what was written: less than n when the card fails
uint32_t deposit_put_close(void);                            // the bytes there now
int    deposit_get_open(const uint8_t id[DEPOSIT_ID_LEN], uint32_t offset, uint32_t *size);
size_t deposit_get_read(uint8_t *buf, size_t room);
void   deposit_get_close(void);

// Closes whatever is open (before the card is unmounted).
void deposit_pause(void);
