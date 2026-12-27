# ESP32-S3로 만드는 첫 녹음기

**[대화를 길게 녹음하고 실시간으로 받아쓰려면 →](LIVE.md#esp)**　아래 3초 녹음은 배선과 연결을 확인할 때 씁니다.

새 버전에서는 같은 버튼 녹음기 프로그램으로 세 가지를 할 수 있습니다. `capture`는 3초 점검, `stream`은 실시간 전송, `studio`는 카드에 원본도 보관합니다.

![microSD · ESP32-S3 · INMP441](bench/voice-assembly.jpg)

[English](ESP32.en.md) · [처음으로](../README.md) · [Claude Code·Codex용 프롬프트](../README.md#agent) · [부품](#parts) · [설치](#install) · [폰 연결](#connect) · [배선](#wiring) · [녹음](#record) · [문제 해결](#help) · [보드 고르기](BOARDS.md#cost)

**먼저 보드만 연결해 보세요.** 마이크를 달기 전에 폰으로 시험음을 받아 놓으면 나중에 소리가 안 들릴 때 어디부터 확인할지 알 수 있습니다. 프로그램은 처음에 한 번만 설치합니다. 선을 다 연결한 뒤에도 같은 프로그램을 씁니다.

λx는 대화를 녹음하면서 AI로 실시간 받아쓰기와 통역을 하고, 녹음이 끝나면 내용을 요약해 주는 앱입니다. 이번 실습에서 녹음을 가져와 들을 때는 키가 필요 없습니다. [폰으로 먼저 녹음해 보기](../README.md#app)도 가능합니다.

**λx 앱 설치**　[**Google Play**](https://play.google.com/store/apps/details?id=com.commonsourcelab.lambdax)　·　[**App Store**](https://apps.apple.com/app/id6842183382)

Windows, Mac 또는 Linux 컴퓨터와 블루투스가 되는 폰을 준비하세요. 가장 간단한 [브라우저 설치](#browser)부터 보세요. 메뉴 이름은 λx 앱 1.23.0 기준입니다. 앱을 아직 받을 수 없다면 [컴퓨터로 시험음 주고받기](START.md)까지 먼저 해 볼 수 있습니다. 폰에 등록하고 실제 소리를 받아 보는 단계에는 호환 앱이 필요합니다.

**처음에는 1 → 2 → 3까지만 해 보세요.** 10초 소리가 들리면 성공입니다. 내 목소리를 녹음하고 싶을 때 4 → 5로 이어 가세요. 코드를 바꿀 때만 [Windows](#native)나 [Mac·Linux](#unix)로 건너뜁니다.

![빵판에 버튼과 저항을 꽂고 보드와 마이크를 양옆에 연결한 3D 완성도](bench/assembly.jpg)

**완성 모습**　왼쪽의 작은 컴퓨터가 ESP32-S3입니다. 가운데 흰 판은 납땜 없이 선을 꽂는 빵판이고, 오른쪽 동그란 부품이 마이크입니다. 연결을 알아보기 쉽게 실제 20 cm 선보다 짧게 그렸습니다. 이 그림은 조립 예시입니다. 선을 꽂을 때는 USB를 빼고 [4단계의 핀 이름과 구멍 번호](#wiring)를 따라가세요.

<a id="parts"></a>
## 1. 부품 고르기

**ESP32-S3는 INMP441을 씁니다.** 마이크가 소리를 숫자로 바꿔 보내므로 배선 후 바로 디지털 입력을 읽을 수 있습니다. Arduino 방식으로 빌드해도 같은 부품을 사세요. [마이크 가격과 연결 방식 비교](BOARDS.md#microphone)

**시험음만 들을 때**는 아래 그림의 ① 보드와 ⑦ USB 데이터 선만 있으면 됩니다. **내 목소리까지 녹음할 때**는 일곱 가지를 모두 준비하세요.

![책상 위에 준비할 일곱 종류의 부품](art/parts-ko.svg)

### 얼마나 들까요?

- **폰으로 직접 녹음**　추가 부품 0원. OpenAI를 쓰면 API 이용료가 별도입니다.
- **보드로 시험음 듣기**　보드와 USB 선 22,554원 + 표시 배송비 6,203원 = **28,757원**.
- **버튼 녹음기 한 대 만들기**　일곱 품목 50,210원 + 표시 배송비 6,203원 = **56,413원**. 보드와 선을 이미 샀다면 나머지 다섯 품목은 **27,656원**입니다.

2026년 12월 27일 AliExpress 한국어 화면에서 아래 옵션을 하나씩 골라 확인했습니다. 신규 회원 전용 할인이 있으면 옆에 표시된 원가를 썼습니다. **가격은 묶음 전체 금액**입니다. 보드 배송비는 4,016원, USB 선은 2,187원이며 나머지 다섯 품목은 무료 배송으로 표시됐습니다. 실제 주소, 묶음 배송, 할인과 세금에 따라 결제액은 달라질 수 있습니다.

상품명을 누르고 **사진 아래 선택한 옵션**을 확인하세요. 같은 페이지에서도 핀이나 선의 종류에 따라 다른 제품이 옵니다. 재고가 없으면 **다른 상품**으로 찾아보세요.

| 부품 | 고를 옵션 | 가격 · 대안 |
| :---: | --- | :---: |
| ![보드 1장](https://ae-pic-a1.aliexpress-media.com/kf/U6d4dac3648e64af89147b9e4d278a20bn.png_120x120q75.jpg)<br>[보드 1장](https://www.aliexpress.com/item/1005003979778978.html) | **S3-DevKitC-1-N16R8**. 양쪽 각 22핀. v1.1, RGB 핀 38, 납땜 확인 | **₩21,041**<br>[다른 상품](https://www.aliexpress.com/w/wholesale-ESP32-S3-DevKitC-1-N16R8.html) |
| ![마이크 1개](https://ae-pic-a1.aliexpress-media.com/kf/S4510c78fa4ab46acb6b421dfbf91f1696.jpg_120x120q75.jpg)<br>[마이크 1개](https://www.aliexpress.com/item/1005010794748755.html) | **Pin Welding**. INMP441. 노란 핀 두 줄이 이미 붙은 사진 선택 | **₩14,270**<br>[다른 상품](https://www.aliexpress.com/w/wholesale-INMP441-I2S-module.html) |
| ![버튼 50개](https://ae-pic-a1.aliexpress-media.com/kf/S9835a78ed5cc4b27877f45dad3779c074.jpg_120x120q75.jpg)<br>[버튼 50개](https://www.aliexpress.com/item/1005009294660310.html) | **6×6×6 mm · 2핀**. 누를 때만 연결되는 버튼. 다리 간격은 약 5 mm. 1개 사용 | **₩2,905**<br>[다른 상품](https://www.aliexpress.com/w/wholesale-6x6-2pin-tact-switch.html) |
| ![빵판 1개](https://ae-pic-a1.aliexpress-media.com/kf/S1d3bde077ca34a1d94ef4d00755a7945J.jpg_120x120q75.jpg)<br>[빵판 1개](https://www.aliexpress.com/item/1005012767719623.html) | **400 holes white**. a부터 j까지, 1부터 30까지 적힌 흰 판 | **₩5,453**<br>[다른 상품](https://www.aliexpress.com/w/wholesale-400-point-breadboard.html) |
| ![점퍼선 40개](https://ae-pic-a1.aliexpress-media.com/kf/S71bbf130435441dfb2fd199c78d92f7ey.jpg_120x120q75.jpg)<br>[점퍼선 40개](https://www.aliexpress.com/item/1005006205169394.html) | **M-F(20CM) 40PCS**. 한쪽은 핀, 반대쪽은 구멍. 13개 사용 | **₩2,086**<br>[다른 상품](https://www.aliexpress.com/w/wholesale-dupont-male-female-20cm.html) |
| ![저항 100개](https://ae-pic-a1.aliexpress-media.com/kf/S9fbc9264d67e4845beea1cf91a369d8cH.jpg_120x120q75.jpg)<br>[저항 100개](https://www.aliexpress.com/item/1005005305821597.html) | **100K · ¼ W · 1%**. 양쪽에 긴 다리가 있는 금속 피막 저항. 1개 사용 | **₩2,942**<br>[다른 상품](https://www.aliexpress.com/w/wholesale-100k-ohm-axial-resistor.html) |
| ![Micro-B 선 1개](https://ae-pic-a1.aliexpress-media.com/kf/H4b7651d3546d43b594247bdb7036537aF.jpg_120x120q75.jpg)<br>[Micro-B 선 1개](https://www.aliexpress.com/item/4000092077490.html) | **파란색 · 1미터**. USB-A와 Micro-B를 잇는 데이터 선 | **₩1,513**<br>[다른 상품](https://www.aliexpress.com/w/wholesale-micro-usb-data-cable.html) |

상품 사진은 각 판매 페이지에서 불러옵니다. 내려받는 그림 설명서에는 인터넷 없이도 보이도록 부품별 3D 그림을 넣었습니다.

![조립한 핀과 납땜이 필요한 빈 구멍 구별하기](art/header-ko.svg)

**납땜 없이 만들려면** 보드와 마이크 양쪽에 금속 핀이 이미 붙어 있어야 합니다. 핀이 작은 봉투에 따로 들어 있는 제품은 납땜이 필요합니다. 마이크는 작은 칩 하나만 파는 상품을 피하고 기판에 달린 모듈을 고르세요. 빵판에 전원을 따로 넣을 필요가 없습니다.

**이름이 비슷한 보드 구별하기**　N16은 프로그램을 넣는 공간이 16 MB, R8은 작업용 메모리가 8 MB라는 뜻입니다. 안테나가 기판 끝에 그려진 DevKitC-1을 고르세요. 1U는 외부 안테나를 연결하는 모델입니다. 같은 N16R8도 초기판은 표시등이 GPIO48에 달려 있습니다. 주문 전에 판매자에게 “ESP32-S3-DevKitC-1 v1.1, N16R8, RGB LED on GPIO38, headers soldered?”라고 물어보세요. 이 조건을 확인하기 어렵다면 [제조사 핀 표](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html)와 대조한 뒤 결정하세요. 호환 보드는 USB 단자 모양과 위치가 다를 수 있습니다.

**마이크를 이미 갖고 있다면**　INMP441은 소리를 디지털 신호로 보내는 I²S 마이크입니다. SCK와 WS가 따로 있습니다. CLK와 DAT만 있는 PDM 모듈은 [PDM 예제](FIELD.md#pdm)의 배선과 프로그램을 함께 사용하세요. 이 두 배선을 섞으면 소리를 받을 수 없습니다.

<a id="install"></a>
## 2. 마이크를 달기 전에 보드에 프로그램 넣기

<a id="browser"></a>
### 가장 쉬운 방법 · 브라우저로 설치

![브라우저에서 예제를 고르고 UART 포트를 선택하는 과정](art/browser-ko.svg)

이제부터 컴퓨터에 명령을 입력할 필요가 없습니다. **실습용 보드의 기존 프로그램과 데이터가 사라질 수 있습니다.**

1. **ESP32-S3-DevKitC-1 v1.1 N16R8** 실습 보드인지 확인합니다. 기존 프로그램을 덮어쓰므로 기존 제품과 다른 보드는 빼세요. 배선은 나중에 합니다.
2. 컴퓨터의 Chrome이나 Edge에서 [USB 설치 화면](https://pkh31337.github.io/lx-device-kit/#ko)을 여세요. 인터넷 없이 사용하려면 [USB 설치 파일](https://github.com/pkh31337/lx-device-kit/releases/download/v0.6.0/LX-Device-Kit-USB.html)을 미리 내려받아 같은 브라우저에서 엽니다. 모바일 브라우저에서는 설치할 수 없습니다.

![윗부분의 안테나와 아래쪽 UART 단자 위치](art/pins-ko.svg)

**① 예제를 고르세요.** 연결할 선은 USB 데이터 선 하나입니다. 한쪽은 컴퓨터, 다른 쪽은 보드의 **UART**에 꽂습니다. 나중에 마이크를 달 생각이라면 **버튼 녹음기**를 고르세요. 시험음도 들어 있습니다.

![첫 번째 카드에서 버튼 녹음기를 선택한 화면](screens/choose-ko.png)

**② 설치하세요.** 다른 보드를 빼고 이 보드를 덮어써도 되는지 확인하세요. 확인란을 누르면 파란 버튼이 켜집니다.

![확인란을 선택하면 USB 포트 선택 후 설치 버튼이 켜집니다](screens/install-ko.png)

**USB 포트 선택 후 설치**를 누르세요. 포트는 컴퓨터가 USB 선을 통해 보드와 통신하는 통로입니다. 목록에 방금 생긴 줄을 고릅니다. 잘 모르겠다면 설치를 시작하기 전에 취소하세요. USB 선을 뺐을 때 사라지고 다시 꽂으면 나타나는 항목을 찾으면 됩니다.

![포트 목록에서 연결 전후 비교하기. COM7은 예시](art/port-ko.svg)

브라우저가 다시 물으면 설치할 보드를 확인하고 승인합니다. **설치와 검사가 끝났습니다**가 나올 때까지 선을 빼지 마세요.

**③ 보드와 대화하세요.** **보드와 대화 열기**를 누르고 같은 포트를 다시 고르세요. `status`를 눌러 보드가 응답하는지 확인하세요. 아래는 실제 설치 화면에 시험용 응답을 띄운 예입니다.

![콘솔을 연 뒤 보이는 명령 버튼과 pair 시험 응답](screens/console-ko.png)

**이미 설치한 보드라면 ③에서 시작하세요.** 아래에서 `pair`처럼 적힌 단어는 화면에 있는 버튼입니다. 명령 창을 쓰는 분만 같은 단어를 입력하고 Enter를 누르세요.

**포트가 안 보이나요?** 충전 전용 선과 데이터 선은 모양이 비슷합니다. 다른 데이터 선으로 바꾸고 다른 터미널을 닫으세요. 필요하면 [USB 드라이버 안내](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/get-started/establish-serial-connection.html)를 확인하세요. 보호된 기기에는 설치하지 않습니다. 단자와 모델을 먼저 확인하세요. 이 페이지에서의 실물 설치 검증은 남아 있습니다.

<a id="connect"></a>
## 3. 폰으로 시험음 받기

![앱에서 보드를 찾고 지문을 비교한 뒤 저장공간에서 파일을 가져오는 순서](art/pair-ko.svg)

1. **폰**에서 블루투스를 켜고 λx 앱의 **기기** 탭을 엽니다. 둘러보기를 사용 중이면 먼저 종료하세요. 블루투스나 근처 기기 접근을 물으면 허용합니다.
2. **컴퓨터**에서 `pair`를 누르세요. `LX pair 120s`가 표시되면 2분 안에 폰에서 **기기 등록**을 누릅니다. 이미 다른 기기를 쓰고 있다면 **기기 추가**를 누르세요.
3. **폰**에서 `LX · …` 항목을 고르고 **본체에서 승인하기**를 누릅니다. 같은 이름이 여러 개라면 시험할 한 대만 등록 대기로 둡니다.
4. **컴퓨터**에서 `pins`를 누르세요. `device`는 폰에 보이는 기기 지문과, `phone`은 폰 지문과 비교합니다. 지문은 상대가 맞는지 확인하는 긴 문자열입니다. **각각 64자리가 모두 같을 때만** 다음으로 진행합니다. 다르거나 모르는 요청이면 컴퓨터에서 `reject`를 누르세요. 지문을 캡처해 공유하지 마세요.

![두 지문은 생체 지문이 아니라 화면에서 비교할 코드입니다](art/compare-ko.svg)

5. **폰**에서 **둘 다 일치합니다**를 누릅니다. 보드에서 `status`를 보냈을 때 `mode=3`이면 `match`를 누르세요. 지문 확인 시간은 최대 60초입니다. 시간이 지났다면 지난 창을 닫고 2번부터 다시 시작합니다.
6. **폰**에서 **기기 연결 → 확인**을 누릅니다. 시험음 모드에서는 파일만 가져옵니다. 기기 탭에서 보드 카드를 누르고 **저장공간**으로 들어가세요. **모든 파일과 트랙**이 있다면 그 목록을 엽니다.
7. `Sample 01`을 골라 **폰으로 가져오기 → 기록 열기**를 누릅니다. 음량을 작게 두고 10초 시험음을 재생합니다. 이 소리는 보드에 미리 들어 있으므로 마이크가 없어도 됩니다.

**시험음이 들리면 여기서 끝내도 됩니다.** 목소리도 녹음하려면 **버튼 녹음기**가 설치되어 있어야 합니다. 시험음 전용을 설치했다면 [2단계](#browser)에서 버튼 녹음기로 바꾸고 연결을 확인한 뒤 진행하세요.

![창을 닫고 USB를 뽑은 뒤 불이 꺼졌는지 확인](art/unplug-ko.svg)

등록은 그대로 두세요. 브라우저에서는 **닫기**를 누르세요. 명령 창에서는 Ctrl+]를 누릅니다. USB 선을 뽑고 보드의 불이 모두 꺼졌는지 확인하세요.

<a id="wiring"></a>
## 4. 전원을 빼고 선 연결하기

보드와 마이크는 책상에 나란히 놓습니다. 점퍼선의 **구멍이 있는 끝**을 보드나 마이크의 금속 핀에 끼우고 **뾰족한 끝**을 빵판에 꽂습니다. 색이 달라도 괜찮습니다. 양 끝에 종이테이프로 단자 이름을 적어 두면 편합니다.

![점퍼선의 구멍 쪽과 뾰족한 핀 쪽 구별하기](art/jumper-ko.svg)

### 빵판에서 연결되는 구멍 찾기

![같은 번호의 a부터 e까지가 한 줄입니다. 가운데 홈 맞은편과 위아래 줄은 따로 떨어져 있습니다.](art/rows-ko.svg)

빵판을 세로로 놓고 숫자 1을 위로 두세요. 왼쪽 a부터 e까지의 다섯 구멍은 **같은 숫자끼리** 안에서 이어져 있습니다. 예를 들어 a8과 e8에 선을 꽂으면 두 선이 연결됩니다. a8과 a9는 연결되지 않습니다. 가운데 홈을 건너면 같은 숫자라도 별개입니다. 이번에는 왼쪽 다섯 열만 씁니다. 양옆의 긴 빨강·파랑 전원 줄은 비워 두세요.

![위에서 본 점퍼선 13개와 버튼, 마이크의 위치](bench/top.jpg)

**위에서 본 완성 모습**　보드에서 빵판으로 7개, 마이크에서 빵판으로 6개가 갑니다. 선 색은 아래 그림과 맞췄습니다. 실제 선은 색이 달라도 됩니다.

### 버튼부터 연결하기

![버튼을 e3과 e5에 꽂고 보드의 6과 G에서 a3과 a5까지 연결](art/button-ko.svg)

1. 버튼 한쪽 다리를 **e3**, 다른 다리를 **e5**에 넣습니다. 다리 간격이 다르면 억지로 밀지 말고 두 다리가 들어가는 서로 다른 빈 줄을 골라 아래 선도 그 줄에 맞추세요.
2. 보드 왼쪽의 숫자 **6**에서 **a3**으로 선 하나를 연결합니다. GPIO는 보드의 신호 핀이라는 뜻입니다. GPIO6은 버튼을 눌렀는지 읽습니다.
3. 보드 왼쪽 맨 아래 **G**에서 **a5**로 연결합니다. G와 GND는 같은 뜻입니다. 두 다리를 같은 줄에 꽂으면 계속 누른 것처럼 보입니다.

### 보드에서 빵판으로, 빵판에서 마이크로

**먼저 전원 두 줄만 연결하세요.** 보드의 3V3을 a8에, 마이크의 VDD를 e8에 꽂습니다. 10번 줄에는 보드 G, 마이크 GND, 마이크 L/R이 함께 연결됩니다. **5V는 비워 두세요.**

![8번 줄은 3V3, 10번 줄은 GND와 L/R](art/power-ko.svg)

**다음은 소리를 전달하는 세 줄입니다.** 보드에 적힌 5, 4, 7을 순서대로 찾으세요. 마이크에서 SD, SCK, WS라고 쓰인 핀을 각각 그림에 맞춰 연결합니다. 줄 번호가 건너뛰는 부분은 비웁니다.

![14번 SD, 18번 SCK, 22번 WS를 한 줄씩 확인](art/signals-ko.svg)

**전체 연결을 대조하세요.** 아래 표와 그림에는 마지막에 연결할 저항도 보입니다.

![왼쪽에 보드 핀, 가운데에 빵판의 왼쪽 다섯 열과 저항, 오른쪽에 INMP441의 각 단자를 표시한 배선도](art/map-ko.svg)

왼쪽 J1, 오른쪽 J3는 보드 양쪽의 핀 묶음입니다. 예를 들어 J1-4는 왼쪽 위에서 네 번째 핀입니다. 마이크 단자 배열은 판매처마다 다르므로 **그림의 순서보다 실제 기판에 인쇄된 이름**을 따르세요. 한 줄씩 끝까지 연결합니다.

| 보드에서 출발 | 빵판에 꽂는 곳 | 반대쪽에 연결할 부품 | 역할 |
| --- | --- | --- | --- |
| J1-6 · 6 | a3 ↔ e3 | 버튼 한쪽 | 누름 감지 |
| J1-22 · G | a5 ↔ e5 | 버튼 반대쪽 | 버튼의 기준 전압 |
| J1-1 · **3V3** | a8 ↔ e8 | VDD 또는 3V3 | 마이크 전원 |
| J3-1 · G | a10 ↔ e10 | GND | 마이크 기준 전압 |
| 같은 10번 줄 | d10 | L/R | 왼쪽 소리 선택 |
| J1-5 · 5 | a14 ↔ e14 | SD 또는 DOUT | 마이크가 소리를 보냄 |
| J1-4 · 4 | a18 ↔ e18 | SCK 또는 BCLK | 보드가 박자를 보냄 |
| J1-7 · 7 | a22 ↔ e22 | WS 또는 LRCLK | 왼쪽과 오른쪽을 구분 |

**마지막으로 저항을 꽂습니다.** 100 kΩ 저항의 한쪽 다리는 **c10**, 다른 다리는 **c14**에 넣습니다. 방향은 상관없습니다. 마이크가 신호를 보내지 않을 때 SD 선의 전압이 불안정해지지 않도록 합니다. SD와 GND를 점퍼선으로 직접 이어 버리면 소리를 받을 수 없습니다. [마이크 제조사 자료](https://product.tdk.com/system/files/dam/doc/product/sw_piezo/mic/mems-mic/data_sheet/inmp441.pdf)의 연결 예도 참고하세요.

![마이크 안쪽 두 줄 확대. d10과 e10은 GND에 연결되고 c10과 c14 사이에는 저항이 있습니다.](art/detail-ko.svg)

![빵판 확대. 검은 버튼은 e3과 e5, 저항은 c10과 c14에 꽂혀 있음](bench/detail.jpg)

**마지막 확인**　검은 버튼은 e3과 e5, 파란 저항은 c10과 c14입니다. 마이크의 GND와 L/R은 각각 e10과 d10에 꽂아 같은 줄에서 만납니다.

**전원을 넣기 전에** 8번 줄에는 3V3와 VDD만, 10번 줄에는 보드 G와 저항 한쪽, L/R, GND가 있는지 확인합니다. **5V는 비워 둡니다.** 마이크의 L/R은 어느 채널로 보낼지 고정하는 핀이고, WS는 보드에서 오는 신호를 받는 핀입니다. 마이크에 난 작은 소리 구멍을 책상이나 테이프로 막지 마세요.

**[대화를 길게 녹음하고 실시간으로 받아쓰려면 →](LIVE.md#esp)**　아래 3초 녹음은 배선과 연결을 확인할 때 씁니다.

<a id="record"></a>
## 5. 내 목소리를 녹음하고 폰으로 가져오기

**본인 목소리로 시험하세요.** 다른 사람이 있다면 먼저 설명하고 동의를 받습니다. 이 예제는 소리를 확인하는 단계와 저장하는 단계를 나눴습니다. 두 단계 모두 명령을 보내고, 보드의 빨간 RGB 표시등을 확인하고, 버튼을 누르는 순서입니다. USB를 꽂으면 항상 켜지는 전원등과 구분하세요.

![meter로 입력 크기 확인, capture로 녹음, 5분 안에 가져오기](art/take-ko.svg)

1. **폰과의 연결만 잠시 끊습니다.** 다른 블루투스 장치에 영향이 없다면 폰 설정에서 블루투스를 잠시 꺼 두는 방법이 간단합니다. 페어링 해제나 기기 삭제는 누르지 마세요.

2. **전원을 다시 연결합니다.** USB를 UART에 꽂으세요. 처음 설치할 때 쓴 방법 한 가지만 고르세요.

- **브라우저**　설치 화면에서 **보드와 대화 열기**를 누르고 동일한 포트를 고릅니다. 다시 설치하지 마세요.
- **Windows에서 직접 빌드**　[포트 확인](#native) 후 `python kit.py monitor --port COM7`에서 번호를 바꿔 실행합니다.
- **Mac·Linux 터미널**　[통신 창](#flash)을 다시 엽니다. WSL 2를 쓰는 경우에만 [USB를 다시 연결](#windows-usb)합니다.

먼저 `status`를 눌러 `mode=0`, `controllers=1`, `serving=0`을 확인합니다. 등록한 폰이 한 대이고 지금 통신 중인 폰이 없어야 합니다.

![빨간불이 켜지면 버튼을 눌러 말하고 불이 꺼지면 놓기](art/hold-ko.svg)

3. **입력을 확인합니다.** `meter`를 누르고 RGB 등이 빨갛게 바뀌면 15초 안에 버튼을 누르세요. “하나, 둘, 셋”이라고 말하면서 불이 꺼질 때까지 3초에서 4초 정도 누릅니다. `LX level` 뒤 숫자가 목소리에 따라 달라지고 `LX meter done, nothing saved`가 나오면 성공입니다. 이때는 아무 소리도 저장되지 않습니다.
4. **녹음합니다.** 버튼을 떼고 `capture`를 보냅니다. 빨간불을 확인한 뒤 다시 누르고 짧게 말합니다. 처음 약 0.3초는 마이크가 준비되기를 기다립니다. 불이 꺼진 뒤 놓으세요. 중간에 손을 떼면 취소됩니다. 빨간불이 들어오지 않으면 버튼을 누르지 말고 전원을 분리하세요.

![화면에 RAM WAV가 보이면 USB를 유지하고 같은 폰으로 가져오기](art/finish-ko.svg)

5. **보드 전원을 유지합니다.** `LX RAM WAV 3 s.`가 보이면 성공입니다. 마이크가 받은 소리 3초가 보드의 임시 메모리에 남습니다. USB를 빼거나 터미널을 다시 열어 보드를 재시작하면 사라집니다.
6. **5분 안에 같은 폰으로 받습니다.** 꺼 둔 블루투스를 켜고 λx의 **기기** 탭에서 등록한 보드를 엽니다. 처음처럼 저장공간에서 이번에는 `Button test`를 고릅니다. **폰으로 가져오기**를 누르고 끝날 때까지 연결을 유지하세요. **기록 열기** 또는 **기록** 탭에서 목소리가 들리는지 확인합니다.

**보드에는 얼마나 남나요?** 녹음 한 개만 잠시 보관합니다. 16 kHz 모노 WAV로 96,044바이트입니다. 읽기를 시작한 뒤 파일을 닫거나 연결이 끊기면 보드의 임시 녹음은 지워집니다. 전송이 중단됐다면 다시 녹음하세요. 가져오기 전에는 `clear`로 지울 수 있습니다. 폰에 이미 저장한 기록은 폰에서 따로 관리합니다.

**7. 내 목소리를 글로 확인하세요.**　[OpenAI 결제와 API 키 발급](AI.md#billing)을 따라 키를 폰에 넣으세요. [가져온 3초 녹음](AI.md#imported)에서 **⋯ → 녹음 분석 → 받아쓰기 → 분석하기**를 누르고 텍스트를 확인하세요. 시험음은 말소리가 없어 받아쓸 수 없습니다.

<a id="help"></a>
## 6. 막힌 곳에서 다시 시작하기

| 보이는 증상 | 먼저 해 볼 일 |
| --- | --- |
| 포트가 생기지 않음 | 충전 전용 선인지 확인하고 UART에 데이터 선을 꽂습니다. [USB 연결 확인](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/get-started/establish-serial-connection.html)에서 운영체제별 드라이버를 확인합니다. |
| `Could not open port` | 다른 터미널이나 보드 프로그램을 닫고 포트를 다시 찾습니다. Linux에서는 시리얼 포트 사용 권한도 확인하세요. |
| `Connecting…`에서 멈춤 | 보드에 달린 BOOT를 누른 채 RST를 한 번 눌렀다 놓고 BOOT를 놓습니다. 설치를 재시도하고, 완료 후 RST를 누릅니다. 빵판의 녹음 버튼은 쓰지 않습니다. |
| 앱에 보드가 안 보임 | 앱이 둘러보기 모드인지 확인하고, 보드가 미등록 상태면 `pair`를 다시 입력한 뒤 **다시 찾기**를 누릅니다. 등록을 마쳤다면 등록 목록에서 선택합니다. |
| `LX unknown command` | 영문 소문자로 입력합니다. `help`에 `meter`가 없다면 설치한 빌드를 확인합니다. INMP441에는 `--mode inmp441`이 필요합니다. |
| `LX use one paired phone…` | `status`를 확인합니다. 등록 0대면 3단계로, 연결 중이면 5단계 처음으로 돌아갑니다. 등록이 여러 대라면 다른 사람의 등록을 지우지 말고 전용 보드를 사용하세요. |
| 빨간불이 안 들어옴 | 녹음을 멈추고 보드 버전과 RGB 핀이 GPIO38인지 확인합니다. |
| `LX cancelled or no signal` | 끝까지 누르기 전에 손을 뗐는지 확인합니다. 전원을 빼고 10번 줄의 L/R, 14번 SD, 18번 SCK, 22번 WS를 다시 맞춥니다. |
| 시험음만 보임 | `meter`는 저장하지 않습니다. `capture` 완료 문구와 5분 제한을 확인하고 등록한 보드의 파일 목록을 다시 여세요. |

## 직접 코드를 바꾸는 분을 위한 설치 방법

위에서 브라우저로 설치했다면 여기서 다시 설치할 필요가 없습니다. **빌드**는 프로그램을 컴퓨터에 만드는 작업입니다. USB로 보드에 쓰는 단계는 따로 있습니다.

[ESP32에서 Arduino 코드를 쓰려면](#arduino) 아래 환경을 먼저 준비하세요. 기본 실습은 브라우저 설치만으로 끝납니다.

<a id="native"></a>
### 소스를 바꿨다면 · Windows에서 직접 빌드

![컴퓨터에 파일 만들기와 기기에 쓰기 구별하기](art/build-ko.svg)

![Windows에서 확인할 폴더와 빌드 완료 문구, COM 번호](art/native-ko.svg)

**처음 한 번**　[Espressif 공식 설치 안내](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/get-started/windows-setup.html)에서 Windows 설치 프로그램을 받아 **ESP-IDF 5.5.6**과 **ESP32-S3**를 선택합니다. [소스 ZIP](https://github.com/pkh31337/lx-device-kit/releases/download/v0.6.0/lx-device-kit-0.6.0.zip)을 풀고 `C:\lx\kit.py`가 보이게 놓으세요. 빈 폴더를 사용하고 공백이 없는 짧은 경로를 권합니다. WSL 2, Ubuntu와 별도 C 컴파일러는 필요 없습니다.

**보드 없이 프로그램 만들기**　시작 메뉴의 **ESP-IDF 5.5.6 PowerShell**을 엽니다. 아래 명령을 한 줄씩 실행하세요.

```powershell
cd C:\lx
python kit.py sample
python kit.py build --mode inmp441 --out C:\lx-build
```

`Checked inmp441 example`과 아래의 설치 파일 네 개가 보이면 성공입니다. 이미 출력 폴더가 있다면 새 이름으로 바꿔 실행하세요. `kit.py check`는 개발자용 별도 검사입니다. 이 실습에서는 건너뜁니다.

**보드가 왔을 때**　USB를 꽂기 전과 UART 단자에 꽂은 후에 각각 `python kit.py ports`를 입력합니다. 새로 생긴 번호가 내 포트입니다. 아래의 `COM7`을 두 군데 모두 직접 확인한 번호로 바꾸세요.

```powershell
python kit.py install --mode inmp441 --out C:\lx-install --port COM7
python kit.py monitor --port COM7
```

첫 줄은 새 폴더에 다시 빌드하고 확인합니다. 연결한 보드가 맞고 기존 프로그램을 덮어써도 될 때만 `INSTALL COM7`처럼 해당 번호를 입력하세요. Enter만 누르면 취소합니다. 설치가 끝나면 두 번째 줄로 보드와 대화합니다. `status`가 응답하면 [3단계](#connect)로 가세요. 터미널을 닫을 때는 Ctrl+]를 누릅니다. 배선 후 다시 연결하면 포트 번호를 확인한 뒤 monitor만 실행합니다.

<a id="unix"></a>
### Mac과 Linux에서 직접 빌드

**WSL 2를 선택한 경우**　[Ubuntu 준비](START.md#wsl)를 마치고 아래 Ubuntu부터 진행합니다.

GitHub의 **Releases**에서 `lx-device-kit-0.6.0.zip`을 받고 압축을 풉니다. 홈 폴더에 `lx-kit`이라는 폴더를 만들고 그 안에 `kit.py`와 `examples`가 바로 보이게 옮기세요. 아래에서 `$HOME`은 내 홈 폴더를 뜻합니다. 경로에는 공백이 없도록 합니다.

터미널은 컴퓨터에 명령을 입력하는 창입니다. 아래 명령은 같은 창에서 위부터 한 줄씩 실행하세요. 오류가 나면 다음 줄로 넘어가기 전에 원인을 확인합니다. 도구가 이미 설치돼 있다면 해당 단계는 건너뛰세요.

**Mac**　터미널을 열고 개발 도구를 설치합니다. 설치 창이 뜨면 완료될 때까지 기다리세요.

```sh
xcode-select --install
```

[Homebrew](https://brew.sh/)를 사용하는 경우 아래 명령으로 필요한 도구를 준비합니다. 설치 후 `python3 --version`이 3.11 이상인지 확인합니다. 이 안내는 Python 3.12로 검사했습니다.

```sh
brew install python cmake ninja dfu-util
```

**Ubuntu**　Python 3.11 이상을 쓸 수 있는 환경에서 다음을 실행합니다. Mac에서는 건너뜁니다.

```sh
sudo apt-get update
sudo apt-get install build-essential git wget flex bison gperf python3 python3-pip python3-venv cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0
```

**Mac과 Ubuntu 공통**　ESP-IDF는 컴퓨터에서 작성한 프로그램을 ESP32-S3가 실행할 수 있게 바꾸는 도구입니다. 아래 명령으로 [ESP-IDF 5.5.6](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/get-started/linux-macos-setup.html)을 설치합니다. 인터넷 연결이 필요합니다. 이미 이 버전이 있다면 다음 단계에서 설치 경로만 맞추세요.

```sh
mkdir -p "$HOME/esp"
cd "$HOME/esp"
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git esp-idf-v5.5.6
cd esp-idf-v5.5.6
./install.sh esp32s3
```

### 프로그램 만들기

새 터미널에서 시작하세요. 두 번째 줄은 지금 쓰는 Python의 위치를 기억해 둡니다. ESP-IDF를 켜면 Python이 바뀔 수 있어서입니다. 세 번째 줄 맨 앞의 점과 공백도 입력하세요.

```sh
cd "$HOME/lx-kit"
KIT_PYTHON="$(python3 -c 'import sys; assert sys.version_info >= (3,11); print(sys.executable)')"
. "$HOME/esp/esp-idf-v5.5.6/export.sh"
idf.py --version
"$KIT_PYTHON" kit.py doctor
"$KIT_PYTHON" kit.py check
```

화면에서 `v5.5.6`과 `LX Device Kit checks passed`를 확인하세요. 여기까지는 컴퓨터에 든 시험 파일을 검사했습니다. `virtual environment ... not found`가 나오면 [설치된 Python 확인](#python)을 먼저 보세요.

![doctor로 도구를 찾고 check로 시험음 전송을 확인하는 터미널 예시](art/terminal-ko.svg)

이제 마이크에 맞는 프로그램을 만듭니다. 이 과정을 빌드라고 부릅니다.

```sh
"$KIT_PYTHON" kit.py build --mode inmp441 --out ../lx-build
```

마지막 줄에 `Checked inmp441 example`이 나오면 완료입니다. `lx-build`는 `lx-kit`과 나란히 만들어집니다. 이미 폴더가 있다면 새 이름을 쓰고 아래 설치 명령의 폴더 이름도 함께 바꾸세요.

**설치 파일 확인**　`lx-build`에 녹음 프로그램 `lx_starter.bin`, 보드를 시작하는 `bootloader/bootloader.bin`, 저장공간을 나누는 `partition_table/partition-table.bin`이 있어야 합니다. `flash_args`는 이 세 파일을 어디에 쓸지 알려 줍니다. 파일을 따로 옮기지 마세요. 여기까지는 USB를 꽂을 필요가 없습니다.

<a id="windows-usb"></a>
### WSL 2를 선택한 경우에만 USB를 Ubuntu에 연결하기

**Mac과 일반 Linux는 [포트 확인](#port)으로 넘어가세요.** 보드 없이 프로그램만 만들었다면 여기서 멈춰도 됩니다.

**처음 한 번**　Windows와 Ubuntu 사이에서 USB를 연결하는 도구가 `usbipd-win`입니다. [Microsoft의 USB 연결 안내](https://learn.microsoft.com/ko-kr/windows/wsl/connect-usb)에서 요구 사항을 먼저 확인하세요. 설치하려면 작업을 저장하고 **관리자 PowerShell**에서 다음 명령을 실행하세요. 재시작했다면 Ubuntu에서 [빌드 준비](#install)의 `cd`와 Python 경로 설정, `export.sh`를 다시 실행하세요. 빌드는 다시 할 필요가 없습니다.

```powershell
winget install --interactive --exact dorssel.usbipd-win
```

**어떤 USB가 보드인가요?**　Ubuntu 창을 열어 두고 다른 개발 보드는 빼세요. 보드에 선을 꽂지 않은 상태로 Ubuntu에서 `python -m serial.tools.list_ports -v`를 실행하고, **관리자 PowerShell**에서 다음 명령을 실행하세요.

```powershell
usbipd list
```

보드의 **UART**에 USB 데이터 케이블을 꽂은 뒤 같은 `usbipd list`를 다시 실행하세요. 새로 생긴 한 줄의 **BUSID**가 보드 번호입니다. 어느 줄인지 확실하지 않으면 멈추세요.

**관리자 PowerShell**　`Not shared`라면 아래 명령을 한 줄씩 입력하세요. 질문이 나오면 방금 확인한 번호를 입력합니다. `Shared`면 이 단계는 건너뜁니다. 공유 설정은 케이블을 빼도 남습니다.

```powershell
$board = Read-Host "Board BUSID"
usbipd bind --busid $board
```

**일반 PowerShell**　보드만 Ubuntu에 연결합니다. 연결 중에는 Windows 프로그램에서 이 포트를 쓸 수 없습니다.

```powershell
$board = Read-Host "Board BUSID"
usbipd attach --wsl --busid $board
usbipd list
```

`Attached`가 보이면 **Ubuntu**에서 `python -m serial.tools.list_ports -v`를 다시 실행하세요. 새로 생긴 `/dev/ttyUSB0` 같은 경로를 [설치 단계](#flash)에 씁니다. BUSID와 Windows의 COM 번호는 이 경로와 다릅니다. 포트가 보이지 않으면 [USB 문제 해결](#usb-help)을 확인하세요.

**케이블을 다시 꽂을 때마다**　`usbipd list`로 현재 번호를 확인하고 `Shared`이면 위의 **일반 PowerShell** 단계만 반복하세요. Ubuntu에서 포트 경로도 다시 확인하세요.

<a id="port"></a>

### 컴퓨터가 보드를 찾는지 확인하기

![안테나를 위로 두고 왼쪽 UART 단자를 찾습니다. 핀 번호와 빨간 표시등의 위치도 함께 확인합니다.](art/pins-ko.svg)

1. 다른 개발 보드와 시리얼 장치는 분리합니다. **아직 보드에 점퍼선을 꽂지 마세요.**
2. 아래 명령을 한 번 실행합니다. 아무것도 안 나와도 됩니다.
3. 보드 앞면을 위로, 안테나를 위쪽으로 둡니다. 기준 보드 왼쪽의 **UART** 단자와 컴퓨터를 데이터 케이블로 연결합니다.
4. 같은 명령을 다시 실행합니다. 새로 생긴 줄의 맨 앞이 이 보드의 포트입니다.

```sh
python -m serial.tools.list_ports -v
```

Mac에서는 `/dev/cu.usbserial-…`, Linux에서는 `/dev/ttyUSB0`처럼 보입니다. 새로 생긴 포트가 분명하지 않다면 설치를 멈추고 케이블과 UART 단자를 확인하세요.

<a id="flash"></a>

### 설치하고 보드에 말 걸기

**실습 전용 빈 보드에서만 진행하세요.** 기존 프로그램의 부팅 정보와 저장공간 구성을 덮어씁니다. 사용 중인 녹음기나 보관할 자료가 있는 보드에는 실행하지 마세요.

첫 줄의 `/dev/your-board`를 방금 찾은 포트로 바꿉니다. 예를 들어 새 포트가 `/dev/ttyUSB0`라면 `PORT=/dev/ttyUSB0`입니다.

```sh
PORT=/dev/your-board
(cd ../lx-build && python -m esptool --chip esp32s3 -p "$PORT" -b 460800 write_flash "@flash_args")
```

쓰기와 검사가 오류 없이 끝나면 보드에 명령을 보낼 창을 엽니다. 숫자 115200은 보드와 컴퓨터가 통신하는 속도입니다.

```sh
python -m serial.tools.miniterm "$PORT" 115200
```

지금부터는 **보드에 보낼 단어만** 입력하고 Enter를 누릅니다. 입력한 글자가 보이지 않을 수 있습니다. `status`를 보낸 뒤 `mode=0 caps=1 controllers=0 serving=0`이 보이면 새 폰을 등록할 수 있습니다. `help`에 `meter`와 `capture`도 있어야 합니다. 창은 그대로 두세요. 보드 통신을 끝내고 컴퓨터 명령으로 돌아갈 때는 **Ctrl+]**를 누릅니다.

[3단계로 돌아가 폰에서 시험음 듣기](#connect)

<a id="usb-help"></a>
### WSL 2에서 포트가 보이지 않을 때

- **Windows**　`wsl -l -v`에서 Ubuntu가 버전 2인지, `usbipd list`에 보드가 `Attached`인지 확인하세요. Windows에서 포트를 쓰는 프로그램을 닫으세요.
- **Ubuntu**　경로는 보이는데 `Permission denied`가 나오면 `ls -l /dev/ttyUSB0`에 실제 포트 경로를 넣어 확인하세요. 소속 그룹이 `dialout`이고 내 `id -nG`에 그 그룹이 없을 때만 `sudo usermod -aG dialout "$USER"`로 추가합니다. Ubuntu 작업을 저장하고 로그아웃한 뒤 다시 열어 [USB 연결](#windows-usb)부터 확인하세요. [Espressif 포트 안내](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/get-started/establish-serial-connection.html)
- **실습을 마쳤다면**　녹음을 폰으로 모두 받은 뒤 통신 창을 `Ctrl+]`로 닫으세요. PowerShell에서 `usbipd list`로 현재 번호를 확인합니다. 연결을 끝낼 때는 `usbipd detach --busid $board`, 이번에 켠 공유도 해제하려면 관리자 PowerShell에서 `usbipd unbind --busid $board`를 실행하세요. 새 창이라면 먼저 `$board = Read-Host "Board BUSID"`로 번호를 입력하세요. [USB 연결과 해제](https://github.com/dorssel/usbipd-win/wiki/WSL-support)

<a id="python"></a>
### ESP-IDF를 켤 때 Python 환경을 찾지 못한다면

이미 ESP-IDF가 있는데 `virtual environment ... not found`가 뜨나요? 새 터미널에서 [프로그램 만들기](#unix)의 `cd`와 `KIT_PYTHON=...` 두 줄을 실행한 뒤 아래 명령으로 설치된 폴더를 찾으세요.

```sh
ls -d "$HOME"/.espressif/python_env/idf5.5_*/bin/activate
```

예를 들어 목록에 `idf5.5_py3.9_env`가 있으면 아래처럼 먼저 켭니다. 실제로 나온 폴더 이름을 쓰세요. 목록이 비어 있으면 [도구 설치](#install)에서 설치한 ESP-IDF 폴더의 `./install.sh esp32s3`부터 확인하세요.

```sh
. "$HOME/.espressif/python_env/idf5.5_py3.9_env/bin/activate"
. "$HOME/esp/esp-idf-v5.5.6/export.sh"
idf.py --version
```

`v5.5.6`이 보이면 위의 `doctor`부터 이어 가세요. `kit.py`는 저장해 둔 `"$KIT_PYTHON"`으로 실행하고, 보드 설치와 통신에 쓰는 `python -m` 명령은 그대로 둡니다. 다른 실습의 `basic` 모드에는 이번 마이크 기능이 없습니다.

[다른 마이크와 버튼](FIELD.md) · [녹음이 많을 때 나머지 목록 불러오기](PORTING.md#practice) · [직접 만든 기기로 확장하기](PORTING.md)

<a id="arduino"></a>
## 선택 사항 · ESP32-S3에서 Arduino 코드 쓰기

`setup()`과 `loop()`를 직접 수정할 때만 이 방법을 쓰세요. 처음 조립한 분은 여기서 바꿀 것이 없습니다. 필요한 부품은 [ESP32-S3 주문표 7종](#parts), 선은 [같은 13개](#wiring)입니다. 배선을 바꿀 때는 먼저 전원을 뽑으세요.

기준 보드는 **ESP32-S3-DevKitC-1 v1.1 N16R8**입니다. [starter.cpp](../examples/arduino/starter.cpp)는 [Arduino-ESP32 3.3.7](https://github.com/espressif/arduino-esp32/releases/tag/3.3.7)을 ESP-IDF 안에서 빌드합니다. UNO에 넣는 스케치나 Nano ESP32용 파일과 호환되지 않습니다.

1. [Windows](#native) 또는 [Mac·Linux](#unix)에서 ESP-IDF 5.5.6 환경을 열고 `kit.py` 폴더로 이동하세요. 아래에서 옵션을 더해 빌드할 것이므로 기본 예제 빌드 직전까지만 진행합니다.
2. 옆에 `arduino` 폴더가 아직 없을 때만 첫 명령을 실행합니다. 둘째 줄 결과가 `c94a9a59dfc294e99a0637cb39a855b8d3e472b5`인지 확인합니다.

```sh
git clone --branch 3.3.7 --depth 1 https://github.com/espressif/arduino-esp32.git ../arduino
git -C ../arduino rev-parse HEAD
```

**Windows**　첫 줄은 빌드입니다. `Checked inmp441 example`이 뜨면 [포트를 확인](#native)하세요. 다음 두 줄의 COM7을 실제 포트로 바꾸고 **내용을 덮어써도 되는 보드**에만 설치합니다. 설치는 새 폴더에서 다시 빌드합니다.

```powershell
python kit.py build --arduino ../arduino --mode inmp441 --out ../arduino-check
python kit.py install --arduino ../arduino --mode inmp441 --out ../arduino-flash --port COM7
python kit.py monitor --port COM7
```

**Mac과 Linux**　아래 명령으로 빌드한 다음 [포트 확인](#port)과 [설치](#flash)를 따르세요. 설치 명령이 같은 폴더를 가리키도록 `../lx-build`를 비워 두세요. 이미 자료가 있으면 새 폴더 이름을 양쪽 명령에 쓰세요.

```sh
"$KIT_PYTHON" kit.py build --arduino ../arduino --mode inmp441 --out ../lx-build
```

3. [폰 등록](#connect)과 [배선](#wiring)을 마친 뒤 [입력 확인과 녹음](#record)에서 `meter`, `capture` 순으로 진행하세요. 이 보드는 빨간불이 꺼질 때까지 버튼을 계속 누릅니다.
4. USB와 터미널을 유지하고 5분 안에 **저장공간 → Button test → 폰으로 가져오기**를 선택하세요. 재생 후 [λx에 API 키를 넣고 그 녹음을 받아 적으세요](AI.md#imported).


**소스 빌드 참고**　마이크 빌드에서 [Espressif 음성 코덱 2.6.2](https://components.espressif.com/components/espressif/esp_audio_codec/versions/2.6.2)를 받고 지문을 검사합니다. 오프라인에서는 미리 받은 ZIP 경로를 `ESP_AUDIO_CODEC_ZIP`에 설정하세요. ESP32-S3 전용입니다.
