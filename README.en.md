# LX Device Kit

[한국어](README.md)　**English**　·　[Parts](docs/ESP32.en.md#parts)　·　[Wiring](docs/ESP32.en.md#wiring)　·　[Pair a phone](docs/ESP32.en.md#connect)

![Record with an ESP32-S3 and listen in the LambdaX app](docs/art/cover-en.svg)

**LambdaX (λx)** is the companion app for the recorder you build here. Hold the button and say “Send the quote by Thursday.” Open the app on your phone, import the clip and hear your voice. You can build the hardware without writing a mobile app.

**Get LambdaX**　[**Google Play**](https://play.google.com/store/apps/details?id=com.commonsourcelab.lambdax)　·　[**App Store**](https://apps.apple.com/app/id6842183382)

[Build the ESP32-S3 recorder](docs/ESP32.en.md)　·　[Source ZIP](https://github.com/pkh31337/lx-device-kit/releases/download/v0.2.0/lx-device-kit-0.2.0.zip)　·　[Offline handbook](https://github.com/pkh31337/lx-device-kit/releases/download/v0.2.0/LX-Device-Kit-Guide.html)

## When did we agree to ship the first order?

Open the meeting in **Recordings**. Tap a line in **Transcript** to play the words that settled the date. **Summary** lists the decisions. In **Docs** you can turn that same conversation into minutes for your team.

| Hear the original words | Find the decision | Write up the minutes |
| --- | --- | --- |
| ![Transcript with times and speaker names](docs/screens/transcript-en.png) | ![Order quantities, deadlines and payment terms](docs/screens/summary-en.png) | ![Minutes generated from the same conversation](docs/screens/minutes-en.png) |

These app screens use a longer sample meeting. **Your first build records and transfers a three-second clip.** You can play both the test tone and your recording without configuring any AI services.

## Build your first recorder

[**Make an ESP32-S3 recorder**](docs/ESP32.en.md) takes you from a shopping list to playback. USB supplies power and Bluetooth carries audio. You can try the first three steps before your microphone arrives. There is no battery or SD card to buy.

![Board, microphone, switch, breadboard, jumpers, resistor and data cable](docs/art/parts-en.svg)

| Step | What to do | How to tell it worked |
| --- | --- | --- |
| 1 | [Choose parts on AliExpress](docs/ESP32.en.md#parts) | Check for N16R8 on the board and INMP441 on the mic module. |
| 2 | [Install the example on a blank board](docs/ESP32.en.md#install) | The board answers `status` in the terminal. |
| 3 | [Pair your phone and listen to the test tone](docs/ESP32.en.md#connect) | `Sample 01` plays for ten seconds. |
| 4 | [Unplug USB and connect the wires](docs/ESP32.en.md#wiring) | The numbered breadboard rows match the mic labels in the drawing. |
| 5 | [Record your voice](docs/ESP32.en.md#record) | Import `Button test` and play it on the phone. |

**Before you start**　The walkthrough uses macOS or Linux and the λx 1.23.0 interface. We compiled the example and tested the audio conversion on a computer. The complete exercise with the listed parts and physical phones still needs verification. See [test coverage](CHANGELOG.md#english) and [troubleshooting](docs/ESP32.en.md#help).

## Try it during a conversation

Choose **Interpret** with the phone microphone to read both sides of a bilingual conversation. Turn the screen toward the other person to show the translation in large type. When practicing a negotiation, turn on **Tips** for a question you might have missed.

| Follow both languages | Show the translation | Get a timely suggestion |
| --- | --- | --- |
| ![Live English and Korean interpretation](docs/screens/interpret-en.png) | ![A translation in large type for the other speaker](docs/screens/partner-en.png) | ![A prompt to confirm the order date](docs/screens/coach-en.png) |

The screens show the app in demo mode. Live features require the phone microphone or a device that supports live audio. The INMP441 tutorial transfers a file after you finish recording.

**Using AI**　Choose a supported AI provider in Settings for summaries, documents and tips. Some devices and features require an API key. If you choose an external provider, it receives the audio or text needed for that task and may charge for use. Get everyone's consent before recording a conversation.

## More ways to learn

- **Waiting for parts?** [Try a transfer on your computer](docs/START.en.md). The sample runs without a microphone.
- **A long list of recordings?** [Load the remaining entries](docs/PORTING.en.md#practice) with a temporary collection on your computer.
- **Different hardware?** [Try the button, PDM microphone or Arduino examples](docs/FIELD.en.md).

## For developers building another product

[Port to your board](docs/PORTING.en.md) · [Audio capture](docs/CAPTURE.md) · [Protocol](docs/PROTOCOL.en.md) · [Tests](docs/TESTING.en.md) · [Coding assistants](AGENTS.md#english) · [Dependencies](THIRD_PARTY.md) · [Report an issue](SECURITY.md)

Other chips can implement the same protocol. The installation commands in the tutorial are for a dedicated development board only.

**LX Device Kit 0.2.0**　[Version policy and changes](CHANGELOG.md#english) · [Apache-2.0](LICENSE)
