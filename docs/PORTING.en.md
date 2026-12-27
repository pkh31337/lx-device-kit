# Record your voice with Arduino or Raspberry Pi and transcribe it in λx

[한국어](PORTING.md) · [Get the app](../README.en.md) · [Costs](#cost) · [Uno](#uno) · [Pi](#pi) · [Arduino on ESP32](#arduino) · [Play and transcribe](#listen) · [Custom ports](#custom)

**“Let's meet Friday at three.”** Press a button and say that sentence. Play your recording in λx, then find the sentence in **Transcript**. Each build captures one three-second clip. You import it first and transcribe it on demand. For [real-time transcription](AI.en.md), use the phone microphone.

![From microphone to a recording and transcript in the phone app](art/voice-path-en.svg)

**Set up your phone first.** [Install λx](../README.en.md), [check your API balance](AI.en.md#billing), [create an OpenAI key](AI.en.md#openai) and [paste it into λx](AI.en.md#phone). Keep it on the phone. The board, computer and coding assistant never need the key. Playback is free. Transcribing with OpenAI sends the chosen audio to OpenAI and uses paid API credit. Get consent to record and share before involving anyone else.

<a id="cost"></a>
## Choose one build

| What you have | How your voice reaches the phone | Cost from scratch |
| --- | --- | ---: |
| [Arduino Uno R3](#uno) | Mic → Uno → computer via USB → λx via Bluetooth | **₩19,884** |
| [Raspberry Pi 4 Model B](#pi) | Mic → Pi → λx via Bluetooth | **₩215,676** |
| [ESP32-S3 with Arduino code](#arduino) | Mic → ESP32-S3 → λx via Bluetooth | **₩56,413** |
| [Computer and phone](START.en.md#computer-mic) | Computer mic → λx via Bluetooth | **No extra parts** |

An Uno works well if you can leave a computer connected. If your Pi already has power and a working OS, budget **₩27,656** for the other five packs. Starting from scratch? The [ESP32 browser installer](ESP32.en.md#browser) is the easiest route. The Uno and Pi use different mics.

Prices are full pack amounts on AliExpress Korea on 27 December 2026. We used the listed original price where a welcome discount appeared. The Uno and Pi selections showed free shipping. The ESP32 total includes ₩6,203 shipping. Allow separately for your computer, phone, Pi setup accessories, soldering and API use. Check your destination, option and total before ordering.

[Download the source ZIP](../README.en.md#downloads) and extract it. Run commands in the folder containing `kit.py`. There is also a [prompt for Claude Code or Codex](#agent-voice).

<a id="uno"></a>
## Arduino Uno R3 with a microphone

![USB goes to a computer. A momentary switch and MAX4466 sit on the breadboard to the right.](bench/uno-assembly.jpg)

The **Uno R3** on the left reads the purple microphone when you press the button. The white board on the right connects the wires. The Uno R3 has no Bluetooth radio, so it sends the audio to your computer over USB. Your computer handles Bluetooth. **Its microphone stays off.** Use the classic 16 MHz ATmega328P model. This sketch does not target the Uno R4, Uno Q or Nano.

### 1. Order five packs

| Part | Option | Price |
| :---: | --- | ---: |
| ![Uno-compatible board and USB cable](https://ae-pic-a1.aliexpress-media.com/kf/S52d97b1fbda14e939cff9ab8b7fb0cccE.jpg_120x120q75.jpg)<br>[Uno-compatible board and USB cable](https://www.aliexpress.com/item/1005010462990932.html) | With cable · ATmega328P · 16 MHz | **₩6,917** |
| ![Mic with amplifier](https://ae-pic-a1.aliexpress-media.com/kf/Sfaeeca4e16ad4c6e83191d08c82bb282o.jpg_120x120q75.jpg)<br>[Mic with amplifier](https://www.aliexpress.com/item/1005007483195353.html) | 1pc · GY-MAX4466 · OUT / GND / VCC | **₩2,448** |
| ![Button, use 1 of 50](https://ae-pic-a1.aliexpress-media.com/kf/S9835a78ed5cc4b27877f45dad3779c074.jpg_120x120q75.jpg)<br>[Button, use 1 of 50](https://www.aliexpress.com/item/1005009294660310.html) | 6×6×6 mm · 2 PIN | **₩2,905** |
| ![Breadboard](https://ae-pic-a1.aliexpress-media.com/kf/S1d3bde077ca34a1d94ef4d00755a7945J.jpg_120x120q75.jpg)<br>[Breadboard](https://www.aliexpress.com/item/1005012767719623.html) | 400 holes white | **₩5,453** |
| ![Male-to-male leads, use 5 of 40](https://ae-pic-a1.aliexpress-media.com/kf/Se190f641b76b41f8ab79a7533d68da7cA.jpg_120x120q75.jpg)<br>[Male-to-male leads, use 5 of 40](https://www.aliexpress.com/item/1005006205169394.html) | M-M(20CM) 40PCS | **₩2,161** |

Total **₩19,884**, or **₩12,967** if you have the board and cable. A second listing offers [R3 SMD with cable at ₩7,445](https://www.aliexpress.com/item/1005008755502272.html), bringing the total to **₩20,412**. Check the USB connector and processor.

![Loose headers and a module with soldered pins](art/header-en.svg)

**Look for the silver microphone capsule.** Some boards only include an amplifier. Our example shows loose pins. Solder the three pins before inserting the module or [look for a soldered header](https://www.aliexpress.com/w/wholesale-MAX4466-soldered-header.html). Loose wires in the holes make intermittent contact.

### 2. Upload with only USB attached

1. Install the [Arduino IDE](https://www.arduino.cc/en/software/). Choose **File → Open** and select [examples/UnoMic/UnoMic.ino](../examples/UnoMic/UnoMic.ino).
2. Select **Tools → Board → Arduino AVR Boards → Arduino Uno**. If necessary, install **Arduino AVR Boards** in Boards Manager. Click the check mark to compile. You can do this before your board arrives.
3. Connect only an Uno whose program you can replace. Choose the new entry in **Tools → Port** and note its name, such as `COM7` or `/dev/cu.usbserial-110`. Click the right arrow to upload. **Close Serial Monitor and disconnect USB** when it finishes.

### 3. Connect five jumpers

![Top view with the USB plug pointing up](bench/uno-top.jpg)

Face the USB socket up. Holes a through e of each numbered row are joined inside the breadboard. Leave the far side of the center gap and both long power rails empty.

![Five wires between the Uno and the two components](art/uno-map-en.svg)

| Uno socket | Jumper end | Component in the same row |
| --- | --- | --- |
| Right side **2** | a3 | e3 first button leg |
| Right **GND** | a5 | e5 second button leg |
| Left **A0** | a18 | e18 microphone OUT |
| Left **GND** | a19 | e19 microphone GND |
| Left **3.3V** | a20 | e20 microphone VCC |

![Match OUT, GND and VCC to the labels on your mic](bench/uno-detail.jpg)

**Read the labels.** If their order differs, move the jumpers accordingly. OUT carries sound. GND is the common reference. VCC supplies power. A0 and digital 0 are different sockets. [Uno pinout](https://docs.arduino.cc/resources/pinouts/A000066-full-pinout.pdf) · [Mic wiring reference](https://learn.adafruit.com/adafruit-microphone-amplifier-breakout/assembly-and-wiring)

### 4. Set up your computer

Use [Python 3.12](https://www.python.org/downloads/release/python-31210/). Run the block for your system once.

**Windows 11**　Right-click inside the extracted folder and choose **Open in Terminal**. Run each line in PowerShell.

```powershell
py -3.12 -m venv ..\lx-uno
..\lx-uno\Scripts\python.exe -m pip install -r reference\python\windows.txt pyserial==3.5
..\lx-uno\Scripts\python.exe -m serial.tools.list_ports
```

**Mac or Linux**　See [how to open Terminal in the right folder](START.en.md#mac). In a fresh terminal run the second line again.

```sh
python3.12 -m venv ../lx-uno
. ../lx-uno/bin/activate
python -m pip install -r reference/python/requirements.txt pyserial==3.5
python -m serial.tools.list_ports
```

### 5. Record and send

Reconnect USB. Repeat the last line of your block to find the new port. Replace **COM7** on Windows or **/dev/cu.usbserial-110** on a Mac with its actual name. On Linux you may see `/dev/ttyUSB0`.

```powershell
..\lx-uno\Scripts\python.exe reference\python\bench.py uno --mic --port COM7
```

```sh
python reference/python/bench.py uno --mic --port /dev/cu.usbserial-110
```

1. Release the button, type `RECORD` and press Enter. The light may briefly flash as USB opens.
2. When you see **PRESS**, tap the breadboard button once within 20 seconds. Say “Let's meet Friday at three” while **L** is lit. The recording stops after three seconds.
3. Look for **WAV 96044 bytes** and [continue to your phone](#listen). To discard the take, press Enter without typing anything. Run the command again to retry.

**For developers**　The [sketch](../examples/UnoMic/UnoMic.ino) samples A0 at 8 kHz. The [computer program](../reference/python/bench.py) checks all 24,000 bytes and converts them to a mono 16 kHz WAV. The original bandwidth remains that of an 8 kHz recording. With [Arduino CLI](https://docs.arduino.cc/arduino-cli/installation/) run `arduino-cli core install arduino:avr@1.8.8`, then `arduino-cli compile --fqbn arduino:avr:uno examples/UnoMic` to verify without uploading.

<a id="pi"></a>
## Use Raspberry Pi 4 without a separate computer

![Pi 4B with a push button, resistor and digital microphone](bench/pi-assembly.jpg)

The **Raspberry Pi 4 Model B** runs the program in Linux and talks to your phone over its built-in Bluetooth radio. These instructions are specific to the Pi 4B. Pico, Pico W and Pi 5 need a separate port.

### 1. Buy only the parts you need

| Part | Option | Price |
| :---: | --- | ---: |
| ![Pi 4B 2GB board](https://ae-pic-a1.aliexpress-media.com/kf/S2128c7fb23904f80be0a8c13de31ec56g.jpg_120x120q75.jpg)<br>[Pi 4B 2GB board](https://www.aliexpress.com/item/1005008226595947.html) | 4B Board · RAM 2GB | **₩157,127** |
| ![USB-C power supply](https://ae-pic-a1.aliexpress-media.com/kf/S207ef29ffe7b431bb4974f039d753898j.jpg_120x120q75.jpg)<br>[USB-C power supply](https://www.aliexpress.com/item/1005008460638560.html) | EU · 5.1V 3A | **₩17,100** |
| ![microSD for Raspberry Pi OS](https://ae-pic-a1.aliexpress-media.com/kf/S6cb79be046b14fb488b4bdecb4e830172.jpg_120x120q75.jpg)<br>[microSD for Raspberry Pi OS](https://www.aliexpress.com/item/1005007498167692.html) | 32GB · microSD | **₩13,793** |
| ![Mic with soldered pins](https://ae-pic-a1.aliexpress-media.com/kf/S4510c78fa4ab46acb6b421dfbf91f1696.jpg_120x120q75.jpg)<br>[Mic with soldered pins](https://www.aliexpress.com/item/1005010794748755.html) | INMP441 · Pin Welding | **₩14,270** |
| ![Button, use 1 of 50](https://ae-pic-a1.aliexpress-media.com/kf/S9835a78ed5cc4b27877f45dad3779c074.jpg_120x120q75.jpg)<br>[Button, use 1 of 50](https://www.aliexpress.com/item/1005009294660310.html) | 6×6×6 mm · 2 PIN | **₩2,905** |
| ![Breadboard](https://ae-pic-a1.aliexpress-media.com/kf/S1d3bde077ca34a1d94ef4d00755a7945J.jpg_120x120q75.jpg)<br>[Breadboard](https://www.aliexpress.com/item/1005012767719623.html) | 400 holes white | **₩5,453** |
| ![Male-to-female leads, use 13 of 40](https://ae-pic-a1.aliexpress-media.com/kf/S71bbf130435441dfb2fd199c78d92f7ey.jpg_120x120q75.jpg)<br>[Male-to-female leads, use 13 of 40](https://www.aliexpress.com/item/1005006205169394.html) | M-F(20CM) 40PCS | **₩2,086** |
| ![Resistor, use 1 of 100](https://ae-pic-a1.aliexpress-media.com/kf/S9fbc9264d67e4845beea1cf91a369d8cH.jpg_120x120q75.jpg)<br>[Resistor, use 1 of 100](https://www.aliexpress.com/item/1005005305821597.html) | 100K · ¼ W · 1% | **₩2,942** |

The Pi 4B 2GB, power supply and card cost **₩188,020** together. The rest costs **₩27,656**, for **₩215,676** in total. A [second Pi 4 2GB listing at ₩161,200](https://www.aliexpress.com/item/1005008690262033.html) brings the total to **₩219,749**. Compare local retailers. This assumes you already have a card reader, monitor, micro-HDMI cable, keyboard and mouse. Choose a certified supply with the right plug for your location.

### 2. Prepare the Pi

1. Skip imaging if the Pi already runs Raspberry Pi OS. Otherwise use [Raspberry Pi Imager](https://www.raspberrypi.com/software/) on a computer. Choose **Raspberry Pi 4 → Raspberry Pi OS (64-bit) → blank microSD**. Writing erases the selected card. Set up your login and Wi-Fi.
2. With power off, insert the card, connect the screen and keyboard, then power up. See the [first boot guide](https://www.raspberrypi.com/documentation/computers/getting-started.html).
3. Now work **on the Pi**. [Download and extract the ZIP](../README.en.md#downloads). Right-click in the folder containing `kit.py` and open a terminal.

```sh
sudo apt update
sudo apt install python3-venv python3-gpiozero python3-lgpio alsa-utils bluez
python3 -m venv --system-site-packages ../lx-pi
. ../lx-pi/bin/activate
python -m pip install -r reference/python/requirements.txt
pinout
bluetoothctl show
```

Compare the header shown by `pinout` with the diagram below. Look for **Powered: yes**. Turn on Bluetooth from the desktop menu if necessary.

### 3. Enable digital microphone input

Check that `ls /boot/firmware/overlays/adau7002-simple.dtbo` finds a file. This configuration makes the Pi generate the clock and receive digital audio. The name refers to the audio driver. You do not need to buy an ADAU7002.

1. Back up the [boot settings](https://www.raspberrypi.com/documentation/computers/config_txt.html) with `sudo cp -n /boot/firmware/config.txt /boot/firmware/config.txt.before-lx`.
2. Run `sudo nano /boot/firmware/config.txt`. Under the **last [all] section** add this line only if it is missing. Stop and check for driver or pin conflicts if you already have another I²S audio device.

```ini
dtoverlay=adau7002-simple
```

3. Press Ctrl+O, Enter and Ctrl+X to save and exit. Run `sudo poweroff`. Wait for shutdown and unplug USB-C power. To undo the change later, remove only the line you added and reboot.

### 4. Connect seven of the forty pins

![Top view with the large USB sockets facing down](bench/pi-top.jpg)

Face the large USB ports down. Locate the two rows along the right edge. **Pin 1 is at the top left**, with pin 2 on its right. GPIO numbers are software names. Count using the **physical pin** column.

![Pins 1, 6, 9, 11, 12, 35 and 38 highlighted](art/pi-header-en.svg)

![Close-up of the Pi header and seven jumpers](bench/pi-detail.jpg)

**Keep power disconnected.** Use only pin 1 for the microphone supply. Leave 5V pins 2 and 4 empty.

![Seven jumpers from the Pi and six from the mic meet on the breadboard](art/pi-map-en.svg)

| Physical pin | Name | Jumper end | Other end of that row |
| --- | --- | --- | --- |
| 11 | GPIO17 | a3 | e3 button |
| 9 | GND | a5 | e5 button |
| 1 | 3.3V | a8 | e8 mic VDD |
| 6 | GND | a10 | e10 mic GND and d10 mic L/R |
| 38 | GPIO20 | a14 | e14 mic SD |
| 12 | GPIO18 | a18 | e18 mic SCK |
| 35 | GPIO19 | a22 | e22 mic WS |

Holes a through e in each numbered row are connected. Place each jumper socket on a header pin and its pointed end in the breadboard. Insert a **100 kΩ resistor between c10 and c14**. Never bridge these holes with a wire. Grounding L/R selects the left channel. [Pi header](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html) · [Mic data sheet](https://product.tdk.com/system/files/dam/doc/product/sw_piezo/mic/mems-mic/data_sheet/inmp441.pdf)

![Button, resistor, GND and L/R connections](art/detail-en.svg)

### 5. Find the input and record

Reconnect power. Open a terminal in the same kit folder.

```sh
. ../lx-pi/bin/activate
arecord -l
```

Find **adau7002**. If its row starts with `card 2`, keep the **2** below. Otherwise substitute that row's number. This is the audio input index, unrelated to the microSD. If the row is missing, check the boot settings and reboot before continuing.

```sh
python reference/python/bench.py pi --mic --card 2
```

Type `RECORD` and press Enter. When you see **PRESS**, tap the button once within 20 seconds. Say your sentence when the terminal shows **Recording 3 s**. Watch the terminal for **WAV 96044 bytes**.

See the [Pi audio overlay](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/arch/arm/boot/dts/overlays/adau7002-simple-overlay.dts) and [capture code](../reference/python/bench.py). The program takes the upper 16 bits of the left channel of a stereo 16 kHz stream. Physical audio and radio tests are pending.

<a id="listen"></a>
## Bring the Uno or Pi recording into λx

1. Type `SHARE` in the terminal and press Enter. Within 90 seconds open **Devices → Add device** in λx. Look for `LX Kit` or the computer name. On your first connection choose **Confirm on device**.
2. Compare **BOARD** with the device fingerprint and **PHONE** with the phone fingerprint. Check all 64 characters of each. Only if both match, **approve on the phone first**, then type `YES` in the terminal within 50 seconds. Cancel with Ctrl+C if either differs.

![Compare each fingerprint with its counterpart](art/compare-en.svg)

3. Allow reading. On your active device open the available files and select **PC audio**. The Pi uses the same name. Tap **Import** and keep both screens on.
4. Under **Recordings**, play the new three-second clip. [Set up your API key and transcribe this recording](AI.en.md#imported). Tap **⋯ → Analyze recording → Transcribe → Analyze**, then find your sentence in **Transcript**.

**Next time** rerun the recording command on the same host. Open the existing device on the paired phone. Only one phone can read the clip. Ending the program releases the temporary audio. Imported files stay on your phone. To switch phones, replace `--mic` and its options with `--forget`, check the target and type `FORGET`. Remove the corresponding registration on the phone.

**Before ordering parts**, replace `--mic` and everything after it with `--sample` to practice connecting. **Sample 01** is a ten-second tone generated for testing. Return to `--mic` to record your own voice.

<a id="arduino"></a>
## Use Arduino code on an ESP32-S3

![ESP32-S3 and INMP441 assembled](bench/assembly.jpg)

If you want Arduino's setup and loop with a direct Bluetooth connection, use the [seven ESP32 parts](ESP32.en.md#parts) and [thirteen jumpers](ESP32.en.md#wiring). You can reuse the Pi's breadboard and INMP441. Unplug power, disconnect all Pi leads, then use the ESP32 pin table.

Use an **ESP32-S3-DevKitC-1 v1.1 N16R8**. The [starter](../examples/arduino/starter.cpp) builds [Arduino-ESP32 3.3.7](https://github.com/espressif/arduino-esp32/releases/tag/3.3.7) inside ESP-IDF. Keep the Uno sketch and Nano ESP32 separate.

1. Open the ESP-IDF 5.5.6 environment on [Windows](ESP32.en.md#native) or [Mac or Linux](ESP32.en.md#unix). Stop before the regular example build, in the folder containing `kit.py`.
2. Run the first command only if there is no sibling folder named `arduino`. The second must print `c94a9a59dfc294e99a0637cb39a855b8d3e472b5`.

```sh
git clone --branch 3.3.7 --depth 1 https://github.com/espressif/arduino-esp32.git ../arduino
git -C ../arduino rev-parse HEAD
```

**Windows**　The first command compiles. After `Checked inmp441 example`, [find your port](ESP32.en.md#native). For the next two lines substitute your port for COM7. Use only a spare board you can overwrite. Installation builds again in a new folder.

```powershell
python kit.py build --arduino ../arduino --mode inmp441 --out ../arduino-check
python kit.py install --arduino ../arduino --mode inmp441 --out ../arduino-flash --port COM7
python kit.py monitor --port COM7
```

**Mac or Linux**　Build below, then [identify the port](ESP32.en.md#port) and [install](ESP32.en.md#flash). Use a fresh folder. If you change `../lx-build`, change the path in the install command too.

```sh
"$KIT_PYTHON" kit.py build --arduino ../arduino --mode inmp441 --out ../lx-build
```

3. [Pair your phone](ESP32.en.md#connect) and [wire the board](ESP32.en.md#wiring). [Check input and record](ESP32.en.md#record) with `meter`, then `capture`. On this board hold the button until the red light goes out.
4. Keep USB connected and the console open. Within five minutes choose **Storage → Button test → Import**. Play the clip, then [add the API key in λx and transcribe it](AI.en.md#imported).

<a id="solve"></a>
## Troubleshooting

| Symptom | Check first |
| --- | --- |
| No PRESS message | Close Serial Monitor. Check the Uno port and sketch. |
| Button does nothing | Use e3 and e5 for the switch, a3 and a5 for the wires. Start with the button released. |
| Pi input missing | Check the overlay, reboot and run `arecord -l` again. |
| Pi has no sound | Power off. Check SD on physical 38, L/R at d10 and GND at e10. SD is the microphone data signal. |
| Uno is quiet or distorts | Move closer for a quiet signal or farther away for distortion. Check OUT to A0. |
| Phone cannot see the computer | Enable Bluetooth and grant λx access. The host needs peripheral mode. For a second Linux adapter specify its name, for example `--adapter hci1`. |
| Playback works but no text | [Check your key and balance](AI.en.md#help). Try one clear sentence in a quiet place. |

<a id="agent-voice"></a>
## Ask Claude Code or Codex

```text
https://github.com/pkh31337/lx-device-kit/tree/v0.4.0
Read AGENTS.md and docs/PORTING.en.md at this tag.
Confirm my board and OS. Use one route only, Uno R3, Pi 4B or Arduino-ESP32.
Show the parts and pin table. I will wire the board. Ask before installing anything.
Use synthetic data for tests. I handle USB writes, microphone, pairing and sharing.
Help me play my clip in λx, then use docs/AI.en.md to guide me through creating
a key, entering it on the phone and transcribing this recording. Never ask for or store my key or audio.
```

**Checks performed**　Uno and ESP32-S3 builds, simulated input conversion for Uno and Pi, damaged input rejection, simulated Bluetooth and reception by the app's Dart client. Use the [field sheet](TESTING.en.md#field-sheet) for real wiring, levels, Android and iOS pairing and speech recognition.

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
