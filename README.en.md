# LX Device Kit

[한국어](README.md)　**English**　·　[Connect a board](docs/FIELD.en.md)　·　[Port a recorder](docs/PORTING.en.md)　·　[Wire reference](docs/PROTOCOL.en.md)　·　[Tests](docs/TESTING.en.md)

![A board sends a ten-second test clip to a phone](docs/art/cover-en.svg)

Want to open a recording from your own hardware on a phone? Start with the ten-second tone in this kit. Your computer plays both roles for the first exercise. You can leave the microphone off and the board in its box.

**Developer preview 0.2.0-dev.2** · wire 2 · [Apache-2.0](LICENSE)

Use wire 2 on both ends. The early wire 1 examples cannot connect to this version. The mobile walkthrough uses the λx 1.23.0 interface. If you cannot get the app yet, use the [computer receiver](docs/FIELD.en.md#pc) to read the file from your board. Check the [tested scope and open items](CHANGELOG.md#english) before you commit to a hardware design.

## 1. Read one file on your computer

On macOS or Linux, start with Python 3.11 or later and a C11 compiler. Open a terminal in the extracted folder that contains `kit.py`. These three commands need no additional Python packages.

```sh
python3 kit.py doctor
python3 kit.py sample
python3 kit.py check
```

![Expected results for the three commands, ending with LX wire 2 checks passed](docs/art/terminal-en.svg)

- **doctor** should print `cc found`. You can continue without Dart or ESP-IDF.
- **sample** verifies the [test clip](vectors/ten-seconds.opus). Look for `20935 bytes` and `160000 valid samples`. At 16,000 samples per second that is ten seconds of audio.
- **check** compiles a C device and reads its file from Python. The last line should say `LX wire 2 checks passed`.

The checks run silently. To listen, open `vectors/ten-seconds.opus` in a player that supports Opus. If a command stops early, match its last message to the [troubleshooting guide](docs/START.en.md#help).

## 2. Give the device a name

```sh
python3 kit.py new ../my-recorder --name "Desk recorder"
python3 kit.py test-project ../my-recorder
```

Look for **Desk recorder** in the output. The file now comes from your project. Change the name in `../my-recorder/device.json` and run only the second command again. If the folder exists, choose a fresh path for both commands. Review any project you did not write before running it. The test compiles and runs C code.

## 3. Pick a path

![The device retains its originals and enforces access. The phone verifies each download before playback.](docs/art/roles-en.svg)

| What you have | Try this | What you will see |
| --- | --- | --- |
| One computer | [Page through 13 recordings](docs/PORTING.en.md#practice) | Saving a copy requires approval on both sides. |
| A Mac and a phone | [Make the Mac act as a recorder](docs/START.en.md#mac) | Import a synthetic clip and play it on the phone. |
| ESP32-S3 and a USB cable | [Flash the first example](docs/FIELD.en.md) | The board sends a file without a mic or SD card. |
| Breadboard, button and PDM mic | [Wire a button](docs/FIELD.en.md#button) and [test the mic](docs/FIELD.en.md#pdm) | Check the level, get consent and record three seconds. |
| Linux and a BLE adapter | [Host an example with BlueZ](docs/FIELD.en.md#linux) | A second computer or phone reads the file. |
| Your own board or a different chip | [Port a recorder](docs/PORTING.en.md) | Read a single original, then add features one at a time. |

## 4. Pair a phone

![Select a device, compare both fingerprints, review access and import the sample](docs/art/pair-en.svg)

Follow the [phone and terminal walkthrough](docs/FIELD.en.md#phone). **Devices → Add device** starts discovery. If several boards share a name, compare both complete fingerprints before you approve the connection.

## 5. Build on the example

The ESP32-S3 is one reference target. You can bring another chip, filesystem or Bluetooth stack. The [porting guide](docs/PORTING.en.md) explains which parts belong to the device and which belong to the client.

| Task | Start here |
| --- | --- |
| Implement a device in C | [Callbacks](include/lx_device.h) · [single-file provider](examples/portable/source.c) |
| Build a Dart client | [Library](dart/lib/lx_device.dart) · [first download](dart/bin/first_record.dart) |
| Check an independent implementation | [Python endpoints](reference/python/) · [interoperability tests](docs/TESTING.en.md) |
| Implement another language | [Limits and opcodes](protocol/profile.json) · [CBOR grammar](protocol/lx.cddl) · [test cases](protocol/cases.json) |
| Record, store and sync | [Capture](docs/CAPTURE.md) · [Storage](docs/STORAGE.md) · [Local Wi-Fi](docs/BULK.md) |
| Handle device trust | [Pairing](docs/PAIRING.md) · [Optional signed updates](docs/RELEASE.md) |
| Work with an agent | [A task you can paste](docs/START.en.md#agent) · [Agent checklist](AGENTS.md#english) |

[Report an issue](SECURITY.md#english) · [Dependencies](THIRD_PARTY.md) · [Source inventory](SOURCE_FILES.txt) · [Changes](CHANGELOG.md#english)
