# Advanced examples and alternative board configurations

**[Record a conversation and follow it live →](LIVE.en.md#esp)**　The short recording below checks wiring and pairing.

**For voice capture**, [choose your board](BOARDS.en.md#cost) then [create a key and transcribe your clip](AI.en.md#imported). Use the tone below for diagnostics.

Start with the [ESP32-S3 and INMP441 walkthrough](ESP32.en.md). This chapter covers a board without a microphone, a separate PDM module and desktop receivers. Do not use the PDM wiring with the INMP441.


[Start](../README.en.md) · [한국어](FIELD.md) · [Porting](PORTING.en.md) · [Tests](TESTING.en.md)

## 1. Start with just a cable

Use a spare **ESP32-S3-DevKitC-1 v1.1, N16R8** with 16 MiB flash, 8 MiB octal PSRAM and a USB data cable. With the antenna pointing up, connect the left USB-to-UART port. Leave the button, mic and SD card disconnected. The basic example serves a built-in file.

![Reference board viewed from the component side with the UART port on the left](board.svg)

Compare the [Espressif board and pin table](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) with your board. The RGB LED on this revision uses GPIO38. If memory, pin assignments or the board revision differ, review the [board adapter](PORTING.en.md) first. Do not use this layout on a finished product with a battery, motor or other attached hardware.

Activate [ESP-IDF 5.5.6](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/get-started/index.html). From the SDK root, use Python 3.11 or later and a fresh output folder with no spaces in the path.

```sh
idf.py --version
python kit.py check
python kit.py build --mode basic --out ../out-basic
```

Look for `Checked basic` followed by a size and SHA-256. Building performs [image and partition checks](../scripts/board_check.py) and leaves the board untouched. If IDF switches to an older Python, save the absolute path to Python 3.11+ in a clean shell before activating IDF.

```sh
KIT_PYTHON="$(python3 -c 'import sys; assert sys.version_info >= (3,11); print(sys.executable)')"
. "$IDF_PATH/export.sh"
"$KIT_PYTHON" kit.py doctor
"$KIT_PYTHON" kit.py build --mode basic --out ../out-basic-retry
```

### Install only on a spare board

The next command writes the bootloader and partition table too. Stop if you need anything already on the device. Disconnect other serial devices and confirm the port belongs to this board. Replace the placeholder and use the output folder you just checked. Keep the board's protection settings intact.

```sh
PORT=/dev/your-development-board
(cd ../out-basic && python -m esptool --chip esp32s3 -p "$PORT" -b 460800 write_flash "@flash_args")
python -m serial.tools.miniterm "$PORT" 115200
```

Type `status` and press Return. A fresh board should show `LX Device Kit mode=0 caps=1 controllers=0 serving=0`. Type `help` to see supported commands. Ctrl+] exits miniterm. Reopening the port may reset the board.

<a id="phone"></a>
## 2. Import your first file

These labels refer to λx 1.23.0. Exit demo mode first. If the app is unavailable, try the [computer receiver](#pc). If you are using a Mac as the recorder, follow the [Mac walkthrough](START.en.md#mac) instead. Its approval command is different.

![Four illustrated steps from Add device through the Import button](art/pair-en.svg)

1. **Board.** Enter `pair`. You have 120 seconds to begin enrollment. Skip this for an already paired phone.
2. **Phone.** Open **Devices → Add device**. Scanning starts automatically. Select the entry marked `LX · …` and tap **Confirm on device**. The suffix is a discovery hint and may change between phones. Leave just one test board ready to pair.
3. **Board.** Enter `pins`. Compare `device` to the device fingerprint on the phone and `phone` to the phone fingerprint. Compare all 64 characters of each. If either differs or the request is unexpected, enter `reject`. Keep the identifiers out of public logs.
4. **Phone.** Tap **Both match**. When the board shows mode 3, enter `match` in the serial terminal. The comparison window lasts up to 60 seconds and the original pairing window can expire sooner. Dismiss any old prompt before retrying.
5. **Access.** Review the requested features and tap **Confirm**. The basic example is read-only. On a recorder that supports live audio, your app settings may allow audio to reach an AI service. Review **Details** first. If you kept the current recorder, select the new card under **Other paired devices** when you're ready to switch.
6. **Playback.** Open the active device and choose **Storage**. Open **All files and tracks** if shown. Find `Sample 01`, choose **Import**, then **Open record** or find the saved item in the recordings tab. Expect a 20,935-byte mono Opus file at 16 kHz. Play all ten seconds.

Reconnect and open the same item. The same revision should open the existing record. If the device is missing, check `status`, then **Manage connection**. Do not accept a changed fingerprint based on a familiar name.

| Mode | Meaning | Next action |
| --- | --- | --- |
| 0 | Idle | Reconnect a known phone or enter `pair`. |
| 1 | Pairing open | Start a scan. |
| 2 | Comparing | Compare both values from `pins`. |
| 3 | Phone confirmed | Enter `match` only if both values match. Otherwise enter `reject`. |
| 4 | Connected | Check which operations are available. |
| 5 | Locked | Diagnose storage or pairing failure before attempting recovery. Preserve the data. |

Keep the pairing for future tests. For a disposable test registration, reconnect to that specific board and choose **Unpair on both sides**. **Forget on this phone** keeps the device grant. If a phone is unavailable, inspect `controllers` on the board and enter `forget` followed by a space and only the intended phone's full fingerprint.

## 3. Choose one build at a time

Use a different folder for each build. Close the serial terminal before flashing. Earlier grants do not expand automatically when firmware gains a new feature. If you need new grants, re-enroll only your own disposable test pairing.

```sh
python kit.py build --mode button --out ../out-button
python kit.py build --mode live --out ../out-live
python kit.py build --mode pdm --out ../out-pdm
python kit.py build --mode usb --out ../out-usb
python kit.py build --project ../my-recorder --out ../out-provider
```

- **live** provides the sample and a synthetic live source. Enter `tone` while connected. Start receiving within 30 seconds. Each approval covers 500 packets. Grant again for a new run.
- **usb** uses the right native USB Serial/JTAG console. This synthetic exercise keeps pairing keys in RAM. After a reboot or `pause` followed by `start`, remove only the stale test pairing on the phone and pair again. Installation still writes flash.
- **project** serves the reviewed `source.c` and `sample.opus` files from the [single-file project](../README.en.md). Choose basic or button mode. The host storage practice project cannot be flashed.

<a id="button"></a>
## 4. Add a button

Disconnect power before wiring. Place a normally open momentary button across e2 and e4 on one side of a breadboard. Connect J1-6 (GPIO6) to a2 and J1-22 (GND) to a4. The internal pull-up is enabled. For a four-leg switch, verify that the chosen rows connect only when pressed. Each row connects a through e.

![Each wire goes from the indicated header pin to its breadboard row and component](art/wiring-en.svg)

Run the button build. Press and release once to open pairing. Holding the button does not keep opening new windows. Compare the fingerprints in the terminal as before.

<a id="pdm"></a>
## 5. Record with a PDM microphone

Use the button and the **pdm** build with [Adafruit 4346](https://www.adafruit.com/product/4346) and [cable 4209](https://www.adafruit.com/product/4209). Disconnect USB power. Follow [signal labels](https://learn.adafruit.com/adafruit-pdm-microphone-breakout/pinouts) even if your wire colors differ. Use 3.3 V and the left channel.

| Header | Breadboard | Mic |
| --- | --- | --- |
| J1-1 · 3V3 | a8 to e8 | 3V |
| J3-1 · G | a10 to e10 | GND |
| J1-5 · GPIO5 | a12 to e12 | DAT |
| J1-4 · GPIO4 | a14 to e14 | CLK |

1. Tell everyone present about the test and obtain consent. Use a dedicated test board with one paired phone. Disconnect the phone and keep USB connected.
2. Enter `meter`. **Check for the red light before pressing the button.** Stop if the light is absent. Hold for three seconds. A level should appear and no audio is saved.
3. Enter `capture` and repeat. Releasing early cancels the take. Success leaves a temporary 96,044-byte, 16 kHz mono WAV in memory. Enter `clear` to discard it.
4. Reconnect the same phone within five minutes and import **Button test**. Once data has been read, closing the file or disconnecting clears the temporary copy. Obtain consent again before repeating an interrupted test.

<a id="pc"></a>
## 6. Read a board from a computer

This receiver checks the fixed test file in memory. Use the basic build. In a separate terminal outside ESP-IDF, start in the SDK root. On the board enter `pair` just before starting the reader.

```sh
python3.12 -m venv ../lx-port
. ../lx-port/bin/activate
python -m pip install -r reference/python/requirements.txt
python reference/python/reader.py --home ../lx-reader-local --pair
```

Pick the test board and compare `BOARD` and `PHONE` with the two values in `pins`. If both match, type `YES` on the computer, then `match` on the board. Look for `verified 20935 sample bytes`. Time shown excludes discovery and enrollment. Reconnect using the same home directory without `--pair`.

```sh
python reference/python/reader.py --home ../lx-reader-local
```

For a disposable pairing only, add `--revoke` and confirm with `REVOKE` to remove it on both sides. The local-only option is `--forget`. Keep this private directory outside Git. Use one directory per test peer.

<a id="linux"></a>
## 7. Host a device on Linux or macOS

In the Python environment above, choose a dedicated, enabled BLE adapter with BlueZ local GATT and advertising support. Replace `hci1` with its actual name. Leave the adapter used by your other devices alone.

```sh
python reference/python/bluez.py --adapter hci1 --home ../lx-board-local --pair
```

Connect a phone or another computer running the reader. Compare both fingerprints before granting access at each end. Restart with the same home directory and omit `--pair` to reconnect. Add `--recorder` for a read-only recorder profile. BlueZ has simulation coverage. Measure indications, write responses, disconnection and reconnect on your adapter separately.

<a id="mac"></a>
On macOS, follow the [Mac and phone exercise](START.en.md#mac). It walks through the permission prompt, pairing, a full read and reconnecting with the same identity.

<a id="arduino"></a>
## 8. Arduino setup and loop

Use Arduino-ESP32 3.3.7 as an [ESP-IDF component](https://docs.espressif.com/projects/arduino-esp32/en/latest/esp-idf_component.html) in an IDF 5.5.6 environment.

```sh
git clone --branch 3.3.7 --depth 1 https://github.com/espressif/arduino-esp32.git ../arduino
git -C ../arduino rev-parse HEAD
python kit.py build --arduino ../arduino --mode inmp441 --out ../out-arduino
```

Check for revision `c94a9a59dfc294e99a0637cb39a855b8d3e472b5`. [Record with the button](ESP32.en.md#arduino), import your voice and [transcribe it](AI.en.md#imported). Omitting `--mode inmp441` leaves only a test tone. [Uno R3](ARDUINO.en.md) uses its own sketch.
