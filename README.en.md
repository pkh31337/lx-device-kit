# LX Device Kit

[한국어](README.md) · [Parts](docs/ESP32.en.md#parts) · [Build](#make) · [App](#app) · [Help](docs/ESP32.en.md#help)

**Press a button, say “one, two, three” and hear your voice on your phone.** Build a recorder that sends a three-second clip over Bluetooth.

<a id="agent"></a>
<details>
<summary><strong>Prompt for Claude Code or Codex</strong></summary>

Paste the whole block into a new chat. Your agent can build the files before your parts arrive. You plug in the board, connect the wires, confirm pairing and press the button.

```text
Help me build a push-button recorder with an ESP32-S3-DevKitC-1 v1.1 N16R8
and an INMP441. I want to hear three seconds of my voice in λx.
Run the computer steps now, even if I have no board. Guide me one step at a time.

https://github.com/pkh31337/lx-device-kit/blob/v0.3.0/AGENTS.md#english
https://github.com/pkh31337/lx-device-kit/blob/v0.3.0/docs/ESP32.en.md
https://github.com/pkh31337/lx-device-kit/tree/v0.3.0

On Windows read docs/ESP32.en.md#native. Skip WSL 2 and Ubuntu.
After step 1, use ESP-IDF 5.5.6 PowerShell to run python kit.py sample and
python kit.py build --mode inmp441 --out ../lx-build, then continue at step 3.
For a stock example on a board also explain docs/ESP32.en.md#browser.
Only if I request PC pairing instead of a build, use docs/START.en.md#pc.
Leave installs, USB writes, Bluetooth sharing, mic access and approvals to me.

1. Clone only tag v0.3.0 from the public repo at the last link into a new
   lx-kit folder. Use another fresh workspace if it exists. Verify the tag
   and commit. Read the first two files locally. Use the included INMP441 example.
2. Check my OS and tools. Save the path to Python 3.11+ for the kit before
   activating ESP-IDF 5.5.6. For a missing Python environment, see
   docs/ESP32.en.md#python. Keep the microphone in inmp441 mode.
   Prepare missing tools. Ask before system changes or using administrator rights.
   From lx-kit, run these commands with the saved Python in place of python3.
   python3 kit.py doctor
   python3 kit.py check
   python3 kit.py build --mode inmp441 --out ../lx-build
   Diagnose and fix errors. Retry in a new output folder. Keep existing files.
3. Verify the Checked inmp441 example message and the following files in lx-build.
   lx_starter.bin, bootloader/bootloader.bin, partition_table/partition-table.bin
   and flash_args. Report the directory and sizes, computer checks and hands-on
   steps still needed.
4. Pause here and guide me as I connect just the board over USB.
   Compare serial ports before and after. Identify the target and what will
   be overwritten. Flash only after I confirm a blank practice board and
   approve installation. Check status and help on the board.
5. I'll compare both fingerprints and approve pairing in λx. Help me play
   Sample 01 for ten seconds. Once I unplug USB, show the wiring and pins.
   After I confirm the wiring, guide me through meter and then capture.
   I'll press the button at each red light and use only my voice. Keep the board
   powered and the terminal open as I import Button test on the same phone within five minutes.
6. Keep fingerprints and audio private. If I ask for AI, use docs/AI.en.md.
   Never request or read my API key. I'll handle sign-in, payment and key entry.
```

</details>

![A button and microphone connect to a board that sends recordings to λx](docs/art/cover-en.svg)

**λx** is an AI recorder for iPhone and Android. It transcribes speech, summarizes recordings and interprets conversations. **LX Device Kit** includes the program and wiring diagram for a little recorder that works with the app.

**Get the λx app**　[**Google Play**](https://play.google.com/store/apps/details?id=com.commonsourcelab.lambdax)　·　[**App Store**](https://apps.apple.com/app/id6842183382)

[AI setup](docs/AI.en.md) · You can record and play back your first clip without a key.

[Build the ESP32-S3 recorder](docs/ESP32.en.md)　·　[Source ZIP](https://github.com/pkh31337/lx-device-kit/releases/download/v0.3.0/lx-device-kit-0.3.0.zip)　·　[Offline handbook](https://github.com/pkh31337/lx-device-kit/releases/download/v0.3.0/LX-Device-Kit-Guide.html)

<a id="make"></a>
## Where can I start?

| What you have | What you can try |
| --- | --- |
| Just a phone | Choose **Try without a device** in λx or [see the app](#app). |
| A Windows PC | [Connect the PC to λx](docs/START.en.md#pc) or [just listen](docs/START.en.md#windows). |
| Mac or Linux | [Pair a Mac](docs/START.en.md#mac) or [try Linux](docs/FIELD.en.md#linux). |
| Board and USB cable | [Install from a browser](docs/ESP32.en.md#browser) · [Open installer](https://pkh31337.github.io/lx-device-kit/#en) |
| I want to change the code | [Build on a PC](docs/ESP32.en.md#native) · [Mac and Linux](docs/ESP32.en.md#install) |

[Full developer checks](docs/START.en.md#wsl) are optional. You can get started without Ubuntu.

### 1. Match your parts to the picture

The **board** is a tiny computer that runs your recorder. When shopping for ① and ②, check the options for **v1.1 N16R8** and **INMP441**. Several versions look alike.

![① Board ② microphone ③ button ④ breadboard ⑤ jumper wires ⑥ resistor ⑦ USB data cable](docs/art/parts-en.svg)

[See quantities and example listings](docs/ESP32.en.md#parts). USB provides power. You can skip the battery and SD card.

### 2. Start with just the board

The program that runs on the board is called **firmware**. A **build** turns the source code into files you can install. [Follow the build instructions](docs/ESP32.en.md#install) or [copy the prompt](#agent).

![The terminal shows tool checks and a successful test transfer](docs/art/terminal-en.svg)

**First time?** Choose **Button recorder** in the [browser installer](docs/ESP32.en.md#browser). You can play the sample without the mic and skip the terminal checks.

The **terminal** is the window where you type commands. After the checks, run the build and look for `Checked inmp441 example`.

![The UART socket is at the lower left when the antenna points up](docs/art/pins-en.svg)

Use the socket marked **UART** for the USB data cable. [Install the files](docs/ESP32.en.md#install) only on a **blank practice board**. Type `status` and look for a reply.

### 3. Hear the ten-second sample on your phone

![Find the board, compare both fingerprints, confirm and play Sample 01](docs/art/pair-en.svg)

[Pair the phone and board](docs/ESP32.en.md#connect). Compare both pairs of codes, called **fingerprints**, in full. Open **Storage → Sample 01 → Import → Open record**. If the clip plays, Bluetooth is working before you even connect a mic.

### 4. Unplug USB and connect the wires

A **breadboard** connects parts when you push wires into its holes. On the left, a8 and e8 are linked inside. Moving up or down a row or crossing the center gap takes you to a separate connection.

![Which holes share a connection and where each strip ends](docs/art/rows-en.svg)

Keep the [full diagram and wiring steps](docs/ESP32.en.md#wiring) open. Read from the board labels on the left, through the breadboard in the center, to the button and microphone on the right.

![Wires from the board through numbered breadboard rows to the button and microphone](docs/art/map-en.svg)

Power the mic from **3V3**. Leave **5V** empty. Check each row number and pin label before you reconnect USB.

### 5. Play back three seconds of your voice

![Check sound with meter, record with capture and import Button test](docs/art/take-en.svg)

[Follow the recording steps](docs/ESP32.en.md#record). Run `meter` to see the sound level and `capture` to record. Each time, hold the button when the light turns red and release it when the light goes out.

**Keep USB connected and the terminal open.** Import **Button test** on the same phone within five minutes. Restarting the board clears the temporary clip.

[No sound?](docs/ESP32.en.md#help) · [Test coverage](CHANGELOG.md#english)

> We built and tested the example on a computer. The full exercise with these parts and a physical phone still needs verification. Menu names follow λx 1.23.0.

<a id="app"></a>
## What can I do with recordings in λx?

**“When did we promise to send the quote?”** In this sample meeting, tap a line in the transcript to hear the exact words. Find the terms in the summary and turn the conversation into minutes.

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

**Speaking different languages?** Choose **Interpret** with the phone microphone. Show the other person a translation in large type or check **Tips** for a question you might have missed.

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

These screens use demo conversations. Live interpretation needs the phone microphone or a device that streams audio. The recorder you just built sends a file after you finish recording.

### Do I need an AI key?

- Recording, playback and supported on-device AI features work without a key.
- To use **OpenAI**, create your own API key and enter it in λx (BYOK). API usage is billed separately from ChatGPT. [Create a key and test it in the app](docs/AI.en.md).
- An external service receives the audio or text needed for the task. Get everyone's consent before recording a conversation.

## Building a different device?

[Other buttons and microphones](docs/FIELD.en.md) · [Load more recordings](docs/PORTING.en.md#practice) · Other chips can use the same protocol.

[Port to your board](docs/PORTING.en.md) · [Audio capture](docs/CAPTURE.md) · [Protocol](docs/PROTOCOL.en.md) · [Tests](docs/TESTING.en.md) · [Coding assistants](AGENTS.md#english) · [Dependencies](THIRD_PARTY.md) · [Report an issue](SECURITY.md)

**LX Device Kit 0.3.0**　[Version policy and changes](CHANGELOG.md#english) · [Apache-2.0](LICENSE)
