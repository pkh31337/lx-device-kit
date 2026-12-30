// SPDX-License-Identifier: Apache-2.0
// Durable, immutable analysis bundles. The caller owns/mounts the filesystem and serializes
// calls. No BLE or RTOS dependency: the same implementation runs in the host fault tests.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ANALYSIS_REQUEST_MAX 4096
#define ANALYSIS_BUNDLE_MAX (8u * 1024u * 1024u)
#define ANALYSIS_CHECKPOINT (32u * 1024u)
#define ANALYSIS_HEAD_SIZE 124
#define ANALYSIS_NAME_SIZE 40
#define ANALYSIS_WIRE 0x40

enum {
    AS_INFO = 1,
    AS_HEAD = 2,
    AS_BEGIN = 3,
    AS_WRITE = 4,
    AS_STATUS = 5,
    AS_COMMIT = 6,
    AS_READ = 7,
    AS_RELEASE = 8,
    AS_DOCUMENTS = 9,
    AS_SOURCE = 10,
    AS_RELATED = 11,
    AS_REFERENCES = 12,
    AS_LEASE = 13,
    AS_PREVIOUS = 14,
    AS_DELETE_VERIFIED = 15,
    AS_HISTORY_READ = 16,
    AS_HISTORY_APPEND = 17,
    AS_CAPTURE_PROOF = 18,
    // Read-only directory search. A hit must still pass AS_SOURCE.
    AS_CAPTURE_HINT = 19,
    AS_CAPTURE_FIND = 20,
    // Optional discovery only. [21, volume:16] -> volume:16 and 8192
    // candidate bits (file number modulo 8192, least significant bit first).
    // Always inspect the actual head before reading, writing or deleting.
    AS_RESULT_HINTS = 21,
    // INFO bit 128. [22, volume:16, token:16]. Start with zero. While
    // incomplete the reply is volume:16, next:16. Zero next is final
    // and is followed by the same 1024-byte bitmap as AS_RESULT_HINTS.
    AS_RESULT_PAGE = 22
};
enum {
    AS_OK = 0,
    AS_RECORDING = 1,
    AS_NO_CARD = 2,
    AS_MISSING = 3,
    AS_BUSY = 4,
    AS_STOPPED = 5,
    AS_IO = 6,
    AS_UNSUPPORTED = 7,
    AS_CONFLICT = 9,
    AS_LIMIT = 10,
    AS_CORRUPT = 11,
    AS_VOLUME = 12,
    AS_DELETED = 13,
    AS_FORMAT = 14,
    AS_SPACE = 15
};

typedef bool (*analysis_reply_fn)(void *ctx, uint8_t status, uint32_t offset, uint32_t total,
                                  const void *data, size_t size);
typedef struct {
    // Called between disk blocks. Must yield to the scheduler and return true on cancellation.
    bool (*stop)(void);
    uint64_t (*free_bytes)(void);
    bool (*source_removed)(const char *name);
} analysis_hooks_t;

// Resolve a leaf supplied by the protocol. Two copies of the same leaf are
// ambiguous and must not be read or removed by guessing a directory.
int analysis_audio_path(const char *name, char out[256], bool create);
// Resolve either a complete file or its .part. AS_MISSING means neither
// exists. A journal must agree with the returned directory before replay.
int analysis_recovery_path(const char *name, char out[256]);
void analysis_init(const char *root, const analysis_hooks_t *hooks);
// Optional immutable capture metadata. Install AFTER each analysis_init.
// Reader must only retrieve the original snapshot, never sign on demand or
// use the current clock. Return AS_MISSING if absent. See docs/PROTOCOL.md.
#define LX_CAPTURE_PROOF_SIZE 180
typedef int (*analysis_capture_reader)(const uint8_t source[68], uint8_t proof[LX_CAPTURE_PROOF_SIZE]);
void analysis_capture_provider(analysis_capture_reader reader);
// For a board writer only, after closing and identifying the recording.
// Clock: 0 absent, 1 valid UTC start, 2 present but invalid (seconds must be 0).
// Signers receive a SHA-256 digest, return fixed-width big-endian P-256 r || s.
// Save the snapshot alongside the original only on AS_OK.
typedef bool (*analysis_capture_signer)(const uint8_t digest[32], uint8_t signature[64]);
int analysis_capture_build(const uint8_t source[68], uint8_t clock, uint32_t start_utc,
                           const uint8_t key_id[32], analysis_capture_signer signer,
                           uint8_t proof[LX_CAPTURE_PROOF_SIZE]);
// Non-mutating lookups for a card shared read-only. Requires the writer's
// sealed metadata. Does not initialize a volume or repair a damaged mirror.
int analysis_existing_volume(uint8_t id[16]);
int analysis_existing_record(const char *name, uint8_t id[16], uint8_t hash[32],
                             uint32_t *bytes, uint8_t source[32]);
void analysis_handle(const uint8_t *request, size_t size, analysis_reply_fn reply, void *ctx);
// Flush a durable checkpoint and close every file before the volume is unmounted.
int analysis_pause(void);
// Persist a tombstone before deleting an audio file. Old uploads cannot resurrect its result.
int analysis_delete(const char *name);
// Before recovering a partial recording, finish any interrupted verified deletion.
// 0 permits recovery; AS_DELETED means deletion won; other errors leave the source intact.
int analysis_prepare_recovery(const char *name);
// An interrupted publication can already have a durable frame count and an
// exact reference. Validate these in the same pass that checks the Ogg pages.
typedef struct {
    bool finished;
    uint32_t frames, bytes;
    uint8_t hash[32];
} analysis_recovery_t;
int analysis_prepare_take_recovery(const char *name, const uint8_t capture[16],
                                   analysis_recovery_t *expected);
// A bounded fragment assembler for commands that must also work at ATT MTU 23.
int analysis_fragment(const uint8_t *frame, size_t size, uint16_t *request_id, const uint8_t **body,
                      size_t *body_size);
void analysis_fragment_reset(void);

// Called by the recording writer while it owns the mounted card, never by a BLE callback.
int analysis_capture_start(const char *name, const uint8_t *capture);
// Writer-only checks. A candidate filename must have no previous references,
// including tombstones. Recovery may touch only a previously begun take.
// Optional reverse catalog. Only the serialized local writer may fill it.
// A match is a candidate. Always re-check the source before using it.
// Call only while idle, once per root entry. False ends the slice series.
// Passing false also cancels the cursor. Always call analysis_pause before unmount.
bool analysis_catalog_idle(bool writable);
int analysis_catalog_add(const char *name);
int analysis_catalog_find(const uint8_t volume[16], const uint8_t capture[16],
                          char name[ANALYSIS_NAME_SIZE]);
int analysis_capture_available(const char *name);
int analysis_capture_matches(const char *name,const uint8_t capture[16]);
// Check journal ownership and absence of any finish or reference before
// removing a work file that contains no playable samples.
int analysis_capture_unfinished(const char *name,const uint8_t capture[16]);
int analysis_capture_abandon(const char *name);          // the recording was discarded unfinished
int analysis_capture_finish(const char *name, uint32_t bytes, const uint8_t *hash,
                            uint32_t first, uint32_t until, uint32_t frames, bool whole);
// Only after checking the journal, pending deletion and complete Ogg pages.
// Never promotes a recovered prefix to a complete take.
int analysis_capture_recovered(const char *name, const uint8_t capture[16], uint32_t frames);

#ifdef __cplusplus
}
#endif
