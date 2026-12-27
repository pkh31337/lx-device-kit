# Arduino와 Raspberry Pi로 녹음하고 λx에서 받아쓰기

[English](PORTING.en.md) · [첫 화면과 앱 설치](../README.md) · [부품값 비교](#cost) · [UNO](#uno) · [Pi](#pi) · [Arduino로 ESP32 쓰기](#arduino) · [폰에서 듣기](#listen) · [직접 이식](#custom)

**“금요일 세 시에 만나요.”** 책상에서 버튼을 누르고 이 말을 해 보세요. 폰의 λx에서 방금 한 말을 다시 듣고, **텍스트** 탭에 문장이 보이면 실습이 끝납니다. 각 보드는 3초씩 한 번 녹음합니다. 녹음을 폰으로 가져온 다음 받아쓰기를 실행합니다. [말하는 동안 글을 보려면 폰으로 녹음하세요.](AI.md)

![버튼 녹음에서 폰으로 가져오기와 받아쓰기까지](art/voice-path-ko.svg)

**먼저 폰을 준비하세요.** [λx 설치](../README.md) 후 [결제 화면 5장](AI.md#billing) → [OpenAI API 키 만들기](AI.md#openai) → [λx에 붙여넣기](AI.md#phone)를 따라 하세요. 키는 본인 폰의 λx에만 넣으세요. 보드나 컴퓨터에 넣지 않습니다. 재생까지는 무료이고, OpenAI를 이용해 받아쓰면 선택한 녹음이 전송되고 API 이용료가 듭니다. 주변 사람이 있다면 녹음과 전송에 동의를 먼저 받으세요.

<a id="cost"></a>
## 가진 보드로 어디까지 할 수 있나요?

| 가진 것 | 녹음해서 폰으로 보내는 방법 | 전부 살 때 |
| --- | --- | ---: |
| [Arduino UNO R3](#uno) | 마이크 → UNO → USB로 컴퓨터 → 블루투스로 λx | **19,884원** |
| [Raspberry Pi 4 Model B](#pi) | 마이크 → Pi → 블루투스로 λx | **215,676원** |
| [Arduino로 개발할 ESP32-S3](#arduino) | 마이크 → ESP32-S3 → 블루투스로 λx | **56,413원** |
| [컴퓨터와 폰](START.md#computer-mic) | 컴퓨터 마이크 → 블루투스로 λx | **추가 부품 0원** |

이미 UNO가 있고 컴퓨터를 켜 둘 수 있다면 첫 줄이 가장 저렴합니다. Pi에 운영체제와 전원이 준비돼 있다면 **마이크 등 5종 27,656원**만 추가하세요. 처음부터 부품을 산다면 [브라우저로 설치하는 ESP32-S3](ESP32.md#browser)가 편합니다. UNO용과 Pi용 마이크가 다르니 한 가지 길만 고르세요.

**가격을 읽는 법**　2026년 12월 27일 AliExpress 한국어 판매 화면에서 고른 옵션과 묶음 전체 가격입니다. 신규 회원 할인이 있으면 표시된 원가를 썼습니다. UNO와 Pi의 아래 품목은 조회 당시 무료 배송, ESP32-S3는 배송비 6,203원을 포함했습니다. 폰과 컴퓨터, 납땜 비용, Pi 초기 설정용 장비, API 요금은 제외했습니다. 결제 전에 현재 가격과 배송지를 다시 확인하세요. 사진은 판매 옵션 예시입니다.

**공통 준비**　[소스 ZIP](../README.md#downloads)을 받아 압축을 풀고 `kit.py`가 있는 폴더를 여세요. 이 글의 명령은 모두 그 폴더에서 실행합니다. 코드를 바꿀 때는 [Claude Code와 Codex에 부탁할 내용](#agent-voice)을 복사하세요.

<a id="uno"></a>
## Arduino UNO R3로 내 목소리 녹음하기

![UNO R3의 USB 단자가 위로 향하고 오른쪽 빵판에 버튼과 MAX4466이 연결된 조립도](bench/uno-assembly.jpg)

왼쪽은 **UNO R3**, 오른쪽은 선을 꽂아 연결하는 **빵판**입니다. 검은 버튼을 누르면 보라색 마이크가 소리를 받고 UNO가 USB 선으로 컴퓨터에 보냅니다. UNO R3에는 블루투스가 없어 컴퓨터가 폰과 통신합니다. **컴퓨터의 마이크는 쓰지 않습니다.** UNO R4, Nano, Uno Q는 이 예제를 그대로 쓸 수 없습니다.

### 1. 부품 다섯 가지 고르기

| 부품 | 고를 옵션 | 가격 |
| :---: | --- | ---: |
| ![UNO 호환 보드와 USB 선](https://ae-pic-a1.aliexpress-media.com/kf/S52d97b1fbda14e939cff9ab8b7fb0cccE.jpg_120x120q75.jpg)<br>[UNO 호환 보드와 USB 선](https://www.aliexpress.com/item/1005010462990932.html) | With cable · ATmega328P · 16 MHz | **₩6,917** |
| ![마이크와 증폭기](https://ae-pic-a1.aliexpress-media.com/kf/Sfaeeca4e16ad4c6e83191d08c82bb282o.jpg_120x120q75.jpg)<br>[마이크와 증폭기](https://www.aliexpress.com/item/1005007483195353.html) | 1pc · GY-MAX4466 · OUT / GND / VCC | **₩2,448** |
| ![버튼 50개 중 1개 사용](https://ae-pic-a1.aliexpress-media.com/kf/S9835a78ed5cc4b27877f45dad3779c074.jpg_120x120q75.jpg)<br>[버튼 50개 중 1개 사용](https://www.aliexpress.com/item/1005009294660310.html) | 6×6×6 mm · 2 PIN | **₩2,905** |
| ![빵판 1개](https://ae-pic-a1.aliexpress-media.com/kf/S1d3bde077ca34a1d94ef4d00755a7945J.jpg_120x120q75.jpg)<br>[빵판 1개](https://www.aliexpress.com/item/1005012767719623.html) | 400 holes white | **₩5,453** |
| ![양쪽에 핀이 달린 선 40개 중 5개 사용](https://ae-pic-a1.aliexpress-media.com/kf/Se190f641b76b41f8ab79a7533d68da7cA.jpg_120x120q75.jpg)<br>[양쪽에 핀이 달린 선 40개 중 5개 사용](https://www.aliexpress.com/item/1005006205169394.html) | M-M(20CM) 40PCS | **₩2,161** |

합계 **19,884원**입니다. 보드와 선이 있으면 **12,967원**입니다. 다른 판매처의 [R3 SMD with cable 7,445원](https://www.aliexpress.com/item/1005008755502272.html)을 고르면 합계 **20,412원**입니다. USB 단자 모양과 16 MHz ATmega328P 표기를 확인하세요.

![핀을 따로 주는 모듈과 핀이 붙어 있는 모듈](art/header-ko.svg)

**마이크는 금속 원통까지 달려 있어야 합니다.** 구멍 세 개와 핀을 따로 주는 상품은 핀을 납땜해야 합니다. 위 예시도 핀이 따로 보입니다. 도구가 없다면 [핀을 붙여 파는 모듈](https://www.aliexpress.com/w/wholesale-MAX4466-soldered-header.html)을 찾거나 판매자에게 조립을 요청하세요. 구멍에 선을 걸치기만 하면 소리가 끊깁니다.

### 2. USB 선만 연결해서 프로그램 넣기

1. [Arduino IDE](https://www.arduino.cc/en/software/)를 설치하고 **파일 → 열기**에서 [examples/UnoMic/UnoMic.ino](../examples/UnoMic/UnoMic.ino)를 여세요. 이 파일이 UNO에 넣을 프로그램입니다.
2. **도구 → 보드 → Arduino AVR Boards → Arduino Uno**를 고르세요. 없으면 보드 매니저에서 **Arduino AVR Boards**를 설치합니다. 왼쪽 위 체크 표시로 컴파일해 보세요. 여기까지는 보드가 없어도 됩니다.
3. 기존 프로그램을 덮어써도 되는 실습용 UNO만 연결하세요. **도구 → 포트**에서 방금 생긴 항목을 고르고 이름을 적어 둡니다. Windows에서는 `COM7`, Mac에서는 `/dev/cu.usbserial-…`처럼 보입니다. 옆의 오른쪽 화살표를 눌러 업로드합니다. 업로드가 끝나면 **시리얼 모니터를 닫고 USB를 빼세요.**

### 3. 선 다섯 개 꽂기

![위에서 본 UNO와 빵판](bench/uno-top.jpg)

USB 단자가 위를 향하게 놓습니다. 빵판에서 숫자가 같은 **a부터 e까지 다섯 구멍**은 안에서 서로 이어집니다. 가운데 골 건너편과 양쪽의 길쭉한 전원 줄은 쓰지 않습니다.

![UNO의 각 핀에서 빵판을 거쳐 버튼과 마이크로 가는 길](art/uno-map-ko.svg)

| UNO에 꽂을 곳 | 선 반대쪽 | 같은 줄에 꽂을 부품 |
| --- | --- | --- |
| 오른쪽 숫자 **2** | a3 | e3 버튼 다리 하나 |
| 오른쪽 **GND** | a5 | e5 버튼의 다른 다리 |
| 왼쪽 **A0** | a18 | e18 마이크 OUT |
| 왼쪽 **GND** | a19 | e19 마이크 GND |
| 왼쪽 **3.3V** | a20 | e20 마이크 VCC |

![마이크에 적힌 OUT, GND, VCC 세 글자를 대조하는 확대도](bench/uno-detail.jpg)

**방향보다 글자가 중요합니다.** 모듈의 핀 순서가 다르면 각 선도 글자에 맞춰 옮기세요. OUT은 소리, GND는 공통 기준, VCC는 전원입니다. A0와 숫자 0은 서로 다릅니다. [UNO 핀 그림](https://docs.arduino.cc/resources/pinouts/A000066-full-pinout.pdf) · [마이크 배선 예](https://learn.adafruit.com/adafruit-microphone-amplifier-breakout/assembly-and-wiring)

### 4. 컴퓨터에 연결 도구 설치하기

[Python 3.12](https://www.python.org/downloads/release/python-31210/)를 준비하세요. 아래에서 **내 컴퓨터에 해당하는 한 상자만** 실행합니다. 처음 한 번만 설치하면 됩니다.

**Windows 11**　폴더에서 마우스 오른쪽 버튼 → 터미널에서 열기를 선택합니다. PowerShell에 한 줄씩 넣으세요.

```powershell
py -3.12 -m venv ..\lx-uno
..\lx-uno\Scripts\python.exe -m pip install -r reference\python\windows.txt pyserial==3.5
..\lx-uno\Scripts\python.exe -m serial.tools.list_ports
```

**Mac 또는 Linux**　[Mac에서 폴더 여는 법](START.md#mac)을 참고하세요. 새 창을 열 때는 두 번째 줄부터 실행합니다.

```sh
python3.12 -m venv ../lx-uno
. ../lx-uno/bin/activate
python -m pip install -r reference/python/requirements.txt pyserial==3.5
python -m serial.tools.list_ports
```

### 5. 녹음하고 보내기

배선을 확인하고 USB를 다시 꽂은 다음, 마지막 줄의 포트 조회를 한 번 더 실행하세요. 새로 생긴 이름으로 아래의 **COM7** 또는 **/dev/cu.usbserial-110**을 바꿉니다. Linux에서는 `/dev/ttyUSB0`처럼 보일 수 있습니다.

```powershell
..\lx-uno\Scripts\python.exe reference\python\bench.py uno --mic --port COM7
```

```sh
python reference/python/bench.py uno --mic --port /dev/cu.usbserial-110
```

1. 버튼에서 손을 떼고 `RECORD`를 입력한 뒤 Enter를 누릅니다. USB 연결 직후 불이 잠깐 깜박일 수 있습니다.
2. **PRESS**가 나온 뒤 20초 안에 빵판 버튼을 한 번 누릅니다. UNO의 **L** 표시등이 켜진 동안 “금요일 세 시에 만나요”라고 말하세요. 3초 뒤 알아서 끝납니다.
3. **WAV 96044 bytes**가 보이면 녹음이 준비됐습니다. [폰으로 가져와 받아쓰기](#listen)를 계속하세요. 다시 녹음하려면 빈칸에서 Enter를 누르고 같은 명령을 다시 실행합니다.

**직접 고칠 때**　[스케치](../examples/UnoMic/UnoMic.ino)는 1초에 8,000번 A0를 읽습니다. UNO가 보낸 24,000바이트를 [컴퓨터 프로그램](../reference/python/bench.py)이 검사하고 16 kHz 모노 WAV로 바꿉니다. 원래 음질은 8 kHz에 해당합니다. [Arduino CLI](https://docs.arduino.cc/arduino-cli/installation/)가 있다면 `arduino-cli core install arduino:avr@1.8.8` 후 `arduino-cli compile --fqbn arduino:avr:uno examples/UnoMic`으로 쓰기 전에 검사할 수 있습니다.

<a id="pi"></a>
## Raspberry Pi 4에서 컴퓨터 없이 폰으로 보내기

![Pi 4B에 버튼과 디지털 마이크를 연결한 조립도](bench/pi-assembly.jpg)

Pi 자체가 작은 컴퓨터입니다. **Raspberry Pi 4 Model B**에 설치하는 Linux 프로그램과 내장 블루투스를 씁니다. Pi Pico, Pico W, Pi 5에는 아래 절차를 그대로 적용하지 마세요.

### 1. 이미 가진 부품은 빼고 주문하세요

| 부품 | 고를 옵션 | 가격 |
| :---: | --- | ---: |
| ![Pi 4B 2GB 보드](https://ae-pic-a1.aliexpress-media.com/kf/S2128c7fb23904f80be0a8c13de31ec56g.jpg_120x120q75.jpg)<br>[Pi 4B 2GB 보드](https://www.aliexpress.com/item/1005008226595947.html) | 4B Board · RAM 2GB | **₩157,127** |
| ![USB-C 전원](https://ae-pic-a1.aliexpress-media.com/kf/S207ef29ffe7b431bb4974f039d753898j.jpg_120x120q75.jpg)<br>[USB-C 전원](https://www.aliexpress.com/item/1005008460638560.html) | EU · 5.1V 3A | **₩17,100** |
| ![운영체제를 담는 microSD](https://ae-pic-a1.aliexpress-media.com/kf/S6cb79be046b14fb488b4bdecb4e830172.jpg_120x120q75.jpg)<br>[운영체제를 담는 microSD](https://www.aliexpress.com/item/1005007498167692.html) | 32GB · microSD | **₩13,793** |
| ![핀을 붙인 마이크](https://ae-pic-a1.aliexpress-media.com/kf/S4510c78fa4ab46acb6b421dfbf91f1696.jpg_120x120q75.jpg)<br>[핀을 붙인 마이크](https://www.aliexpress.com/item/1005010794748755.html) | INMP441 · Pin Welding | **₩14,270** |
| ![버튼 50개 중 1개 사용](https://ae-pic-a1.aliexpress-media.com/kf/S9835a78ed5cc4b27877f45dad3779c074.jpg_120x120q75.jpg)<br>[버튼 50개 중 1개 사용](https://www.aliexpress.com/item/1005009294660310.html) | 6×6×6 mm · 2 PIN | **₩2,905** |
| ![빵판 1개](https://ae-pic-a1.aliexpress-media.com/kf/S1d3bde077ca34a1d94ef4d00755a7945J.jpg_120x120q75.jpg)<br>[빵판 1개](https://www.aliexpress.com/item/1005012767719623.html) | 400 holes white | **₩5,453** |
| ![한쪽에만 핀이 달린 선 40개 중 13개 사용](https://ae-pic-a1.aliexpress-media.com/kf/S71bbf130435441dfb2fd199c78d92f7ey.jpg_120x120q75.jpg)<br>[한쪽에만 핀이 달린 선 40개 중 13개 사용](https://www.aliexpress.com/item/1005006205169394.html) | M-F(20CM) 40PCS | **₩2,086** |
| ![저항 100개 중 1개 사용](https://ae-pic-a1.aliexpress-media.com/kf/S9fbc9264d67e4845beea1cf91a369d8cH.jpg_120x120q75.jpg)<br>[저항 100개 중 1개 사용](https://www.aliexpress.com/item/1005005305821597.html) | 100K · ¼ W · 1% | **₩2,942** |

Pi 4B 2GB와 전원, 카드가 **188,020원**, 나머지가 **27,656원**입니다. 합계 **215,676원**입니다. [다른 판매처의 Pi 4 2GB 161,200원](https://www.aliexpress.com/item/1005008690262033.html)을 고르면 **219,749원**입니다. Pi 가격은 국내 판매처와도 비교하세요. 카드 리더, 모니터, micro-HDMI 선, 키보드와 마우스는 이미 있다고 보았습니다. 전원은 사용 지역의 플러그와 안전 인증을 확인하세요.

### 2. Pi에서 명령을 입력할 준비하기

1. 이미 Pi OS가 실행된다면 카드를 다시 쓰지 마세요. 처음이라면 컴퓨터에서 [Raspberry Pi Imager](https://www.raspberrypi.com/software/)를 열고 **Raspberry Pi 4 → Raspberry Pi OS (64-bit) → 비어 있는 microSD**를 선택합니다. 쓰기를 시작하면 선택한 카드가 지워집니다. 계정과 Wi-Fi를 설정하세요.
2. Pi 전원을 빼고 카드를 꽂으세요. 화면과 키보드를 연결한 뒤 전원을 켜세요. [처음 시작하는 방법](https://www.raspberrypi.com/documentation/computers/getting-started.html)을 참고하세요.
3. 이제부터 **Pi 화면에서** [소스 ZIP](../README.md#downloads)을 받아 압축을 풉니다. 파일 관리자에서 `kit.py`가 보이는 폴더의 빈 곳을 오른쪽 클릭하고 터미널을 여세요.

```sh
sudo apt update
sudo apt install python3-venv python3-gpiozero python3-lgpio alsa-utils bluez
python3 -m venv --system-site-packages ../lx-pi
. ../lx-pi/bin/activate
python -m pip install -r reference/python/requirements.txt
pinout
bluetoothctl show
```

`pinout`은 아래 그림과 비교할 핀 배치를 보여 줍니다. 블루투스는 **Powered: yes**인지 확인하세요. 꺼져 있으면 화면 위의 블루투스 메뉴에서 켭니다.

### 3. 디지털 마이크 입력 준비하기

`ls /boot/firmware/overlays/adau7002-simple.dtbo`로 파일이 있는지 확인하세요. 이 설정은 Pi가 마이크의 박자를 만들고 디지털 소리를 읽도록 합니다. 설정 이름은 소리 입력 방식에서 왔습니다. 별도 ADAU7002 부품을 살 필요는 없습니다.

1. [부팅 설정](https://www.raspberrypi.com/documentation/computers/config_txt.html)을 열기 전에 `sudo cp -n /boot/firmware/config.txt /boot/firmware/config.txt.before-lx`로 원본을 남깁니다.
2. `sudo nano /boot/firmware/config.txt`로 열고 **파일 끝의 [all] 아래**에 다음 한 줄만 추가합니다. 이미 있으면 중복해서 쓰지 마세요. 다른 I²S 음향 장치가 있다면 여기서 멈추고 핀과 드라이버 충돌을 먼저 확인하세요.

```ini
dtoverlay=adau7002-simple
```

3. Ctrl+O, Enter, Ctrl+X 순서로 저장하고 닫습니다. `sudo poweroff`를 실행하고 종료가 끝나면 USB-C 전원을 뺍니다. 원상 복구할 때는 이번에 추가한 한 줄만 지우고 재부팅하세요.

### 4. 40개 핀 중 일곱 곳만 연결하기

![위에서 본 Pi와 빵판. USB 포트가 아래쪽에 있다](bench/pi-top.jpg)

큰 USB 단자를 아래로 두세요. 오른쪽에 긴 두 줄이 보입니다. **왼쪽 맨 위가 1번**, 오른쪽 맨 위가 2번입니다. GPIO는 프로그램에서 부르는 이름입니다. 선을 꽂을 때는 표의 **물리 핀** 숫자를 세세요.

![Pi 핀 1, 6, 9, 11, 12, 35, 38 위치. 전원 5V는 사용하지 않음](art/pi-header-ko.svg)

![Pi 헤더와 실제 점퍼선 위치 확대](bench/pi-detail.jpg)

**전원이 빠져 있는지 다시 확인하세요.** 마이크에는 1번의 3.3V만 씁니다. 2번과 4번은 5V라서 비워 둡니다.

![Pi에서 빵판으로 가는 선 일곱 개와 마이크에서 오는 선 여섯 개](art/pi-map-ko.svg)

| 물리 핀 | 이름 | 빵판에 꽂을 곳 | 같은 줄에 꽂을 부품 |
| --- | --- | --- | --- |
| 11 | GPIO17 | a3 | e3 버튼 |
| 9 | GND | a5 | e5 버튼 |
| 1 | 3.3V | a8 | e8 마이크 VDD |
| 6 | GND | a10 | e10 마이크 GND, d10 마이크 L/R |
| 38 | GPIO20 | a14 | e14 마이크 SD |
| 12 | GPIO18 | a18 | e18 마이크 SCK |
| 35 | GPIO19 | a22 | e22 마이크 WS |

빵판은 한 줄에서 a부터 e까지 이어집니다. 구멍 쪽을 기판 핀에, 뾰족한 쪽을 빵판에 꽂습니다. **100 kΩ 저항은 c10과 c14**에 걸칩니다. 전선으로 대신하지 마세요. L/R을 GND에 연결하면 왼쪽 소리만 받습니다. [Pi 핀 안내](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html) · [마이크 자료](https://product.tdk.com/system/files/dam/doc/product/sw_piezo/mic/mems-mic/data_sheet/inmp441.pdf)

![버튼과 저항, GND와 L/R을 한 줄에 꽂은 확대 그림](art/detail-ko.svg)

### 5. 마이크 번호를 찾고 녹음하기

전원을 다시 연결하고 위에서 압축을 푼 폴더에서 터미널을 엽니다.

```sh
. ../lx-pi/bin/activate
arecord -l
```

목록에서 **adau7002**를 찾으세요. 그 줄 앞에 `card 2`가 보이면 아래 명령의 **2**가 맞습니다. 숫자가 다르면 바꾸세요. 이 번호는 microSD 번호와 무관합니다. 목록에 없다면 다른 장치를 대신 고르지 말고 설정과 재부팅을 확인하세요.

```sh
python reference/python/bench.py pi --mic --card 2
```

`RECORD` 입력 후 Enter를 누르세요. **PRESS**가 보이면 20초 이내에 버튼을 한 번 누르세요. 터미널에 **Recording 3 s**가 나오면 한 문장을 말하세요. 표시등 대신 화면을 확인합니다. **WAV 96044 bytes**가 나오면 아래 단계를 계속합니다.

[Pi의 입력 설정](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/arch/arm/boot/dts/overlays/adau7002-simple-overlay.dts)과 [예제 소스](../reference/python/bench.py)를 함께 볼 수 있습니다. 16 kHz에서 두 채널을 받아 왼쪽의 상위 16비트만 사용합니다. 이 조합의 실제 소리와 무선 연결은 실물 확인이 남았습니다.

<a id="listen"></a>
## UNO와 Pi에서 녹음한 파일을 λx로 가져오기

1. 컴퓨터나 Pi에서 `SHARE`를 입력하고 Enter를 누릅니다. 90초 안에 λx의 **기기 → 기기 등록**을 여세요. 이미 다른 기기가 있으면 **기기 추가**를 누르세요. `LX Kit` 또는 컴퓨터 이름이 보일 수 있습니다. 처음에는 **본체에서 승인하기**를 누르세요.
2. 터미널의 **BOARD**와 폰의 기기 지문, **PHONE**과 폰의 폰 지문을 각각 64자리 끝까지 대조합니다. 둘 다 같을 때만 **폰에서 먼저 승인**하고 터미널에 50초 안에 `YES`를 입력하세요. 다르면 Ctrl+C로 중단하세요.

![기기와 폰에서 두 번호를 각각 비교하는 방법](art/compare-ko.svg)

3. 읽기를 허용하고 **기기 → 지금 쓰는 기기 → 가져올 수 있는 파일**에서 **PC audio**를 고르세요. Pi에서도 같은 이름입니다. **폰으로 가져오기**가 끝날 때까지 두 화면을 켜 두세요.
4. **기록 → 방금 받은 3초 녹음**을 재생하세요. 내 목소리가 들리면 [API 키 발급부터 받아쓰기까지](AI.md#imported) 따라 하세요. **⋯ → 녹음 분석 → 받아쓰기 → 분석하기**를 누르고 **텍스트**에서 방금 말한 문장을 확인하세요.

**다시 하려면** 같은 컴퓨터에서 녹음 명령부터 반복합니다. 이미 등록된 폰은 기기 탭에서 기존 항목을 여세요. 한 번에 한 폰만 읽습니다. 예제를 닫으면 임시 소리가 사라지고 폰으로 가져온 파일은 남습니다. 처음 등록한 폰을 바꾸려면 같은 명령에서 `--mic`과 그 뒤 옵션을 `--forget`으로 바꾼 후 대상을 확인하고 `FORGET`을 입력하세요. 폰에서도 해당 등록만 해제합니다.

**마이크를 사기 전에** 위 녹음 명령의 `--mic`부터 끝까지를 `--sample`로 바꾸면 선을 꽂지 않고도 연결부터 확인할 수 있습니다. 이때 **Sample 01**은 컴퓨터가 보내는 10초짜리 시험음입니다. 목소리 실습은 `--mic`으로 다시 실행해야 합니다.

<a id="arduino"></a>
## Arduino 코드로 ESP32-S3에서 직접 녹음하기

![ESP32-S3와 INMP441의 완성 모습](bench/assembly.jpg)

**컴퓨터에서 소리를 중계하지 않고 Arduino의 setup과 loop를 쓰고 싶다면** 이 구성을 고르세요. 필요한 부품은 [ESP32-S3 주문표 7종](ESP32.md#parts), 선은 [같은 13개](ESP32.md#wiring)입니다. Pi에서 쓰던 빵판과 INMP441을 재사용할 수 있습니다. 전원을 빼고 Pi 쪽 선을 전부 분리한 다음 ESP32-S3 핀 표를 따라 연결하세요.

기준 보드는 **ESP32-S3-DevKitC-1 v1.1 N16R8**입니다. [starter.cpp](../examples/arduino/starter.cpp)는 [Arduino-ESP32 3.3.7](https://github.com/espressif/arduino-esp32/releases/tag/3.3.7)을 ESP-IDF 안에서 빌드합니다. UNO에 넣는 스케치나 Nano ESP32용 파일과 호환되지 않습니다.

1. [Windows](ESP32.md#native) 또는 [Mac·Linux](ESP32.md#unix)에서 ESP-IDF 5.5.6 환경을 열고 `kit.py` 폴더로 이동하세요. 아래에서 옵션을 더해 빌드할 것이므로 기본 예제 빌드 직전까지만 진행합니다.
2. 옆에 `arduino` 폴더가 아직 없을 때만 첫 명령을 실행합니다. 둘째 줄 결과가 `c94a9a59dfc294e99a0637cb39a855b8d3e472b5`인지 확인합니다.

```sh
git clone --branch 3.3.7 --depth 1 https://github.com/espressif/arduino-esp32.git ../arduino
git -C ../arduino rev-parse HEAD
```

**Windows**　첫 줄은 빌드입니다. `Checked inmp441 example`이 뜨면 [포트를 확인](ESP32.md#native)하세요. 다음 두 줄의 COM7을 실제 포트로 바꾸고 **내용을 덮어써도 되는 보드**에만 설치합니다. 설치는 새 폴더에서 다시 빌드합니다.

```powershell
python kit.py build --arduino ../arduino --mode inmp441 --out ../arduino-check
python kit.py install --arduino ../arduino --mode inmp441 --out ../arduino-flash --port COM7
python kit.py monitor --port COM7
```

**Mac과 Linux**　아래 명령으로 빌드한 다음 [포트 확인](ESP32.md#port)과 [설치](ESP32.md#flash)를 따르세요. 설치 명령이 같은 폴더를 가리키도록 `../lx-build`를 비워 두세요. 이미 자료가 있으면 새 폴더 이름을 양쪽 명령에 쓰세요.

```sh
"$KIT_PYTHON" kit.py build --arduino ../arduino --mode inmp441 --out ../lx-build
```

3. [폰 등록](ESP32.md#connect)과 [배선](ESP32.md#wiring)을 마친 뒤 [입력 확인과 녹음](ESP32.md#record)에서 `meter`, `capture` 순으로 진행하세요. 이 보드는 빨간불이 꺼질 때까지 버튼을 계속 누릅니다.
4. USB와 터미널을 유지하고 5분 안에 **저장공간 → Button test → 폰으로 가져오기**를 선택하세요. 재생 후 [λx에 API 키를 넣고 그 녹음을 받아 적으세요](AI.md#imported).

<a id="solve"></a>
## 어디서 막혔나요?

| 증상 | 가장 먼저 확인할 것 |
| --- | --- |
| UNO에서 PRESS가 안 보임 | Arduino IDE 시리얼 모니터를 닫고 UNO 포트와 스케치를 확인하세요. |
| 버튼을 눌러도 반응 없음 | e3과 e5를 사용하고 a3과 a5에 선을 꽂았는지 확인하세요. 버튼을 누른 채 실행하지 마세요. |
| Pi에서 카드가 안 보임 | 부팅 설정에 한 줄이 들어갔는지, 재부팅했는지 확인하고 `arecord -l`을 다시 보세요. |
| Pi에서 소리가 없음 | 전원을 끄고 SD는 물리 38번, L/R은 d10, GND는 e10인지 대조하세요. SD는 마이크 신호선입니다. |
| UNO에서 소리가 작거나 찌그러짐 | 마이크에 조금 더 가까이 말하세요. 너무 크면 멀리 두세요. OUT과 A0를 확인하세요. |
| 폰에서 컴퓨터가 안 보임 | 양쪽 블루투스와 λx의 권한을 확인하세요. 컴퓨터가 블루투스 주변 기기로 동작해야 합니다. Linux에서 다른 어댑터를 쓰면 `--adapter hci1`처럼 실제 이름을 지정하세요. |
| 목소리가 들리는데 글이 안 나옴 | [OpenAI 잔액과 키 확인](AI.md#help) 후 조용한 곳에서 짧고 분명하게 다시 말하세요. |

<a id="agent-voice"></a>
## Claude Code나 Codex에 부탁하기

```text
https://github.com/pkh31337/lx-device-kit/tree/v0.4.0
이 공개 태그에서 AGENTS.md와 docs/PORTING.md를 읽어 줘.
보드와 운영체제를 먼저 확인하고 UNO R3, Pi 4B, Arduino-ESP32 중 알맞은 경로 하나만 따라 줘.
설치와 실물 조작 전에 내게 알려 줘. 부품과 핀을 표로 보여 주고, 연결은 내가 할게.
자동 시험은 합성 자료만 써 줘. USB 쓰기와 마이크, 등록 및 공유는 내가 직접 승인할게.
내 목소리를 λx에서 재생한 뒤 docs/AI.md에 따라 내가 키를 만들어 폰에 입력하고
가져온 녹음을 받아 적을 수 있게 안내해 줘. 키와 녹음은 요청하거나 저장하지 마.
```

**확인한 범위**　UNO와 ESP32-S3는 빌드를 확인했습니다. UNO와 Pi의 입력을 본뜬 자료로 변환, 끊어진 입력 거절, 모의 블루투스 전달과 앱이 쓰는 Dart 코드의 수신을 확인했습니다. 실제 배선, 마이크 음량, 두 폰 운영체제에서의 연결과 본인 목소리 인식은 [실물 시험표](TESTING.md#field-sheet)에 따로 기록하세요.

<a id="custom"></a>
## 다른 기기에 직접 이식하는 분께

[통신 규격](PROTOCOL.md) · [실물 기준](FIELD.md) · [검사 절차](TESTING.md)

**시작 목표는 한 건을 올바르게 읽고 닫는 것입니다.** C로 된 기기 구현, Dart로 된 앱 구현과 Python 송수신 예제 중 필요한 쪽을 골라 쓰세요. ESP32-S3 예제는 BLE와 터미널을 연결하는 한 가지 구현입니다. 다른 칩은 같은 [통신 규격](../protocol/profile.json)을 구현하면 됩니다.

## 1. 내 기기에서 구현할 기능 정하기

| 첫 단계 | 기기에서 할 일 | 앱에서 확인할 일 |
| --- | --- | --- |
| 보드 없이 파일 한 건 | [C 예제](../examples/portable/source.c)의 이름을 정합니다. | Python이 목록을 읽고 10초 음원의 모든 바이트를 대조합니다. |
| 기존 녹음기 | 읽기만 허용해 카드의 마감된 녹음을 제공합니다. | 등록 전에는 파일이 보이지 않습니다. 끊긴 뒤 같은 파일을 이어받습니다. |
| 실시간 수신 | 사용자가 기기에서 시작한 녹음을 구독하게 합니다. | 중간부터 받았거나 빠진 구간을 표시합니다. 기기의 원본은 따로 검증합니다. |
| 전체 기능 | 필요한 아래 행을 하나씩 추가합니다. | 실제 허용한 기능에만 버튼을 표시합니다. 요청할 때 다시 검사합니다. |

보드에서 사용하지 않는 기능은 `caps`에서 빼세요. 각 연결에서 승인한 기능만 `grants`에 포함합니다. 등록이 끝난 후 펌웨어가 새 기능을 추가해도 이미 허용한 권한을 자동으로 늘리지 않습니다.

## 2. C에서 첫 파일 바꾸기

```sh
python3 kit.py new ../my-recorder --name "첫 녹음기"
python3 kit.py test-project ../my-recorder --sanitize
```

- `device.json`에는 `{"name": "첫 녹음기"}`가 들어갑니다. 이름은 빈칸뿐인 값이나 제어 문자를 제외한 UTF-8 1 – 64바이트입니다. 이름을 바꿔 시험을 반복해 보세요.
- `sample.opus`가 기기에 내장될 모노 Ogg Opus입니다. `new`의 `--sample`로 직접 만든 짧은 합성음을 지정할 수 있습니다. 이 예제에는 256 KiB 한도가 있습니다.
- `source.c`는 빌드 과정에서 생성되는 `sample.inc`를 사용합니다. [lx_source](../include/lx_device.h)의 읽기 콜백 네 개와 이름을 돌려줍니다. 사용자 코드를 컴파일하고 실행하므로 신뢰하는 폴더에서만 시험하세요.
- `test-project`가 확인하는 대상은 읽기 전용 파일 **한 건**입니다. 여러 파일의 구현은 [목록과 중단 시험](../scripts/session.py)을 사용하세요. 시험용 고정 승인은 로컬 파이프에만 있으며 실제 보드에서는 [링크 코드](../esp/lx_pair.c)가 인증을 맡습니다.

| 함수 | 필요한 결과 | 실패할 때 |
| --- | --- | --- |
| `view` → `snapshot` | 16바이트 매체 ID, 목록 세대, 보이는 건수, 한 파일의 최대 크기 | 카드가 없으면 `LX_NO_MEDIA`, 녹음 우선이면 `LX_RECORDING` |
| `list` | 순번에 해당하는 정확한 파일 ID, 트랙, 판본, 길이, SHA-256, 형식과 제목 | 마지막을 벗어나면 `LX_RANGE`, 목록이 바뀌면 `LX_STALE` |
| `read_file` → `read` | 선택한 판본의 지정 위치에서 요청 바이트를 모두 읽음 | 매체·판본·파일이 달라지면 읽기를 중단하고 목록을 다시 얻습니다. |
| `close_file` → `close` | 선택 해제와 파일 핸들 반환 | 연결이 끊겨도 같은 정리가 가능해야 합니다. |

고정 합성음은 내용에서 매체 ID를 정합니다. 실제 카드는 고유한 매체 ID를 저장하고 교체를 구분하세요. 각 녹음과 녹음 시작 시점에도 고유한 ID가 필요합니다. 중복 판정에는 기기, 매체, 녹음 ID, 트랙, 판본, 길이와 전체 해시가 들어갑니다. 제목·순번·시각은 화면 표시용입니다.

<a id="practice"></a>

### 녹음이 많을 때 나머지 목록 불러오기

녹음이 많으면 앱은 목록을 나눠서 받습니다. 예를 들어 기기에 녹음이 13개 있고 앱이 한 번에 12개까지 요청한다면, 첫 요청에서는 12개를 받고 다음 요청에서 마지막 1개를 받습니다. 이때 나눠 받는 대상은 제목과 길이 등이 담긴 목록입니다. 녹음 파일은 사용자가 선택했을 때 따로 가져옵니다.

![처음 12개를 받고 같은 목록에서 마지막 한 개를 이어 받는 예](art/list-ko.svg)

마이크와 SD 카드 없이도 여러 건을 읽고, 폰의 사본과 녹음 결과를 따로 관리할 수 있습니다. 새 폴더를 고르고 SDK에서 아래 두 명령을 실행하세요. macOS는 C 컴파일러를 사용합니다. Linux에서는 OpenSSL 개발 헤더와 `libcrypto`도 준비하세요. 직접 검토한 소스만 컴파일하고 실행하세요.

```sh
python3 kit.py new ../practice --name "책상 위 녹음기" --recorder
python3 kit.py test-project ../practice --sanitize
```

첫 명령은 프로젝트를 만듭니다. 두 번째 명령은 프로젝트 밖의 임시 공간에 매번 새 카드를 만듭니다. 같은 합성음이라도 번호, 녹음 ID와 시작 시간이 다른 13건입니다. 두 번째 페이지의 한 건을 지웠을 때 나머지 12건이 남아야 합니다. 카드가 있던 임시 폴더는 시험이 끝나면 사라집니다.

| 터미널의 표시 | 기기와 폰에서 일어나는 일 | 확인할 결과 |
| --- | --- | --- |
| `read` | 양쪽 모두 읽기만 허용 | 목록을 끝까지 불러오고 마지막 녹음을 읽습니다. |
| `device` 또는 `phone` | 한쪽에서만 관리 허용 | 사본을 쓰거나 원본을 지울 수 없습니다. |
| `withdraw` | 연결 직후 기기에서 관리 권한 철회 | 쓰기를 거절합니다. 목록을 새로 읽어 원본을 확인합니다. |
| `both` | 양쪽에서 관리 허용 | 사본 이어 쓰기, 결과 확인, 잘못된 삭제 요청 거절, 선택한 원본 한 건 삭제를 확인합니다. |

마지막 줄에 기기 이름과 `13 originals, 2 pages`가 보이면 성공입니다. 처음에 쓴 이름을 `device.json`에서 바꾼 뒤 두 번째 명령을 다시 실행해 보세요. 출력 이름이 바뀌어도 각 시험에서 권한을 확인하는 과정은 같습니다.

**어디를 수정할까요?** [예제의 source.c](../examples/recorder/source.c)는 카드 연결과 잠금, 기기 상태, 목록 요약을 담당합니다. 먼저 `identity`의 모델명과 판 이름을 바꿔 보세요. 목록을 읽고 사본과 결과를 보관하는 코드는 [공통 녹음기](../lx_recorder.c)에서 가져옵니다. 파일 수는 [로컬 실행기](../tests/recorder_host.c)가 정한 실습 조건입니다. 이 숫자가 저장 한도는 아닙니다.

**실물로 옮길 때**는 [등록 절차](PAIRING.md)를 먼저 구현하세요. 실습은 로컬 프로세스 사이에서 승인과 저장공간을 흉내 냅니다. 예제의 가짜 매체 용량, 단일 스레드용 잠금과 모의 등록을 제품에 사용하지 마세요. `test-project`만 이 프로젝트를 받습니다. 실제 장치에는 아래의 하드웨어별 연결부가 필요합니다. 초기에는 읽기만 열고 양쪽 승인을 철회하는 시험을 마친 다음 쓰기를 추가하세요.

## 3. 보드에 연결하기

1. GPIO, 전원, 카드, 버튼과 표시등은 보드별로 구현합니다. [기준 보드](FIELD.md)를 쓸 때만 해당 핀 표를 사용하세요. 승인된 실장인지 확인되지 않으면 마이크·무선·충전기 같은 주변 장치를 활성화하지 않습니다.
2. [서비스와 특성](../include/lx_ble.h)에 맞춰 순서가 유지되는 읽기·쓰기·indication을 구현합니다. 무선 콜백에서는 짧은 큐 작업만 합니다. [ESP 예제](../esp/lx_radio.c)와 [등록 처리](../esp/lx_pair.c)를 참고하세요.
3. [등록](PAIRING.md)과 [보호된 스트림](../include/lx_secure.h)을 연결합니다. 한 연결에 `lx_serve` 하나만 실행합니다. 기기별로 만든 인증 정보와 승인 목록을 안전하게 영속화하고, 저장에 실패하면 서비스를 잠급니다.
4. 다른 TLS 라이브러리를 쓴다면 같은 상호 인증·등록·프레이밍을 검증한 뒤 한 연결마다 `lx_init`을 호출합니다. 인증이 성립한 요청 본문만 `lx_handle`에 넘기고 0을 반환하면 연결을 종료합니다. 모든 종료 경로에서 `lx_end`를 호출합니다. [통신 예시](PROTOCOL.md)의 원시 요청을 BLE에 직접 쓰지 마세요.
5. `authorize`는 **지금 연결한 상대**의 현재 권한만 돌려줘야 합니다. `cancel`은 중단 지점을 저장하고 대용량 전송을 끝냅니다. `revoke`는 이 상대의 등록만 해제합니다. 다른 사용자의 등록과 원본은 그대로 두세요.

## 4. 기능별로 연결할 코드

아래 비트는 [profile.json](../protocol/profile.json)에서 생성됩니다. 기능이 있다고 선언하기 전에 읽기, 거절, 중간 취소, 재연결을 한 묶음으로 시험하세요.

| 기능 | 기기에서 구현하는 경로 | 앱의 Dart API |
| --- | --- | --- |
| `record.read` | `snapshot/list/read/close`. [고정 크기 인덱스](../include/lx_catalog.h) 또는 기존 데이터베이스 | `LxClient.page`, `pages`, `LxDownload.receive` |
| `track.read` | 권한이 있을 때만 보조 트랙을 목록에 포함. 기본 녹음은 트랙 0 | `LxFile.track`, `format`. 형식 3은 해시를 검증한 바이트로만 취급 |
| `audio.live` | `start/pull/stop`과 [로컬 큐](../include/lx_live.h) | `startLive`, `liveCapture`, `pull`, `stopLive` |
| `state.read` | `state`에서 녹음·전원·용량 상태를 일관되게 읽기 | `state`, `profile.grants` |
| `settings.read`, `settings.write`, `clock.set` | `setting`에서 지원 키와 범위를 확인. `clock`은 UTC 밀리초 | `setting`과 [클라이언트](../dart/lib/src/client.dart)의 시각 설정 |
| `analysis.read`, `analysis.write` | `extension`, 명령 14. 원본 해시와 이전 판본을 대조한 다음 결과 기록 | [LxAnalysis](../dart/lib/src/analysis.dart) |
| `copy.read`, `copy.write`, `copy.delete` | `extension`, 명령 15. 올리던 사본과 확정한 사본을 분리 | [LxCopies](../dart/lib/src/copies.dart) |
| `record.delete` | `remove`에서 대상과 권한을 다시 확인하고 지운 사실을 먼저 남김 | `delete` 호출 전 사용자가 고른 파일 확인 |
| `wifi.bulk` | `wifi`, [일회성 전송](BULK.md)과 별도 네트워크 드라이버 | [LxNetwork·LxBulk](../dart/lib/src/bulk.dart) |
| `firmware.update` | `install`과 [서명·부팅 확인·복구](RELEASE.md) | [LxReleases](../dart/lib/src/release.dart) |

**파일 저장까지 구현한다면** [녹음과 복구 절차](CAPTURE.md), [저장 명령 표](STORAGE.md)를 먼저 읽으세요. `lx_take_begin_linked`를 쓰면 사용자가 기기에서 시작한 한 녹음의 실시간 패킷과 카드 원본이 같은 녹음 번호를 사용합니다. 수신이 느려져도 카드 녹음을 중단하지 않습니다. 실시간으로 받은 파일과 원본은 별도로 보관합니다.

**기존 저장소에 연결한다면** 읽기부터 구현하세요. 읽기 전용 어댑터는 앱이 쓴 사본과 기기가 만든 원본을 구분해야 합니다. 형식이나 권한을 확신할 수 없는 카드에 메타데이터를 새로 만들지 마세요. 세대가 달라지면 목록을 갱신하고, 카드가 빠지면 파일을 닫습니다.

### 기본 녹음기 화면을 지원하는 읽기 전용 기기

1. `record.read`와 `state.read`를 제공하고 앱과 기기에서 각각 승인합니다. 쓰기·삭제·실시간 수신은 구현과 검증을 마친 경우에만 추가하세요. 녹음 시각을 모르면 0을 보냅니다.
2. [기기 설명과 현재 활동](../include/lx_device.h)의 `descriptor`, `activity`에 모델, 실제 펌웨어, 등록 방법과 지금 사용할 수 있는 기능을 적습니다. `activity.available`에는 승인 범위 안의 기능만 돌아갑니다. 승인된 키가 기기의 신원을 확인합니다.
3. `catalog`의 `LX_RECORDER`는 공통 원본 파일명과 번호 규칙을 지킬 때만 선택합니다. 매체 ID와 건수는 같은 목록에서 얻어야 합니다. [공통 폴더](../include/lx_folder.h)의 `lx_folder_snapshot`이 성공하면 `original_bytes`와 `newest`도 함께 준비됩니다. 다른 기기 파일이나 임시 파일을 더하지 마세요. 저장 중에는 이미 확인한 정보만 보여 주세요.
4. 새 ESP 제품에서 이전 무선 등록이 없다면 `LX_UNIT_NO_PREVIOUS`를 정의해 `esp/lx_unit.c`를 빌드합니다. `lx_unit_usb`에 실제로 허용한 권한을 지정하고 실패하면 등록을 중단합니다. 승인 화면에서 확인한 두 지문과 허용 기능이 여전히 같을 때만 `lx_unit_accept`를 호출하세요. [USB 절차](PAIRING.md)에서 쓰는 키와 기록은 계속 유지합니다.

## 5. Dart 또는 Flutter에서 읽기

목록을 화면에 보관할 때는 그 시점의 `client.directoryToken`도 메모리에 두세요. 새로 읽기, 취소, 권한 회수, 실시간 녹음 전환이나 삭제 뒤 `identical(old, client.directoryToken)`이 거짓이면 목록을 다시 읽습니다. 토큰은 한 연결 안에서만 씁니다. 다시 연결한 뒤 원본을 선택할 때는 기기와 카드, 녹음 판본 및 내용이 포함된 `LxFile.key`를 대조하세요. 이름과 크기만으로 이전 화면의 삭제 결정을 재사용하지 마세요.

네이티브 Dart VM을 사용합니다. 먼저 [오프라인 예제](../dart/bin/first_record.dart)로 목록을 읽고 임시 파일에 저장한 뒤 표본 수를 검증합니다.

```sh
cd dart
dart pub get
dart run bin/first_record.dart
cd ..
```

자체 앱의 `pubspec.yaml`에는 SDK의 `dart` 폴더를 `lx_device`의 로컬 경로로 지정합니다. 다음은 이미 구독한 BLE 연결을 여는 함수입니다. `indications`에는 TX 조각만 들어가고 `send`는 RX에 쓴 결과가 확인될 때 완료해야 합니다. `identity`는 이 기기를 위해 만든 폰 인증 정보입니다.

```dart
import 'dart:typed_data';
import 'package:lx_device/lx_device.dart';

Future<LxClient> connect({
  required Stream<List<int>> indications,
  required Future<void> Function(Uint8List) send,
  required List<int> bootstrap,
  required int mtu,
  required LxIdentity identity,
  String? knownFingerprint,
  ComparePins? confirmNewPair,
}) async {
  final channel = await LxTls.connect(
    input: indications,
    send: send,
    fragment: LxGatt.fragment(bootstrap, mtu: mtu),
    identity: identity,
    pinned: knownFingerprint,
    compare: confirmNewPair,
  );
  return LxClient.open(channel);
}
```

- 처음에는 `confirmNewPair`만 넘깁니다. 두 지문을 구분해 끝까지 표시하고 사용자가 비교한 결과를 반환합니다. 기기의 승인과 `open` 성공 후 등록을 확정합니다. 다시 연결할 때는 이전 `identity`와 `knownFingerprint`를 씁니다.
- `client.profile.files`와 `count`를 확인한 뒤 필요한 페이지만 가져옵니다. 재생할 수 있는 음성은 형식 1과 2입니다. 진행량은 `LxDownload.receive`의 `progress`에서 갱신하고, 완료 판정은 반환값과 검증 결과를 사용합니다.
- 인증서가 바뀌면 자동 등록하지 않습니다. 모든 종료 경로에서 `await client.close()`로 닫고 BLE 구독·네트워크·임시 자원도 해제합니다. 저장을 확인한 사용자의 자료는 별도로 보존합니다.
- [Python 수신기와 Linux 제공자](FIELD.md#pc)는 Dart와 독립적으로 첫 연결을 대조하는 예제입니다. 실제 앱의 전체 기능을 구현할 때는 각 행의 명령과 거절 조건을 따로 검증하세요.

<a id="download"></a>
### 목록에서 고른 녹음 한 건 받기

첫 예제는 블루투스만 씁니다. 아래 함수에 연결, 사용자가 고른 목록 항목과 앱 전용 임시 폴더를 넘깁니다. 기기와 앱이 모두 Wi-Fi 전송을 지원하고 사용자가 허용한 경우에만 `network`를 함께 넘깁니다.

```dart
import 'dart:io';
import 'package:lx_device/lx_device.dart';

Future<LxDownload> receiveOriginal(
  LxClient client, LxFile listed, Directory scratch, {LxNetwork? network}
) async {
  if (listed.format != 1 && listed.format != 2) {
    throw const FormatException('Expected Ogg Opus or WAV');
  }
  final download = LxDownload(scratch, listed);
  await download.receive(client, bulk: network == null ? null : LxBulk(network));
  return download;
}
```

1. `LxDownload`가 원본을 선택하고 목록의 판본과 대조합니다. 이어 받을 때도 이 절차를 거칩니다. 수신이 끝나면 파일의 SHA-256과 음성 형식을 검사합니다. 성공한 뒤 `download.file`을 앱에 보관하고, 저장이 끝난 뒤에만 `download.discard()`를 호출하세요.
2. 사용자가 Wi-Fi 연결을 취소하면 기기가 카드를 닫을 수 있습니다. 다시 받기로 했을 때 `await client.refresh()` 후 목록에서 **같은 `key`**를 찾습니다. 이름이나 목록 순번만 보고 이어 받지 마세요.
3. 직접 바이트를 처리할 때는 `await client.info(listed.index)`로 파일을 선택합니다. 반환한 항목의 `key`와 `listed.key`가 같을 때만 `LxBulk.receive`로 넘깁니다. `finally`에서 `await client.closeFile()`로 닫습니다. 이 경로에서는 호출자가 전체 길이와 SHA-256을 직접 대조합니다.

**Wi-Fi 창이 뜨지 않고 `stale`이 뜨면** 마지막으로 목록을 읽은 뒤 파일을 선택했는지 확인하세요. 목록을 다시 읽거나 전송을 취소하면 선택이 풀립니다. `client.isSelected(file)`로 이 연결의 선택 상태를 확인할 수 있습니다. 매체나 판본이 실제로 달라진 경우에는 중단하고 사용자에게 다시 고르도록 안내합니다.

## 선택 기능인 서명 업데이트

두 실행 영역을 모두 교체할 수 있고 부트로더가 시험판 실패 시 복귀할 수 있을 때만 [서명 업데이트](RELEASE.md)를 연결합니다. 순정판을 지켜야 하는 기기는 USB 경로를 유지하세요. [메모리에서 동작하는 예제](../tests/installer.c)는 ESP32 없이도 승인, 중단과 부팅 확인을 시험합니다. 등록 및 녹음 영역은 설치 영역과 분리합니다. 앱과 기기 양쪽에서 발행자와 대상 기판을 독립적으로 확인하고, 해당 기기의 물리적 승인과 폰의 권한이 모두 있어야 합니다.
