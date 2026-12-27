# Raspberry Pi 4B 녹음기 만들기

**[대화를 길게 녹음하고 실시간으로 받아쓰려면 →](LIVE.md#pi)**　아래 3초 녹음은 배선과 연결을 확인할 때 씁니다.

[English](RASPBERRY_PI.en.md) · [보드 고르기](BOARDS.md#cost) · [부품](#parts) · [준비](#setup) · [배선](#wiring) · [녹음](#record) · [폰으로 가져오기](#listen) · [문제 해결](#solve)

<a id="pi"></a>
Pi에 마이크와 버튼을 연결하고 3초간 녹음합니다. Pi가 블루투스로 폰에 직접 보냅니다. 처음에 운영체제를 준비하고 나면 별도 컴퓨터가 필요 없습니다.

![Pi 4B에 버튼과 디지털 마이크를 연결한 조립도](bench/pi-assembly.jpg)

Pi 자체가 작은 컴퓨터입니다. **Raspberry Pi 4 Model B**에 설치하는 Linux 프로그램과 내장 블루투스를 씁니다. Pi Pico, Pico W, Pi 5에는 아래 절차를 그대로 적용하지 마세요.

**시작하기 전에**　[λx를 설치](../README.md#app)하고 [소스 ZIP](../README.md#downloads)을 풀어 두세요. 명령은 `kit.py`가 보이는 폴더에서 실행합니다. 주변 사람의 동의를 받고 본인 목소리로 시험하세요. 녹음과 재생에는 키가 필요 없습니다.

[코딩 도구용 프롬프트](BOARDS.md#agent-voice)

<a id="parts"></a>
## 1. 이미 가진 부품은 빼고 주문하세요

**Pi 4B는 ESP32-S3와 같은 INMP441을 씁니다.** Pi의 핀은 UNO의 A0처럼 소리에 따라 달라지는 전압을 바로 읽을 수 없습니다. 마이크가 숫자로 바꾼 소리를 받으면 별도의 변환기가 필요 없습니다. [마이크 가격과 연결 방식 비교](BOARDS.md#microphone)

상품명을 누르면 판매 페이지가 열립니다. 한 묶음에 여러 개가 든 품목은 실제 쓸 개수만 꺼내세요. 아래 옵션은 확인 당시 모두 무료 배송이었습니다.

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

**가격 기준**　[보드별 비용 비교](BOARDS.md#cost)와 같은 12월 27일 한국 배송 기준입니다. 신규 할인은 제외했습니다. 주문 전 옵션과 배송비를 다시 확인하세요.

운영체제가 설치된 카드가 있다면 그대로 쓰세요. microSD는 Pi를 켤 때 필요합니다. 마이크 배선표의 **SD**는 소리 신호를 보내는 핀입니다.

마이크에 핀이 납땜된 옵션을 고르세요. 한쪽에 구멍이 있고 반대쪽은 뾰족한 선을 13개 꺼내세요. Pi에 7개, 마이크에 6개를 씁니다.

<a id="setup"></a>
## 2. Pi에서 명령을 입력할 준비하기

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

## 3. 디지털 마이크 입력 준비하기

`ls /boot/firmware/overlays/adau7002-simple.dtbo`로 파일이 있는지 확인하세요. 이 설정은 Pi가 마이크의 박자를 만들고 디지털 소리를 읽도록 합니다. 설정 이름은 소리 입력 방식에서 왔습니다. 별도 ADAU7002 부품을 살 필요는 없습니다.

1. [부팅 설정](https://www.raspberrypi.com/documentation/computers/config_txt.html)을 열기 전에 `sudo cp -n /boot/firmware/config.txt /boot/firmware/config.txt.before-lx`로 원본을 남깁니다.
2. `sudo nano /boot/firmware/config.txt`로 열고 **파일 끝의 [all] 아래**에 다음 한 줄만 추가합니다. 이미 있으면 중복해서 쓰지 마세요. 다른 I²S 음향 장치가 있다면 여기서 멈추고 핀과 드라이버 충돌을 먼저 확인하세요.

```ini
dtoverlay=adau7002-simple
```

3. Ctrl+O, Enter, Ctrl+X 순서로 저장하고 닫습니다. `sudo poweroff`를 실행하고 종료가 끝나면 USB-C 전원을 뺍니다. 원상 복구할 때는 이번에 추가한 한 줄만 지우고 재부팅하세요.

<a id="wiring"></a>
## 4. 40개 핀 중 일곱 곳만 연결하기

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

**[대화를 길게 녹음하고 실시간으로 받아쓰려면 →](LIVE.md#pi)**　아래 3초 녹음은 배선과 연결을 확인할 때 씁니다.

<a id="record"></a>
## 5. 마이크 번호를 찾고 녹음하기

전원을 다시 연결하고 위에서 압축을 푼 폴더에서 터미널을 엽니다.

```sh
. ../lx-pi/bin/activate
arecord -l
```

목록에서 **adau7002**를 찾으세요. 그 줄 앞에 `card 2`가 보이면 아래 명령의 **2**가 맞습니다. 숫자가 다르면 바꾸세요. 이 번호는 microSD 번호와 무관합니다. 목록에 없다면 다른 장치를 대신 고르지 말고 설정과 재부팅을 확인하세요.

```sh
python reference/python/bench.py pi --mic --card 2
```

`RECORD` 입력 후 Enter를 누르세요. **PRESS**가 보이면 20초 이내에 버튼을 한 번 누르세요. 터미널에 **Recording 3 s**가 나오면 한 문장을 말하세요. 표시등 대신 화면을 확인합니다. **WAV 96044 bytes**가 나오면 [폰으로 가져오기](#listen)를 계속합니다.

[Pi의 입력 설정](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/arch/arm/boot/dts/overlays/adau7002-simple-overlay.dts)과 [예제 소스](../reference/python/bench.py)를 함께 볼 수 있습니다. 16 kHz에서 두 채널을 받아 왼쪽의 상위 16비트만 사용합니다. 이 조합의 실제 소리와 무선 연결은 실물 확인이 남았습니다.

<a id="listen"></a>
## 6. λx에서 내 목소리 듣고 받아쓰기

1. Pi 터미널에서 `SHARE`를 입력하고 Enter를 누릅니다. 90초 안에 λx의 **기기 → 기기 등록**을 여세요. 이미 다른 기기가 있으면 **기기 추가**를 누르세요. `LX Kit` 또는 컴퓨터 이름이 보일 수 있습니다. 처음에는 **본체에서 승인하기**를 누르세요.
2. 터미널의 **BOARD**와 폰의 기기 지문, **PHONE**과 앱에 표시된 휴대폰 지문을 각각 64자리 끝까지 대조합니다. 둘 다 같을 때만 **폰에서 먼저 승인**하고 터미널에 50초 안에 `YES`를 입력하세요. 다르면 Ctrl+C로 중단하세요.

![기기와 폰에서 두 번호를 각각 비교하는 방법](art/compare-ko.svg)

3. 읽기를 허용하고 **기기 → 지금 쓰는 기기 → 가져올 수 있는 파일**에서 **PC audio**를 고르세요. Pi에서도 같은 이름입니다. **폰으로 가져오기**가 끝날 때까지 두 화면을 켜 두세요.
4. **기록 → 방금 받은 3초 녹음**을 재생하세요. 내 목소리가 들리면 [API 키 발급부터 받아쓰기까지](AI.md#imported) 따라 하세요. **⋯ → 녹음 분석 → 받아쓰기 → 분석하기**를 누르고 **텍스트**에서 방금 말한 문장을 확인하세요.

**다시 하려면** 같은 Pi에서 녹음 명령부터 반복합니다. 이미 등록된 폰은 기기 탭에서 기존 항목을 여세요. 한 번에 한 폰만 읽습니다. 예제를 닫으면 임시 소리가 사라지고 폰으로 가져온 파일은 남습니다. 처음 등록한 폰을 바꾸려면 같은 명령에서 `--mic`과 그 뒤 옵션을 `--forget`으로 바꾼 후 대상을 확인하고 `FORGET`을 입력하세요. 폰에서도 해당 등록만 해제합니다.

**마이크를 사기 전에** 위 녹음 명령의 `--mic`부터 끝까지를 `--sample`로 바꾸면 선을 꽂지 않고도 연결부터 확인할 수 있습니다. 이때 **Sample 01**은 컴퓨터가 보내는 10초짜리 시험음입니다. 목소리 실습은 `--mic`으로 다시 실행해야 합니다.

<a id="solve"></a>
## 어디서 막혔나요?

| 증상 | 가장 먼저 확인할 것 |
| --- | --- |
| 버튼을 눌러도 반응 없음 | e3과 e5를 사용하고 a3과 a5에 선을 꽂았는지 확인하세요. 버튼을 누른 채 실행하지 마세요. |
| 마이크 입력이 안 보임 | 부팅 설정에 한 줄이 들어갔는지, 재부팅했는지 확인하고 `arecord -l`을 다시 보세요. |
| Pi에서 소리가 없음 | 전원을 끄고 SD는 물리 38번, L/R은 d10, GND는 e10인지 대조하세요. SD는 마이크 신호선입니다. |
| 폰에서 Pi가 안 보임 | 양쪽 블루투스와 λx의 권한을 확인하세요. Linux에서 다른 어댑터를 쓰면 `--adapter hci1`처럼 실제 이름을 지정하세요. |
| 목소리가 들리는데 글이 안 나옴 | [OpenAI 잔액과 키 확인](AI.md#help) 후 조용한 곳에서 짧고 분명하게 다시 말하세요. |

**확인한 범위**　Pi 마이크 입력을 본뜬 자료로 검사했습니다. 앱의 수신 코드로 파일을 읽었습니다. [실제 배선과 음질, 폰 연결은 확인이 남았습니다.](TESTING.md)
