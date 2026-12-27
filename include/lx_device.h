// SPDX-License-Identifier: Apache-2.0
// One context per protected link. Never infer identity or permissions from labels.
#pragma once
#include "lx_wire.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { LX_FORMAT_OGG=1, LX_FORMAT_WAV=2, LX_FORMAT_TRACK=3 };
enum { LX_F_RECORDING=1, LX_F_LOW_POWER=2, LX_F_NO_CARD=4,
       LX_F_CHARGING=8, LX_F_USB=16, LX_F_BUSY=32, LX_F_WIFI=64 };
enum { LX_R_TIME_UNCERTAIN=1, LX_R_INCOMPLETE=2, LX_R_RECOVERED=4 };

typedef struct {
    uint8_t medium[16];                    // persistent opaque volume identity
    uint64_t generation, count, max_object;
} lx_snapshot;

typedef struct {
    uint8_t id[16], capture[16], sha256[32];
    uint64_t track, revision, bytes, part, utc_ms, frames, flags;
    char title[LX_MAX_LABEL+1];
    uint8_t format;
} lx_record;

typedef struct {
    uint64_t first;                        // monotonic 20 ms frame position
    uint8_t count;
    bool last;
    uint8_t lengths[LX_MAX_PACKETS];
    uint8_t data[LX_MAX_PACKETS][LX_MAX_PACKET];
} lx_audio;

typedef struct {
    uint64_t free_bytes, capacity, utc_ms;
    uint32_t flags, millivolts, percent;   // 101 if unknown
} lx_state;

// Optional. Authenticated display hints never identify a peer or select a key.
// Values are immutable for one connection. Setting ranges may only narrow the
// profile limits. A zero step and zero bounds use the full profile interval.
typedef struct { uint16_t low, high, step; } lx_interval;
// Optional, strictly increasing writable subset of a readable interval.
// Keep each array alive and immutable for as long as the source is used.
#define LX_MAX_CHOICES 32
typedef struct { const uint16_t *values; uint8_t count; } lx_choices;
typedef struct {
    const char *model, *board, *firmware;
    uint8_t suffix[6], suffix_size, enrollment, controllers, wake, updates;
    lx_interval ranges[11];                // indexed by LX_SETTING_*
    lx_choices writable[11];               // absent = every step is writable
} lx_descriptor;

// A cached card report for a recorder. It must not mount the card or
// interrupt the writer. File numbers are hints, never selectors for a write.
enum { LX_GENERIC=0, LX_RECORDER=1 };
enum { LX_CARD_UNKNOWN=0, LX_CARD_MISSING, LX_CARD_READY, LX_CARD_RECORDING,
       LX_CARD_BUSY, LX_CARD_FAULT };
typedef struct {
    uint64_t count, capacity, free_bytes, recordings;
    uint32_t current, newest;
    uint8_t medium[16], layout, state;
} lx_card_report;

// Snapshot of local activity. change is a hint for refreshing the view.
// Neither polling nor reading this data is a remote capture command.
typedef struct {
    uint64_t change, frames;
    uint32_t flags, lease, available;
    uint8_t capture[16];
    bool trial;
} lx_activity;

typedef struct {
    // Supplied by a trusted local assembly, never inferred from a peer.
    // The hardware gate must check replacement, rollback, trust and interlocks.
    bool (*admit)(void *);
    lx_result (*command)(void *,const uint8_t *,size_t,uint8_t *,size_t *);
    void (*disconnect)(void *);
    lx_result (*ack)(void *,const uint8_t image[32]);
    void *ctx;
} lx_update_provider;

typedef struct {
    void *ctx;
    const char *name;
    uint32_t caps, required, settings;
    uint32_t block;                         // zero uses the profile maximum
    // Mandatory. Current connection only. False revokes the entire session;
    // a true result can reduce grants at any time. Fail closed if unsure.
    bool (*authorize)(void *, uint32_t *grants);
    // Provide a consistent snapshot for the granted view. No storage-sized
    // allocation. The session compares generation and medium before and
    // after a read. The provider checks its own media change/recording lock.
    lx_result (*snapshot)(void *, lx_snapshot *);
    lx_result (*list)(void *, uint64_t index, lx_record *out);
    lx_result (*read)(void *, const lx_record *, uint64_t offset, uint8_t *out, uint32_t length);
    void (*close)(void *, const lx_record *);
    // Subscribe to a physical capture. Starting a microphone remotely is
    // outside this interface. The local indicator and consent are mandatory.
    lx_result (*start)(void *, uint8_t capture[16], uint64_t *first);
    lx_result (*pull)(void *, lx_audio *);
    void (*stop)(void *);
    lx_result (*state)(void *, lx_state *);
    lx_result (*setting)(void *, unsigned key, bool write, uint64_t *value);
    lx_result (*clock)(void *, uint64_t utc_ms);
    // Called only with the currently selected immutable record. Implementations
    // must recheck the identity and digest atomically before a tombstone.
    lx_result (*remove)(void *, const lx_record *);
    // One pending Wi-Fi offer per session. The selected record is supplied
    // only for an authorized original. A run or cancel consumes the offer.
    lx_result (*wifi)(void *, const lx_record *, const uint8_t *in, size_t length,
                      uint8_t *out, size_t *produced);
    // Modules must enforce their own stored revision, battery and confirmation
    // policies too. Input and output do not overlap. Output has LX_MAX_READ bytes.
    lx_result (*extension)(void *, uint32_t op, const uint8_t *in, size_t length,
                           uint8_t *out, size_t *produced);
    // Independent, opt-in firmware path. Never route to file storage.
    lx_result (*install)(void *, const uint8_t *, size_t, uint8_t *, size_t *);
    void (*cancel)(void *);                // checkpoint open work, stop bulk mode
    lx_result (*revoke)(void *);           // exactly this controller's access
    const lx_descriptor *descriptor;
    lx_result (*activity)(void *, lx_activity *);
    // Volatile invitation. The local user still has to confirm the controller.
    lx_result (*invite)(void *, const uint8_t phone[32], uint32_t rights, uint32_t *lifetime_ms);
    // Only for the prepared controller after durable migration and local self checks.
    lx_result (*trial_ack)(void *, const uint8_t running_hash[32]);
    // Optional product extensions. The offset is east of UTC in minutes.
    lx_result (*catalog)(void *, lx_card_report *);
    lx_result (*local_clock)(void *, uint64_t utc_ms, int minutes);
    const lx_update_provider *publisher; // optional, exclusive of install
} lx_source;

typedef struct {
    const lx_source *src;
    bool opened, selected, streaming, finished, updating;
    uint8_t offered;
    uint32_t grants;
    uint64_t next_request, next_frame;
    lx_snapshot snapshot;
    lx_record record;
    union { uint8_t file[LX_MAX_READ]; lx_audio batch; } buffer;
} lx_session;

bool lx_init(lx_session *, const lx_source *);
void lx_end(lx_session *);
// Zero requests immediate closure. Otherwise send exactly the returned bytes.
size_t lx_handle(lx_session *, const uint8_t *, size_t, uint8_t reply[LX_MAX_MESSAGE]);
// Pure policy. Unknown or invalid subcommands return UINT32_MAX.
uint32_t lx_permission(const lx_request *);

#ifdef __cplusplus
}
#endif
