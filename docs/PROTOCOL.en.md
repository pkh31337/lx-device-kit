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

Counts, offsets and lengths can reach 2⁶³−1. Empty lists are valid. Individual files and revisions require positive lengths and numbers. Read up to 12 rows per page, then follow the next offset. A read is at most 4,096 bytes. Stream and validate rather than holding an entire recording in RAM.

The single-file flash exercise has a 256 KiB limit. The reference catalog is exercised with 100,000 synthetic rows. The copy store defaults to 200 MiB per copy, 200 completed and 200 partial copies, with 64 MiB reserved for recording. A filesystem, device or client may impose a tighter limit. Live packets contain 1 to 240 bytes of Opus. Use sequence numbers to detect gaps and account for pre-skip and the final sample count.

## What to do with an error

- **1 unsupported, 2 denied**. Check the advertised feature and current grant. Do not automatically retry refusal.
- **3 busy, 11 recording, 14 power**. Wait for local conditions to change.
- **4 stale, 9 conflict**. Reload the medium, selection or base revision. Preserve both versions until resolved.
- **5 range, 6 data, 13 integrity**. Recheck lengths, structure and the entire file. Keep incomplete data out of the catalog.
- **7 io, 10 space, 12 no_media**. Inspect storage and free space. **8 cancelled** must leave no late success state.
