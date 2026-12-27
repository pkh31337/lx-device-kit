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

### Why only three seconds?

Each board example stops after three seconds so you can say “one, two, three” and check the microphone and phone connection right away. The ESP32-S3 holds the clip in memory without a storage card. Import it before turning off the board.

These examples send a file after recording stops. Playback needs no key. You can [transcribe an imported file with AI](AI.en.md#imported) or [use your phone microphone](AI.en.md#phone) for live transcription and interpretation of a longer conversation.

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
https://github.com/pkh31337/lx-device-kit/tree/v0.4.0
Read AGENTS.md, then docs/BOARDS.en.md if it exists.
Use only my board’s instructions in docs/ARDUINO.en.md, docs/RASPBERRY_PI.en.md or docs/ESP32.en.md. For missing pages in 0.4.0 use the matching section of docs/PORTING.en.md.
Show the parts and pin table. I will wire the board. Ask before installing anything.
Use synthetic data for tests. I handle USB writes, microphone, pairing and sharing.
Help me play my clip in λx, then use docs/AI.en.md to guide me through creating
a key, entering it on the phone and transcribing this recording. Never ask for or store my key or audio.
```

**Checks performed**　Uno and ESP32-S3 builds, simulated input conversion for Uno and Pi, damaged input rejection, simulated Bluetooth and reception by the app's Dart client. Use the [field sheet](TESTING.en.md#field-sheet) for real wiring, levels, Android and iOS pairing and speech recognition.
