# Build a push-button recorder with an ESP32-S3

**[Record a conversation and follow it live →](LIVE.en.md#esp)**　The short recording below checks wiring and pairing.

The same button recorder supports three modes. Use `capture` for a three-second check, `stream` for live audio, and `studio` to save originals on a card too.

![microSD · ESP32-S3 · INMP441](bench/voice-assembly.jpg)

[한국어](ESP32.md) · [Home](../README.en.md) · [Use Claude Code or Codex](../README.en.md#agent) · [Parts](#parts) · [Install](#install) · [Pair](#connect) · [Wire the mic](#wiring) · [Record](#record) · [Troubleshooting](#help) · [Compare boards](BOARDS.en.md#cost)

**Start with just the board.** Transfer a built-in test tone to your phone first. That way, if your own recording is silent later, you know the Bluetooth connection worked. Install the program once. It can play the sample and read the microphone.

λx records conversations on iPhone and Android. AI transcribes or interprets speech in real time and can summarize the recording afterward. To import and play the example you do not need a key. [Try recording on your phone first](../README.en.md#app).

**Get the λx app**　[**Google Play**](https://play.google.com/store/apps/details?id=com.commonsourcelab.lambdax)　·　[**App Store**](https://apps.apple.com/app/id6842183382)

Use a Windows PC, Mac or Linux computer and a Bluetooth phone. Start with the [browser installer](#browser). Menu names match the λx 1.23.0 app. If the app is unavailable, you can [try a transfer on your computer](START.en.md) while you wait. Pairing and importing your voice require a compatible app.

**Start with steps 1 to 3.** Stop when the ten-second clip plays. Come back to steps 4 and 5 to record your voice. Only jump to [Windows](#native) or [Mac and Linux](#unix) if you want to change the code.

![3D view of the complete recorder with button, resistor, board and microphone](bench/assembly.jpg)

**Finished layout**　The little computer on the left is the ESP32-S3. The white breadboard holds the button and resistor without solder. The round board on the right is the microphone. The model uses shorter leads than the 20 cm set so the connections are easy to see. Unplug USB and follow the [pin names and hole numbers in step 4](#wiring) when wiring.

<a id="parts"></a>
## 1. Choose the parts

**Choose an INMP441.** It converts sound to digital samples the ESP32-S3 can read directly. Use the same part for the Arduino build on this board. [Compare microphone prices and wiring](BOARDS.en.md#microphone)

**For the test clip**, get just ① the board and ⑦ the USB data cable. **To record your own voice**, get all seven items.

![Seven items for the workbench](art/parts-en.svg)

### What will it cost?

- **Record on your phone**　No additional parts. OpenAI API usage is billed separately.
- **Play the board's test clip**　Board and USB cable ₩22,554 + shipping ₩6,203 = **₩28,757**.
- **Build one button recorder**　All seven packs ₩50,210 + shipping ₩6,203 = **₩56,413**. Already bought the board and cable? The other five items cost **₩27,656**.

These are Korean won prices seen on the Korean AliExpress site on 27 December 2026. We selected the options below and used the original price wherever a new customer offer appeared. Each price covers **one entire pack**. Shipping showed ₩4,016 for the board, ₩2,187 for the cable and free shipping for the other five items. Your address, combined shipping, discounts and taxes can change the checkout total.

Open each listing and **check the selected option**. Several versions often share one page. Use **Search** if the item is unavailable.

| Item | Option | Price |
| :---: | --- | :---: |
| ![1 board](https://ae-pic-a1.aliexpress-media.com/kf/U6d4dac3648e64af89147b9e4d278a20bn.png_120x120q75.jpg)<br>[1 board](https://www.aliexpress.com/item/1005003979778978.html) | **S3-DevKitC-1-N16R8**. 22 pins per side. Check v1.1, LED on GPIO38 and soldered pins. | **₩21,041**<br>[Search](https://www.aliexpress.com/w/wholesale-ESP32-S3-DevKitC-1-N16R8.html) |
| ![1 mic](https://ae-pic-a1.aliexpress-media.com/kf/S4510c78fa4ab46acb6b421dfbf91f1696.jpg_120x120q75.jpg)<br>[1 mic](https://www.aliexpress.com/item/1005010794748755.html) | **Pin Welding**. INMP441. Two yellow rows soldered in place. Check all six pin labels below. | **₩14,270**<br>[Search](https://www.aliexpress.com/w/wholesale-INMP441-I2S-module.html) |
| ![50 but&shy;tons](https://ae-pic-a1.aliexpress-media.com/kf/S9835a78ed5cc4b27877f45dad3779c074.jpg_120x120q75.jpg)<br>[50 but&shy;tons](https://www.aliexpress.com/item/1005009294660310.html) | **6×6×6 mm · 2 pins**. Press to close. Legs about 5 mm apart. Use one. | **₩2,905**<br>[Search](https://www.aliexpress.com/w/wholesale-6x6-2pin-tact-switch.html) |
| ![1 bread&shy;board](https://ae-pic-a1.aliexpress-media.com/kf/S1d3bde077ca34a1d94ef4d00755a7945J.jpg_120x120q75.jpg)<br>[1 bread&shy;board](https://www.aliexpress.com/item/1005012767719623.html) | **400 holes white**. Columns a to j, rows 1 to 30. | **₩5,453**<br>[Search](https://www.aliexpress.com/w/wholesale-400-point-breadboard.html) |
| ![40 leads](https://ae-pic-a1.aliexpress-media.com/kf/S71bbf130435441dfb2fd199c78d92f7ey.jpg_120x120q75.jpg)<br>[40 leads](https://www.aliexpress.com/item/1005006205169394.html) | **M-F(20CM) 40PCS**. One pin, one socket. Use 13. | **₩2,086**<br>[Search](https://www.aliexpress.com/w/wholesale-dupont-male-female-20cm.html) |
| ![100 resis&shy;tors](https://ae-pic-a1.aliexpress-media.com/kf/S9fbc9264d67e4845beea1cf91a369d8cH.jpg_120x120q75.jpg)<br>[100 resis&shy;tors](https://www.aliexpress.com/item/1005005305821597.html) | **100K · ¼ W · 1%** metal film resistor with a lead at each end. Use one. | **₩2,942**<br>[Search](https://www.aliexpress.com/w/wholesale-100k-ohm-axial-resistor.html) |
| ![1 USB cable](https://ae-pic-a1.aliexpress-media.com/kf/H4b7651d3546d43b594247bdb7036537aF.jpg_120x120q75.jpg)<br>[1 USB cable](https://www.aliexpress.com/item/4000092077490.html) | **Blue · 1 m**. USB-A to Micro-B data cable. Check your computer port. | **₩1,513**<br>[Search](https://www.aliexpress.com/w/wholesale-micro-usb-data-cable.html) |

The photos load from the sellers’ listings. The downloadable guide includes original 3D views of each part so you can see them offline.

![Compare fitted pins with empty holes before ordering](art/header-en.svg)

**To avoid soldering**, look for metal pins already attached to both the board and the microphone. Pins in a separate bag still need soldering. Get a microphone module with a small circuit board and six labeled connections. You can skip the breadboard power supply.

**Similar-looking boards.** N16 means 16 MB of flash for the program. R8 means 8 MB of working memory. Pick the DevKitC-1 with the antenna printed on the board. The 1U needs an external antenna. Even an N16R8 can have the older RGB LED on GPIO48. Ask the seller, “Is this the ESP32-S3-DevKitC-1 v1.1, N16R8, with the RGB LED on GPIO38 and headers soldered?” Compare the [manufacturer’s pin table](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) before ordering. Compatible boards may have different USB connectors and positions.

**Already have a mic?** The INMP441 uses a digital audio interface called I²S with separate SCK and WS signals. If your microphone uses PDM with CLK and DAT, follow the [PDM example](FIELD.en.md#pdm) for both the wiring and the program. The two types need different connections.

<a id="install"></a>
## 2. Install the example before attaching the mic

<a id="browser"></a>
### Easiest route · Install from a browser

![Choose the example and select the board’s UART port in your browser](art/browser-en.svg)

You can follow this path without typing commands. **Installation can replace software and make existing data inaccessible. Use a spare board.**

1. Check the label on a spare **ESP32-S3-DevKitC-1 v1.1 N16R8**. Unplug other boards and products. The installer replaces the program. Leave the microphone disconnected for now.
2. Open the [USB installer](https://pkh31337.github.io/lx-device-kit/#en) in desktop Chrome or Edge. For offline use, [download the installer](https://github.com/pkh31337/lx-device-kit/releases/download/v0.7.0/LX-Device-Kit-USB.html) first and open it in the same browser. Use a computer for this step.

![Locate the antenna and the UART connector](art/pins-en.svg)

**① Choose an example.** Plug a USB data cable into your computer and the **UART** port on the board. Choose **Button recorder** if you might add the mic later. The test clip is included.

![Example picker with Button recorder selected](screens/choose-en.png)

**② Install.** Disconnect any other boards. Check that this board can be overwritten. The checkbox enables the blue button.

![The checked box enables the USB installation button](screens/install-en.png)

**Choose USB port and install** opens a list of connections. A port is how the computer talks to a board. Select the entry that appeared when you plugged it in. If unsure, cancel before starting the installation. Look for the entry that disappears when you unplug and returns when you reconnect.

![Compare the port list before and after plugging in. COM7 is an example](art/port-en.svg)

Confirm the board when the browser asks again. Keep the cable connected until you see **Verified**.

**③ Talk to the board.** Click **Open console**, select the same port and click `status` to check for a reply. The actual installer below shows a simulated response.

![Buttons in the installer console with a simulated pair reply](screens/console-en.png)

**Already installed? Start at ③.** Words such as `pair` below are buttons in this window. In a terminal, type the same word and press Enter.

**No port?** Try a USB data cable and close other serial terminals. Check [USB driver instructions](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/get-started/establish-serial-connection.html). Protected boards are unsupported. Physical installation from this page is still pending verification.

<a id="connect"></a>
## 3. Get the sample on your phone

![Find the device, compare fingerprints, confirm access and import a file](art/pair-en.svg)

1. **Phone.** Turn on Bluetooth and open **Devices** in λx. Leave demo mode first. Allow Bluetooth or Nearby devices access if prompted.
2. **Computer.** Press `pair`. Once you see `LX pair 120s`, tap **Add device** on the phone within two minutes.
3. **Phone.** Pick the entry marked `LX · …` and tap **Confirm on device**. If several devices have similar names, put only your test board in pairing mode.
4. **Computer.** Press `pins`. Compare `device` with the device fingerprint on your phone and `phone` with the phone fingerprint. These long strings identify the two ends of the connection. Check **all 64 characters in each pair**. If either differs or you did not request pairing, enter `reject`. Keep the fingerprints private.

![These fingerprints are codes to compare on screen](art/compare-en.svg)

5. **Phone.** Tap **Both match**. On the board, send `status` and enter `match` when it shows `mode=3`. The comparison window lasts up to 60 seconds. If it expires, dismiss the old prompt and start again at step 2.
6. **Phone.** Check the requested access and tap **Confirm**. This example only offers reading. In **Devices**, open the board’s card and choose **Storage**. If you see **All files and tracks**, open that list.
7. Choose `Sample 01`, then **Import → Open record**. Start with low playback volume. You should hear a ten-second tone. It is built into the board and works without a microphone.

**You can stop when you hear the clip.** For a voice recording, you need **Button recorder**. If you installed the sample-only program, select Button recorder in [step 2](#browser) and check the connection before wiring.

![Close the console, unplug USB and check that the lights go out](art/unplug-en.svg)

Keep the phone paired. Click **Close** in the browser or press Ctrl+] in the terminal. Unplug USB and wait for all lights to go out.

<a id="wiring"></a>
## 4. Unplug power and connect the parts

Lay the board and microphone next to the breadboard. Slide the **socket end** of each jumper onto a metal pin on the board or mic. Push the **pin end** into the breadboard. Wire colors are up to you. Small tape labels at both ends help.

![Find the socket and metal pin on the jumper lead](art/jumper-en.svg)

### How a breadboard connects the holes

![Holes a through e in one numbered row connect inside the breadboard. The next row and the opposite side of the gap are separate.](art/rows-en.svg)

Place row 1 at the top. Each row of five holes on the left, a through e, is connected internally. Putting one wire in a8 and another in e8 joins them together. Holes a8 and a9 are separate. The center gap also breaks the connection. Use only a through e. Leave the long red and blue power rails empty.

![All 13 wires seen from above](bench/top.jpg)

**From above**　Seven jumpers go to the board and six to the microphone. The model follows the colors in the diagrams. Your wires can be different colors.

### Start with the button

![Connect e3 and e5 to the button, a3 and a5 to 6 and G](art/button-en.svg)

1. Insert one leg in **e3** and the other in **e5**. If your legs have a different spacing, use two empty rows that fit and move both jumper ends to the corresponding rows.
2. Connect the pin marked **6** on the left side of the board to **a3**. GPIO means a signal pin. GPIO6 reads the button.
3. Connect **G** at the bottom left of the board to **a5**. G and GND both mean ground. Putting the legs in the same row makes the button look permanently pressed.

### Connect the board, then the microphone

**Wire power first.** Connect 3V3 to a8 and the microphone VDD to e8. Row 10 joins the board G, microphone GND and L/R. **Leave 5V empty.**

![Use row 8 for 3V3, row 10 for GND and L/R](art/power-en.svg)

**Add three signal leads on each side.** Match the numbers 5, 4 and 7 on the board with SD, SCK and WS on the mic. Leave the intervening rows empty.

![Check SD on row 14, SCK on 18 and WS on 22](art/signals-en.svg)

**Check the whole layout.** The drawing includes the resistor you will add last.

![Board pin labels on the left, individual breadboard holes and resistor in the center, microphone connections on the right](art/map-en.svg)

J1 and J3 label the left and right headers. J1-4 is the fourth pin from the top on the left. Mic layouts vary. **Follow the names printed on your module** even if their order differs from the drawing. Finish each row before moving on.

| Start on the board | Breadboard | Connect to | What it does |
| --- | --- | --- | --- |
| J1-6 · 6 | a3 ↔ e3 | Button leg | Detect a press |
| J1-22 · G | a5 ↔ e5 | Other leg | Button ground |
| J1-1 · **3V3** | a8 ↔ e8 | VDD or 3V3 | Supply power |
| J3-1 · G | a10 ↔ e10 | GND | Mic ground |
| Same row 10 | d10 | L/R | Select the left channel |
| J1-5 · 5 | a14 ↔ e14 | SD or DOUT | Audio from the mic |
| J1-4 · 4 | a18 ↔ e18 | SCK or BCLK | Clock from the board |
| J1-7 · 7 | a22 ↔ e22 | WS or LRCLK | Identify left and right slots |

**Add the resistor last.** Put one lead of the 100 kΩ resistor in **c10** and the other in **c14**. Either orientation works. This holds the data line low while the mic releases it. A plain jumper here would short SD to ground. See the [microphone manufacturer’s connection example](https://product.tdk.com/system/files/dam/doc/product/sw_piezo/mic/mems-mic/data_sheet/inmp441.pdf).

![Row 10 joins the two ground pins, L/R and a resistor lead. The other resistor lead goes to row 14.](art/detail-en.svg)

![Close-up of the button in e3 and e5 and the resistor in c10 and c14](bench/detail.jpg)

**Final check**　The black button uses e3 and e5. The blue resistor uses c10 and c14. The microphone GND and L/R leads share row 10 at e10 and d10.

**Before restoring power**, row 8 should contain only 3V3 and VDD. Row 10 should contain G from the board, one resistor lead, L/R and GND. **Leave 5V unused.** L/R fixes the mic to the left channel. WS receives timing pulses from the board. Keep the tiny sound port clear of tape and the desk.

**[Record a conversation and follow it live →](LIVE.en.md#esp)**　The short recording below checks wiring and pairing.

<a id="record"></a>
## 5. Record your voice and bring it back to the phone

Use your own voice. Explain the exercise to anyone nearby and get consent first. You will check the level once, then make a separate recording. Each time you send a command, check that the RGB LED turns red before pressing the button. The power light that comes on with USB is a separate indicator.

![Check the level, capture a short clip, then import it within five minutes](art/take-en.svg)

1. **Disconnect temporarily.** If you can do so without interrupting other devices, turn Bluetooth off in the phone’s Settings. Keep the pairing. Leave the device in the app.

2. **Restore power.** Plug USB into UART. Use only the method you chose for installation.

- **Browser**　Use **Open console** and select the same port. Skip installation.
- **Windows native build**　[Find the current port](#native) and replace COM7 in `python kit.py monitor --port COM7`.
- **Mac or Linux terminal**　[Open the serial terminal](#flash) again. Only WSL 2 users need to [reattach USB](#windows-usb).

Press `status` and look for `mode=0`, `controllers=1` and `serving=0`. One phone should be paired and none actively connected.

![Wait for red, hold the button while speaking and release when the light goes out](art/hold-en.svg)

3. **Check the level.** Press `meter`. When the RGB LED turns red, press the button within 15 seconds. Count to three while holding it until the light goes out, about 3 to 4 seconds. Look for changing `LX level` numbers followed by `LX meter done, nothing saved`. The meter discards the samples.
4. **Record.** Release the button and enter `capture`. Check for red again, then press and hold. Allow about 0.3 seconds for the mic to settle before speaking. Release after the light goes out. Releasing early cancels the take. If the light never turns red, leave the button alone and unplug the board.

![Keep USB connected and import Button test on the same phone](art/finish-en.svg)

5. **Keep USB connected.** `LX RAM WAV 3 s.` means the board has a three-second clip in temporary memory. Unplugging it or reopening a serial port that resets the board loses the clip.
6. **Use the same phone within five minutes.** Restore Bluetooth, open the paired board in **Devices** and return to **Storage**. Select `Button test` this time. Tap **Import** and keep the connection open until it finishes. Listen with **Open record** or find the clip in **Recordings**.

**What stays on the board?** It holds one temporary 96,044-byte mono WAV at 16 kHz. Once reading starts, closing the file or disconnecting removes the temporary copy. Make another recording if the transfer breaks. Before import, `clear` discards it. Manage any copy already imported on the phone separately.

**7. Read your words.** [Check credit and create an API key](AI.en.md#billing). Open [your imported three-second clip](AI.en.md#imported), tap **⋯ → Analyze recording → Transcribe → Analyze** and inspect the transcript. The test tone contains no speech.

<a id="help"></a>
## 6. If something goes wrong

| Symptom | What to try |
| --- | --- |
| No new port | Try a data cable in the UART socket. Check the [serial connection guide](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/get-started/establish-serial-connection.html) for drivers. |
| `Could not open port` | Close other serial monitors and find the port again. Check your Linux user’s access to serial devices. |
| Stuck at `Connecting…` | Hold BOOT on the board, tap RST and release BOOT. Retry flashing, then tap RST. The breadboard button has a different job. |
| No board in the app | Exit demo mode. For a new board, enter `pair` again and tap **Scan again**. For a paired board use the existing entry. |
| `LX unknown command` | Type lower-case commands. If `help` lacks `meter`, check the build. The INMP441 needs `--mode inmp441`. |
| `LX use one paired phone…` | Send `status`. For zero registrations, go back to step 3. If connected, start step 5 again. If several phones are enrolled, use a dedicated board and keep other people’s registrations intact. |
| No red RGB indicator | Stop. Check the board revision and confirm the LED uses GPIO38. |
| `LX cancelled or no signal` | Hold until the light goes out. With USB unplugged, check L/R on row 10, SD on 14, SCK on 18 and WS on 22. |
| Only the sample appears | `meter` discards the audio. Check for the `capture` success message and five-minute window. Reopen the paired board’s file list. |

## Developer setup for editing the code

If you used the browser above, there is no need to reinstall. A **build** creates the program on your computer. Writing it to the board is a separate step.

[To use Arduino on ESP32](#arduino), set up the environment below. The browser installer is enough for the standard project.

<a id="native"></a>
### Build your changes directly on Windows

![Build on disk, write to the board, then use the console](art/build-en.svg)

![Find the kit folder, check the build result and identify the new COM port](art/native-en.svg)

**First use**　Follow [Espressif’s Windows installer guide](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/get-started/windows-setup.html). Choose **ESP-IDF 5.5.6** and **ESP32-S3**. Extract the [source ZIP](https://github.com/pkh31337/lx-device-kit/releases/download/v0.7.0/lx-device-kit-0.7.0.zip) into a fresh folder so you can see `C:\lx\kit.py`. Keep paths short and free of spaces. You can skip WSL 2, Ubuntu and a host C compiler.

**Build without a board**　Open **ESP-IDF 5.5.6 PowerShell** from the Start menu. Run one line at a time.

```powershell
cd C:\lx
python kit.py sample
python kit.py build --mode inmp441 --out C:\lx-build
```

Look for `Checked inmp441 example` and the four files listed below. Choose another output folder if one already exists. Skip `kit.py check` here. It runs separate host developer tests.

**When your board arrives**　Run `python kit.py ports` before and after connecting the board's UART socket. Use the new port in both lines instead of the example `COM7`.

```powershell
python kit.py install --mode inmp441 --out C:\lx-install --port COM7
python kit.py monitor --port COM7
```

The first line rebuilds and verifies a fresh image. Only type `INSTALL COM7` with the correct number if you want to replace the program on this spare board. Enter alone cancels. After installation, run the second line. When `status` answers, continue to [step 3](#connect). Close the terminal with Ctrl+]. After wiring, check the port again and use monitor only.

<a id="unix"></a>
### Build on Mac or Linux

**Optional WSL 2 route**　[Set up Ubuntu](START.en.md#wsl) and follow the Ubuntu instructions below.

In **Releases** on GitHub, download `lx-device-kit-0.7.0.zip`. Extract it into a folder called `lx-kit` inside your home folder. Opening `lx-kit` should immediately show `kit.py` and `examples`. The commands below use `$HOME` for the home folder. Keep spaces out of the path.

Open a terminal, the window for typing commands on your computer. Run the lines in order, in the same window. Stop at any error before continuing. Skip tools you already have.

**Mac.** Request the command line tools and finish the installation dialog before continuing.

```sh
xcode-select --install
```

With [Homebrew](https://brew.sh/) installed, use the following command. Check that `python3 --version` reports 3.11 or later. The example was checked with Python 3.12.

```sh
brew install python cmake ninja dfu-util
```

**Ubuntu.** Use an environment with Python 3.11 or later. Skip this block on a Mac.

```sh
sudo apt-get update
sudo apt-get install build-essential git wget flex bison gperf python3 python3-pip python3-venv cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0
```

**Mac and Ubuntu.** ESP-IDF turns the source code into a program the ESP32-S3 can run. Install [ESP-IDF 5.5.6](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/get-started/linux-macos-setup.html) with the commands below. This requires internet access. If you already have this version, use your installation path in the next step.

```sh
mkdir -p "$HOME/esp"
cd "$HOME/esp"
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git esp-idf-v5.5.6
cd esp-idf-v5.5.6
./install.sh esp32s3
```

### Build the program

Start in a fresh terminal. The second line saves the location of your current Python because ESP-IDF can switch to a different one. Include the dot and the space at the start of the third line.

```sh
cd "$HOME/lx-kit"
KIT_PYTHON="$(python3 -c 'import sys; assert sys.version_info >= (3,11); print(sys.executable)')"
. "$HOME/esp/esp-idf-v5.5.6/export.sh"
idf.py --version
"$KIT_PYTHON" kit.py doctor
"$KIT_PYTHON" kit.py check
```

Look for `v5.5.6` and `LX Device Kit checks passed`. So far you have tested the sample on your computer. If you see `virtual environment ... not found`, first [check which Python ESP-IDF uses](#python).

![Doctor locates tools and check verifies the sample transfer](art/terminal-en.svg)

Now build the program for your microphone.

```sh
"$KIT_PYTHON" kit.py build --mode inmp441 --out ../lx-build
```

Wait for `Checked inmp441 example`. The new `lx-build` folder sits next to `lx-kit`. If the folder already exists, choose a new name here and use the same name when flashing below.

**Check the build folder.** Keep the recorder program `lx_starter.bin`, startup code `bootloader/bootloader.bin` and storage layout `partition_table/partition-table.bin` together in `lx-build`. The file named `flash_args` tells the installer where each one goes. You can get this far with the board unplugged.

<a id="windows-usb"></a>
### Connect USB to Ubuntu only if you chose WSL 2

**On a Mac or native Linux, [find the port](#port).** If you have no board yet, you can stop here.

**Once per PC.** The `usbipd-win` tool connects a Windows USB device to Ubuntu. Check [Microsoft’s USB guide](https://learn.microsoft.com/en-us/windows/wsl/connect-usb) for prerequisites. Save your work, then run this in **administrator PowerShell** to install the tool. After a restart, repeat the `cd`, Python path and `export.sh` lines in [Build the program](#unix) in Ubuntu. Keep the files you already built.

```powershell
winget install --interactive --exact dorssel.usbipd-win
```

**Which USB device is the board?** Keep Ubuntu open and disconnect other boards. With the board unplugged and no jumpers attached, run `python -m serial.tools.list_ports -v` in Ubuntu. Then run this in **administrator PowerShell**.

```powershell
usbipd list
```

Connect a USB data cable to **UART** on the board. Run `usbipd list` again. Read the **BUSID** on the one new line. Stop if you cannot identify it.

**Administrator PowerShell.** For `Not shared`, enter the lines one at a time. Type the BUSID when prompted. Skip this step if it says `Shared`. Sharing persists after unplugging.

```powershell
$board = Read-Host "Board BUSID"
usbipd bind --busid $board
```

**Regular PowerShell.** Attach only the board. Windows programs cannot use the port while it is attached to WSL.

```powershell
$board = Read-Host "Board BUSID"
usbipd attach --wsl --busid $board
usbipd list
```

Once it says `Attached`, run `python -m serial.tools.list_ports -v` again in **Ubuntu**. Use the new Linux path, such as `/dev/ttyUSB0`, for [installation](#flash). The BUSID and Windows COM number are separate identifiers. [Troubleshoot USB](#usb-help) if the port is missing.

**Each time you reconnect the cable**, check the current BUSID with `usbipd list`. If it says `Shared`, repeat only the **regular PowerShell** step above. Check the port path again in Ubuntu.

<a id="port"></a>

### Find the right USB port

![With the antenna at the top, locate the UART connector on the left, the header pins and the RGB indicator](art/pins-en.svg)

1. Unplug other development boards and serial devices. **Leave all jumper wires off the board.**
2. Run the command below once. An empty list is fine.
3. Face the board toward you with the antenna up. Use a data cable to connect the **UART** socket on the left of the reference board to the computer.
4. Run the command again. The new line starts with the name of your board’s port.

```sh
python -m serial.tools.list_ports -v
```

On macOS it may look like `/dev/cu.usbserial-…`. On Linux it may be `/dev/ttyUSB0`. If you cannot identify the new port, check the cable and UART socket before proceeding.

<a id="flash"></a>

### Flash the board and talk to it

**Use a blank development board dedicated to this exercise.** Flashing replaces the bootloader and partition table. Do not run this on a recorder in use or any board containing data you need to keep.

Replace `/dev/your-board` with the port you found. For example, if the new port is `/dev/ttyUSB0`, type `PORT=/dev/ttyUSB0` on the first line.

```sh
PORT=/dev/your-board
(cd ../lx-build && python -m esptool --chip esp32s3 -p "$PORT" -b 460800 write_flash "@flash_args")
```

After writing and verification finish successfully, open the serial console below. The number 115200 is the speed of the connection.

```sh
python -m serial.tools.miniterm "$PORT" 115200
```

Now type **only the command for the board** and press Return. You may not see your own typing. Send `status`. A fresh board should report `mode=0 caps=1 controllers=0 serving=0`. Send `help` and check for `meter` and `capture`. Leave the window open. To return to computer commands later, press **Ctrl+]**.

[Return to step 3 and play the sample](#connect)

<a id="usb-help"></a>
### If the board is missing in WSL 2

- **Windows.** Look for version 2 in `wsl -l -v` and `Attached` in `usbipd list`. Close any Windows programs using the port.
- **Ubuntu.** If the port appears but reports `Permission denied`, use `ls -l /dev/ttyUSB0` with the actual path. Only if the device belongs to `dialout` and `id -nG` does not include that group, run `sudo usermod -aG dialout "$USER"`. Save your work, log out of Ubuntu, reopen it and [check USB again](#windows-usb). [Espressif serial guide](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/get-started/establish-serial-connection.html)
- **When finished**, complete the phone transfer and close the console with `Ctrl+]`. Check the current BUSID with `usbipd list` in PowerShell. Use `usbipd detach --busid $board` to disconnect it. To remove sharing you enabled, run `usbipd unbind --busid $board` in administrator PowerShell. In a new window, set `$board = Read-Host "Board BUSID"` first. [USB connection and disconnection](https://github.com/dorssel/usbipd-win/wiki/WSL-support)

<a id="python"></a>
### ESP-IDF cannot find its Python environment

If you already have ESP-IDF and see `virtual environment ... not found`, open a fresh terminal. Run the `cd` and `KIT_PYTHON=...` lines from [Build the program](#unix), then look for an installed environment.

```sh
ls -d "$HOME"/.espressif/python_env/idf5.5_*/bin/activate
```

For example, if you see `idf5.5_py3.9_env`, activate it as shown below. Use the actual folder you found. If no path appears, revisit [tool installation](#install) and check the `./install.sh esp32s3` step in your ESP-IDF directory.

```sh
. "$HOME/.espressif/python_env/idf5.5_py3.9_env/bin/activate"
. "$HOME/esp/esp-idf-v5.5.6/export.sh"
idf.py --version
```

When you see `v5.5.6`, resume at `doctor`. Run `kit.py` with the saved `"$KIT_PYTHON"`. Keep the `python -m` commands for flashing and serial access as written. Stay in `inmp441` mode for this microphone.

[Other modules and buttons](FIELD.en.md) · [Load the rest of a long list](PORTING.en.md#practice) · [Port the kit to another device](PORTING.en.md)

<a id="arduino"></a>
## Optional · Use Arduino code on the ESP32-S3

If you want Arduino's setup and loop with a direct Bluetooth connection, use the [seven ESP32 parts](#parts) and [thirteen jumpers](#wiring).

Use an **ESP32-S3-DevKitC-1 v1.1 N16R8**. The [starter](../examples/arduino/starter.cpp) builds [Arduino-ESP32 3.3.7](https://github.com/espressif/arduino-esp32/releases/tag/3.3.7) inside ESP-IDF. Keep the Uno sketch and Nano ESP32 separate.

1. Open the ESP-IDF 5.5.6 environment on [Windows](#native) or [Mac or Linux](#unix). Stop before the regular example build, in the folder containing `kit.py`.
2. Run the first command only if there is no sibling folder named `arduino`. The second must print `c94a9a59dfc294e99a0637cb39a855b8d3e472b5`.

```sh
git clone --branch 3.3.7 --depth 1 https://github.com/espressif/arduino-esp32.git ../arduino
git -C ../arduino rev-parse HEAD
```

**Windows**　The first command compiles. After `Checked inmp441 example`, [find your port](#native). For the next two lines substitute your port for COM7. Use only a spare board you can overwrite. Installation builds again in a new folder.

```powershell
python kit.py build --arduino ../arduino --mode inmp441 --out ../arduino-check
python kit.py install --arduino ../arduino --mode inmp441 --out ../arduino-flash --port COM7
python kit.py monitor --port COM7
```

**Mac or Linux**　Build below, then [identify the port](#port) and [install](#flash). Use a fresh folder. If you change `../lx-build`, change the path in the install command too.

```sh
"$KIT_PYTHON" kit.py build --arduino ../arduino --mode inmp441 --out ../lx-build
```

3. [Pair your phone](#connect) and [wire the board](#wiring). [Check input and record](#record) with `meter`, then `capture`. On this board hold the button until the red light goes out.
4. Keep USB connected and the console open. Within five minutes choose **Storage → Button test → Import**. Play the clip, then [add the API key in λx and transcribe it](AI.en.md#imported).


**Source builds** download [Espressif Audio Codec 2.6.2](https://components.espressif.com/components/espressif/esp_audio_codec/versions/2.6.2) for microphone modes and check its digest. For offline builds, set `ESP_AUDIO_CODEC_ZIP` to the downloaded archive. For use with ESP32-S3 only.
