# Build a recorder with Raspberry Pi 4B

**[Record a conversation and follow it live →](LIVE.en.md#pi)**　The short recording below checks wiring and pairing.

[한국어](RASPBERRY_PI.md) · [Compare boards](BOARDS.en.md#cost) · [Parts](#parts) · [Setup](#setup) · [Wiring](#wiring) · [Record](#record) · [Import](#listen) · [Help](#solve)

<a id="pi"></a>
Connect a microphone and button to your Pi and record a three-second clip. The Pi sends it to your phone over Bluetooth. Once the operating system is ready, you can put the other computer away.

![Pi 4B with a push button, resistor and digital microphone](bench/pi-assembly.jpg)

The **Raspberry Pi 4 Model B** runs the program in Linux and talks to your phone over its built-in Bluetooth radio. These instructions are specific to the Pi 4B. Pico, Pico W and Pi 5 need a separate port.

**Before you begin**　[Install λx](../README.en.md#app) and unzip the [source download](../README.en.md#downloads). Run the commands from the folder containing `kit.py`. Get consent and record your own voice. No key is needed to record or play it back.

[Coding assistant prompt](BOARDS.en.md#agent-voice)

<a id="parts"></a>
## 1. Buy only the parts you need

**Use the same INMP441 as the ESP32-S3.** The Pi has no equivalent of the Uno’s analog A0 pin. The INMP441 converts sound to numbers before it reaches the Pi, so you need no extra converter. [Compare microphone prices and wiring](BOARDS.en.md#microphone)

Open a product name to see the listing. Only use the indicated number from each pack. These options had free shipping when checked.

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

**About the prices**　These examples use complete packs offered on AliExpress for delivery to Korea on 27 December 2026, before welcome discounts. Allow separately for a phone, computer, soldering and API usage. Recheck options and shipping at checkout.

Keep your existing system card if you have one. The microSD boots the Pi. **SD** on the microphone is the audio signal pin.

Choose the mic with headers already soldered. Set aside 13 jumpers with a socket at one end and a pin at the other, seven for the Pi and six for the microphone.

<a id="setup"></a>
## 2. Prepare the Pi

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

## 3. Enable digital microphone input

Check that `ls /boot/firmware/overlays/adau7002-simple.dtbo` finds a file. This configuration makes the Pi generate the clock and receive digital audio. The name refers to the audio driver. You do not need to buy an ADAU7002.

1. Back up the [boot settings](https://www.raspberrypi.com/documentation/computers/config_txt.html) with `sudo cp -n /boot/firmware/config.txt /boot/firmware/config.txt.before-lx`.
2. Run `sudo nano /boot/firmware/config.txt`. Under the **last [all] section** add this line only if it is missing. Stop and check for driver or pin conflicts if you already have another I²S audio device.

```ini
dtoverlay=adau7002-simple
```

3. Press Ctrl+O, Enter and Ctrl+X to save and exit. Run `sudo poweroff`. Wait for shutdown and unplug USB-C power. To undo the change later, remove only the line you added and reboot.

<a id="wiring"></a>
## 4. Connect seven of the forty pins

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

**[Record a conversation and follow it live →](LIVE.en.md#pi)**　The short recording below checks wiring and pairing.

<a id="record"></a>
## 5. Find the input and record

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
## 6. Listen and transcribe in λx

1. Type `SHARE` in the terminal and press Enter. Within 90 seconds open **Devices → Add device** in λx. Look for `LX Kit` or the computer name. On your first connection choose **Confirm on device**.
2. Compare **BOARD** with the device fingerprint and **PHONE** with the phone fingerprint. Check all 64 characters of each. Only if both match, **approve on the phone first**, then type `YES` in the terminal within 50 seconds. Cancel with Ctrl+C if either differs.

![Compare each fingerprint with its counterpart](art/compare-en.svg)

3. Allow reading. On your active device open the available files and select **PC audio**. The Pi uses the same name. Tap **Import** and keep both screens on.
4. Under **Recordings**, play the new three-second clip. [Set up your API key and transcribe this recording](AI.en.md#imported). Tap **⋯ → Analyze recording → Transcribe → Analyze**, then find your sentence in **Transcript**.

**Next time** rerun the recording command on the same host. Open the existing device on the paired phone. Only one phone can read the clip. Ending the program releases the temporary audio. Imported files stay on your phone. To switch phones, replace `--mic` and its options with `--forget`, check the target and type `FORGET`. Remove the corresponding registration on the phone.

**Before ordering parts**, replace `--mic` and everything after it with `--sample` to practice connecting. **Sample 01** is a ten-second tone generated for testing. Return to `--mic` to record your own voice.

<a id="solve"></a>
## Troubleshooting

| Symptom | Check first |
| --- | --- |
| Button does nothing | Use e3 and e5 for the switch, a3 and a5 for the wires. Start with the button released. |
| Pi input missing | Check the overlay, reboot and run `arecord -l` again. |
| Pi has no sound | Power off. Check SD on physical 38, L/R at d10 and GND at e10. SD is the microphone data signal. |
| Phone cannot see the Pi | Enable Bluetooth and grant λx access. For a second Linux adapter specify its name, for example `--adapter hci1`. |
| Playback works but no text | [Check your key and balance](AI.en.md#help). Try one clear sentence in a quiet place. |

**Checks performed**　We simulated the Pi microphone input. The Dart receiver read the result. [Wiring, sound quality and physical phone pairing are pending.](TESTING.en.md)
