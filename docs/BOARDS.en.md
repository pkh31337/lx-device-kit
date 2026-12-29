# Which recorder should I build?

[한국어](BOARDS.md) · [Home](../README.en.md) · [Get λx](../README.en.md#app) · [ESP32-S3](ESP32.en.md) · [Arduino UNO R3](ARDUINO.en.md) · [Raspberry Pi 4B](RASPBERRY_PI.en.md) · [Claude Code · Codex](#agent-voice)

**Starting from scratch? Choose ESP32-S3.** Install from a browser and let the board talk to your phone over Bluetooth. If you have an Uno or a Pi, start with the matching guide and skip buying another board.

<a id="cost"></a>
## Compare costs and connections

| What you have | How your voice reaches the phone | Cost from scratch |
| --- | --- | ---: |
| [ESP32-S3](ESP32.en.md) | Mic → ESP32-S3 → λx via Bluetooth | **₩56,413** |
| [Arduino Uno R3](ARDUINO.en.md) | Mic → Uno → computer via USB → λx via Bluetooth | **₩19,884** |
| [Raspberry Pi 4 Model B](RASPBERRY_PI.en.md) | Mic → Pi → λx via Bluetooth | **₩215,676** |
| [Computer and phone](START.en.md) | Computer mic → λx via Bluetooth | **No extra parts** |

**About the prices**　These examples use complete packs offered on AliExpress for delivery to Korea on 27 December 2026, before welcome discounts. Allow separately for a phone, computer, soldering, Pi setup accessories and API usage. Recheck options and shipping at checkout.

### Choose a quick test or a full conversation

Say “one, two, three” to check new wiring. For a full conversation, [start and stop at the push of a button](LIVE.en.md). The ESP32-S3 price covers live streaming without a card. [See extra parts for local storage](LIVE.en.md#esp).

<a id="microphone"></a>
## Can I use the cheaper Uno microphone on every board?

**Buy the MAX4466 microphone module for the Uno R3. Buy the INMP441 for the ESP32-S3 or Raspberry Pi 4B.** Running Arduino code on the ESP32-S3 still calls for the INMP441.

| Uno R3 | ESP32-S3 and Raspberry Pi 4B |
| --- | --- |
| ![MAX4466 module with microphone capsule and OUT pin](bench/max4466.jpg) | ![INMP441 board with SD, SCK and WS pins](bench/mic.jpg) |
| [MAX4466 module ₩2,448](ARDUINO.en.md#parts) | [INMP441 module ₩14,270](ESP32.en.md#parts) |
| Sound changes the voltage on a single wire called OUT. | The mic sends numbers over SD. SCK and WS tell the board when to read them. |

- **Uno R3** can measure a voltage on A0. A module with a microphone and a MAX4466 amplifier connects directly. The sketch reads 8,000 samples per second and sends them to a computer over USB. A tiny screw on the back lets you adjust the gain.
- **ESP32-S3 and Pi 4B** both use a digital audio connection called I²S. Both examples read 16,000 samples per second. You can reuse the same INMP441. Turn the power off first and follow the pin list for the [ESP32-S3](ESP32.en.md#wiring) or the [Pi](RASPBERRY_PI.en.md#wiring).
- **Already own a MAX4466?** The Uno is the easiest route. On the ESP32-S3 you would need to change the input pin and write code to sample a voltage. On the Pi you also need a separate audio input that converts the voltage to numbers. Connecting the INMP441 SD pin to A0 will not work with the Uno sketch either.

The two offers differ by **₩11,822**. The INMP441 option includes soldered pins. You may need to solder the MAX4466 pins yourself. We have yet to compare sound or transcription accuracy under identical conditions. If you want to leave your computer at home, choose the ESP32-S3. The Uno needs a computer throughout the recording.

[Uno R3 inputs](https://docs.arduino.cc/hardware/uno-rev3/) · [How a MAX4466 module works](https://www.adafruit.com/product/1063) · [INMP441 data sheet](https://invensense.tdk.com/wp-content/uploads/2015/02/INMP441.pdf)

## ESP32-S3

![ESP32-S3 recorder layout](bench/assembly.jpg)

Start with a board and a USB data cable to hear the test tone. Add an INMP441 and a button for your voice. Seven items and ₩6,203 shipping came to ₩56,413.

[Parts](ESP32.en.md#parts) · [Wiring](ESP32.en.md#wiring) · [Record](ESP32.en.md#record)

## Arduino UNO R3

![Arduino UNO R3 recorder layout](bench/uno-assembly.jpg)

An external MAX4466 microphone connects to the Uno. The board sends audio over USB to a computer that communicates with the phone over Bluetooth. With an Uno and cable, the remaining items cost ₩12,967.

[Parts](ARDUINO.en.md#parts) · [Wiring](ARDUINO.en.md#wiring) · [Record](ARDUINO.en.md#record)

## Raspberry Pi 4B

![Raspberry Pi 4B recorder layout](bench/pi-assembly.jpg)

The Pi is the computer. If you have power and Pi OS ready, add an INMP441, a button, a breadboard, jumper wires and a resistor. These five items cost ₩27,656.

[Parts](RASPBERRY_PI.en.md#parts) · [Wiring](RASPBERRY_PI.en.md#wiring) · [Record](RASPBERRY_PI.en.md#record)

## Transcribe your recording

![From microphone to a recording and transcript in the phone app](art/voice-path-en.svg)

**After playback, try transcription.** [Install λx](../README.en.md), [check your API balance](AI.en.md#billing), [create an OpenAI key](AI.en.md#openai) and [paste it into λx](AI.en.md#phone). Keep it on the phone. The board, computer and coding assistant never need the key. Playback is free. Transcribing with OpenAI sends the chosen audio to OpenAI and uses paid API credit. Get consent to record and share before involving anyone else.

<a id="help"></a>
## Troubleshooting

[ESP32-S3](ESP32.en.md#help) · [Arduino UNO R3](ARDUINO.en.md#solve) · [Raspberry Pi 4B](RASPBERRY_PI.en.md#solve) · [API](AI.en.md#help)

<a id="agent-voice"></a>
## Ask Claude Code or Codex

```text
https://github.com/pkh31337/lx-device-kit/tree/v0.7.0
Read AGENTS.md, then docs/BOARDS.en.md if it exists.
Use only my board’s instructions in docs/ARDUINO.en.md, docs/RASPBERRY_PI.en.md or docs/ESP32.en.md. Continue through live recording and interpretation in docs/LIVE.en.md.
Show the parts and pin table. I will wire the board. Ask before installing anything.
Use synthetic data for tests. I handle USB writes, microphone, pairing and sharing.
Help me play my clip in λx, then use docs/AI.en.md to guide me through creating
a key, entering it on the phone and transcribing this recording. Never ask for or store my key or audio.
```

**Checks performed**　Uno and ESP32-S3 builds, simulated input conversion for Uno and Pi, damaged input rejection, simulated Bluetooth and reception by the app's Dart client. Use the [field sheet](TESTING.en.md#field-sheet) for real wiring, levels, Android and iOS pairing and speech recognition.
