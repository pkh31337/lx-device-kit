// SPDX-License-Identifier: Apache-2.0
// Device Kit 0.1.  One instance per authenticated connection. No RTOS or BLE headers.
#ifndef LX_DEVICE_H
#define LX_DEVICE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LX_WIRE 1
#define LX_MAX_MESSAGE 2304
#define LX_MAX_READ 2048
#define LX_MAX_OBJECT (16u * 1024u * 1024u)
#define LX_MAX_FILES 32
#define LX_MAX_LIVE 8
#define LX_MAX_PACKET 240
#define LX_NAME_BYTES 64
#define LX_CAP_FILES 1
#define LX_CAP_LIVE 2
#define LX_FORMAT_OGG 1
#define LX_FORMAT_WAV 2
#define LX_OPUS_SAMPLES 320

typedef enum {
    LX_OPEN = 0, LX_INFO, LX_READ, LX_CLOSE,
    LX_LIVE_START, LX_LIVE_PULL, LX_LIVE_STOP, LX_REVOKE
} lx_op;
typedef enum {
    LX_OK = 0, LX_UNSUPPORTED, LX_DENIED, LX_BUSY, LX_STALE,
    LX_BAD_RANGE, LX_BAD_DATA, LX_IO, LX_CANCELLED
} lx_result;

typedef struct {
    uint8_t id[16];                 // stable unique opaque ID within a device
    uint32_t revision, bytes;       // nonzero revision, immutable within the session
    uint8_t sha256[32];
    char title[LX_NAME_BYTES + 1];
    uint8_t format;
} lx_record;

// Total size of a batch <= LX_MAX_LIVE * LX_MAX_PACKET.
// Each packet represents exactly 20 ms mono Opus, with no container or pre-skip.
typedef struct {
    uint32_t first;                 // absolute frame number, from zero
    uint8_t count;
    bool last;
    uint8_t lengths[LX_MAX_LIVE];
    uint8_t data[LX_MAX_LIVE][LX_MAX_PACKET];
} lx_audio;

typedef struct {
    void *ctx;
    const char *name;
    uint8_t caps;
    size_t (*count)(void *ctx);
    lx_result (*list)(void *ctx, uint32_t index, lx_record *out);
    // Fill exactly 'length' bytes. Return LX_STALE if this revision is no longer available.
    lx_result (*read)(void *ctx, const lx_record *record, uint32_t offset,
                      uint8_t *out, uint32_t length);
    void (*close)(void *ctx, const lx_record *record);
    // Start requires physical consent. Pull may return zero packets if waiting.
    lx_result (*start)(void *ctx);
    lx_result (*pull)(void *ctx, lx_audio *out);
    void (*stop)(void *ctx);
    // Optional. Revokes the current client's own grant, never other clients' data.
    lx_result (*revoke)(void *ctx);
} lx_source;

typedef struct {
    const lx_source *src;
    bool opened, selected, streaming, finished;
    uint32_t next_request, next_frame, total;
    lx_record record;
    union { uint8_t file[LX_MAX_READ]; lx_audio batch; } buffer;
} lx_session;

// A NUL-terminated UTF-8 label with at most LX_NAME_BYTES before the terminator.
bool lx_valid_name(const char *name);

// Call only after peer authentication and local approval. Free or reuse only after lx_end.
// Bodies are canonical CBOR. The caller supplies/consumes the two-byte transport length.
// Zero return means malformed peer data or configuration fault. Close the connection.
void lx_init(lx_session *s, const lx_source *source);
size_t lx_handle(lx_session *s, const uint8_t *request, size_t n, uint8_t response[LX_MAX_MESSAGE]);
void lx_end(lx_session *s);
#endif
