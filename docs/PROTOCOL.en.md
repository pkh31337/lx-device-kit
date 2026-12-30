# LX Device Kit protocol

[한국어](PROTOCOL.md) · [Profile](../protocol/profile.json) · [CBOR grammar](../protocol/lx.cddl) · [Examples](../protocol/cases.json) · [Tests](TESTING.en.md)

## One connection

1. Find the [BLE service and its three characteristics](../include/lx_ble.h) on one peer. Reject missing or duplicate characteristics. The advertised name is only a hint.
2. Read the bootstrap. Its first four bytes are `4c 58 02 00`. The final two bytes are a big-endian receive fragment size from 20 to 512. Limit RX writes to the smaller of this value and ATT MTU minus three.
3. Subscribe to TX indications before writing to RX with response. Treat the fragments as one ordered stream. A fragment may end in the middle of a message. Perform mutual TLS 1.3 authentication and [local fingerprint comparison](PAIRING.md).
4. Inside TLS, send a two-byte big-endian body length followed by a single definite-length CBOR array. The prefix does not count toward the 1 to 4,608 bytes of body. Use shortest encodings. Start at sequence 1, increment by one, and reconnect after 4,294,967,294. Complete one request before sending another.
5. Request `[2, seq, op, ...]`. Success `[2, seq, op, 0, ...]`. Errors have exactly four fields `[2, seq, op, error]`. Close on bad version, framing, shape or ordering.

## Trace one selection

These are plaintext examples before TLS. Write TLS output to BLE. The list generation comes from the open response. This example uses generation 1.

| Action | Array | Length and body in hex |
| --- | --- | --- |
| Open | `[2,1,0]` | `00 04 83 02 01 00` |
| First page of up to 12 | `[2,2,8,1,0,12]` | `00 07 86 02 02 08 01 00 0c` |
| Select index 0 | `[2,3,1,1,0]` | `00 06 85 02 03 01 01 00` |
| Close selection | `[2,4,3]` | `00 04 83 02 04 03` |

The open result describes the name, capabilities, required features, granted features, maximum read length, count, medium ID, generation, maximum file length and settings mask. Check each grant again on use.

## Command map

| Opcodes | Purpose | What matters |
| --- | --- | --- |
| 0, 8, 1, 2, 3, 9 | Open, page, select, read, close, refresh | On a changed medium, reload before reselecting a track and revision. |
| 4 to 6 | Start, pull, stop live audio | Local approval first. Up to eight 20 ms packets at 16 kHz per pull. |
| 7, 19 | Revoke this controller, cancel current work | Preserve other grants. Release temporary resources. |
| 10 to 13 | State, read and change settings, set time | Battery 101 means unknown. Validate key ranges and choices. |
| 14, 15, 16 | [Analysis, phone copies, deletion](STORAGE.md) | Check revision, original identity and authorization. |
| 17 | [Wi-Fi](BULK.md) | A single authorized transfer. Discard credentials afterward. |
| 18 | [Signed delivery](RELEASE.md) | Trust a matching publisher and target. Require recovery support. |
| 20, 21 | Describe, activity | Require state access. Older implementations can return unsupported. |
| 22, 23 | Invite another controller, acknowledge a trial | [Pairing and handoff](PAIRING.md) bind the new controller or approved image. |
| 24 | Card summary | Require both state and original read access. Layout 0 is generic and 1 follows the recorder directory rules. |
| 25 | Local time | Send UTC milliseconds and the minute offset east of UTC plus 840. UTC+9 encodes as 1380. |

The descriptor advertises implemented settings in ascending key order. Constrain writes to both the range and the advertised choices. Activity describes current eligibility, recording identity and frame count. Hide recording details without the required grant. Poll only while needed and never start a microphone by polling.

## Distinguish a page from a limit

To [find written results](STORAGE.md#results), send subcommand 21 or 22 inside analysis command 14. Sending a top-level command 22 would request an invitation instead.

Counts, offsets and lengths can reach 2⁶³−1. Empty lists are valid. Individual files and revisions require positive lengths and numbers. Read up to 12 rows per page, then follow the next offset. A read is at most 4,096 bytes. Stream and validate rather than holding an entire recording in RAM.

The single-file flash exercise has a 256 KiB limit. The reference catalog is exercised with 100,000 synthetic rows. The copy store defaults to 200 MiB per copy, 200 completed and 200 partial copies, with 64 MiB reserved for recording. A filesystem, device or client may impose a tighter limit. Live packets contain 1 to 240 bytes of Opus. Use sequence numbers to detect gaps and account for pre-skip and the final sample count.

## What to do with an error

- **1 unsupported, 2 denied**. Check the advertised feature and current grant. Do not automatically retry refusal.
- **3 busy, 11 recording, 14 power**. Wait for local conditions to change.
- **4 stale, 9 conflict**. Reload the medium, selection or base revision. Preserve both versions until resolved.
- **5 range, 6 data, 13 integrity**. Recheck lengths, structure and the entire file. Keep incomplete data out of the catalog.
- **7 io, 10 space, 12 no_media**. Inspect storage and free space. **8 cancelled** must leave no late success state.

## Per-record activity (optional)

Check the last little-endian word of the 28-byte analysis info response. Mask 2 means read and mask 4 means append. A 24-byte reply or unset bits leave existing audio and results unchanged. Check analysis read or write permission on each request. A phone may publish events only after the owner enables storage for that device. Other phones with read access can see them.

Pass the original LxHead and a zero-based page index to LxAnalysis.historyPage. Read until the first empty reply. Supply append only at that index. After a disconnect, read back the page before retrying. An identical retry succeeds without duplicating data. A conflicting page or a skipped index returns status 9. Deleting the recording also removes its activity.

Analysis subcommands 16 (read) and 17 (append) share a 129-byte header. Fields in order are opcode (1), zero-padded filename (40), medium ID (16), record ID (16), audio bytes (4), original SHA-256 (32), document ID (16, all zero for primary), and index (4). Numbers are little endian. A document holds up to 8,192 pages. Append adds 1 to 3,800 bytes of UTF-8 JSON and returns an empty success reply.

- An event page is `{"v":1,"items":[...]}`. Deduplicate by random 16-byte event ID in lowercase hex. Keep actual writing in the current analysis bundle. Never include text, prompts, contacts or credentials in activity.
- Optional receipt pages use v, stamp, part, of and data. The stamp key is the digest of the ordered event array. Join data in zero-based part order only after all of the indicated parts arrive. The result is JSON with ids and a base64 response. An incomplete receipt proves nothing.
- Two phones may receive different replies for the same event batch. Include the same `receipt` on every part of a reply. Use the lowercase 64-character SHA-256 of the exact UTF-8 JSON bytes before splitting. Group parts by both `stamp` and `receipt`, then check the digest after joining. Read older pages without `receipt` in a separate group.
- A storage provider need only check the binding, permissions and durable write, then return each page byte for byte. Leave both bits clear on a device without durable storage.

### Optional capture clock and device signature

Support a clock, a signer or both. With neither, keep the existing response. Bit 8 in the last four bytes of the 28-byte analysis INFO advertises a reader. It makes no claim about any individual recording.

1. At recording start, capture UTC seconds and the clock status. A stopped clock or lost power means invalid (2), seconds zero. Never substitute the time of connection.
2. After closing the recording, take the first 68 bytes of its final head (medium ID 16, recording ID 16, file size 4 little endian, audio SHA-256 32). Call `analysis_capture_build` from the trusted recording writer only. Pass NULL for both key ID and signer if unsigned. A signer receives the 32-byte digest. Do not hash it twice. Keep the recording on failure and discard the failed output.
3. On success, persist all 180 bytes once with that recording and remove them with the original. Register the reader via `analysis_capture_provider` after each `analysis_init` or `lx_folder_init`. Return AS_MISSING for older files. Never sign a read request.
4. With analysis read permission, send subcommand 18 (one byte), zero-padded filename (40), then the 68 bytes above. The SDK exposes `captureProof(head)`. An empty response means no snapshot. Reject any mismatch, even if the filename matches.

| Offset | Value |
|---|---|
| 0 to 7 | ASCII LXCP, version 1, clock (0 absent, 1 valid, 2 invalid), signature (0 none, 1 P-256), reserved zero |
| 8 to 75 | First 68 bytes of the original head |
| 76 to 83 | Start time as little-endian Unix UTC seconds in 2000 through 2099, zero unless valid |
| 84 to 115 | SHA-256 of DER SubjectPublicKeyInfo using an uncompressed P-256 public key, zero if unsigned |
| 116 to 179 | ECDSA on SHA-256 of bytes 0 through 115. Two 32-byte big-endian integers r then s, all zero if unsigned |

Use a separately trusted public key to verify the recording and its clock reading. The signature does not cover later writing or establish the time of any later activity.
