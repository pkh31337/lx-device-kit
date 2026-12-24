# LX Device Kit wire 1

Development profile 0.1.0-dev.1. Start with a **read-only, single file**. Use this text for order and limits, the [machine profile](../protocol/profile.json) for constants, [CDDL](../protocol/lx.cddl) for positive shapes and [byte fixtures](../protocol/cases.json) for exact exchanges. A conflict among these is a release blocker. The profile is independent of the MCU, file system, IDE and OS.

The client is a phone or lab reader. The server is the peripheral. The peripheral can offer files (bit 0), approved live audio (bit 1) or both. A live-only peripheral needs no storage. There is no generic product management command, device impersonation, remote microphone trigger, upload, deletion, photo, Wi-Fi credential exchange or firmware update in this profile.

## 1. Discover the service

Use a private 128-bit GATT service and three characteristics. Advertise the service UUID. Keep device-specific information and user data out of advertising and the bootstrap. Treat the advertised name, signal strength, address and OS identifier as discovery hints. Check the properties, subscribe to TX **indications**, and wait for subscription success before sending the first ClientHello. Read bootstrap before sending. UUIDs below are in normal text order. [NimBLE constants](../core/include/lx_ble.h) use the opposite byte order in memory.

|Role|UUID|Client action|
|---|---|---|
|Primary|`5f2cd356-611a-4e3b-b66c-d78a88c2b09d`|Discover|
|Bootstrap|`5f2cd357-611a-4e3b-b66c-d78a88c2b09d`|Read 6 bytes|
|RX on device|`5f2cd358-611a-4e3b-b66c-d78a88c2b09d`|Write request, await response|
|TX on device|`5f2cd359-611a-4e3b-b66c-d78a88c2b09d`|Enable indications, CCCD `02 00` when managed manually|

Bootstrap is exactly `4c 58 01 00 hi lo`. The first four bytes are fixed, then a big-endian maximum value length in 20…512. The sample offers `02 00` (512). Reject other lengths, prefixes or bounds. ATT MTU must be at least 23. Limit each value to the smallest of MTU − 3, the offer and the platform's safe limit. Use 20 when the real limit is unknown. Each value is a nonempty slice of a reliable ordered TLS stream. Do not prepend per-fragment indices, terminators or a plaintext record length. Accept arbitrary splits, including inside a TLS header. Reassemble across GATT values, TLS records and callbacks. Handle backpressure on both directions independently. Allow short reads and writes. Never discard a byte to keep a queue moving.

The device awaits completion of each indication before starting another. A write response acknowledges transport only. A lost link, queue overflow, failed write, subscription loss, timeout or uncertain ordering ends the session. Clear queued bytes before allowing another connection, even if the controller reuses the handle. TLS, user input and media I/O run outside radio callbacks. [NimBLE](../examples/esp32s3/main/radio.c), [BlueZ](../reference/python/bluez.py) and [Dart stream](../dart/lib/src/byte_socket.dart) are examples.

## 2. Establish and grant a session

1. Provision unique local key pairs and random serials with the platform CSPRNG. Never distribute device keys with the image. The reference uses one self-signed X.509 v3 leaf for each peer, EC P-256, ECDSA with SHA-256, CA false, digitalSignature, DER up to 1,536 bytes. Use an uncompressed EC point, identical issuer and subject and an absent ECDSA signature parameters field per [RFC 5758 section 3.2](https://www.rfc-editor.org/rfc/rfc5758.html#section-3.2). The C device's own fixed buffers fit 768 DER certificate bytes and 256 key bytes. The phone uses `lx-client.invalid`, the device `lx-device.invalid`. These names need no DNS or network.
2. Use an established [TLS 1.3](https://www.rfc-editor.org/rfc/rfc8446.html) implementation over the ordered stream. The device requests and requires a client certificate. Use fresh ephemeral key exchange, full public-key authentication, no early data, shared passwords, resumption-only path or downgrade. Verify peer proof of private key possession. Send only the leaf. Use SHA-256 over **the complete DER leaf** for the 32-byte pin. Never hash the PEM text or only the public key. The references use explicit private trust, separate from public web trust. Validate certificate shape, usage and validity where a trusted clock exists. See [clock and flash limitations](../SECURITY.md).
3. Before granting access, the device admits only an exact known client pin or a candidate in a physical enrollment window on an unclaimed board. Show both pins via a trusted local interface. At this point a candidate has no data rights. The phone verifies the server against its pin on reconnect. For first use it compares **both** full 64-digit hex fingerprints locally with the user. Case and display grouping are cosmetic. A previously pinned peer that changed identity fails closed.
4. After successful TLS and phone-side confirmation, the first encrypted application body must be `83 01 01 00` (OPEN). Now ask for current local consent at the device. Bind to this exact session and these pins. Rejection, time expiry or loss of connection cancels the operation. Persist the exact client grant before sending OPEN success. The client finalizes enrollment only on a valid OPEN success. It may keep a previously verified, unconfirmed pin for recovery across a lost reply. Never silently replace a grant.
5. Recheck authorization on each operation. In particular, invalidate active connections on physical revocation. Never grant media access before OPEN. Compare identities without depending on product labels, addresses, OS bonding or an internet account.

The S3 fixture allows one registered phone. `pair` opens a local 90-second window. The second approval lasts at most 50 seconds and is also bounded by the window. `no` ends the pending request and current connection. `forget` removes that phone's grant. Revoke the local app entry too when changing owners. Live start always requires separate local consent.

## 3. Frame and decode

Inside TLS, concatenate `uint16be(n) || n bytes of CBOR`, 1 ≤ n ≤ 2,304. Exactly one definite-length CBOR array per body. Use [RFC 8949](https://www.rfc-editor.org/rfc/rfc8949.html) shortest unsigned integers up to 32 bits, byte strings, strict UTF-8 text and definite arrays. No bool, negative, null, map, tag, float, indefinite length, padding, surplus fields or trailing data. Decode just the bounded grammar. Check all fields before any side effect.

Client requests are `[1, seq, op, ...args]`. Responses are `[1, seq, op, status, ...values]`. Wire version is 1. Sequence starts at 1 on each connection and increases by exactly one **including matched errors**. One request in flight, one response, no unsolicited messages. End before sequence 4,294,967,295. Transport failure or duplicate, skip, malformed body, invalid length, wrong version, unmatched reply or invalid response terminates the connection. Never reissue an uncertain command in that session. A vector with a null response means termination without an application reply. The fixtures omit both the length and TLS.

Example plaintext inside TLS for the test provider `Kit A`, starting at the first body. The two bytes at left are lengths in hex.

```text
→ 00 04   83010100
← 00 10   8801010000654b697420410119080001
→ 00 05   8401020100
← 00 47   8a01020100502b30e9cc0f4baded36fb56dcd4fb8e09011951c758202b30e9cc0f4baded36fb56dcd4fb8e095d9379f602f972d27a7d05a7a8cb6b676953616d706c6520303101
```

## 4. Operations

Table cells show the tail **after** the request or response prefix. All numeric arguments are unsigned. The success status is 0. An error reply has exactly four fields and no tail.

|Op|Request tail|Success tail|Effect|
|---|---|---|---|
|0 OPEN|empty|`name, caps, maxRead, count`|One immutable enumeration snapshot for this connection|
|1 INFO|`index`|`id, revision, size, sha256, title, format`|Select this object, zero-based|
|2 READ|`id, revision, offset, limit`|`offset, bytes`|Read exactly one range from the selected object|
|3 CLOSE|empty|empty|Release any selected object. Idempotent for the file capability|
|4 LIVE_START|empty|`16000, 320`|Close any file, require fresh local consent and start at frame 0|
|5 LIVE_PULL|empty|`first, last, packets`|Read an ordered batch, stop at last|
|6 LIVE_STOP|empty|empty|Release the live source. Idempotent for the live capability|
|7 REVOKE_SELF|empty|empty|Optional. Close any file and durably remove the **current** client grant. Reply and disconnect|

- `caps` is exactly 1 (read), 2 (live) or 3 (both). `maxRead` is 1…2,048. `count` is 0…32, always 0 without read. A UI derives available actions from these fields. Avoid version comparisons and device allowlists for feature detection.
- `name` and `title` are 1…64 UTF-8 **bytes** with visible content. Reject C0/C1 controls, U+061C, U+200B…200F, U+2028…202E, U+2066…2069 and U+FEFF. Use [the common label check](../core/lx_device.c). Treat text as untrusted display data. Never build file paths or commands from it.
- `id` is exactly 16 opaque bytes, unique in the device snapshot and stable across reconnects. `revision` is 1…4,294,967,295. Keep content, size, digest and format immutable for one (device identity, id, revision). On change increment revision or assign a new ID. Do not wrap into a prior revision. `size` is 1…16,777,216 bytes. `sha256` is 32 raw digest bytes over the complete container. `format` is 1 or 2. A title or list position is never an identity.
- Valid INFO releases the previous selection. Enumerating all items then closing them is legal. Re-select with INFO before READ. `offset` is in bytes, 0…size−1. `limit` is 1…maxRead. Echo the requested offset and return a byte string of **exactly** min(limit, size − offset). Short replies, zero padding, an empty end marker or implicit cursor advancement are invalid. Treat a source read failure as a closed selection. Release any active selection or stream on every disconnect.
- At most one stream or file selection is active. While streaming, only LIVE_PULL and LIVE_STOP are usable. `first` is the absolute zero-based frame number. It cannot go backwards. `packets` is an array of 0…8 byte strings of 1…240 bytes each. `first + count` must fit uint32. `last` is the integer 0 or 1. An empty batch with last 0 means wait. Back off and enforce a timeout. Drop active resources after last, error, stop or disconnect. Stop the microphone and indicator together on any exit. A forward gap represents missing 20 ms frames. Report gaps to the user. The sample Dart client rejects a single gap over 500 frames.
- REVOKE_SELF does not touch other clients, the card, downloaded records or the device identity. Close the link after success. If the reply is lost, check local grant state through the physical interface before re-enrollment. Retain a local recovery route when this optional command is unsupported.

|Status|Meaning|Client action|
|---|---|---|
|1 unsupported|Missing capability or unrecognized operation with no arguments|Hide unavailable operations|
|2 denied|Operation has no grant or live stream is inactive|Require current local approval|
|3 busy|Conflicting operation|Finish or cancel the old work first|
|4 stale|No matching selection or revision changed|Discard mismatched partial state and enumerate again|
|5 range|Invalid index, offset or limit|Check bounds before retrying|
|6 data|Invalid source metadata, repeated OPEN or invalid batch|Keep the old record intact and inspect producer|
|7 io|Source or persistence failure|Retry only after checking state|
|8 cancelled|Local cancellation|Stop without publishing the incomplete result|

A structurally unknown request with arguments is fatal. For a known, correctly shaped request, out-of-range integers can be answered with an error even when the positive CDDL would reject them. A denied authentication or invalid initial OPEN can end the transport with no application error. CDDL validates positive shapes only. Test sequence, consent, state transitions, framing and invalid cases independently.

## 5. Media and durable import

**Format 1** is a deliberately small subset of [Ogg Opus](https://www.rfc-editor.org/rfc/rfc7845.html). Use one logical stream, one serial number, consecutive page numbers from zero, valid page CRCs, first page BOS, final page EOS. No chaining, continued packets, empty segments or lacing value 255. Each packet fits one segment. Page 0 contains only a 19-byte OpusHead v1 with one channel, zero gain and mapping family 0. Page 1 contains only a valid OpusTags packet with bounded vendor and comment lengths. Both header granules are zero. Other pages contain mono [Opus](https://www.rfc-editor.org/rfc/rfc6716.html) packets of exactly 20 ms and 1…240 bytes each.

Use the 48 kHz Opus granule clock. Non-final audio granules equal 960 × cumulative packet count. Final granule is greater than that number minus 960 and at most that number. Require nondecreasing granules. Subtract pre-skip and trim the tail. The difference between final granule and pre-skip is positive and divisible by 3. For the 10-second file, `(480312 − 312) / 3 = 160000` samples at 16 kHz, despite 501 container packets. **Live** uses raw mono 20 ms Opus packets without a container or pre-skip. The test source plays 500 of them. Validate every decoded packet and the final decoded length.

**Format 2** is canonical little-endian PCM WAV. Use the 44-byte RIFF WAVE header with a 16-byte fmt chunk, PCM 1, 1 channel, 16,000 Hz, 32,000 bytes/s, block align 2 and 16 bits/sample. One data chunk starts at byte 36 with payload from byte 44. RIFF size equals file size − 8. Data length equals file size − 44 and is even and positive. No optional chunks or trailing bytes. Use [media.dart](../dart/lib/src/media.dart) as the profile validator, followed by a real decoder.

For interruption recovery keep a private temporary file and a durable offset. Flush data before advancing the checkpoint. On reconnection authenticate again, enumerate and verify the same device pin, object ID, revision, length, digest and format. Truncate any unacknowledged tail. Fail safely if a file vanished or changed. Validate complete SHA-256, structure, decoder output and destination durability before reporting success. Never overwrite an existing local entry on mismatch. A user stop during an in-flight request may close the transport. A one-shot source may delete its copy after the first read closes. Resume works only while the same revision is available.

## 6. Interoperability and change control

Run [the conformance steps](TESTING.md). The [C core](../core/lx_device.c) takes just one decrypted body and returns one body or 0 for fatal errors. [The TLS driver](../core/lx_secure.c) adds framing and first-OPEN admission. [The Python port](../reference/python/session.py) uses a different CBOR and TLS stack. Implementers should compare against both. An implementation on another chip needs no product source, private addresses, company identifier or application change.

Keep experimental changes out of wire 1 until all constants, grammar, fixtures, tests and clients agree. Incompatible framing, new mandatory rights or a changed media contract require a distinct negotiated profile. Unknown flags or versions fail closed. Keep the original sample and the old fixtures available for regression. A passing local test does not grant certification or access to any other protocol.
