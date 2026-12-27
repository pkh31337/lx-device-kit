# Build a recorder with Arduino UNO R3

**[Record a conversation and follow it live →](LIVE.en.md#uno)**　The short recording below checks wiring and pairing.

[한국어](ARDUINO.md) · [Compare boards](BOARDS.en.md#cost) · [Parts](#parts) · [Setup](#setup) · [Wiring](#wiring) · [Record](#record) · [Import](#listen) · [Help](#solve)

<a id="uno"></a>
Add a mic to an Uno R3 and press a button to record for three seconds. Keep the Uno plugged into a computer over USB. The computer uses Bluetooth to share the clip with your phone.

![USB goes to a computer. A momentary switch and MAX4466 sit on the breadboard to the right.](bench/uno-assembly.jpg)

The **Uno R3** on the left reads the purple microphone when you press the button. The white board on the right connects the wires. **The computer microphone stays off.** Use the classic 16 MHz ATmega328P model. This sketch does not target the Uno R4, Uno Q or Nano.

**Before you begin**　[Install λx](../README.en.md#app) and unzip the [source download](../README.en.md#downloads). Run the commands from the folder containing `kit.py`. Get consent and record your own voice. No key is needed to record or play it back.

[Coding assistant prompt](BOARDS.en.md#agent-voice)

<a id="parts"></a>
## 1. Order five packs

**Choose a MAX4466 module with a mic.** It amplifies the signal so the Uno can read it on A0 and pass samples to the computer over USB. [Compare microphone prices and wiring](BOARDS.en.md#microphone)

Open a product name to see the listing. Only use the indicated number from each pack. These options had free shipping when checked.

| Part | Option | Price |
| :---: | --- | ---: |
| ![Uno-compatible board and USB cable](https://ae-pic-a1.aliexpress-media.com/kf/S52d97b1fbda14e939cff9ab8b7fb0cccE.jpg_120x120q75.jpg)<br>[Uno-compatible board and USB cable](https://www.aliexpress.com/item/1005010462990932.html) | With cable · ATmega328P · 16 MHz | **₩6,917** |
| ![Mic with amplifier](https://ae-pic-a1.aliexpress-media.com/kf/Sfaeeca4e16ad4c6e83191d08c82bb282o.jpg_120x120q75.jpg)<br>[Mic with amplifier](https://www.aliexpress.com/item/1005007483195353.html) | 1pc · GY-MAX4466 · OUT / GND / VCC | **₩2,448** |
| ![Button, use 1 of 50](https://ae-pic-a1.aliexpress-media.com/kf/S9835a78ed5cc4b27877f45dad3779c074.jpg_120x120q75.jpg)<br>[Button, use 1 of 50](https://www.aliexpress.com/item/1005009294660310.html) | 6×6×6 mm · 2 PIN | **₩2,905** |
| ![Breadboard](https://ae-pic-a1.aliexpress-media.com/kf/S1d3bde077ca34a1d94ef4d00755a7945J.jpg_120x120q75.jpg)<br>[Breadboard](https://www.aliexpress.com/item/1005012767719623.html) | 400 holes white | **₩5,453** |
| ![Male-to-male leads, use 5 of 40](https://ae-pic-a1.aliexpress-media.com/kf/Se190f641b76b41f8ab79a7533d68da7cA.jpg_120x120q75.jpg)<br>[Male-to-male leads, use 5 of 40](https://www.aliexpress.com/item/1005006205169394.html) | M-M(20CM) 40PCS | **₩2,161** |

Total **₩19,884**, or **₩12,967** if you have the board and cable. A second listing offers [R3 SMD with cable at ₩7,445](https://www.aliexpress.com/item/1005008755502272.html), bringing the total to **₩20,412**. Check the USB connector and processor.

![Loose headers and a module with soldered pins](art/header-en.svg)

**Look for the silver microphone capsule.** Some boards only include an amplifier. Solder the three pins before inserting the module or [look for a soldered header](https://www.aliexpress.com/w/wholesale-MAX4466-soldered-header.html). Loose wires in the holes make intermittent contact.

**About the prices**　These examples use complete packs offered on AliExpress for delivery to Korea on 27 December 2026, before welcome discounts. Allow separately for a phone, computer, soldering and API usage. Recheck options and shipping at checkout.

If you already have an Uno, check for an **ATmega328P** and a **16 MHz** clock. Use a USB data cable so the board appears as a port on your computer.

Set aside five wires with metal pins at both ends, two for the button and three for the **OUT, GND, VCC** microphone connections.

<a id="setup"></a>
## 2. Upload with only USB attached

1. Install the [Arduino IDE](https://www.arduino.cc/en/software/). Choose **File → Open** and select [examples/UnoMic/UnoMic.ino](../examples/UnoMic/UnoMic.ino).
2. Select **Tools → Board → Arduino AVR Boards → Arduino Uno**. If necessary, install **Arduino AVR Boards** in Boards Manager. Click the check mark to compile. You can do this before your board arrives.
3. Connect only an Uno whose program you can replace. Choose the new entry in **Tools → Port** and note its name, such as `COM7` or `/dev/cu.usbserial-110`. Click the right arrow to upload. **Close Serial Monitor and disconnect USB** when it finishes.

<a id="wiring"></a>
## 3. Connect five jumpers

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

## 4. Set up your computer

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

**[Record a conversation and follow it live →](LIVE.en.md#uno)**　The short recording below checks wiring and pairing.

<a id="record"></a>
## 5. Record and send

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

<a id="listen"></a>
## 6. Listen and transcribe in λx

1. Type `SHARE` in the terminal and press Enter. Within 90 seconds open **Devices → Add device** in λx. Look for `LX Kit` or the computer name. On your first connection choose **Confirm on device**.
2. Compare **BOARD** with the device fingerprint and **PHONE** with the phone fingerprint. Check all 64 characters of each. Only if both match, **approve on the phone first**, then type `YES` in the terminal within 50 seconds. Cancel with Ctrl+C if either differs.

![Compare each fingerprint with its counterpart](art/compare-en.svg)

3. Allow reading. On your active device open the available files and select **PC audio**. Tap **Import** and keep both screens on.
4. Under **Recordings**, play the new three-second clip. [Set up your API key and transcribe this recording](AI.en.md#imported). Tap **⋯ → Analyze recording → Transcribe → Analyze**, then find your sentence in **Transcript**.

**Next time** rerun the recording command on the same host. Open the existing device on the paired phone. Only one phone can read the clip. Ending the program releases the temporary audio. Imported files stay on your phone. To switch phones, replace `--mic` and its options with `--forget`, check the target and type `FORGET`. Remove the corresponding registration on the phone.

**Before ordering parts**, replace `--mic` and everything after it with `--sample` to practice connecting. **Sample 01** is a ten-second tone generated for testing. Return to `--mic` to record your own voice.

<a id="solve"></a>
## Troubleshooting

| Symptom | Check first |
| --- | --- |
| No PRESS message | Close Serial Monitor. Check the Uno port and sketch. |
| Button does nothing | Use e3 and e5 for the switch, a3 and a5 for the wires. Start with the button released. |
| Uno is quiet or distorts | Move closer for a quiet signal or farther away for distortion. Check OUT to A0. |
| Phone cannot see the computer | Enable Bluetooth and grant λx access. The host needs peripheral mode. For a second Linux adapter specify its name, for example `--adapter hci1`. |
| Playback works but no text | [Check your key and balance](AI.en.md#help). Try one clear sentence in a quiet place. |

**Checks performed**　The Uno sketch compiled. We simulated the USB input. The Dart receiver read the result. [Wiring, sound quality and physical phone pairing are pending.](TESTING.en.md)
