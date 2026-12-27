# 어떤 녹음기를 만들까요?

[English](BOARDS.en.md) · [첫 화면](../README.md) · [λx 설치](../README.md#app) · [ESP32-S3](ESP32.md) · [Arduino UNO R3](ARDUINO.md) · [Raspberry Pi 4B](RASPBERRY_PI.md) · [Claude Code · Codex](#agent-voice)

**처음 시작한다면 ESP32-S3를 권합니다.** 브라우저에서 프로그램을 설치할 수 있고, 녹음할 때는 보드가 직접 폰과 연결됩니다. 이미 UNO나 Pi가 있다면 새 보드를 사기 전에 아래에서 가진 보드를 고르세요. 세 종류 중 하나만 준비하면 됩니다.

<a id="cost"></a>
## 부품값과 연결 방법 비교

| 가진 것 | 녹음해서 폰으로 보내는 방법 | 전부 살 때 |
| --- | --- | ---: |
| [ESP32-S3](ESP32.md) | 마이크 → ESP32-S3 → 블루투스로 λx | **56,413원** |
| [Arduino UNO R3](ARDUINO.md) | 마이크 → UNO → USB로 컴퓨터 → 블루투스로 λx | **19,884원** |
| [Raspberry Pi 4 Model B](RASPBERRY_PI.md) | 마이크 → Pi → 블루투스로 λx | **215,676원** |
| [컴퓨터와 폰](START.md) | 컴퓨터 마이크 → 블루투스로 λx | **추가 부품 0원** |

**가격 기준**　2026년 12월 27일 AliExpress 한국 배송 옵션을 확인한 예입니다. 신규 회원 할인을 빼고 묶음 전체 가격을 더했습니다. 폰, 컴퓨터, 납땜, Pi 초기 설정용 장비와 API 요금은 제외했습니다. 결제 전 옵션과 배송비를 확인하세요.

### 3초 점검과 연속 녹음 중에서 고르세요

처음 배선한 날에는 “하나, 둘, 셋”을 녹음해 마이크와 폰 연결을 확인하세요. 대화를 녹음할 때는 [버튼으로 시작하고 끝내기](LIVE.md)를 보세요. ESP32-S3 기본 가격은 카드 없는 구성입니다. [원본을 보관하는 추가 부품](LIVE.md#esp)도 확인하세요.

<a id="microphone"></a>
## UNO용 마이크가 더 싼데, 다른 보드에도 써도 될까요?

**이 설명서대로 조립한다면 UNO R3에는 MAX4466을, ESP32-S3와 Raspberry Pi 4B에는 INMP441을 사세요.** ESP32-S3에 Arduino 방식으로 프로그램을 올려도 보드는 그대로여서 INMP441을 씁니다.

| UNO R3 | ESP32-S3와 Raspberry Pi 4B |
| --- | --- |
| ![금속 마이크와 OUT 핀이 달린 MAX4466 모듈](bench/max4466.jpg) | ![SD, SCK, WS가 표시된 INMP441 모듈](bench/mic.jpg) |
| [MAX4466 모듈 ₩2,448](ARDUINO.md#parts) | [INMP441 모듈 ₩14,270](ESP32.md#parts) |
| 소리에 따라 바뀌는 전압을 OUT 한 선으로 보냅니다. | 마이크가 소리를 숫자로 바꿔 SD로 보냅니다. SCK와 WS는 읽을 때를 맞추는 선입니다. |

- **UNO R3**는 A0에서 전압을 읽을 수 있습니다. 마이크와 증폭기가 붙은 모듈을 쓰면 별도의 변환기 없이 연결됩니다. 예제는 1초에 8,000번 소리를 읽어 USB로 컴퓨터에 보냅니다. 모듈 뒤의 작은 나사로 소리 크기도 조절할 수 있습니다.
- **ESP32-S3와 Pi 4B**는 디지털 소리를 받는 I²S 방식을 함께 씁니다. 두 예제 모두 1초에 16,000번 소리를 읽습니다. 같은 INMP441 하나를 옮겨 쓸 수 있습니다. 전원을 끄고 [ESP32-S3](ESP32.md#wiring) 또는 [Pi](RASPBERRY_PI.md#wiring) 배선표를 다시 확인하세요.
- **이미 MAX4466이 있다면** UNO에 쓰는 게 가장 간단합니다. ESP32-S3에서 쓰려면 전압을 읽는 핀과 녹음 코드를 바꿔야 합니다. Pi에는 전압을 숫자로 바꿀 수 있는 별도 오디오 입력 장치도 필요합니다. 반대로 INMP441의 SD를 UNO의 A0에 꽂아도 이 예제로는 녹음되지 않습니다.

두 상품의 가격 차이는 **₩11,822**입니다. 위에서 고른 INMP441은 핀이 납땜된 옵션이고 MAX4466은 직접 납땜해야 할 수 있습니다. 같은 조건으로 음질이나 AI의 받아쓰기 정확도를 비교한 결과는 아직 없습니다. UNO는 녹음하는 내내 컴퓨터가 필요하므로 컴퓨터 없이 쓸 계획이면 ESP32-S3가 편합니다.

[UNO R3 입력 단자](https://docs.arduino.cc/hardware/uno-rev3/) · [MAX4466 모듈의 동작 예](https://www.adafruit.com/product/1063) · [INMP441 신호 규격](https://invensense.tdk.com/wp-content/uploads/2015/02/INMP441.pdf)

## ESP32-S3

![ESP32-S3 녹음기 조립도](bench/assembly.jpg)

보드와 USB 데이터 선만 있으면 시험음부터 들을 수 있습니다. 내 목소리를 녹음할 때 INMP441과 버튼을 추가하세요. 부품 일곱 가지와 배송비 6,203원을 합쳐 56,413원입니다.

[부품표](ESP32.md#parts) · [배선](ESP32.md#wiring) · [녹음하기](ESP32.md#record)

## Arduino UNO R3

![Arduino UNO R3 녹음기 조립도](bench/uno-assembly.jpg)

UNO에 연결한 MAX4466 마이크로 녹음합니다. USB로 연결한 컴퓨터의 블루투스를 통해 폰에 보냅니다. 보드와 USB 선이 있다면 나머지는 12,967원입니다.

[부품표](ARDUINO.md#parts) · [배선](ARDUINO.md#wiring) · [녹음하기](ARDUINO.md#record)

## Raspberry Pi 4B

![Raspberry Pi 4B 녹음기 조립도](bench/pi-assembly.jpg)

Pi가 컴퓨터 역할까지 합니다. Pi OS와 전원이 준비되어 있다면 INMP441, 버튼, 빵판, 연결선, 저항만 추가하세요. 다섯 품목은 27,656원입니다.

[부품표](RASPBERRY_PI.md#parts) · [배선](RASPBERRY_PI.md#wiring) · [녹음하기](RASPBERRY_PI.md#record)

## 녹음을 글로 바꾸기

![버튼 녹음에서 폰으로 가져오기와 받아쓰기까지](art/voice-path-ko.svg)

**녹음을 가져온 다음 글로 바꾸려면** [λx 설치](../README.md) 후 [결제 화면 5장](AI.md#billing) → [OpenAI API 키 만들기](AI.md#openai) → [λx에 붙여넣기](AI.md#phone)를 따라 하세요. 키는 본인 폰의 λx에만 넣으세요. 보드나 컴퓨터에 넣지 않습니다. 재생까지는 무료이고, OpenAI를 이용해 받아쓰면 선택한 녹음이 전송되고 API 이용료가 듭니다. 주변 사람이 있다면 녹음과 전송에 동의를 먼저 받으세요.

<a id="help"></a>
## 어디서 막혔나요?

[ESP32-S3](ESP32.md#help) · [Arduino UNO R3](ARDUINO.md#solve) · [Raspberry Pi 4B](RASPBERRY_PI.md#solve) · [API](AI.md#help)

<a id="agent-voice"></a>
## Claude Code나 Codex에 부탁하기

```text
https://github.com/pkh31337/lx-device-kit/tree/v0.5.0
AGENTS.md를 먼저 읽고, docs/BOARDS.md가 있으면 그 안내를 따라 줘.
내 보드 한 종류만 골라 줘. UNO는 docs/ARDUINO.md, Pi는 docs/RASPBERRY_PI.md, ESP32는 docs/ESP32.md를 써 줘. 설치 후 docs/LIVE.md에서 내 보드로 연속 녹음과 통역까지 안내해 줘.
설치와 실물 조작 전에 내게 알려 줘. 부품과 핀을 표로 보여 주고, 연결은 내가 할게.
자동 시험은 합성 자료만 써 줘. USB 쓰기와 마이크, 등록 및 공유는 내가 직접 승인할게.
내 목소리를 λx에서 재생한 뒤 docs/AI.md에 따라 내가 키를 만들어 폰에 입력하고
가져온 녹음을 받아 적을 수 있게 안내해 줘. 키와 녹음은 요청하거나 저장하지 마.
```

**확인한 범위**　UNO와 ESP32-S3는 빌드를 확인했습니다. UNO와 Pi의 입력을 본뜬 자료로 변환, 끊어진 입력 거절, 모의 블루투스 전달과 앱이 쓰는 Dart 코드의 수신을 확인했습니다. 실제 배선, 마이크 음량, 두 폰 운영체제에서의 연결과 본인 목소리 인식은 [실물 시험표](TESTING.md#field-sheet)에 따로 기록하세요.
