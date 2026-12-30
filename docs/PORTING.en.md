# Port λx to your own device

[한국어](PORTING.md) · [Home](../README.en.md) · [Compare boards](BOARDS.en.md#cost)

<a id="uno"></a>
<a id="pi"></a>
<a id="arduino"></a>
<a id="listen"></a>
<a id="cost"></a>
<a id="solve"></a>
<a id="agent-voice"></a>

**Building your first recorder?**　[Compare boards](BOARDS.en.md#cost) · [ESP32-S3](ESP32.en.md) · [Arduino UNO R3](ARDUINO.en.md) · [Raspberry Pi 4B](RASPBERRY_PI.en.md) · [Arduino on ESP32](ESP32.en.md#arduino) · [Transcribe the recording](AI.en.md#imported)

<a id="custom"></a>
## For developers porting a different device

[Protocol](PROTOCOL.en.md) · [Hardware](FIELD.en.md) · [Tests](TESTING.en.md)

![The device owns its originals. The phone can request only operations it has been granted.](art/roles-en.svg)

## 1. Make one file work

Start with a read-only source. Your first milestone is to fetch one known clip, close it, disconnect and repeat. No Wi-Fi, clock, display or microphone is required. You can replace the BLE and filesystem drivers without replacing the protocol format.

```sh
python3 kit.py new ../single --name "My recorder"
python3 kit.py test-project ../single --sanitize
```

Open `../single/source.c`. The build generates `sample.inc` from the included file. Connect the four [source callbacks](../include/lx_device.h) one at a time.

| Example | Contract | Test the failure too |
| --- | --- | --- |
| `view` | Take a snapshot with a 16-byte medium ID, generation, visible count and maximum file size. | Return `LX_NO_MEDIA` when absent and `LX_RECORDING` when the writer owns the card. |
| `list` | Return an ID, track, revision, length, full SHA-256, format and label for this index. | Reject an out-of-range index. Invalidate stale snapshots. |
| `read_file` | Return the requested bytes from the requested offset of the selected revision. | Stop if the medium, file or revision changes. |
| `close_file` | Release the selection and close the file handle. | Perform the same cleanup on disconnect. |

The test fixture derives an ID from a fixed clip. Assign each real medium its own persistent ID. Give each capture a distinct identity. Match the device, medium, recording, track, revision, length and hash before reusing data. Two files with the same title and size can contain different audio.

<a id="practice"></a>
## 2. Load the rest of a long recording list

Imagine 13 recordings on a card. The phone asks for up to 12 entries at a time. It gets the first 12 titles and lengths, then requests the last entry using the same snapshot. This is what “2 pages” means in the test output. The phone only needs the audio for the item you pick.

![Fetch twelve entries, then the last one from the same list](art/list-en.svg)

The following project uses temporary storage. Its mock grants only exist to exercise the branches on your computer. Never install that project on a board. On Linux, install the OpenSSL development headers and libcrypto first.

```sh
python3 kit.py new ../practice --recorder
python3 kit.py test-project ../practice --sanitize
```

Expect **13 originals, 2 pages**. A request returns at most 12 rows. Look for four denials and one success. Read-only access, device consent alone, phone consent alone and withdrawn consent must all block a write. Only the case marked `both` can save a copy, modify a result and verify removal. The next run starts again with fresh storage.

![Keep the device original, its analysis and the imported phone copy distinct](art/files-en.svg)

To attach an SD card, first test on a spare card with synthetic recordings. Your board code owns power, mounting, locking, free-space checks and the write task. The kit supplies the [folder interface](../include/lx_folder.h), [writer](CAPTURE.md) and [storage commands](STORAGE.md). Start read-only. Do not format an unfamiliar card, create metadata on it or infer write permission from a successful mount. Release open handles on removal and invalidate the snapshot before mounting another volume.

### Find originals on a computer

For a recording started on December 29, 2026 at 09:30, look for a path like this.

```text
Recordings/261200_/261229_093000_badge_000156.opus
```

The month folder uses 00 for the day. Sort by name to see months and known start times in order. Files at the card root remain readable. Leave them in place. Two copies of the same name in different locations are ambiguous.

- A board using the shared `lx_take` writer can supply a trusted UTC start time in seconds as `start_utc`. Use zero without a clock. These recordings go into `Recordings/000000_/`. The numeric suffix need not be sequential.
- Use the capture ID in the catalog and the recorded frame ranges to match a live session. Matching a time or name alone is unsafe. Check the length and SHA-256 of the downloaded original.
- Only a local writer with permission to change the card may call `analysis_catalog_idle(true)` once per idle interval to index old files. Stop when it returns false. Call `analysis_pause()` before recording or unmounting. Read-only adapters can omit this step.

### Speed up access to monthly folders

Sort by name on a computer. For example, `261200_` is December 2026 and `270100_` is January 2027. An unknown start time goes in `000000_`. If a file exists at the top of the card and under the same name in its monthly folder, keep both until you can check them. The recorder cannot safely choose which one to read or remove. Preserve all digits. The suffixes `000156` and `000000156` can refer to different files.

Boards with PSRAM running ESP-IDF 5.5 can keep a temporary copy of directory entries to speed up repeated lookups. Skip this option when following the basic example.

1. Use 512-byte sectors and fixed, per-file FatFs buffers. Include [this CMake file](../esp/lx_fat_cache.cmake) after `idf_component_register` and include [the header](../esp/lx_fat_cache.h) in the SD owner.
2. Only enable this if one task owns the card. Call `lx_fat_cache_start(ff_diskio_get_pdrv_card(card))` after a successful mount. When memory is tight, the cache shrinks or the device uses its normal read path.
3. Close every file and call `lx_fat_cache_stop()` before unmounting or formatting the card. Leave this feature off if another task or a USB host can write directly to the card at the same time.

The first sequential directory reads fetch up to four sectors. On longer scans the cache can fetch up to 16 sectors within the same cluster. Each read releases its temporary buffer of up to 8 KiB as soon as it finishes. When memory is tight, the device can still read a single sector at a time.

Audio and hashes still come from the card. All writes go straight to the driver. Measure the first lookup after mounting separately from repeated lookups in the same folder.

## 3. Add one capability

Declare what is implemented in `caps`. Set `required` only for features the peer must understand. Recheck the current grant and the local state on each request. A firmware upgrade must never increase a saved phone's access on its own.

| Goal | Device work | Client entry point |
| --- | --- | --- |
| Original and optional tracks | `record.read` and optionally `track.read`. Track 0 is primary. | `LxClient.page`, `pages`, `LxDownload.receive` |
| Read-only recorder | Add `state.read`, consistent `descriptor`, `activity` and `catalog` callbacks. Report zero for an unknown time. | `state`, `describe`, `activity` |
| Live audio | Enforce local consent and implement `start/pull/stop` with a [bounded queue](../include/lx_live.h). | `startLive`, `pull`, `stopLive` |
| Settings and time | Check supported keys, ranges and discrete choices. Keep reads and writes separate. | `setting`, [client](../dart/lib/src/client.dart) |
| Text and copies | Extensions 14 and 15. Compare the base revision before editing. Keep staged and committed data separate. | [LxAnalysis](../dart/lib/src/analysis.dart), [LxCopies](../dart/lib/src/copies.dart) |
| Delete an original | Require explicit confirmation. Recheck the exact selected revision and record the deletion durably. | `delete` |
| One file over Wi-Fi | Recheck the requested direction and provide a [network driver](BULK.md). | [LxBulk](../dart/lib/src/bulk.dart) |
| Firmware updates | Require publisher trust, board match and recovery. Keep the capability off for USB-only products. | [LxReleases](../dart/lib/src/release.dart) |

Use `LX_RECORDER` only if your files meet the recorder naming and numbering rules. Report the same medium and snapshot in the catalog and file list. An unfamiliar format or missing grant must never enable a destructive action. For a new ESP product without legacy bonds, see [local enrollment](PAIRING.md) and the `LX_UNIT_NO_PREVIOUS` build option.

## 4. Add a native Dart client

```sh
(cd dart && dart pub get && dart run bin/first_record.dart)
```

In a separate app, give the `lx_device` dependency a local path to this kit's `dart` folder. Subscribe to TX first. Deliver only its indication bytes to `indications`. Complete `send` when the RX write is acknowledged.

```dart
import 'dart:typed_data';
import 'package:lx_device/lx_device.dart';

Future<LxClient> connect({
  required Stream<List<int>> indications,
  required Future<void> Function(Uint8List) send,
  required List<int> bootstrap,
  required int mtu,
  required LxIdentity identity,
  String? knownFingerprint,
  ComparePins? confirmNewPair,
}) async {
  final channel = await LxTls.connect(
    input: indications,
    send: send,
    fragment: LxGatt.fragment(bootstrap, mtu: mtu),
    identity: identity,
    pinned: knownFingerprint,
    compare: confirmNewPair,
  );
  return LxClient.open(channel);
}
```

For first enrollment supply a comparison callback and a new controller identity. Display both full fingerprints separately. Save the registration only after local approval and a successful open. On reconnect, pass the stored identity and pinned fingerprint. See [trust and revocation](PAIRING.md).

<a id="download"></a>
## 5. Receive exactly the item selected

Start with Bluetooth. Pass a network implementation only if both peers support Wi-Fi and the user permits it. Keep partial files in private scratch storage.

```dart
import 'dart:io';
import 'package:lx_device/lx_device.dart';

Future<LxDownload> receiveOriginal(
  LxClient client, LxFile listed, Directory scratch, {LxNetwork? network}
) async {
  if (listed.format != 1 && listed.format != 2) {
    throw const FormatException('Expected Ogg Opus or WAV');
  }
  final download = LxDownload(scratch, listed);
  await download.receive(client, bulk: network == null ? null : LxBulk(network));
  return download;
}
```

Move the verified file into durable app storage before calling `download.discard()`. Use progress from actual bytes received. Remember the list's `client.directoryToken`. If it changes after a refresh, cancellation or permission change, rebuild the list. Across connections compare the complete `LxFile.key`.

If a user dismisses the Wi-Fi prompt, a device may have closed the card. On retry call `await client.refresh()`, find the same key and reselect it. For low-level reads compare the result of `client.info(listed.index)` with the selected key and close the selection in a `finally` block. Stop if the card or revision changed.

![A partial upload resumes at its verified offset. Only a matching final file counts as saved.](art/resume-en.svg)

## 6. Decide whether to support updates

A USB-only recorder can use all other capabilities independently. Offer [signed delivery](RELEASE.md) only when the board can keep its previous image, test the new image and recover if confirmation fails. Validate the issuer separately for each product. Test interruption on spare hardware first.

![Keep the known image through a trial and return to it if confirmation fails](art/boot-en.svg)
