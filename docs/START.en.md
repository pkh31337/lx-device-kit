# Try both ends of the connection on one computer

The kit runs two programs. One sends a test clip as if it were a recorder. The other receives it as a phone would. No microphone or board is needed.

**Windows**　[Pair without a board](#pc) · [Install in a browser](ESP32.en.md#browser) · [Build locally](ESP32.en.md#native)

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


[Start](../README.en.md) · [한국어](START.md) · [Use a board](ESP32.en.md) · [Troubleshooting](#help)

You have three ways to start. Stay on one computer to see what a file provider does. Use a Windows PC or Mac and a phone to hear the clip in the app. Move to the [board guide](ESP32.en.md) when you want to connect a button or microphone. On Windows, skip the Mac Bluetooth exercise below.

<a id="windows"></a>
## Start on Windows

**Hear the clip now.** Download the **Offline handbook** from the [GitHub home page](../README.en.md) and open the HTML file in your browser. Press ▶ below the “Where can I start?” table on the first page. The ten-second clip needs no board or development tools.

<a id="pc"></a>
## Use your Windows PC as the recorder

You need a Windows 11 x64 PC and a phone running λx. Your Bluetooth adapter needs **peripheral mode**. This lets the PC announce itself to your phone. A PC that can pair with headphones may still lack this feature. The program checks when you make it visible.

![Choose a sample on Windows, check both IDs and import it in λx](art/desk-en.svg)

### 1. Launch the program

1. Download the **Source ZIP** from the [home page](../README.en.md). Right-click it and select **Extract All**. Open the extracted folder.
2. If you do not have Python 3.12, get the **Windows installer (64-bit)** from [Python 3.12.10](https://www.python.org/downloads/release/python-31210/). Keep the Python launcher and Tcl/Tk options selected.
3. Right-click an empty area of the folder containing `Start-PC.cmd` and choose **Open in Terminal**. Run `.\Start-PC.cmd --en`. Double-clicking the file opens the Korean interface.
4. On first use, press `Y` to download dependencies into a separate environment for your account. Press `N` to cancel. Use the same command next time. If your workplace blocks scripts, check with your administrator.

### 2. Get the sample on your phone

1. Choose **10-second sample → Make visible to phone**. Keep the phone nearby. Start pairing within 90 seconds.
2. Open **λx → Devices → Add device** and select the PC. Windows may show your computer name. Choose approval on the device.
3. Compare **DEVICE** with the device ID on your phone and **PHONE** with the phone ID. Check all 64 characters of each. Approve on the phone first, then click **Both fingerprints match · Approve** on the PC within 50 seconds. If either differs, select **Stop and clear clip**.
4. Allow reading on the phone. Under **Available files**, select **Sample 01**, import it, and play it from Records. You should hear ten seconds of audio. If the session ends, select the same clip on the PC and use the blue button again. Your paired phone can reconnect.

### 3. Try your own clip

- **Choose a WAV file** opens one 16-bit PCM WAV, mono or stereo, up to ten seconds. The PC converts a copy to 16 kHz mono. The phone sees **PC audio** in place of the original filename.
- **Record my voice for 3 seconds** asks before opening the microphone. Get everyone's consent first. The phone can only read the result after you press the blue button.
- One phone can read one clip at a time. Stopping or closing the window clears the temporary clip from the PC. Files already imported remain on the phone. To change phones, choose **Forget phone on this PC** and remove the PC on the old phone separately. The Windows account protects your registration.

**Troubleshooting**　Check Bluetooth on both devices. If peripheral mode is unavailable, use the sample player or [install on a board](ESP32.en.md#browser). Check desktop app microphone permission in **Settings → Privacy & security → Microphone**. Automated Windows tests cover the window, registration storage and a simulated connection. Over-the-air transfer from Windows to a physical phone still needs verification.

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

Once you have a board, continue in the same Ubuntu window with [Build the ESP32-S3 program](ESP32.en.md#install). The [USB tools](ESP32.en.md#windows-usb) can wait until you are ready to install it on the board.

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

<a id="mac"></a>
## Play the clip on a phone using a Mac

The Mac advertises a read-only recorder with a single synthetic original. Keep the Mac and the phone close together. This exercise needs Python 3.12, Bluetooth and a compatible app on the phone. We use the λx 1.23.0 screen labels.

![Compare the device and phone fingerprints on the Mac and mobile screen](art/mac-en.svg)

**One-time setup.** Start in the SDK directory. Package installation needs internet access. The virtual environment lives in `../lx-test`. The Mac's local identity will live in `../lx-mac-local`. Keep both outside version control and cloud sync folders.

```sh
python3.12 -m venv ../lx-test
. ../lx-test/bin/activate
python -m pip install -r reference/python/requirements.txt
python kit.py python-port
```

The last command tests local connections. Your phone will only see the Mac **after you run the following command**.

```sh
python reference/python/macos.py --home ../lx-mac-local --recorder --pair
```

1. Allow Bluetooth access for your terminal if macOS asks. On the phone, open **Devices → Add device** and begin connecting within 90 seconds.
2. Pick the test device and choose **Confirm on device**. Here the device is the Mac. Compare the device fingerprints with each other and then the phone fingerprints. Check all 64 characters in each pair. Press Ctrl+C in the terminal if anything differs.
3. If both match, tap **Both match** on the phone. Type `YES` on the Mac within 50 seconds and press Return. Review read access on the phone and tap **Confirm**.
4. In **Devices**, open the active device, then **Storage**. Open **All files and tracks** if available. Import the item for `badge_000000001.opus`. Open the saved record and play all ten seconds.
5. The example exits after one connection or three minutes. Run the following command with the same home folder to reconnect. Keep the same profile and omit `--pair`.

```sh
python reference/python/macos.py --home ../lx-mac-local --recorder
```

Open the same item again. Importing the same revision should leave a single record. Press Ctrl+C when you're done and keep the home folder to reconnect another day. If you open a new terminal, activate the virtual environment again.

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

<a id="agent"></a>
## Try a coding assistant

Open the repository and give the assistant a narrow task. Include your board revision, microphone type and storage medium if you've already chosen them.

> Read AGENTS.md and docs/PORTING.en.md. Create a read-only project in a fresh directory and serve the included ten-second file. Compare its size and hash with the received file. Check that requesting it twice leaves the original intact. Do not flash a board or start a microphone. Report what you observed on the host and what still needs hardware.

Next, [add a single capability](PORTING.en.md) and test what happens when either side declines it.
