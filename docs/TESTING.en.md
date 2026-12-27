# How to test an implementation

For [Windows builds](ESP32.en.md#native) or [PC pairing](START.en.md#pc), skip Ubuntu. On Windows with Python 3.12 install `reference/python/windows.txt` and run `python -m unittest test_desktop test_apple_pipe test_provider` from that folder. Run `node web/test.mjs` from the root for simulated installation checks.

[Start](../README.en.md) · [한국어](TESTING.md) · [Porting](PORTING.en.md) · [Hardware](FIELD.en.md)

Run from the SDK root with normal Python assertions enabled. Avoid `-O` and `PYTHONOPTIMIZE`. Use synthetic audio and disposable test identities. Keep all keys, device identifiers and field observations outside source control.

Only for the full host checks on Windows, [prepare Ubuntu in WSL 2](START.en.md#windows) and run the commands in Ubuntu.

## 1. First pass without hardware

```sh
python3 kit.py doctor
python3 kit.py check
python3 kit.py new ../first-board --name "My device"
python3 kit.py test-project ../first-board
```

The test reads 20,935 bytes and validates 160,000 samples. The file has 501 Opus packets including encoder delay and a trimmed tail. The live generator produces 500 packets of 20 ms each. Both represent ten seconds.

## 2. Exercise the client, storage and transfer paths

Use Dart 3.9 or later for the locked dependencies. The full suite also needs pkg-config, libopus development headers and, on Linux, OpenSSL development headers with libcrypto. Enable sanitizers with a supporting C compiler.

```sh
(cd dart && dart pub get && dart analyze && dart run bin/first_record.dart)
python3 kit.py check --dart
python3 kit.py check --full --sanitize
```

| Check | What it demonstrates |
| --- | --- |
| [Protocol cases](../scripts/contract.py) | C, Dart and Python accept and reject the same inputs. |
| [Paging](../scripts/session.py) | Read empty, small, boundary and 100,000-row synthetic catalogs. Stop on stale generations. |
| [Storage](../scripts/volume.py) | Resume interrupted copies, retain originals, catch conflicts and check removal. |
| [Transfers](../scripts/bulk.py) | Loopback checks both directions, interruptions and resumption. This cannot predict phone Wi-Fi speed. |
| [Capture](../scripts/capture.py) | Check two and four channels, segment boundaries, full storage and packet consistency. |

## 3. Test a second implementation

```sh
python3.12 -m venv ../lx-test
. ../lx-test/bin/activate
python -m pip install -r reference/python/requirements.txt
python kit.py python-port
```

This simulates radio adapters and connects Python to Dart locally. To check long synthetic files with a second decoder, install `av` and `numpy` in that virtual environment and run `python -B scripts/capture.py --long --decode` and `python -B scripts/media.py --long --decode`. For the short clip, pass a trusted local library to `python kit.py sample --opus /path/to/libopus`.

## 4. Check reconnects and signed update behavior

Use a complete release of Mbed TLS and CMake. For 4.x include the matching TF-PSA-Crypto source. The examples below assume the source sits in the adjacent `mbedtls` directory.

```sh
python3 kit.py interop --mbedtls ../mbedtls --sanitize
python3 kit.py interop --mbedtls ../mbedtls --project ../first-board --sanitize
```

Check that mismatches, expired approvals and refusals leave earlier registrations intact. Interrupt at 10%, 50% and 90%. Restore only verified data. Transfer progress reaching 100% does not prove a successful commit. If the device can update, a wrong target or missing boot confirmation must leave a bootable previous version.

<a id="field-sheet"></a>
## 5. Record what happened on real hardware

A human observer can keep a local field sheet. Create it once for the exact source snapshot you plan to test.

```sh
python3 kit.py trial out/observations.json --new
python3 kit.py trial out/observations.json
python3 kit.py trial out/observations.json --strict
```

An empty sheet reports `incomplete`. Strict mode exits unsuccessfully until the required observations are present. Never submit this file with a bug report.

1. Use one row for one attempt. Keep failures too. Choose `physical`, `simulation` or `unverified`. Leave unknown values null. Record the Android API or iOS major version, adapter stack, negotiated MTU and whether the board is an example or independent design.
2. Record enrollment, deliberate rejection, reconnection and full playback separately. A successful sample needs the expected byte count, digest, sample count **and playback**. Measure preparation, confirmation, transfer, validation and commit separately.
3. Give each first-time participant a separate row. Measure seconds from an empty setup to first playback and record help requests and any point where they got stuck.

| Checks | What to examine |
| --- | --- |
| T01, T02 | Keep prior data and pairings. Respect fragment sizes at different MTUs. |
| T03, T04 | Reject mismatches. Ignore late responses after switching devices. |
| T05, T06 | Resume migration without duplicates. Hide unavailable features. |
| T07, T08 | Resume interruptions, change the medium, verify length and play through. |
| T09, T10 | Detect live gaps and completion over one hour. Try an independent device and radio stack. |
| T11, T12 | Revoke access, test offline operation and observe a new user's first playback. |

The full review target includes five runs per phone platform, at least two peripheral stacks, an independent board and three new users each reaching playback unaided within 30 minutes. Report the Android API 26 and iOS 15 lower bounds separately. Check for zero lost records and zero unapproved accesses. Keep incomplete or simulated rows separate. A positive review result still needs human verification. The tool cannot publish, install or certify a board.

## 6. Check the source package

```sh
python3 -B tests/distribution_test.py
python3 kit.py audit
python3 kit.py bundle ../review.zip
```

Choose a fresh ZIP filename outside the SDK. Compare two builds from identical listed inputs. Extract into a clean directory and repeat the exercises. Check the [allowlist](../SOURCE_FILES.txt) before distribution.
