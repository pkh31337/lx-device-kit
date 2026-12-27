# Local registration and link protection

[한국어 안내](RECORDER.md#approval) · [English guide](../README.en.md)

Run `python3 -B scripts/interop.py --mbedtls /path/to/mbedtls-release --sanitize` after `dart pub get` in `dart/`. Use the Mbed TLS 3.6 or 4.1 release archive, including its dependencies. For a matching existing CMake build supply `--compiled <build-directory>`. The test process carries TLS on private pipes, erases its temporary credentials at the end and never needs a network.

## Bind the endpoint

1. Provision a distinct local identity with `lx_make_identity` once. Use secure storage for the private key and prevent export in production. Keep a separate identity for each device on the controller. A storage error must fail closed. Never substitute fresh credentials for unreadable settings or a missing prior grant.
2. Use `lx_access_init` on a valid store, or with `NULL,0` only during first setup. The four-controller example persists a versioned table through the platform callback. Its 152 bytes belong in trusted storage with atomic commit, confidentiality and integrity protection. The grant store must stay separate from media. Corrupt or ambiguous state disables access. Never evict an existing controller to make space.
3. Advertise the service in `lx_ble.h`, return the six bootstrap bytes, accept acknowledged writes on RX and send indications on TX. On the worker thread, pass ordered bytes through `lx_serve`. Bound time in each I/O callback, enforce one connection, clear buffered bytes on disconnect, and wake blocked callbacks on local cancel. The device does no interactive work in the BLE event callback.
4. Only a local gesture opens a window with a chosen permission subset using `lx_access_open`. Use a monotonic millisecond clock. `candidate` checks `lx_access_candidate`. Both peers complete TLS 1.3 certificate verification before the application grant. No discovery name, recorded title, short address, network name or partial fingerprint carries trust.
5. `present` calls `lx_access_present`. For a new controller show both full SHA-256 fingerprints with distinct labels on the trusted device interface. An unavailable display rejects enrollment. The phone presents the same pair in `LxTls.connect(compare: ...)`. Users must compare both in full. Reject on mismatch. On a known controller, require its saved pin. Never silently switch from a failed pin to first-use pairing.
6. After the controller accepts, its first request is the three-member OPEN array encoded as `83 02 01 00`. In `approve` use a fresh local action for this request, then call `lx_access_accept` with the exact pending fingerprint. Reject on timeout, consent withdrawal or persistence error. Close the offer on disconnect, rejection and restart. The window is at most two minutes. An identified pending offer expires after at most one minute.
7. Check the active peer on every message. In `lx_source.authorize` return the currently granted subset. Check again in long-running operations. Call `lx_access_restrict` to reduce grants or pass zero to remove a peer. This operation cannot expand a grant. Stop live and bulk sessions, release storage handles and invalidate offers on withdrawal. Report a failed persistent update so the controller can retry. No grant change deletes a recording.
8. The phone may call `revoke` before discarding its local key. A local “forget” action while disconnected cannot prove removal from the device. The board needs a local way to remove lost controllers.

The host example in `tests/peer.c` substitutes scripted choices for user gestures. Never ship a scripted approval path or host fixture on a board.

## Native Dart deployment

Use `LxIdentity.context()` from [channel.dart](../dart/lib/src/channel.dart).
Sign the device build and test it on each target OS. The PKCS#12 path registers both the
certificate chain and private key in the TLS runtime, then clears the temporary envelope.
A successful connection on the phone alone is insufficient. Verify that the device also sees
the client certificate, that both fingerprints match, and that revocation is effective after
reconnecting. Keep local identity material in platform-protected storage.

The [Dart 3.12.2 runtime](https://github.com/dart-lang/sdk/blob/3.12.2/runtime/bin/security_context.cc)
handles the two imports separately. The [API note for usePrivateKey](https://api.dart.dev/dart-io/SecurityContext/usePrivateKey.html)
also describes platforms with a combined import. Exercise the actual deployment path in addition
to the desktop interoperability test.

## Devices without a display

The ordinary TLS certificate comparison above is still available on a trusted panel. On a device with no panel, never open an unrestricted window to nearby clients. Use one of these methods and require a fresh **physical** decision in LX_CONFIRM. A local action starts a window of up to 120 seconds. Once both certificates are present, at most 60 seconds remain. Losing the link during approval cancels the offer.

- **Existing phone or local USB.** Accept a proposed 32-byte controller fingerprint from a previously bonded and encrypted link or an attended USB console. Give that phone the full device fingerprint over the same trusted path. Use `lx_link_prepare` with the selected rights. A Bluetooth name, address, or newly established bond is insufficient. No files or settings are accessible through this handoff.
- **Another phone.** Present the new phone's request code on the trusted phone. The sponsoring phone must have its own `peer.invite` grant. Its user chooses a subset of the existing permissions, excluding firmware updates and further invitations. Operation 22 returns the exact target fingerprint, granted subset and remaining lifetime. Show the bound reply on the sponsoring phone, disconnect it and scan the reply with the new phone. The new phone must already possess the matching key. Revoking the sponsor during the offer cancels it. Never evict a slot to accept a new controller.
- **First owner QR.** Only use a factory-generated code tied to a unique device identity. The credential is consumed with the first successful grant in a single local write. Removing a phone does not reactivate that code. Protect the printed code and its contents as sensitive material. Do not use shared, predictable or demo passwords.

### Code formats

Use case-sensitive ASCII, no whitespace. Binary fields use unpadded URL-safe Base64. The `LX2:P:` request contains the new phone's 32-byte certificate fingerprint. The `LX2:D:` reply contains the same fingerprint, the device fingerprint, a four-byte big-endian grant and optionally the 32-byte digest of an already authorized trial image. These codes transfer public fingerprints. Compare the returned target against the device-specific key in protected storage and verify the device certificate before OPEN. The code alone never creates a grant.

A first-owner code is `LX2:Q:` followed by the device fingerprint in Base64, a dot, a 16-character random user, a dot, a 32-character random password, a dot, and the eight lowercase hex digits of the exact grant. Generate the user and password from 12 and 24 random bytes respectively using URL-safe Base64. Provision the matching salt (16 bytes) and verifier (384 bytes) generated by the vendor tool into protected storage. Do not put these in the firmware image. If no unique credentials exist, disable this path.

Use [Protocomm Security 2](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/provisioning/protocomm.html), patch 1. The device uses `lx_first_open` from [lx_first.h](../esp/lx_first.h). For the reviewed IDF sources run [align_provision.py](../scripts/align_provision.py) on the SDK directory and a build-only path ending in `lx_aligned_security2.c`. Use that copy in place of the matching provider source. Only a buffer alignment attribute is added. Do not change the installed toolchain. The default examples do not include this module. On the controller, implement `LxSecurity2` with the platform library. Stop immediately on any setup failure.

Before OPEN and only inside pinned mutual TLS, exchange three length-prefixed packets in each direction. Each packet is the ASCII marker LXQ2, a step byte (0, 1 or 2), and 1 to 1,024 bytes. The two-byte big-endian length counts everything after itself. The first two steps carry the vendor's session requests and responses unchanged. In step 2 the controller uses Security 2 to encrypt the marker, the device fingerprint, the phone fingerprint and the grant in network order. Verify all four against this connection and local policy. Only then reply with the same marker, step 2 and a single byte 1 inside TLS. Destroy transient proof state even on a short read. This proof never replaces the local button, explicit app decision or OPEN. Never fall back to an ordinary unbound pairing if it fails.

### Provisioning a new unit

Use the [manufacturing API](../reference/python/first_owner.py) at a trusted
station. Load the device identity once on the board with its supported entropy
source enabled. Obtain the 32-byte fingerprint through the authenticated
factory connection. Keep the same device connected and use its product policy
to obtain the exact initial grant. Pass these to `personalize` with the vendor
function `security.srp6a.generate_salt_and_verifier`. The callbacks belong
to the manufacturing station.

* `read(device)` must check identity on each access. Return `None` only for
  a confirmed empty slot. Raise on any error.
* `create(device, record)` must verify identity and perform one atomic,
  create-only write into protected device storage. Never replace an existing
  record or reset the history of previous claims.
* On success send the returned label's `code` directly to the local printer.
  Never log it or pass it on the command line. A failure during read-back
  or printing needs operator review. Never reissue a label automatically.

The 440-byte record holds `LXQ2` at byte 0, the fingerprint at 4, a
big-endian 32-bit grant at 36, the salt at 40 and the verifier at 56.
Protect integrity and confidentiality at rest. A format check alone cannot
authenticate storage. A board can use [lx_first_record_valid](../esp/lx_first.h)
after radio initialization before advertising QR support. On a physical
gesture call `lx_first_open_record` with the same grant. Keep the record
in immutable storage until the session ends. The successful first grant
consumes the claim even if that phone is subsequently removed. Do not
enable this feature on hardware without suitable storage and factory controls.

Run `python3 -B reference/python/test_first_owner.py` for the simulated
station. Its dummy inputs have no use on real hardware.

### Trial acknowledgment

Operation 23 echoes the expected image digest only after the product callback checks the current image, intended controller, migration state and local self-tests. This is optional. A TLS connection or successful OPEN is insufficient. Keep the old image and existing settings until the device has confirmed the installation. The app must durably save the new pairing and the link to old records before acknowledgment. Persist trial authorization and the trusted expected digest separately from the untrusted device description.

### Optional bridge for previously bonded hardware

[The reference adapter](../esp/lx_previous.h) runs a separate temporary GATT server under the old BLE identity. For a product that also has a local owner record, check it in the owner callback. No pairing or key replacement is allowed. The server verifies the pre-existing bond and current encrypted link on each access. Use the identifiers in `profile.json:previous`. The new service is absent until the temporary server has stopped. Do not start another host if shutdown fails.

1. Read the 88-byte offer on the handoff characteristic. It contains ASCII LXM2, allowed rights (uint32 big-endian), full device fingerprint (32 bytes), running image digest (32 bytes or all zeros outside a trial) and a fresh 16-byte nonce. Require an independent trusted digest for a trial. Keep the old app record and credential intact. Persist a pending controller with its key in protected storage.
2. Concatenate the nonce, device fingerprint, phone fingerprint and selected rights (uint32 big-endian). Write the 84 bytes in five acknowledged fragments of 17, 17, 17, 17 and 16 bytes. Prefix each fragment with 0x4d and its zero-based index. Read the 88-byte receipt. It must match the offer with LXR2, the selected rights and the phone fingerprint in place of the image. Confirm with 0x4d, 0x05 and the nonce. Close the old BLE connection. A missing receipt or interrupted exchange never creates a grant.
3. The device stops this service, starts its ordinary private address and offers only the exact proposed phone for local approval. Do not import any record before mutual TLS and OPEN. Use `LxMigration.inspect`, `prepare`, or [the Python implementation](../reference/python/lxwire.py). If the previous credentials no longer work, use a local setup path. Never repair a failed migration by deleting a bond.

### USB and the single-link handoff

Use [lx_phone_request and lx_device_reply](../include/lx_handoff.h) only on an attended local console. Pass exactly 49 ASCII characters to the former, excluding the line ending. Reject other commands without echoing their contents. Prepare the authenticated phone fingerprint first. Encode a public reply only after preparation succeeded. A reply for a confirmed device has 97 characters. A trial reply has 140 characters, including the locally measured digest. The client must compare it with a separately trusted installation record.

When a registered controller invites another, the sponsor must release its BLE connection after receiving the reply and suspend its automatic reconnect while showing it. The radio reserves the next connection for the specified target until the window expires or enrollment finishes. The sponsor keeps its old grant. Other nearby devices do not gain access. A new controller must still prove possession of its key and receive explicit local approval. A failed or abandoned invitation does not add a controller.

### Single radio for products

Drive `esp/lx_unit.h` from one local task. Start with a zeroed unit and
a long-lived source. Use the standard LX Device Kit service for ordinary connections. After a deliberate action
on the product, `lx_unit_previous` can temporarily replace it with an
existing-bond-only transfer. The temporary service cannot read files, grant
access or update firmware. `lx_unit_tick` stops the first host before starting
the other. If teardown fails, quarantine the unit until local recovery.
An independent USB terminal can prepare a single phone via `lx_unit_usb`.
Only show a successful reply. Never log arbitrary commands or setup secrets.
Present the current phone, board and scope on a trusted screen or through
a bound local ceremony. On approval call `lx_unit_accept` with the exact UI
snapshot. Both identities and grants are compared again while locked.

For a measured trial, bind the chosen controller using `lx_trial_bind`.
Track authenticated state and activity observations. Clear them on disconnect.
Use [lx_trial_commit](../include/lx_trial.h) under the product's boot lock.
Its argument `healthy` includes the local self-test and the receipt deadline.
The port reads the running image's boot state. Its save callback checks
the same live phone, current rights, deadline and local interlocks again
immediately before writing. Return `LX_BUSY` or `LX_DENIED` if no write was
attempted, `LX_IO` if a write might have succeeded, and `LX_OK` when the
write completed. The shared code also requires a successful readback.
A retry cannot repeat a successful write if the first readback was lost.

Before shutting down a timed-out trial call `lx_trial_expire` under the same
lock. Pass current recording, transfer and hardware activity in `busy`.
Keep a separate known-good image throughout the trial.

| Result | Action |
| --- | --- |
| `LX_TRIAL_WAIT` | Defer recovery. Keep the recording and its final writes safe. |
| `LX_TRIAL_KEEP` | A prior approved write is now verified. Keep the image and the link. |
| `LX_TRIAL_RETURN` | The trial is still unconfirmed. Recheck local interlocks after radio shutdown before returning to the previous slot. |
| `LX_TRIAL_RECHECK` | Preserve boot metadata. If the bootloader independently resolves pending and valid images on reset, restart when safe. Otherwise stay read-only for local recovery. |

The test in [recorder.c](../tests/recorder.c) simulates a lost write response
and a lost readback. Validate reset and power loss separately on expendable
hardware. An untrusted USB transcript never defines installer policy.

### Public fingerprints over a cable

Run the [offline companion](../reference/python/handoff.py) on a trusted
computer attached to the intended board. Keep the setup label and all
credentials away from it. The companion only accepts public phone requests
and public device replies. Work in a private, unlogged terminal. Install
pyserial 3.5 in an isolated environment for a serial session. Segno 1.6.6
is optional for displaying the response locally as a QR code.

1. Open the app and generate a public phone request. Keep the same request
   and key if retrying. Choose a stable, already installed device in its
   local pairing mode. Do not interrupt recording or updates.
2. For the plain template, run
   `python3 reference/python/handoff.py --port "$PORT" --qr`.
   Paste the public request at the hidden prompt. This sends a single line
   containing the request and expects `KIT ` followed by the reply.
   The optional `--frame console` sends `kit prepare ` before the request
   and waits for `Kit reply `. No other command is sent. Use
   `--device` to require a known fingerprint and `--ceiling` to restrict the
   accepted permissions. Omit `--qr` to display text.
3. Scan or paste the result in the app. Check the fingerprints and
   permissions on both ends and approve locally. For a new phone, connect
   within 120 seconds and approve within 60 seconds of the comparison,
   before the registration window closes. The companion never approves.
4. During a trial keep the installer attached. Do not reopen the serial port.
   Use `--reply "$REPLY" --image "$VERIFIED_SHA256"` in place of
   `--port "$PORT"` to render its saved public response. Get this digest
   from the verified installer. The phone must independently recognize
   the build. No file from the serial link determines that policy.

For an offline test without a board run
`python3 -B reference/python/test_handoff.py`.
