# LX Device Kit

[한국어](README.md)　**English**　·　[Parts](docs/ESP32.en.md#parts)　·　[Wiring](docs/ESP32.en.md#wiring)　·　[Pair a phone](docs/ESP32.en.md#connect)

**λx is an AI voice recorder for iPhone and Android.** It transcribes conversations, interprets between languages and summarizes meetings. Can't remember when you promised to send a quote? Find the date in the AI summary, then tap the line in the transcript to hear the exact words. You can turn the same recording into meeting minutes.

**LX Device Kit** connects a recorder you build to λx. The mobile app is ready to use. While you wait for parts, record with your phone or choose **Try without a device** to explore the AI features.

**Get the λx app**　[**Google Play**](https://play.google.com/store/apps/details?id=com.commonsourcelab.lambdax)　·　[**App Store**](https://apps.apple.com/app/id6842183382)

**Using OpenAI?** You need to enter your own API key in λx (BYOK). API usage is billed separately from ChatGPT. Recording, playback and supported on-device AI features work without a key. [Create an OpenAI key and set up λx](docs/AI.en.md)

<a id="agent"></a>
<details>
<summary><strong>Start with Claude Code or Codex · Copy the prompt</strong></summary>

Copy the entire block into your coding agent. It can check the tools and build the example before your parts arrive. You connect the wires, confirm the phone pairing and press the button.

```text
Help me build a push-button recorder with an ESP32-S3-DevKitC-1 v1.1 N16R8
and an INMP441. My goal is to hear three seconds of my own voice in the λx app.
Do the computer work yourself. Guide me through hands-on steps one at a time.

Read the first two links. Get v0.2.1 from the last link in a new folder.
https://github.com/pkh31337/lx-device-kit/blob/v0.2.1/AGENTS.md#english
https://github.com/pkh31337/lx-device-kit/blob/v0.2.1/docs/ESP32.en.md
https://github.com/pkh31337/lx-device-kit/tree/v0.2.1

1. Check my OS, Python 3.11 or later and ESP-IDF 5.5.6. Set up missing tools.
   Start with the checks and build even if I have no parts yet.
   python3 kit.py doctor
   python3 kit.py check
   python3 kit.py build --mode inmp441 --out ../lx-build
   Keep existing folders intact. Diagnose failures, fix them and retest.
2. Compare serial ports before and after I plug in just the board over USB.
   Tell me the target and what will be overwritten. Flash only after I confirm
   this is a blank practice board and approve the installation.
   Check status and help on the board.
3. Guide me through pairing in λx. I'll compare both fingerprints locally
   and approve the match myself. Help me play the ten-second Sample 01
   before connecting the microphone.
4. Once I unplug USB, show me the wiring diagram and pins. I'll do the wiring.
   After I confirm it, guide me through meter and then capture. I'll press
   the button at each red light and use only my own voice. Keep the board
   powered and the serial session open while I import Button test on the
   same phone within five minutes and play it back.
5. Report what I verified on the phone, what passed on the computer and
   what remains. Keep fingerprints and audio private.
6. If I want AI transcription, guide me using the included docs/AI.en.md.
   Never ask for or read a key. I handle sign-in, billing and key entry.
```

</details>

![Record with an ESP32-S3 and use AI to summarize the recording in λx](docs/art/cover-en.svg)

[Build the ESP32-S3 recorder](docs/ESP32.en.md)　·　[Source ZIP](https://github.com/pkh31337/lx-device-kit/releases/download/v0.2.1/lx-device-kit-0.2.1.zip)　·　[Offline handbook](https://github.com/pkh31337/lx-device-kit/releases/download/v0.2.1/LX-Device-Kit-Guide.html)

## When did we agree to ship the first order?

Open the meeting in **Recordings**. Tap a line in **Transcript** to play the words that settled the date. **Summary** lists the decisions. In **Docs** you can turn that same conversation into minutes for your team.

<table>
<thead><tr>
  <th width="33.33%" align="center">Play a line</th>
  <th width="33.33%" align="center">Find a decision</th>
  <th width="33.33%" align="center">Write minutes</th>
</tr></thead>
<tbody><tr>
  <td><img src="docs/screens/transcript-en.png" alt="Transcript with times and speaker names" width="100%"></td>
  <td><img src="docs/screens/summary-en.png" alt="Order quantities, deadlines and payment terms" width="100%"></td>
  <td><img src="docs/screens/minutes-en.png" alt="Minutes generated from the same conversation" width="100%"></td>
</tr></tbody>
</table>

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

<table>
<thead><tr>
  <th width="33.33%" align="center">Read both sides</th>
  <th width="33.33%" align="center">Show a reply</th>
  <th width="33.33%" align="center">Get a tip</th>
</tr></thead>
<tbody><tr>
  <td><img src="docs/screens/interpret-en.png" alt="Live English and Korean interpretation" width="100%"></td>
  <td><img src="docs/screens/partner-en.png" alt="A translation in large type for the other speaker" width="100%"></td>
  <td><img src="docs/screens/coach-en.png" alt="A prompt to confirm the order date" width="100%"></td>
</tr></tbody>
</table>

The screens show the app in demo mode. Live features require the phone microphone or a device that supports live audio. The INMP441 tutorial transfers a file after you finish recording.

**Set up AI**　Open [the illustrated BYOK guide](docs/AI.en.md) to choose on-device processing or enter your own OpenAI API key. If you choose an external provider, it receives the audio or text needed for that task and may charge for use. Get everyone's consent before recording a conversation.

## More ways to learn

- **Waiting for parts?** [Try a transfer on your computer](docs/START.en.md). The sample runs without a microphone.
- **A long list of recordings?** [Load the remaining entries](docs/PORTING.en.md#practice) with a temporary collection on your computer.
- **Different hardware?** [Try the button, PDM microphone or Arduino examples](docs/FIELD.en.md).

## For developers building another product

[Port to your board](docs/PORTING.en.md) · [Audio capture](docs/CAPTURE.md) · [Protocol](docs/PROTOCOL.en.md) · [Tests](docs/TESTING.en.md) · [Coding assistants](AGENTS.md#english) · [Dependencies](THIRD_PARTY.md) · [Report an issue](SECURITY.md)

Other chips can implement the same protocol. The installation commands in the tutorial are for a dedicated development board only.

**LX Device Kit 0.2.1**　[Version policy and changes](CHANGELOG.md#english) · [Apache-2.0](LICENSE)
