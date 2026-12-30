# Record at the push of a button and follow along in λx

[한국어](LIVE.md) · [Pick a board](BOARDS.en.md) · [ESP32-S3](#esp) · [Uno](#uno) · [Pi](#pi) · [Computer](#pc) · [Pair](#share) · [Live AI](#ai) · [Help](#help)

**Say “Let’s meet at three on Friday” and watch for the words on your phone.** Press once to start and again to stop. Choose just one of the four setups below, then go to [pairing](#share).

![Finished ESP32-S3 recorder with microphone, switch and microSD](bench/voice-assembly.jpg)

If you just assembled the recorder, try the three-second wiring check first. The voice recorder has its own pairing. A phone that could play the sample does not automatically get access to conversations.

- Ask everyone present before recording. Explain whether audio will go to an AI provider.
- [Set up an API key](AI.en.md#billing) on the phone for online transcription and interpretation. Enter it only in λx. Recording and playback work without a key.
- Extract the [0.8.0 source ZIP](../README.en.md#downloads) into a new folder. Run commands from the folder containing `kit.py`.

<a id="esp"></a>
## ESP32-S3

[Install the button recorder](ESP32.en.md#browser), then [connect the button and microphone](ESP32.en.md#wiring). The same commands work for the Arduino build on this board and for the [PDM microphone build](FIELD.en.md).

**Try it without a card.** Disconnect the sample device on your phone and choose `stream` in the USB console. Go to [pairing](#share). No file is saved on the board. You can lose what is said before the phone connects or during a dropout.

### Keep the original when the phone goes out of range

![3D example of a 3.3 V SPI microSD adapter and its header](bench/voice-slot.jpg)

Allow for three extra items in addition to the basic kit price. The links below are shopping examples. Verify the voltage and pins on the exact option before ordering.

| Extra part | What to look for |
|---|---|
| [One microSD breakout](https://www.aliexpress.com/wholesale?SearchText=3.3V+SPI+microSD+breakout+pullup) | SPI, 3.3 V power and logic, soldered pins, 10 kΩ pull-ups on CMD and DAT0 through DAT3. Avoid modules that require 5 V input. |
| [One microSD card](https://www.aliexpress.com/item/1005007498167692.html) | An empty FAT32 card. Start with 16 or 32 GB. The firmware never formats it. |
| [Six female-to-female leads](https://www.aliexpress.com/wholesale?SearchText=dupont+female+to+female+10cm) | Choose F-F leads around 10 cm long. Keep the existing mic leads in place. |

![Example microSD card](bench/pi-card.jpg)

Unplug all power, including USB. Put the adapter to the left of the board with the board's USB ports facing you. **Match printed labels.** Pin order varies between adapters.

![Top view of the six connections to the dev board](bench/voice-top.jpg)

| Adapter label | ESP32-S3 pin | Lead in illustration |
|---|---|---|
| 3V3 or VCC | Second 3V3 from the top left | Red |
| CS or DAT3 | 10 | Purple |
| MOSI or CMD | 11 | Green |
| SCK or CLK | 12 | Orange |
| MISO or DAT0 | 13 | Blue |
| GND | Second G from the bottom right | Black |

The **SD** pin on your microphone carries sound. Leave it on GPIO5. The card uses separate connections. [Board pinout](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) · [Card pull-ups](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/peripherals/sd_pullup_requirements.html)

1. Insert the card. Reconnect USB and use `studio` in the USB console. Disconnect any phone using the short test first.
2. When you see `LX Voice`, [pair the phone](#share). If you see `check FAT32`, remove power and check the card and wiring. A storage failure never silently switches to live-only operation.
3. For subsequent sessions **hold the added button while connecting power**. Release it after two seconds to enter card mode. Leave BOOT alone. Press the added button again to start recording. Powering up normally returns to the short test.

<a id="uno"></a>
## Arduino Uno R3

![Uno, MAX4466 microphone and switch](bench/uno-assembly.jpg)

Complete steps 1 through 4 of the [Uno guide](ARDUINO.en.md#setup). Install the new UnoMic sketch even if an earlier one worked. You need no extra parts. Keep the USB cable connected. Close Serial Monitor and replace the port below with your port.

On Windows

```powershell
..\lx-uno\Scripts\python.exe reference\python\voice.py uno --port COM7
```

On Mac or Linux

```sh
. ../lx-uno/bin/activate
python reference/python/voice.py uno --port /dev/cu.usbserial-110
```

The computer stores your files and sends the sound to your phone. Speak when the Uno's L light comes on. Continue to [pairing](#share).

<a id="pi"></a>
## Raspberry Pi 4B

![Pi 4B, INMP441 and button](bench/pi-assembly.jpg)

Follow [Pi setup and wiring](RASPBERRY_PI.en.md#setup). Find adau7002 in `arecord -l`. Replace 2 with its card number. Audio goes on the Pi’s system disk. No second card module is needed. Keep the recording indicator in the terminal visible.

```sh
. ../lx-pi/bin/activate
python reference/python/voice.py pi --card 2
```

<a id="pc"></a>
## Computer microphone

- On **Windows**, open [Start-PC.cmd](START.en.md#pc) and choose **Continuous recording and live AI**. Use the terminal window that opens.
- On **Mac and Linux**, complete [microphone setup](START.en.md#computer-mic), then run this in the same terminal. Allow the terminal to use the microphone if prompted.

```sh
python reference/python/voice.py pc
```

<a id="share"></a>
## Pair one phone

1. **Computer or Pi** users should check the storage folder shown before typing `RECORD`. Typing `SHARE` gives the approved phone read access to **all existing recordings in this folder** and live audio. To keep the session local, append `--local` to the command instead. **ESP32-S3** users should choose `pair`.
2. Open **Devices** in λx, then register or add a device. Choose the new recorder and approve on the device. Start within two minutes on ESP32-S3 or 90 seconds on the computer or Pi. If names repeat, open pairing on just one recorder.

![Check the two fingerprints before approving](art/compare-en.svg)

3. On ESP32-S3 choose `pins`. Compare both full fingerprints and accept on the phone only when both match. Then choose `match` on ESP32-S3 or type `YES` at the computer or Pi approval prompt. Reject mismatches.
4. Check **Receive live audio from this device** and confirm. Select the new recorder as the active device. The short test, SD recorder and live-only mode on ESP32-S3 have separate registrations.

<a id="ai"></a>
## Try transcription and interpretation

| Transcription | Conversation interpreting |
|---|---|
| ![Example live speech view](screens/speech-en.png) | ![Example interpretation view](screens/interpret-en.png) |

1. [Set up your key](AI.en.md#billing) on the phone. Keep it out of the board and terminal. Online AI sends audio to the selected service and can incur charges.
2. In the live tab choose transcription. Check that the input is your recorder. Press its button once. For the computer mic type `s` and press Enter.
3. Watch for red on ESP32-S3, the L light on Uno, or **Recording** on your computer or Pi. Say “Let’s meet at three on Friday.” Check for words as you speak.
4. Press again, or enter `s` again on the computer. Keep power connected until saving finishes. Open the recording in the app. If it is only on the recorder, import it from device storage.
5. Choose conversation interpreting and the two languages. Start a new recording and say “Where is the meeting room?” Check the translation in the other language. Keep the phone awake for this first test.

<a id="stop"></a>
## Finish and keep your files

- On computers and Pi, enter `q` to exit. Check the folder printed at launch. The `--forget` option removes a phone registration only. Unpairing does not erase recordings.
- The `LXVOICE` folder on the ESP32-S3 card holds files and the index together. Renaming or moving individual files can make the list unreadable. Anyone holding the card can read the recordings. Keep it private.
- With sufficient storage and power, the recorder starts a new file every eight hours. Budget about 11 MB per hour at 24 kbit/s. Your AI provider may impose separate session limits.
- A phone dropout can leave gaps in live audio and text. Check the stored original after reconnecting. If power fails or the card stops responding, the last file may be missing from the list.

<a id="duplicate"></a>
## Why are there two files for one recording?

The phone receives small packets for live transcription. Walk out of range and some packets may never reach it. A recorder with local storage keeps recording. After you choose **Get original**, the phone can hold both the live file and the imported original.

![A late connection and a gap in the same recording](recording.en.svg)

**Grouping requires an updated λx app.** Installing this kit alone cannot change the app on your phone. In the updated app, tap the title to listen to the complete original. Use **⋯** to inspect the imported record's text and notes. Keep both files if you are unsure.

| Example | What to look for |
|---|---|
| ESP32-S3, live only | Only the phone saves a recording. There is no local original to compare. |
| ESP32-S3 with microSD | Use the card example. Stop with the button, refresh the list and import the original. |
| Arduino UNO R3 with a PC | Stop before unplugging USB. The original lives on the PC. |
| Raspberry Pi or computer | Reopen the same storage folder and import the original. Keep the registration and folder intact. |

### Try it without a board

Run just the first command in the kit folder. You need neither a microphone nor an API key. The next two commands require a C compiler and a fresh project folder. Only run C projects you trust. On Windows use `python` if that is the command for Python 3.11 or later.

```sh
python3 kit.py check-recording
python3 kit.py new ../my-recorder --recorder
python3 kit.py check-recording --project ../my-recorder
```

The first check changes the container of a ten-second tone and rebuilds the received file byte for byte. **31 clock checks passed** covers timeline calculations for 3 seconds, 1 minute, 1 hour and 8 hours. It does not measure battery life or record for eight hours. The last command also builds and reads the C provider and checks its sample. The last four lines explain possible phone decisions. This command never reads or removes recordings on a phone.

| Result | What the phone does |
|---|---|
| automatic | Share storage only after a byte-for-byte reconstruction and a net space saving. |
| manual | If the complete decoded sound and timing match but exact restoration is impractical, keep both. Only **⋯ → Review duplicate audio** lets you give up verification of the received file. |
| group-only | Keep both files together when sounds differ or there is no safe saving. |
| unverified | Show separate records when the origin or timing is uncertain. |

### Building your own recorder

Create a fresh 16-byte `capture` ID when recording starts. Keep it through reconnections. Count 20 ms frames from the beginning. Connect one second late and the first position is 50. Miss positions 100 through 102 and the next one is 103. Publish the final duration and SHA-256 after closing the file. Exclude the encoder's final lookahead packet from the live duration.

In Dart compare `lxRecordingKey(device, medium, capture)` with `LxFile.recordingKey`. Check the final object, revision, size, digest and frame ranges as well. Leave unknown IDs, other tracks, ambiguous parts and overlapping live sessions separate. The [capture example](CAPTURE.md) starts a new capture at each segment boundary. Re-encoded WAV input may have different bytes. On hardware, record a test phrase, briefly disconnect, reconnect and listen through the gap in the imported original.

<a id="help"></a>
## Troubleshooting

| What happened | What to check |
|---|---|
| Stops after three seconds | You may be running `capture` or `bench.py`. Choose the continuous mode above. |
| Only the sample appears | Switch to continuous mode, then pair the new recorder. |
| File saved but no live words | Check live permission, audio input, AI setup and internet access. You can also [transcribe an imported file](AI.en.md#imported). |
| Computer hard to find | Check peripheral support and Bluetooth permission. If the first window expired, quit and restart. |
| Missing av module | Reinstall dependencies from this ZIP. Use 64-bit Raspberry Pi OS on Pi. |

**Test coverage** includes generated audio and the app’s communication code. Phone screens illustrate the steps. Verify physical wiring, microphone quality and live AI on iPhone and Android in the [hardware checklist](TESTING.md#field-sheet).
