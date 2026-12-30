# LX Device Kit

[한국어](README.md) · [Choose a goal](#make) · [Downloads](#downloads) · [Live recording](docs/LIVE.en.md) · [Help](docs/ESP32.en.md#help)

**λx records conversations on iPhone and Android. AI transcribes or interprets speech in real time and can summarize the recording afterward.** Start with your phone. Use this kit to connect a recorder you build.

**Get the λx app**　[**Google Play**](https://play.google.com/store/apps/details?id=com.commonsourcelab.lambdax)　·　[**App Store**](https://apps.apple.com/app/id6842183382)

**Two files after one recording?** [Check how a live recording and the original fit together](docs/LIVE.en.md#duplicate). Try it with a ten-second tone before you buy parts.

<a id="make"></a>
## What would you like to do?

| I want to… | What I need |
| :---: | --- |
| ![](docs/icons/app.svg)<br>[Record on my phone and try AI](#app) | A smartphone |
| ![](docs/icons/computer.svg)<br>[Test the connection before buying parts](#computer) | A [Windows PC](docs/START.en.md#pc) or [Mac](docs/START.en.md#mac) and a phone |
| ![](docs/icons/board.svg)<br>[Build a recorder](#board) | Start with [ESP32-S3](docs/ESP32.en.md#browser) or use your [Arduino Uno R3](docs/ARDUINO.en.md) or [Raspberry Pi 4B](docs/RASPBERRY_PI.en.md) |
| ![](docs/icons/voice.svg)<br>[Connect a mic and a button](#voice) | [Check the parts and wiring for your board](docs/BOARDS.en.md#cost) |
| ![](docs/icons/develop.svg)<br>[Write my own firmware](#develop) | A development setup on [Windows](docs/ESP32.en.md#native), [Mac or Linux](docs/ESP32.en.md#unix) |

**Pick just one row.** Start with the first row to try live transcription. Recording and playback need no key. [Listen to the sample first](docs/START.en.md#windows)

<a id="agent"></a>
<details>
<summary><strong>Prompt for Claude Code or Codex</strong></summary>

Paste the whole block into a new chat. Your agent can build the files before your parts arrive. You plug in the board, connect the wires, confirm pairing and press the button.

```text
Help me build a push-button recorder with an ESP32-S3-DevKitC-1 v1.1 N16R8
and an INMP441. I want live transcription and interpretation in λx.
Run the computer steps now, even if I have no board. Guide me one step at a time.

https://github.com/pkh31337/lx-device-kit/blob/v0.8.0/AGENTS.md#english
https://github.com/pkh31337/lx-device-kit/blob/v0.8.0/docs/ESP32.en.md
https://github.com/pkh31337/lx-device-kit/tree/v0.8.0

Ask which board I have. Default to the ESP32-S3 path below. Use docs/ARDUINO.en.md for Uno R3,
or docs/RASPBERRY_PI.en.md for Pi 4B. Follow just one path.
Read the matching section of docs/LIVE.en.md. Show me the costs and pins.
Run builds and synthetic tests. Let me wire and approve all hardware operations.
After the short test, follow docs/LIVE.en.md through local start and stop, live
transcription, interpreting and original playback. Explain any storage limits. I enter the API key on my phone. Never request or store it.

For Uno or Pi, clone the source in step 1 and continue in the matching board guide.
Only ESP32-S3 uses ESP-IDF and steps 2 to 5 below.
On Windows read docs/ESP32.en.md#native. Skip WSL 2 and Ubuntu.
After step 1, use ESP-IDF 5.5.6 PowerShell to run python kit.py sample and
python kit.py build --mode inmp441 --out ../lx-build, then continue at step 3.
For a stock example on a board also explain docs/ESP32.en.md#browser.
If I only want to pair a computer, skip building and use docs/START.en.md
#pc for Windows or #mac for Mac. For a phone alone, show README.en.md#app and stop.
Leave installs, USB writes, Bluetooth sharing, mic access and approvals to me.

1. Clone only tag v0.8.0 from the public repo at the last link into a new
   lx-kit folder. Use another fresh workspace if it exists. Verify the tag
   and commit. Read AGENTS.md and the selected board guide locally.
2. Check my OS and tools. Save the path to Python 3.11+ for the kit before
   activating ESP-IDF 5.5.6. For a missing Python environment, see
   docs/ESP32.en.md#python. Keep the microphone in inmp441 mode.
   Prepare missing tools. Ask before system changes or using administrator rights.
   From lx-kit, run these commands with the saved Python in place of python3.
   python3 kit.py doctor
   python3 kit.py check
   python3 kit.py check-recording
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

<a id="downloads"></a>

[Build the ESP32-S3 recorder](docs/ESP32.en.md)　·　[Source ZIP](https://github.com/pkh31337/lx-device-kit/releases/download/v0.8.0/lx-device-kit-0.8.0.zip)　·　[Offline handbook](https://github.com/pkh31337/lx-device-kit/releases/download/v0.8.0/LX-Device-Kit-Guide.html)

<a id="app"></a>
## 1. Record on your phone and follow the live transcript

**All you need is a phone and λx.** You can skip device registration. Get everyone's consent before recording.

1. Tap **Record on phone** at the bottom of the welcome screen. Already using λx? Open **Live**.
2. New to the API? [Check your balance and add credit if needed](docs/AI.en.md#billing). With credit available, [create your API key](docs/AI.en.md#openai) and save it under **Set up AI → Enter OpenAI key**. OpenAI processes the audio or text you send. API usage is billed separately from ChatGPT. Supported phones can [run models locally](docs/AI.en.md#local).
3. In **Live**, select **Transcribe**, then **Record on phone**. Tap **Continue** and allow microphone access. Say “Let's meet Friday at three” and watch the words appear.
4. Tap the red stop button. Open the new item in **Recordings** and tap a sentence in **Transcript** to hear it again. Check **Summary** too. To try live interpretation, choose **Interpret** before your next recording.

These screens show the app before AI setup. You can already record and listen without a key.

<table>
<thead><tr>
  <th width="33.33%" align="center">① Phone</th>
  <th width="33.33%" align="center">② Set up AI</th>
  <th width="33.33%" align="center">③ Allow mic</th>
</tr></thead>
<tbody><tr>
  <td><img src="docs/screens/phone-start-en.png" alt="Record on phone at the bottom of the welcome screen" width="100%"></td>
  <td><img src="docs/screens/phone-ready-en.png" alt="Set up AI and Record on phone in Live" width="100%"></td>
  <td><img src="docs/screens/phone-mic-en.png" alt="Continue to use the phone microphone" width="100%"></td>
</tr></tbody>
</table>

### If key setup is difficult, try the guided demo

The virtual recorder plays a prepared conversation. It does not record your voice.

1. Open λx and follow the welcome screens. Tap **Try without a device**.
2. In **Live**, turn on the **Virtual device switch**. A sample conversation appears even if you stay silent.
3. Turn the switch off. In **Recordings**, open a sample to explore the summary and transcript.

<table>
<thead><tr>
  <th width="33.33%" align="center">① Try the demo</th>
  <th width="33.33%" align="center">② Flip the switch</th>
  <th width="33.33%" align="center">③ Follow the script</th>
</tr></thead>
<tbody><tr>
  <td><img src="docs/screens/tour-en.png" alt="Try without a device on the first run screen" width="100%"></td>
  <td><img src="docs/screens/switch-en.png" alt="Virtual device switch at the top of the Live tab" width="100%"></td>
  <td><img src="docs/screens/speech-en.png" alt="Sample text appears when the virtual switch is on" width="100%"></td>
</tr></tbody>
</table>

**Demo mode** at the top means you are looking at examples. Turn the switch off and tap **Exit** before connecting a real device. [See what λx can make from a conversation](#results)

<a id="computer"></a>
## 2. Pair a computer before buying parts

Your computer acts as the recorder. Find it in λx and bring a ten-second test clip to your phone. The microphone stays off.

![The computer sends the test clip to the phone over Bluetooth](docs/art/listen-en.svg)

- **[Start on Windows](docs/START.en.md#pc)**　Extract the ZIP and open `Start-PC.cmd`. You need Windows 11 and a Bluetooth adapter that lets your phone discover the PC.
- **[Start on a Mac](docs/START.en.md#mac)**　Copy the commands into Terminal. The guide shows how to connect for the first time and how to come back.

Once you hear the tone, record your own voice on [Windows](docs/START.en.md#voice) or [Mac and Linux](docs/START.en.md#computer-mic). [Create your key and transcribe the imported clip](docs/AI.en.md#imported).

<a id="board"></a>
## 3. Which board should I use?

**ESP32-S3 is the easiest first build.** Install from your browser, then connect the board directly to your phone.

**No ESP32?** Pick the board you already own and follow just that guide.

| Board | Choose this if… | Microphone |
| --- | --- | --- |
| ![ESP32-S3](docs/bench/board.jpg)<br>[ESP32-S3](docs/ESP32.en.md) | You want the browser installer for a first build. | [INMP441](docs/ESP32.en.md#parts) |
| ![Arduino UNO R3](docs/bench/uno-board.jpg)<br>[Arduino UNO R3](docs/ARDUINO.en.md) | You have an Uno and can leave it connected to a computer over USB. | [MAX4466](docs/ARDUINO.en.md#parts) |
| ![Raspberry Pi 4B](docs/bench/pi-board.jpg)<br>[Raspberry Pi 4B](docs/RASPBERRY_PI.en.md) | You want your Pi to send audio directly to the phone. | [INMP441](docs/RASPBERRY_PI.en.md#parts) |

[Compare costs and finished builds](docs/BOARDS.en.md#cost) · [Why do the microphones differ?](docs/BOARDS.en.md#microphone)

### Try the test tone on your ESP32-S3

![3D assembly with the ESP32-S3 on the left, breadboard in the middle and microphone on the right](docs/bench/assembly.jpg)

**Here is the finished layout.** The button and resistor sit on the breadboard. Check the [parts, photos and prices](docs/ESP32.en.md#parts) before ordering. A complete set in our Korean example costs **₩56,413** including shipping.

A **board** is the tiny computer inside your recorder. Start with the board and a USB data cable. You can attach the microphone later.

![A finished recorder connected to λx](docs/art/cover-en.svg)

1. [Check the parts guide](docs/ESP32.en.md#parts) for **ESP32-S3-DevKitC-1 v1.1 N16R8**. Leave the other parts disconnected.
2. On your computer open the [illustrated installation guide](docs/ESP32.en.md#browser). Use a **spare board** whose existing software you can replace.
3. Plug the cable into the **UART** port shown below. Choose **Button recorder** in the [Chrome or Edge installer](https://pkh31337.github.io/lx-device-kit/#en). It includes the test clip.

![With the antenna on top, find UART at the bottom left](docs/art/pins-en.svg)

Follow [Pair your board](docs/ESP32.en.md#connect) and import **Sample 01**. Hearing it confirms the Bluetooth connection and playback.

![Pair the board and play Sample 01](docs/art/pair-en.svg)

<a id="voice"></a>
## 4. Record your voice with a mic and button

**Press once to start and again to stop.** Read along in λx as you speak, or hold a conversation in two languages. You can also use just a computer and a phone.

![From left to right, microSD, ESP32-S3, button and INMP441](docs/bench/voice-assembly.jpg)

**[Continuous recording and live AI](docs/LIVE.en.md)** · [Use a computer microphone](docs/LIVE.en.md#pc) · [API key and billing](docs/AI.en.md#billing)

ESP32-S3 can stream without a card. To keep originals on the board, [add a microSD breakout and six leads](docs/LIVE.en.md#esp). Uno saves to a computer. Pi uses its own storage. For new wiring, try the three-second check below first.

[ESP32-S3](docs/ESP32.en.md#wiring) · [Arduino UNO R3](docs/ARDUINO.en.md#wiring) · [Raspberry Pi 4B](docs/RASPBERRY_PI.en.md#wiring)

### Wiring example for ESP32-S3

If you have the board and cable, get items ② through ⑥. The white **breadboard** connects parts when you push the wires into the holes. [Shopping list and quantities](docs/ESP32.en.md#parts)

![Board, mic, button, breadboard, leads, resistor and USB cable](docs/art/parts-en.svg)

**Unplug USB and wait for the lights to go out** before wiring. The picture shows the finished layout. [Connect one row at a time](docs/ESP32.en.md#wiring).

![Complete wiring for the microphone and button](docs/art/map-en.svg)

Follow the [three-second voice test](docs/ESP32.en.md#record) to check the level, then record. Get consent from everyone nearby. Wait for red, hold the button and count to three. Release when the light goes out.

![Check the level, record and import Button test](docs/art/take-en.svg)

**Keep the cable connected and the console open.** Import **Button test** on the same phone within five minutes. A restart clears the recording. [Troubleshooting](docs/ESP32.en.md#help)

[After playback, set up your key and transcribe your clip](docs/AI.en.md#imported).

<a id="develop"></a>
## 5. Write your own program

**Firmware** is the program that runs on your board. A **build** turns code into files you can install. You can build before the board arrives.

![Windows commands for building, installing and opening the console](docs/art/build-en.svg)

[Build on Windows](docs/ESP32.en.md#native) · [Build on Mac or Linux](docs/ESP32.en.md#unix) · [Ask Claude Code or Codex](#agent)

Windows can build directly. Use [WSL 2 and Ubuntu](docs/START.en.md#wsl) only for the full developer checks.

> Screens show λx 1.23.0. Builds and simulated connections have been tested. Physical installation, wireless transfer from Windows to a phone and recording with a wired mic still need hardware tests.

<a id="results"></a>
## How can λx help with a recording?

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
- To use **OpenAI**, create your own API key and enter it in λx (BYOK). API usage is billed separately from ChatGPT. [From your first credits to live transcription](docs/AI.en.md).
- An external service receives the audio or text needed for the task. Get everyone's consent before recording a conversation.

## Building a different device?

If your recorder uses an SD card, see [how to find recordings with summaries and documents](docs/STORAGE.md#results).

[Other buttons and microphones](docs/FIELD.en.md) · [Load more recordings](docs/PORTING.en.md#practice) · Other chips can use the same protocol.

[Port to your board](docs/PORTING.en.md) · [Audio capture](docs/CAPTURE.md) · [Protocol](docs/PROTOCOL.en.md) · [Tests](docs/TESTING.en.md) · [Coding assistants](AGENTS.md#english) · [Dependencies](THIRD_PARTY.md) · [Report an issue](SECURITY.md)

**LX Device Kit 0.8.0**　[Version policy and changes](CHANGELOG.md#english) · [Apache-2.0](LICENSE)
