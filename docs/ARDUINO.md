# Arduino UNO R3 녹음기 만들기

**[대화를 길게 녹음하고 실시간으로 받아쓰려면 →](LIVE.md#uno)**　아래 3초 녹음은 배선과 연결을 확인할 때 씁니다.

[English](ARDUINO.en.md) · [보드 고르기](BOARDS.md#cost) · [부품](#parts) · [준비](#setup) · [배선](#wiring) · [녹음](#record) · [폰으로 가져오기](#listen) · [문제 해결](#solve)

<a id="uno"></a>
UNO R3에 마이크를 달고 버튼을 누르면 3초간 녹음합니다. 녹음하는 동안 USB로 연결된 컴퓨터가 필요합니다. 폰과 연결할 때는 컴퓨터의 블루투스를 씁니다.

![UNO R3의 USB 단자가 위로 향하고 오른쪽 빵판에 버튼과 MAX4466이 연결된 조립도](bench/uno-assembly.jpg)

왼쪽은 **UNO R3**, 오른쪽은 선을 꽂아 연결하는 **빵판**입니다. 검은 버튼을 누르면 보라색 마이크가 소리를 받고 UNO가 USB 선으로 컴퓨터에 보냅니다. **컴퓨터의 마이크는 쓰지 않습니다.** UNO R4, Nano, Uno Q는 이 예제를 그대로 쓸 수 없습니다.

**시작하기 전에**　[λx를 설치](../README.md#app)하고 [소스 ZIP](../README.md#downloads)을 풀어 두세요. 명령은 `kit.py`가 보이는 폴더에서 실행합니다. 주변 사람의 동의를 받고 본인 목소리로 시험하세요. 녹음과 재생에는 키가 필요 없습니다.

[코딩 도구용 프롬프트](BOARDS.md#agent-voice)

<a id="parts"></a>
## 1. 부품 다섯 가지 고르기

**UNO R3는 MAX4466 마이크 모듈을 씁니다.** 마이크에서 나온 작은 전압을 키워 A0에서 읽습니다. USB로 컴퓨터에 연결해 쓰는 이 예제에 가장 간단한 구성입니다. [마이크 가격과 연결 방식 비교](BOARDS.md#microphone)

상품명을 누르면 판매 페이지가 열립니다. 한 묶음에 여러 개가 든 품목은 실제 쓸 개수만 꺼내세요. 아래 옵션은 확인 당시 모두 무료 배송이었습니다.

| 부품 | 고를 옵션 | 가격 |
| :---: | --- | ---: |
| ![UNO 호환 보드와 USB 선](https://ae-pic-a1.aliexpress-media.com/kf/S52d97b1fbda14e939cff9ab8b7fb0cccE.jpg_120x120q75.jpg)<br>[UNO 호환 보드와 USB 선](https://www.aliexpress.com/item/1005010462990932.html) | With cable · ATmega328P · 16 MHz | **₩6,917** |
| ![마이크와 증폭기](https://ae-pic-a1.aliexpress-media.com/kf/Sfaeeca4e16ad4c6e83191d08c82bb282o.jpg_120x120q75.jpg)<br>[마이크와 증폭기](https://www.aliexpress.com/item/1005007483195353.html) | 1pc · GY-MAX4466 · OUT / GND / VCC | **₩2,448** |
| ![버튼 50개 중 1개 사용](https://ae-pic-a1.aliexpress-media.com/kf/S9835a78ed5cc4b27877f45dad3779c074.jpg_120x120q75.jpg)<br>[버튼 50개 중 1개 사용](https://www.aliexpress.com/item/1005009294660310.html) | 6×6×6 mm · 2 PIN | **₩2,905** |
| ![빵판 1개](https://ae-pic-a1.aliexpress-media.com/kf/S1d3bde077ca34a1d94ef4d00755a7945J.jpg_120x120q75.jpg)<br>[빵판 1개](https://www.aliexpress.com/item/1005012767719623.html) | 400 holes white | **₩5,453** |
| ![양쪽에 핀이 달린 선 40개 중 5개 사용](https://ae-pic-a1.aliexpress-media.com/kf/Se190f641b76b41f8ab79a7533d68da7cA.jpg_120x120q75.jpg)<br>[양쪽에 핀이 달린 선 40개 중 5개 사용](https://www.aliexpress.com/item/1005006205169394.html) | M-M(20CM) 40PCS | **₩2,161** |

합계 **19,884원**입니다. 보드와 선이 있으면 **12,967원**입니다. 다른 판매처의 [R3 SMD with cable 7,445원](https://www.aliexpress.com/item/1005008755502272.html)을 고르면 합계 **20,412원**입니다. USB 단자 모양과 16 MHz ATmega328P 표기를 확인하세요.

![핀을 따로 주는 모듈과 핀이 붙어 있는 모듈](art/header-ko.svg)

**마이크는 금속 원통까지 달려 있어야 합니다.** 구멍 세 개와 핀을 따로 주는 상품은 핀을 납땜해야 합니다. 도구가 없다면 [핀을 붙여 파는 모듈](https://www.aliexpress.com/w/wholesale-MAX4466-soldered-header.html)을 찾거나 판매자에게 조립을 요청하세요. 구멍에 선을 걸치기만 하면 소리가 끊깁니다.

**가격 기준**　[보드별 비용 비교](BOARDS.md#cost)와 같은 12월 27일 한국 배송 기준입니다. 신규 할인은 제외했습니다. 주문 전 옵션과 배송비를 다시 확인하세요.

UNO 보드가 이미 있다면 CPU에 **ATmega328P**, 보드에 **16 MHz**가 표시되어 있는지 먼저 확인하세요. USB 선은 컴퓨터에서 포트를 찾을 수 있는 데이터용이어야 합니다.

마이크는 **OUT, GND, VCC** 세 곳에 연결합니다. 두 끝이 뾰족한 선을 다섯 개 꺼내세요. 버튼용 두 개, 마이크용 세 개입니다.

<a id="setup"></a>
## 2. USB 선만 연결해서 프로그램 넣기

1. [Arduino IDE](https://www.arduino.cc/en/software/)를 설치하고 **파일 → 열기**에서 [examples/UnoMic/UnoMic.ino](../examples/UnoMic/UnoMic.ino)를 여세요. 이 파일이 UNO에 넣을 프로그램입니다.
2. **도구 → 보드 → Arduino AVR Boards → Arduino Uno**를 고르세요. 없으면 보드 매니저에서 **Arduino AVR Boards**를 설치합니다. 왼쪽 위 체크 표시로 컴파일해 보세요. 여기까지는 보드가 없어도 됩니다.
3. 기존 프로그램을 덮어써도 되는 실습용 UNO만 연결하세요. **도구 → 포트**에서 방금 생긴 항목을 고르고 이름을 적어 둡니다. Windows에서는 `COM7`, Mac에서는 `/dev/cu.usbserial-…`처럼 보입니다. 옆의 오른쪽 화살표를 눌러 업로드합니다. 업로드가 끝나면 **시리얼 모니터를 닫고 USB를 빼세요.**

<a id="wiring"></a>
## 3. 선 다섯 개 꽂기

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

## 4. 컴퓨터에 연결 도구 설치하기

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

**[대화를 길게 녹음하고 실시간으로 받아쓰려면 →](LIVE.md#uno)**　아래 3초 녹음은 배선과 연결을 확인할 때 씁니다.

<a id="record"></a>
## 5. 녹음하고 보내기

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

<a id="listen"></a>
## 6. λx에서 내 목소리 듣고 받아쓰기

1. 컴퓨터에서 `SHARE`를 입력하고 Enter를 누릅니다. 90초 안에 λx의 **기기 → 기기 등록**을 여세요. 이미 다른 기기가 있으면 **기기 추가**를 누르세요. `LX Kit` 또는 컴퓨터 이름이 보일 수 있습니다. 처음에는 **본체에서 승인하기**를 누르세요.
2. 터미널의 **BOARD**와 폰의 기기 지문, **PHONE**과 앱에 표시된 휴대폰 지문을 각각 64자리 끝까지 대조합니다. 둘 다 같을 때만 **폰에서 먼저 승인**하고 터미널에 50초 안에 `YES`를 입력하세요. 다르면 Ctrl+C로 중단하세요.

![기기와 폰에서 두 번호를 각각 비교하는 방법](art/compare-ko.svg)

3. 읽기를 허용하고 **기기 → 지금 쓰는 기기 → 가져올 수 있는 파일**에서 **PC audio**를 고르세요. **폰으로 가져오기**가 끝날 때까지 두 화면을 켜 두세요.
4. **기록 → 방금 받은 3초 녹음**을 재생하세요. 내 목소리가 들리면 [API 키 발급부터 받아쓰기까지](AI.md#imported) 따라 하세요. **⋯ → 녹음 분석 → 받아쓰기 → 분석하기**를 누르고 **텍스트**에서 방금 말한 문장을 확인하세요.

**다시 하려면** 같은 컴퓨터에서 녹음 명령부터 반복합니다. 이미 등록된 폰은 기기 탭에서 기존 항목을 여세요. 한 번에 한 폰만 읽습니다. 예제를 닫으면 임시 소리가 사라지고 폰으로 가져온 파일은 남습니다. 처음 등록한 폰을 바꾸려면 같은 명령에서 `--mic`과 그 뒤 옵션을 `--forget`으로 바꾼 후 대상을 확인하고 `FORGET`을 입력하세요. 폰에서도 해당 등록만 해제합니다.

**마이크를 사기 전에** 위 녹음 명령의 `--mic`부터 끝까지를 `--sample`로 바꾸면 선을 꽂지 않고도 연결부터 확인할 수 있습니다. 이때 **Sample 01**은 컴퓨터가 보내는 10초짜리 시험음입니다. 목소리 실습은 `--mic`으로 다시 실행해야 합니다.

<a id="solve"></a>
## 어디서 막혔나요?

| 증상 | 가장 먼저 확인할 것 |
| --- | --- |
| UNO에서 PRESS가 안 보임 | Arduino IDE 시리얼 모니터를 닫고 UNO 포트와 스케치를 확인하세요. |
| 버튼을 눌러도 반응 없음 | e3과 e5를 사용하고 a3과 a5에 선을 꽂았는지 확인하세요. 버튼을 누른 채 실행하지 마세요. |
| UNO에서 소리가 작거나 찌그러짐 | 마이크에 조금 더 가까이 말하세요. 너무 크면 멀리 두세요. OUT과 A0를 확인하세요. |
| 폰에서 컴퓨터가 안 보임 | 양쪽 블루투스와 λx의 권한을 확인하세요. 컴퓨터가 블루투스 주변 기기로 동작해야 합니다. Linux에서 다른 어댑터를 쓰면 `--adapter hci1`처럼 실제 이름을 지정하세요. |
| 목소리가 들리는데 글이 안 나옴 | [OpenAI 잔액과 키 확인](AI.md#help) 후 조용한 곳에서 짧고 분명하게 다시 말하세요. |

**확인한 범위**　UNO 스케치를 컴파일하고 모의 USB 입력으로 검사했습니다. 앱의 수신 코드로 파일을 읽었습니다. [실제 배선과 음질, 폰 연결은 확인이 남았습니다.](TESTING.md)
