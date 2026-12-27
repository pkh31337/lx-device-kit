# Moving one file over local Wi-Fi

[한국어 안내](RECORDER.md#wifi) · [English guide](../README.en.md)

Use this optional extension for one large download or upload. Keep the approved BLE control session open. A board without enough memory for both radios can leave `wifi.bulk` clear. Reading a file in ordered BLE chunks works without this extension.

1. Check the user's Wi-Fi preference and granted operations. Select the exact original with INFO, a sealed copy with LIST, or start or resume an upload with BEGIN. Retain the digest and the durable offset. Ask for access to only that object.
2. Send a WIFI (17) offer as a byte string over the protected session. Its numeric fields are little endian. No path or URL is accepted.

| Byte position | Length | Meaning |
|---|---:|---|
| 0 | 1 | 1 original download, 2 copy download, 3 copy upload |
| 1 | 16 | Current medium ID from OPEN or SNAPSHOT |
| 17 | 16 | Object ID |
| 33 | 32 | SHA-256 of the complete bytes |
| 65 | 8 | Total size, positive and at most 2⁶³−1 |
| 73 | 8 | Start offset below the size. A PUT must start at the exact partial size. |
| 81 | 8 | Selected track, or zero for copies |
| 89 | 8 | Selected revision, or zero for copies |

3. Validate the 56-byte local offer before joining. The bytes are `0a 01 09`, nine ASCII characters `lx-` and six lowercase hex digits, a fresh 16-character base32 password, six unicast BSSID bytes, `192.168.4.1` as four octets, port 4717 as a little-endian u16 and a fresh independent 16-byte token. `01` describes this network information frame only. The application messages have a separate protocol version. Choose a fresh random suffix for each new AP, independent of the password and token. Keep the same offer for socket retries on that AP. Do not derive device identity from its SSID. Never retain these credentials. The SDK's explicit loopback test accepts only 127.0.0.1 and a non-privileged port.
4. The device creates a single-station WPA2 or stronger access point without routing, persistent settings or an upstream network. The phone joins temporarily and opens TCP to the approved endpoint. On refusal send WIFI with byte 0 to cancel and restore networking. A fresh snapshot may be needed.
5. Send WIFI with the single byte `0x80 | direction` on BLE, then drive TCP concurrently. The phone sends `4c 58 42 02` and the 16-byte token once. The device validates the token, grant and object, then sends the direction as one byte. Exchange exactly `size - offset` payload bytes in the approved direction. The device flushes the upload or closes the read, sends `a5`, and waits for `5a`. The protected WIFI reply carries the final absolute position as a little-endian u64.
6. Keep TCP open until the protected reply or failure. A successful socket write of the final byte only queues it. Close TCP and the access point and restore the phone's normal network on every exit. Require the complete SHA-256 and media checks before making a download visible. An upload remains pending until a protected COPY COMMIT checks it. A lost response can be resolved by another BEGIN for the same digest. Both BEGIN and COMMIT may read a complete file back from storage. The typed copy API and the folder adapter allow 900 seconds for each. This limit is separate from the socket stall timeout. Transfer completion means the bytes arrived. Show verification as a separate step until a protected response confirms the copy.

Use independent hardware randomness for credentials. WPA protects the payload on the local radio hop. The data socket carries no general commands. Only the approved control session can start a transfer, and only once per offer. Poll for loss of that session, recording, storage changes, low power and revoked rights between blocks and during blocked I/O. The provider needs exclusive access to the medium during RUN. It must let go between OFFER and RUN. Use callbacks that return within 100 ms when blocked. Enforce expiry during an idle offer even when no further request is made.

## Selecting a recording in Dart

For a resumable download, pass an `LxBulk` instance to `LxDownload.receive` as shown in the [Dart guide](PORTING.md#download). It selects the original and checks its revision. When supplying your own byte sink, call `client.info(listed.index)` and compare the returned key to `listed.key` before calling `LxBulk.receive`. Close the file in a `finally` block. Check the complete length and digest before publishing the bytes.

Reading another page, refreshing, closing or cancelling drops the selection. A transfer attempted with a list entry alone returns `stale` locally, before a Wi-Fi prompt. Cancelling the offer with WIFI 0 can also unmount the medium. On the next user request, refresh the directory and find the same key again. An index or a title can now belong to a different original.

## Time limits

The device measures time with a monotonic clock. All limits start at the offer, apart from the stall timer which restarts when bytes move. Use the constants in [`bulk_timing`](../protocol/profile.json) for new ports. The C and Dart constants are generated from this table.

| Condition | Device | Phone |
| --- | --- | --- |
| Waiting for the connection | 60 seconds | Stop joining after 55 seconds and leave the temporary network. |
| No progress on the data connection | 12 seconds | Allow 15 seconds for one socket operation. |
| Whole transfer | Clamp `60 + ceil(remainingBytes / 65536)` to 600–3,600 seconds. | Allow 15 extra seconds for the control reply. |

Compute the budget using the confirmed starting offset. For 22 MiB it is 600 seconds. A full 200 MiB copy gets 3,260 seconds. Resuming with 22 MiB left gets 600 seconds. Never extend the whole transfer budget as more blocks arrive. In all cases a recording, lost authorization, or a stall must still stop the session promptly. Verification after the socket closes is a separate storage operation.

[`tests/bulk_clock.c`](../tests/bulk_clock.c) advances a simulated clock through the real transport. It checks a steady 64 KiB every 546 ms, stalled sockets, an unanswered offer, the maximum duration and a shorter resume window.

The portable implementation is [lx_bulk.c](../lx_bulk.c) with its [card adapter](../lx_folder_bulk.c). [The Dart implementation](../dart/lib/src/bulk.dart) accepts an OS-specific network binding. Run `python3 -B scripts/bulk.py --sanitize` after `dart pub get` in `dart/`. The test uses local sockets with short I/O and synthetic data. Report real device, permission prompts and recovery timings separately.

## ESP-IDF access point

Initialize the network stack and default event loop in the board profile. Install [lx_ap_network](../esp/lx_ap.h) only in a profile that owns the Wi-Fi driver. No other network interface should be active. Use the channel, transmit ceiling and memory floors validated for your board. Include the boot-time transmit cap in the build settings.

- The guard checks local recording, power, available RAM, active connection and the current grants for the exact operation. Start with a 16 KiB PSRAM buffer. Measure the largest internal block, free internal memory and task stack on the physical board before enabling this capability.
- Check `lx_ap_overdue()` from the board loop. When true drop the protected connection. Its owner must cancel the transfer under the same lock used for the card. Before local capture, signal recording priority, acquire that lock, cancel any pending transfer, and then open the recorder.
- Bind the data connection to the AP address. Drop the AP on every exit. Never log an offer, password or token. Advertise the Wi-Fi bit only if all the callbacks and the buffer are available. A pre-existing grant must never gain the new bit automatically.
