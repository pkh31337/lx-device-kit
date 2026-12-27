# Recording to an owned volume

[한국어 안내](RECORDER.md#audio) · [English guide](../README.en.md)

The optional C writer accepts one measured pair from 2 or 4 interleaved signed 16-bit channels.
Pass an explicit lane permutation and use the same channel count during the entire file.
The encoder callback receives exactly 320 samples at 16 kHz. Return one mono Opus packet of
20 ms and up to 240 bytes. Check a 104-sample lookahead at open, reset the encoder per file,
and keep capture and encoding out of the transport callback. See [capture.c](../tests/capture.c).

1. Obtain local consent, display a recording indicator and acquire exclusive storage access.
2. Initialize `lx_folder` with a private volume directory, invalidate any previous snapshot and call
   `lx_take_recover` before a writable session. Quarantine unknown journals and corrupted files.
3. Zero-initialize the writer, allocate its storage outside a small task stack and call `lx_take_begin`.
4. Keep the reader independent of storage stalls. Use `lx_fifo` with a measured queue budget.
   One slot is reserved. A full queue leaves the previous contents untouched.
5. Call `lx_take_write` on the storage thread. On a normal file boundary end the take,
   reset the encoder and submit the unused input suffix to the new file. A lane change or overrun
   ends the segment with `lost=true`. Mark a discontinuity even if its final page decodes cleanly.
6. Wait for the writer to finish, release handles, invalidate the folder view and only then
   unmount. `lx_take_pause` releases the stream after an I/O failure. It cannot certify a file.

The journal stores the number, stream serial, capture ID and a checksum. The numeric path and
the capture ID must both match the private writer's metadata. Never use the presence of a journal
as proof of the card owner's identity. Protect removable media separately.
The reader cannot see a partial recording under the temporary name. Recovery checks pages in order,
including the serial, CRC, granule and packet durations. Only a short tail after the last verified
page of an owned work file may be trimmed. A corrupt complete page stops recovery. Deletion wins
over recovery and older filenames with retained metadata cannot be reused.

Run `python3 -B scripts/capture.py --sanitize --decode` from the kit root with a C compiler,
pkg-config, libopus, Dart and Python packages av and numpy. Add `--long` to encode and decode
two hours on each input arrangement. On Linux also install OpenSSL development headers.
The test compares the received hashes, signal frequency, input sample counts, exact decoded
length and SDK parser output. The long test uses generated audio and a host filesystem.

## Use one ID for the live view and the local recording

A file ID identifies an immutable item. A capture ID links a live view to the corresponding
take. It does **not** prove that the listener received every packet or the original file.

1. Allocate a bounded queue and call `lx_live_init` with a fresh local, random, nonzero
   16-byte ID. Serialize the `lx_live_*` calls. A subscriber may already be waiting for that ID.
2. After local consent and an active indicator, use `lx_live_begin` to get the reserved ID.
   Pass those bytes to `lx_take_begin_linked` as the final argument. Do not accept an ID from
   a remote application. Use `lx_take_begin` for a standalone take without a live view.
3. In `lx_encoder.packet` submit each encoded frame to `lx_live_packet`. Never let a slow
   subscriber block the card writer. The subscriber uses `lx_live_start`, `lx_live_pull` and
   `lx_live_stop`. Subscribing only observes a local capture. It never starts a microphone.
4. End the writer before calling `lx_live_end` with a fresh ID, so that the last packet can
   be observed. Rotate the ID on a failed open as well. Invalidate the listing after a change.
5. Link a saved live view only to the matching device, medium and capture. If the first frame
   is nonzero or packets are missing, show that the view may be incomplete. Verify and save the
   original independently. A changed edition, another card, a zero ID or an unrelated track
   must not overwrite a recording.

The `linked`, `late` and `drop` cases in [the host test](../tests/capture.c) exercise 2- and
4-channel input. [The test driver](../scripts/capture.py) compares each delivered Opus packet
to its actual position in the sealed recording, including the final, trimmed frame.
