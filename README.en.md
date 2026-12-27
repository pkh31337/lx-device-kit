# LX Device Kit

[한국어](README.md)　**English**　·　[Parts](docs/ESP32.en.md#parts)　·　[Wiring](docs/ESP32.en.md#wiring)　·　[Pair a phone](docs/ESP32.en.md#connect)

![Send a three-second recording from an ESP32-S3 and a small microphone to your phone](docs/art/cover-en.svg)

**Developer preview 0.2.0-dev.3** · [Apache-2.0](LICENSE)

Hold a button and count to three. The recorder you built keeps three seconds of your voice in memory. Open the λx app on your phone, import the clip and play it back.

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

On GitHub, open **Releases** to download the source ZIP and `LX-Device-Kit-Guide.html`. Open the HTML file in a browser and select **English**. Search and zoom work offline.

## More ways to learn

- **Waiting for parts?** [Try a transfer on your computer](docs/START.en.md). The sample runs without a microphone.
- **A long list of recordings?** [Load the remaining entries](docs/PORTING.en.md#practice) with a temporary collection on your computer.
- **Different hardware?** [Try the button, PDM microphone or Arduino examples](docs/FIELD.en.md).

## For developers building another product

[Port to your board](docs/PORTING.en.md) · [Audio capture](docs/CAPTURE.md) · [Protocol](docs/PROTOCOL.en.md) · [Tests](docs/TESTING.en.md) · [Coding assistants](AGENTS.md#english) · [Dependencies](THIRD_PARTY.md) · [Report an issue](SECURITY.md)

Other chips can implement the same protocol. The installation commands in the tutorial are for a dedicated development board only.
