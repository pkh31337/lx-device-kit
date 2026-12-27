# Optional signed firmware delivery

[한국어 안내](RECORDER.md#update) · [English guide](../README.en.md)

Keep `firmware.update` clear on a USB-only board. An update-capable board needs two bootable regions, a checked board descriptor, an independent approval control and rollback before enabling this capability. First test with volatile slots.

`python3 -B scripts/interop.py --mbedtls /path/to/release --sanitize` builds [the receiver](../lx_release.c) and [a host fixture](../tests/release.c). The fixture creates and destroys a temporary signing key, changes each of 232 manifest bytes in turn, injects nine failures and exercises the [Dart controller](../dart/tool/release.dart). The zero-length **test pipe** frame simulates a new boot. It is illegal on a real link.

## Provisioning

1. Allocate a nonzero 16-byte manufacturer ID. Select a unique project of 1–31 ASCII letters, digits, underscores, dots or hyphens. Define a stable 32-byte SHA-256 of the canonical board descriptor including the assembly, functional pins and revision. Document its exact bytes in the manufacturer's build process. Give each incompatible partition layout a separate nonzero number.
2. Provision the device and controller independently with these values and an approved P-256 public key (65-byte uncompressed point). The signing key stays with the manufacturer. Bind controller policy to an enrolled device identity. Never discover a signing key, a board layout or an update URL from a radio name. Remove a revoked key on both ends. Key provisioning and rotation require a separate authenticated process.
3. Use the two-slot service below. For a custom bootloader with its own transaction manager, populate [lx_release_ops](../include/lx_release.h) from the actual unit and its inactive region. Initialize one engine on boot. Feed `lx_source.install` to `lx_release_command` and route `lx_source.cancel` to `lx_release_cancel`. Serialize calls and local changes. On a disconnect, revocation, recording start, low power or error abort a partial write. Keep the last accepted region and reversible settings intact.
4. Use `LxReleases.inspect` with locally trusted publishers. Verify the signed package with `check`, show the actual previous and proposed versions, project and size. After opt-in, `stage` streams with progress. Require local approval bound to the exact manifest before changing the boot selection. If a reply is lost, reconnect and inspect the running image before doing anything else. A declined or incomplete write restarts at byte zero.

## Using the two-slot service

Start with [the in-memory board](../tests/installer.c). The test writes a synthetic image, checks that the first region remains identical, simulates a rejected boot and confirms the selected image with the original controller. Its in-memory key and permissive callbacks are test data. They must never be linked into a device. Run the interoperability command above with a local Mbed TLS build.

| Layer | Supply locally | Common implementation |
| --- | --- | --- |
| Flash | Dedicated, disjoint regions of equal capacity, native image validation, live power and activity checks | [Slot transaction](../include/lx_slot.h) verifies the current file, every byte of the retired region and the complete new image |
| Boot | Readable rollback state, measured running image, publisher policy and independently persisted intent | [Installer](../include/lx_installer.h) checks the journal, connection, approval and interrupted selection |
| Access | Enrolled controller with explicit update and state permissions, exclusive worker, physical approval | [Source binding](../include/lx_updates.h) adds the feature to an existing source without changing controller grants |
| Confirmation | Local self-tests and a time limit, bootloader read and save callbacks | [Trial guard](../include/lx_trial.h) binds the controller and checks observations and durable confirmation |

1. Compile lx_release.c, lx_slot.c and lx_installer.c with PSA Crypto. A non-ESP target implements lx_slot_port. For ESP-IDF also compile [lx_ota.c](../esp/lx_ota.c) with app_update and bootloader_support. Set [lx_ota_plan](../esp/lx_ota.h) from a reviewed partition table with two dedicated OTA regions, 8192 bytes of OTA metadata, a fixed project and a rollback-enabled bootloader. Preserve every recovery or vendor slot. If either region is reserved, keep the USB path.
2. Call lx_installer_start once at boot with a measured lx_slot_grant, store, port and the bootloader result. Set bridge only on a separately approved first local installation. The store reads empty, present or uncertain distinctly. Use protected, durable storage separate from registration and recordings. The 208-byte journal checksum only detects damage. A rejected image is reported as reverted only after verifying its digest. Do not treat a selection without a known outcome as a return.
3. Call lx_updates_bind before serving a source. With a null provider the original path stays in place. Otherwise supply a persistent lx_update_provider. Its admit callback checks hardware and local provisioning, command calls lx_installer_call, disconnect calls lx_installer_stop and clears session observations. Serialize these calls with the recorder and the board approval UI. The ack callback must check lx_installer_owner, local health and the measured image before lx_trial_commit. Check the bootloader readback before lx_installer_healthy. A local USB bridge may use its own initial approval. Never treat a signed trial as a bridge.
4. Observe state and activity from that same authenticated controller. Refuse writes during a trial. Recheck the physical control, recording, power, current permission, key revocation and monotonic clock throughout each operation. Call lx_installer_stop on cancellation, recording, expiry, loss of authorization or disconnect. After a successful selection, deliver the receipt, wait for an idle link and check lx_slot_reboot_ready. Make trial expiry and return independent of the phone.
5. The controller keeps a durable intent before any write. Verify the publisher, device pin, board and selected digest on reconnect. Never acknowledge an orphaned trial, a changed identity or a package withdrawn from review. Resolve a lost confirmation by reading the current boot state.

## Preparing a package offline

Use [release_pack.py](../scripts/release_pack.py) on a build station. A local policy JSON contains exactly maker, project, board, publicKey, layout and bootApi. Use hexadecimal for the manufacturer ID, board digest and uncompressed public point. Keep layout and bootApi as positive integers. The image must pass the target's native build and layout checks before signing.

    python3 scripts/release_pack.py policy.json 2 app.bin header.bin
    python3 scripts/release_pack.py policy.json 2 app.bin signed.bin --signature signature.bin

Between commands the publisher signs the exact header with its own offline signer. Pass the 64-byte raw signature to the second command. It requires Python cryptography and verifies the signature against the rebuilt header before creating the output. Ship the 232-byte signed manifest and image separately. The local approval is never shipped with the package.

The trusted local control calls lx_installer_arm with 400 lowercase hexadecimal characters. The underlying 200 bytes are device pin, controller pin, running SHA-256, header ID, full retired region SHA-256, expected native version (each 32 bytes, version zero-padded), then the retired address and new release (four bytes each). The Python approval function encodes these bytes. Check the full snapshot against an independent record and identify the people and hardware involved before authorizing retirement. The local approval lasts at most 15 minutes. Reopening an unresolved selection needs a fresh snapshot, the original package and controller, and explicit recovery mode. A partial write cannot reuse an old approval.

## Encoding

All integers below are unsigned little-endian 32-bit words unless specified. The signature uses the PSA ECDSA P-256 SHA-256 verification operation, with 32-byte big-endian r and s. The 32-byte offer ID is SHA-256 of the exact 168-byte header including its domain tag.

| Offset | Bytes | Signed manifest | Device information |
| ---: | ---: | --- | --- |
| 0 | 8 | `LXFW2` and three zero bytes | `LXSTAT2` and one zero byte |
| 8 | 16 | manufacturer | same |
| 24 | 32 | project, zero-padded | same |
| 56 | 32 | board descriptor digest | same |
| 88 | 32 | SHA-256 of public key bytes | same |
| 120 | 4 | layout | same |
| 124 | 4 | minimum boot API | available boot API |
| 128 | 4 | strictly increasing release | running release |
| 132 | 4 | image bytes | running image bytes |
| 136 | 32 | image SHA-256 | measured running image SHA-256 |
| 168 | 64 or 5 | signature of header | inactive capacity then boot state byte |

State 0 is healthy, 1 a pending trial, 2 a return to the previous release. Nonzero versions only. Reject new offers during a trial. The platform also enforces its durable rollback floor and revocation policy. Never advance the floor while the new image is pending.

Opcode 18 requires a fresh `firmware.update` grant on each call. Its blob is a one-byte command and the fields below. Responses to commands 1–4 contain the 32-byte ID followed by cumulative bytes written. Reject extra bytes, changed IDs, gaps, repeated blocks and stale approvals.

| Command | Request fields | Side effect |
| --- | --- | --- |
| 0 | none | Return 173 bytes of device information |
| 1 | 232-byte signed manifest | Check target, key, capacity and signature before opening the inactive region |
| 2 | ID, byte offset, 1–4,059 bytes | Write the contiguous block |
| 3 | ID | Validate the native image, lock the inactive region, hash its full readback |
| 4 | ID | Recheck signature, power, permissions and physical approval, then select the trial |
| Opcode 19 | no blob | Discard an unselected trial and release its locks |

A selected slot is immutable. Queue reboot after the protected receipt. Confirm only after checking board identity, safe outputs, media recovery, input, audio and authenticated reconnection within the board's trial window. On failure or expiry roll back. The controller calls `inspect().confirms(candidate)` on the next authenticated link. A healthy result requires the same device, publisher, release, byte count and digest.

See the [Arm PSA signature API](https://arm-software.github.io/psa-api/crypto/1.2/api/ops/sign.html) and [ESP-IDF trial boot and rollback](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html). The host fixture exercises the protocol. Each port must separately validate its bootloader, partition writes, power loss and physical approval.
