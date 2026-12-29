# Connect your computer to λx without a board

**[Record a conversation and follow it live →](LIVE.en.md#pc)**　The short recording below checks wiring and pairing.

[Use Windows](#pc) · [Use Mac](#mac) · [Troubleshooting](#help) · [Home](../README.en.md#make)

**Record your own voice on [Windows](#voice) or [Mac and Linux](#computer-mic).** Use the ten-second tone to check the connection first. Finish by [creating a key and transcribing your words](AI.en.md#imported).

**On the phone**　Install λx and turn on Bluetooth. If you see **Demo mode**, turn the virtual switch off and tap **Exit**. Keep the phone near the computer.

**On the computer**　[Download the source ZIP](https://github.com/pkh31337/lx-device-kit/releases/download/v0.7.0/lx-device-kit-0.7.0.zip) and extract it on your computer. It contains all the kit files.

<a id="windows"></a>
## Want to hear the sample first?

Download the [offline handbook](../README.en.md#downloads). Open the HTML file in your browser and press Play below the first table. To connect a phone, continue below.

<a id="pc"></a>
## Use your Windows PC as the recorder

You need a Windows 11 x64 PC and a phone running λx. Your Bluetooth adapter needs **peripheral mode**. This lets the PC announce itself to your phone. A PC that can pair with headphones may still lack this feature. The program checks when you make it visible.

### 1. Launch the program

1. Download the **Source ZIP** from the [home page](../README.en.md#downloads). Right-click it and select **Extract All**. Open the extracted folder.

![Find Start-PC.cmd in the extracted folder](art/unpack-en.svg)

2. If you do not have Python 3.12, get the **Windows installer (64-bit)** from [Python 3.12.10](https://www.python.org/downloads/release/python-31210/). Keep the Python launcher and Tcl/Tk options selected.
3. Right-click an empty area of the folder containing `Start-PC.cmd` and choose **Open in Terminal**. Run `.\Start-PC.cmd --en`. Double-clicking the file opens the Korean interface.
4. On first use, press `Y` to download dependencies into a separate environment for your account. Press `N` to cancel. Use the same command next time. If your workplace blocks scripts, check with your administrator.

![Choose a sample on Windows, check both IDs and import it in λx](art/desk-en.svg)

### 2. Get the sample on your phone

1. Choose **10-second sample → Make visible to phone**. Keep the phone nearby. Start pairing within 90 seconds.
2. Open **λx → Devices → Add device** and select the PC. Windows may show your computer name. Tap **Confirm on device**.

![Start sharing on the PC and find the computer in λx](art/discover-en.svg)

**What is a fingerprint?** It is a long code that identifies the PC or the phone. No fingerprint sensor is needed. Compare codes with matching labels across the two screens.

![Compare all 64 characters for each device and phone ID](art/compare-en.svg)

3. Compare **DEVICE** with the device ID on your phone and **PHONE** with the phone ID. Check all 64 characters of each. Approve on the phone first, then click **Both fingerprints match · Approve** on the PC within 50 seconds. If either differs, select **Stop and clear clip**.
4. Allow reading on the phone. Under **Available files**, select **Sample 01**, import it, and play it from Records. You should hear ten seconds of audio. If the session ends, select the same clip on the PC and use the blue button again. Your paired phone can reconnect.

![Import Sample 01 from Available files and play it back](art/playback-en.svg)

**If the sample plays, the connection works.** You can stop here.

<a id="voice"></a>
### 3. Try your own clip

![Allow recording, capture three seconds and then choose whether to share](art/pcvoice-en.svg)

- **Choose a WAV file** opens one 16-bit PCM WAV, mono or stereo, up to ten seconds. The PC converts a copy to 16 kHz mono. The phone sees **PC audio** in place of the original filename.
- **Record my voice for 3 seconds** asks before opening the microphone. Get everyone's consent first. The phone can only read the result after you press the blue button.
- One phone can read one clip at a time. Stopping or closing the window clears the temporary clip from the PC. Files already imported remain on the phone. To change phones, choose **Forget phone on this PC** and remove the PC on the old phone separately. The Windows account protects your registration.

**Troubleshooting**　Check Bluetooth on both devices. If peripheral mode is unavailable, use the sample player or [install on a board](ESP32.en.md#browser). Check desktop app microphone permission in **Settings → Privacy & security → Microphone**. Automated Windows tests cover the window, registration storage and a simulated connection. Over-the-air transfer from Windows to a physical phone still needs verification.

[Home](../README.en.md#make) · [Connect a board](ESP32.en.md#browser)

**After importing PC audio**, [create a key and transcribe the clip](AI.en.md#imported).

<a id="computer-mic"></a>
## Record with the microphone on a Mac or Linux computer

Extract the [source ZIP](../README.en.md#downloads) and open the folder containing `kit.py` in a terminal. See [Mac step 1](#mac) for help. Use Python 3.12. Linux requires PortAudio and a BlueZ adapter with peripheral support.

```sh
python3.12 -m venv ../lx-voice
. ../lx-voice/bin/activate
python -m pip install -r reference/python/requirements.txt sounddevice==0.5.6
python reference/python/bench.py pc --mic
```

Get consent, type `RECORD`, allow microphone access and speak for three seconds. Type `SHARE`, [compare both fingerprints and import PC audio](#listen). [Create your key and transcribe the clip](AI.en.md#imported). Repeat just the last command for another take. Your default microphone must support mono 16 kHz input.

<a id="listen"></a>
### Listen and transcribe in λx

1. Within 90 seconds open **Devices → Add device** in λx. Look for `LX Kit` or the computer name. On your first connection choose **Confirm on device**.
2. Compare **BOARD** with the device fingerprint and **PHONE** with the phone fingerprint. Check all 64 characters of each. Only if both match, **approve on the phone first**, then type `YES` in the terminal within 50 seconds. Cancel with Ctrl+C if either differs.

![Compare each fingerprint with its counterpart](art/compare-en.svg)

3. Allow reading. On your active device open the available files and select **PC audio**. Tap **Import** and keep both screens on.
4. Under **Recordings**, play the new three-second clip. [Set up your API key and transcribe this recording](AI.en.md#imported). Tap **⋯ → Analyze recording → Transcribe → Analyze**, then find your sentence in **Transcript**.

The Mac test tone below creates a separate device registration. Skip it if your voice clip already works.

<a id="mac"></a>
## Play the clip on a phone using a Mac

The Mac advertises a read-only recorder with a single synthetic original. Keep the Mac and the phone close together. This exercise needs Python 3.12, Bluetooth and a compatible app on the phone. We use the λx 1.23.0 screen labels.

### 1. Open the extracted folder in Terminal

1. Double-click the [source ZIP](https://github.com/pkh31337/lx-device-kit/releases/download/v0.7.0/lx-device-kit-0.7.0.zip) and find the folder containing `kit.py`.
2. Press **Command + Space**, find **Terminal** and open it. This is where you enter commands.
3. Type `cd` followed by a space. Drag the **folder** containing `kit.py` from Finder into Terminal. Press Return.
4. Enter `ls kit.py`. If it prints `kit.py`, you are in the right place. Paste the commands below one line at a time.

![Drag the folder into Terminal and check for kit.py](art/finder-en.svg)

### 2. Set up the connection tools

Run `python3.12 --version`. Look for a version beginning with 3.12. If the command is missing, install the macOS package from [Python 3.12.10](https://www.python.org/downloads/release/python-31210/) and repeat step 1.

**One-time setup.** Start in the extracted folder. Package installation needs internet access. The virtual environment lives in `../lx-test`. The Mac's local identity will live in `../lx-mac-local`. Keep both outside version control and cloud sync folders.

```sh
python3.12 -m venv ../lx-test
. ../lx-test/bin/activate
python -m pip install -r reference/python/requirements.txt
python kit.py python-port
```

The last command tests local connections. Your phone will only see the Mac **after you run the following command**.

### 3. Find your Mac and approve pairing

```sh
python reference/python/macos.py --home ../lx-mac-local --recorder --pair
```

![Compare the device and phone fingerprints on the Mac and mobile screen](art/mac-en.svg)

1. Allow Bluetooth access for your terminal if macOS asks. On the phone, open **Devices → Add device** and begin connecting within 90 seconds.
2. Pick the test device and choose **Confirm on device**. Here the device is the Mac. Compare the device fingerprints with each other and then the phone fingerprints. Check all 64 characters in each pair. Press Ctrl+C in the terminal if anything differs.
3. If both match, tap **Both match** on the phone. Type `YES` on the Mac within 50 seconds and press Return. Review read access on the phone and tap **Confirm**.
4. In **Devices**, open the active device, then **Storage**. Open **All files and tracks** if available. Import the item for `badge_000000001.opus`. Open the saved record and play all ten seconds.

### Reconnect later

![Use --pair only the first time](art/macstep-en.svg)

If you opened a new window, return to the folder in step 1 and run `. ../lx-test/bin/activate` first.

The example exits after one connection or three minutes. Run the following command with the same home folder to reconnect. Keep the same profile and omit `--pair`.

```sh
python reference/python/macos.py --home ../lx-mac-local --recorder
```

Open the same item again. Importing the same revision should leave a single record. Press Ctrl+C when you're done and keep the home folder to reconnect another day. If you open a new terminal, activate the virtual environment again.

[Home](../README.en.md#make) · [Connect a board](ESP32.en.md#browser)

<a id="help"></a>
## Get unstuck

| What happened | What to try |
| --- | --- |
| Python can't find `kit.py` | Use `pwd` and `ls` to find the directory containing both `kit.py` and `protocol`. |
| Python is too old | Try `python3 --version`. If you installed 3.12 alongside an older system Python, try `python3.12 kit.py doctor`. |
| No `cc` | On macOS, run `xcode-select --install`. On Linux, install your distribution's C development tools. Check with `cc --version`. |
| `No module named 'OpenSSL'` | Activate the virtual environment and run `python -m pip install -r reference/python/requirements.txt` in that terminal. |
| The device doesn't appear | Make sure the program is still running, allow Bluetooth on the phone and choose **Scan again**. |
| The prompt expired | Dismiss the old prompt. Compare both values again on a fresh request. If pairing finished, reconnect without `--pair`. |
| The file appears but I can't save to the device | Check the direction. This example grants read access. Sending a copy back requires a writable implementation. |

## Optional checks for developers

If the clip played on your phone, you can skip this part. These checks run both ends on one computer. On Windows, [prepare Ubuntu first](#wsl).

<a id="check"></a>
## Send and receive the test clip

Use Python 3.11+ and a C11 compiler on macOS or Linux. On Windows, enter the commands below in Ubuntu. Open a terminal in the folder containing `kit.py` and run each line separately. The last two commands build and test your own project. If the folder already exists, choose a fresh path in both commands.

```sh
python3 kit.py doctor
python3 kit.py sample
python3 kit.py check
python3 kit.py new ../my-recorder --name "My recorder"
python3 kit.py test-project ../my-recorder
```

![Tool check, sample size and success message](art/terminal-en.svg)

Look for `LX Device Kit checks passed`, followed by the name you chose. The checks are silent.

## What's in my project?

Open the `my-recorder` folder created in the [first exercise](#check). It sits next to the SDK. Keep the included clip for now so you can compare results without recording anyone.

| File | Try this | What to look for |
| --- | --- | --- |
| `device.json` | Set `name` to `Kitchen desk`. | The test prints your new name. |
| `sample.opus` | Listen in an Opus player. | The sender and receiver should agree on the exact bytes. |
| `source.c` | Find `view`, `list` and `read_file`. | Trace how the client selects one item and reads from a byte offset. |

Run this from the SDK folder after each change.

```sh
python3 kit.py test-project ../my-recorder
```

If the name didn't change, check the path at the end of the command. Each project has its own copy of these files. To try multiple items, create a separate [storage practice project](PORTING.en.md#practice).

<a id="wsl"></a>
## Optional developer exercise in Ubuntu

Use Ubuntu to run the host C checks and simulate a full transfer inside your computer. Skip this section for [browser installation](ESP32.en.md#browser), [native Windows builds](ESP32.en.md#native) or [PC pairing](#pc).

**Developer environment.** Windows can run Linux through **WSL 2**. We use Ubuntu inside WSL 2. These steps target Windows 11. Testing on a physical Windows PC with a board is still pending.

| Window | Use it for |
| --- | --- |
| **PowerShell** in Windows | Install Ubuntu and later connect the board over USB |
| **Ubuntu** in the Start menu | Test files, build the program and talk to the board |

### 1. Prepare Ubuntu in PowerShell

Already have Ubuntu? Run `wsl -l -v` and look for **2** under **VERSION**. If `python3 --version` in Ubuntu shows 3.11 or later, go to step 2. For a new installation, save your work and open PowerShell with **Run as administrator**.

```powershell
wsl --list --online
```

If `Ubuntu-24.04` is listed, run the next command. For different names or version 1, see [Microsoft’s installation guide](https://learn.microsoft.com/en-us/windows/wsl/install).

```powershell
wsl --install -d Ubuntu-24.04
```

Restart if prompted. Open **Ubuntu 24.04** from Start and choose a username and password. The password stays invisible while you type. Check for **2** with `wsl -l -v` in PowerShell.

### 2. Prepare tools and a folder in Ubuntu

```sh
sudo apt-get update
sudo apt-get install build-essential python3 git
python3 --version
cd ~
explorer.exe .
```

File Explorer opens your Ubuntu home folder. Extract the **Source ZIP** from the [home page](../README.en.md) in Windows. Copy the folder containing `kit.py` into this window and name it `lx-kit`. Reuse an existing copy of the same release. Keep other work intact. Skip copying if your coding agent will fetch the files.

### 3. Check the folder in Ubuntu

```sh
cd "$HOME/lx-kit"
ls kit.py
```

If you see `kit.py`, go back to [Send and receive the test clip](#check). If the file is missing, look for an extra folder inside `lx-kit`. The test is silent. Look for `LX Device Kit checks passed`.

Once you have a board, continue in the same Ubuntu window with [Build the ESP32-S3 program](ESP32.en.md#unix). The [USB tools](ESP32.en.md#windows-usb) can wait until you are ready to install it on the board.

<a id="agent"></a>
## Try a coding assistant

Open the repository and give the assistant a narrow task. Include your board revision, microphone type and storage medium if you've already chosen them.

> Read AGENTS.md and docs/PORTING.en.md. Create a read-only project in a fresh directory and serve the included ten-second file. Compare its size and hash with the received file. Check that requesting it twice leaves the original intact. Do not flash a board or start a microphone. Report what you observed on the host and what still needs hardware.

Next, [add a single capability](PORTING.en.md) and test what happens when either side declines it.
