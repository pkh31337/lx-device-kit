# Try both ends of the connection on one computer

The kit runs two programs. One sends a test clip as if it were a recorder. The other receives it as a phone would. No microphone or board is needed.

On macOS or Linux, install Python 3.11+ and a C11 compiler. Open a terminal in the folder containing `kit.py` and run each line separately. The last two commands build and test your own project. If the folder already exists, choose a fresh path in both commands.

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

You have three ways to start. Stay on one computer to see what a file provider does. Use a Mac and a phone to hear the clip in the app. Move to the [board guide](ESP32.en.md) when you want to connect a button or microphone.

## What's in my project?

Open the `my-recorder` folder created in the [first exercise](../README.en.md). It sits next to the SDK. Keep the included clip for now so you can compare results without recording anyone.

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
