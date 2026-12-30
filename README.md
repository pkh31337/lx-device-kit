# LX Device Kit

[English](README.en.md) · [처음 시작하기](#make) · [파일 받기](#downloads) · [연속 녹음](docs/LIVE.md) · [도움말](docs/ESP32.md#help)

**λx는 대화를 녹음하면서 AI로 실시간 받아쓰기와 통역을 하고, 녹음이 끝나면 내용을 요약해 주는 앱입니다.** 폰으로 바로 녹음할 수 있어요. 직접 만든 녹음기를 연결할 때 이 키트를 쓰세요.

**λx 앱 설치**　[**Google Play**](https://play.google.com/store/apps/details?id=com.commonsourcelab.lambdax)　·　[**App Store**](https://apps.apple.com/app/id6842183382)

**한 번 녹음했는데 파일이 두 개라면** [폰에서 받은 소리와 기기 원본이 어떻게 연결되는지](docs/LIVE.md#duplicate) 살펴보세요. 부품을 사기 전에 10초 시험음으로 확인할 수 있습니다.

<a id="make"></a>
## 무엇을 해 보고 싶으세요?

| 하고 싶은 일 | 필요한 것 |
| :---: | --- |
| ![](docs/icons/app.svg)<br>[폰으로 실시간 받아쓰기를 하고 싶어요](#app) | 스마트폰 |
| ![](docs/icons/computer.svg)<br>[부품을 사기 전에 기기 연동을 시험하고 싶어요](#computer) | [Windows PC](docs/START.md#pc) 또는 [Mac](docs/START.md#mac)과 스마트폰 |
| ![](docs/icons/board.svg)<br>[직접 녹음기를 만들고 싶어요](#board) | [ESP32-S3](docs/ESP32.md#browser) 권장 · 가지고 있는 [Arduino UNO R3](docs/ARDUINO.md) 또는 [Raspberry Pi 4B](docs/RASPBERRY_PI.md)도 가능 |
| ![](docs/icons/voice.svg)<br>[마이크와 버튼을 연결하고 싶어요](#voice) | [보드에 맞는 마이크와 배선 고르기](docs/BOARDS.md#cost) |
| ![](docs/icons/develop.svg)<br>[나만의 펌웨어를 개발하고 싶어요](#develop) | [Windows](docs/ESP32.md#native), [Mac 또는 Linux](docs/ESP32.md#unix) 개발 환경 |

**한 가지만 골라 시작하세요.** 실시간 받아쓰기를 해 보려면 첫 줄을 고르세요. 녹음과 재생에는 키가 필요 없습니다. [시험음만 먼저 듣기](docs/START.md#windows)

<a id="agent"></a>
<details>
<summary><strong>Claude Code · Codex 프롬프트 열기</strong></summary>

아래 상자를 통째로 복사해 새 대화에 붙여 넣으세요. 부품이 없어도 컴퓨터에서 설치 파일을 만들 수 있습니다. 보드 연결과 배선, 등록 확인, 버튼 누르기는 직접 합니다.

```text
ESP32-S3-DevKitC-1 v1.1 N16R8과 INMP441로 버튼 녹음기를 만들어
직접 만든 녹음기로 λx에서 실시간 받아쓰기와 통역을 해 보고 싶어. 한국어로 한 단계씩 도와줘.
보드가 아직 없어도 컴퓨터에서 가능한 단계는 지금 직접 실행해 줘.

https://github.com/pkh31337/lx-device-kit/blob/v0.8.0/AGENTS.md
https://github.com/pkh31337/lx-device-kit/blob/v0.8.0/docs/ESP32.md
https://github.com/pkh31337/lx-device-kit/tree/v0.8.0

내가 가진 보드를 확인해 줘. ESP32-S3이면 아래 기본 경로를, UNO R3라면 docs/ARDUINO.md를,
Raspberry Pi 4B라면 docs/RASPBERRY_PI.md를 따라 줘. 한 가지 경로만 안내해 줘.
docs/LIVE.md에서 내 보드의 연속 녹음 방법까지 읽어 줘. 부품값과 핀 표를 보여 줘.
코드와 모의 시험은 네가, 조립과 실행 승인은 내가 할게. 시험음에서 끝내지 말고
3초 점검 후 docs/LIVE.md에 따라 버튼으로 시작과 정지, 실시간 받아쓰기와 통역,
원본 확인까지 안내해 줘. SD 카드가 없으면 보드에 파일이 남지 않는다고 알려 줘.
API 키는 내가 폰에 입력해. 어디에도 요청하거나 저장하지 마.

UNO와 Pi는 아래 1번에서 소스를 받은 뒤 해당 보드 설명서로 넘어가 줘.
ESP-IDF와 2번부터 5번까지는 ESP32-S3만 해당해.
Windows에서는 docs/ESP32.md#native를 우선 읽어 줘. WSL 2와 Ubuntu는 설치하지 마.
1번을 마친 뒤 ESP-IDF 5.5.6 PowerShell에서 python kit.py sample을 실행하고
python kit.py build --mode inmp441 --out ../lx-build로 만든 뒤 3번으로 가 줘.
보드가 있고 소스를 바꾸지 않을 때는 docs/ESP32.md#browser도 안내해 줘.
내가 부품 없이 연결만 원하면 빌드를 건너뛰고 docs/START.md에서 Windows는 #pc,
Mac은 #mac만 따라 줘. 폰만 있다면 README.md#app을 보여 주고 멈춰 줘.
설치, USB 쓰기, 블루투스 공개, 마이크와 등록 승인은 내가 직접 확인할게.

1. 마지막 링크의 공개 저장소에서 태그 v0.8.0만 새 폴더 lx-kit에 받아 줘.
   같은 이름이 있으면 다른 작업 폴더를 써 줘. 태그와 커밋을 확인하고
   AGENTS.md와 내 보드의 설명서를 내려받은 폴더에서 먼저 읽어 줘.
2. 운영체제와 도구를 확인해 줘. 키트용 Python 3.11 이상의 경로를 저장하고
   ESP-IDF 5.5.6을 활성화해 줘. Python 환경을 찾지 못하면
   docs/ESP32.md의 Python 문제 해결을 봐 줘. 마이크 모드는 inmp441이야.
   부족한 도구는 준비하되 시스템 변경이나 관리자 권한이 필요하면 먼저 물어봐 줘.
   lx-kit 폴더에서 아래 명령의 python3 자리에 키트용 Python을 써 줘.
   python3 kit.py doctor
   python3 kit.py check
   python3 kit.py check-recording
   python3 kit.py build --mode inmp441 --out ../lx-build
   오류는 원인을 찾아 고치고 새 출력 폴더에서 재시도해 줘. 기존 파일은 보존해 줘.
3. Checked inmp441 example 문구와 lx-build 안의 lx_starter.bin,
   bootloader/bootloader.bin, partition_table/partition-table.bin, flash_args를
   확인해 줘. 폴더 위치와 파일 크기, 통과한 검사와 남은 실물 단계를 알려 줘.
4. 여기서 멈추고 보드만 USB로 연결할 수 있게 안내해 줘.
   연결 전후 포트를 비교하고 대상과 덮어쓸 내용을 알려 줘. 내가 빈 실습용
   보드라고 확인하고 설치에 동의한 뒤에만 써 줘. 설치 후 status와 help를 확인해 줘.
5. λx에서 내가 두 지문을 직접 대조하고 승인한 뒤 Sample 01을 10초간 듣도록 도와줘.
   USB를 뺀 뒤 배선 그림과 핀을 보여 줘. 내가 배선을 확인하면 meter와 capture
   순으로 안내해 줘. 빨간불이 켜질 때마다 내가 버튼을 누르고 내 목소리만 쓸게.
   5분 안에 같은 폰으로 Button test를 가져올 때까지 전원과 터미널을 유지해 줘.
6. 지문과 녹음은 외부로 보내지 마. 내가 AI를 원하면 docs/AI.md로 안내해 줘.
   API 키를 요청하거나 읽지 마. 로그인과 결제, 키 입력은 직접 할게.
```

</details>

<a id="downloads"></a>

[ESP32-S3 녹음기 만들기](docs/ESP32.md)　·　[소스 ZIP](https://github.com/pkh31337/lx-device-kit/releases/download/v0.8.0/lx-device-kit-0.8.0.zip)　·　[그림 설명서 내려받기](https://github.com/pkh31337/lx-device-kit/releases/download/v0.8.0/LX-Device-Kit-Guide.html)

<a id="app"></a>
## 1. 내 폰으로 녹음하고 실시간으로 받아써 보세요

**폰과 λx만 있으면 됩니다.** 별도 녹음기나 기기 등록은 필요 없습니다. 녹음하기 전에 함께 있는 사람에게 알리고 동의를 받으세요.

1. 시작 화면 맨 아래 **폰으로 녹음하기**를 누르세요. 이미 앱을 쓰고 있다면 **실시간** 탭을 여세요.
2. 처음이라면 [결제 수단 등록과 첫 충전](docs/AI.md#billing)을 확인하세요. 잔액이 있으면 [API 키를 만들고](docs/AI.md#openai) **AI 준비 → OpenAI 키 넣기**에서 저장하세요. OpenAI를 선택하면 처리할 음성이나 글을 전송하며, API 사용료는 ChatGPT 구독과 별도입니다. 지원되는 폰은 [폰 안에서 처리](docs/AI.md#local)도 가능합니다.
3. **실시간 → 받아쓰기 → 폰으로 녹음**을 누르세요. **계속**을 누르고 마이크 사용을 허용하세요. “금요일 세 시에 만나요”라고 말하면 화면에 글이 나타납니다.
4. 빨간 정지 버튼을 누르고 **기록**에서 방금 녹음을 여세요. **텍스트**에서 문장을 누르면 그 부분이 재생됩니다. **요약**도 확인해 보세요. 통역을 해 보려면 다음 녹음 전에 **대화 통역**을 고르세요.

아래는 AI를 설정하기 전 화면입니다. 키를 아직 준비하지 못해도 폰으로 녹음하고 다시 들을 수 있습니다.

<table>
<thead><tr>
  <th width="33.33%" align="center">① 폰으로 녹음하기</th>
  <th width="33.33%" align="center">② AI 준비와 녹음 버튼</th>
  <th width="33.33%" align="center">③ 마이크 사용 확인</th>
</tr></thead>
<tbody><tr>
  <td><img src="docs/screens/phone-start-ko.png" alt="시작 화면 맨 아래 폰으로 녹음하기" width="100%"></td>
  <td><img src="docs/screens/phone-ready-ko.png" alt="실시간 화면의 AI 준비와 폰으로 녹음 버튼" width="100%"></td>
  <td><img src="docs/screens/phone-mic-ko.png" alt="폰 마이크로 녹음할지 묻는 창에서 계속 선택" width="100%"></td>
</tr></tbody>
</table>

### API 키 설정이 어렵다면 예시로 먼저 둘러보세요

가상 녹음기는 미리 준비한 대화를 보여 줍니다. 내 목소리는 녹음되지 않습니다.

1. λx를 처음 열고 안내를 넘기면 아래에 **기기 없이 둘러보기**가 나옵니다. 눌러 보세요.
2. **실시간** 화면 위쪽에서 **가상 기기의 스위치**를 켜세요. 말하지 않아도 준비된 대화가 나타납니다.
3. 스위치를 끄고 **기록** 탭을 여세요. 예시 기록을 하나 골라 **요약**과 **텍스트**를 살펴보세요.

<table>
<thead><tr>
  <th width="33.33%" align="center">① 기기 없이 둘러보기</th>
  <th width="33.33%" align="center">② 가상 스위치 켜기</th>
  <th width="33.33%" align="center">③ 대본 확인하기</th>
</tr></thead>
<tbody><tr>
  <td><img src="docs/screens/tour-ko.png" alt="시작 화면 아래 기기 없이 둘러보기" width="100%"></td>
  <td><img src="docs/screens/switch-ko.png" alt="실시간 화면 상단 가상 기기의 스위치" width="100%"></td>
  <td><img src="docs/screens/speech-ko.png" alt="스위치를 켠 뒤 대본의 첫 문장이 보이는 화면" width="100%"></td>
</tr></tbody>
</table>

왼쪽 위에 **둘러보기 중**이 보이면 체험 화면입니다. 실제 폰이나 보드를 연결하려면 스위치를 끄고 오른쪽 위 **끝내기**를 누르세요. [λx가 대화를 정리하는 모습 보기](#results)

<a id="computer"></a>
## 2. 부품을 사기 전에 내 컴퓨터를 연결해 보세요

컴퓨터가 녹음기 역할을 합니다. 폰에서 컴퓨터를 찾아 **10초짜리 시험음**을 가져와 보세요. 이 단계에서는 마이크가 켜지지 않습니다.

![컴퓨터에서 블루투스로 시험음을 보내고 폰에서 듣는 과정](docs/art/listen-ko.svg)

- **[Windows에서 시작](docs/START.md#pc)**　압축을 풀고 `Start-PC.cmd`를 엽니다. Windows 11과 폰에서 검색할 수 있는 블루투스가 필요합니다.
- **[Mac에서 시작](docs/START.md#mac)**　터미널에 안내된 명령을 복사하세요. 처음 등록할 때와 다시 연결할 때가 다릅니다.

시험음이 들리면 **[Windows에서 내 목소리 녹음](docs/START.md#voice)** 또는 **[Mac과 Linux에서 녹음](docs/START.md#computer-mic)**을 따라 하세요. [OpenAI 키를 발급받고 방금 가져온 녹음 받아쓰기](docs/AI.md#imported)

<a id="board"></a>
## 3. 어떤 보드로 만들까요?

처음 부품을 사신다면 **ESP32-S3**를 권합니다. 브라우저에서 설치하고 폰에 바로 연결할 수 있어요.

**ESP32가 없어도** UNO나 Pi로 만들 수 있어요. 아래에서 가진 보드 하나만 고르세요.

| 보드 | 연결 방법 | 필요한 마이크 |
| --- | --- | --- |
| ![ESP32-S3](docs/bench/board.jpg)<br>[ESP32-S3](docs/ESP32.md) | 브라우저로 설치한 뒤 폰에 바로 연결해요. | [INMP441](docs/ESP32.md#parts) |
| ![Arduino UNO R3](docs/bench/uno-board.jpg)<br>[Arduino UNO R3](docs/ARDUINO.md) | 컴퓨터에 USB로 연결해 써요. | [MAX4466](docs/ARDUINO.md#parts) |
| ![Raspberry Pi 4B](docs/bench/pi-board.jpg)<br>[Raspberry Pi 4B](docs/RASPBERRY_PI.md) | Pi에 설치하고 폰에 바로 연결해요. | [INMP441](docs/RASPBERRY_PI.md#parts) |

[세 보드의 부품값과 완성 모습 비교](docs/BOARDS.md#cost) · [UNO용 마이크가 더 싼데, 바꿔 써도 될까요?](docs/BOARDS.md#microphone)

### ESP32-S3로 시작했다면 시험음 듣기

![조립한 녹음기의 3D 모습. 왼쪽은 보드, 가운데는 버튼과 저항을 꽂은 빵판, 오른쪽은 마이크](docs/bench/assembly.jpg)

**완성하면 이런 모습입니다.** 3D 그림에서 왼쪽은 ESP32-S3, 가운데는 빵판, 오른쪽은 마이크입니다. [부품 사진과 가격](docs/ESP32.md#parts)을 보고 필요한 것만 준비하세요. 일곱 품목을 모두 사면 예시 배송비를 합쳐 **56,413원**입니다.

**보드**는 녹음기 안에서 일하는 작은 컴퓨터입니다. 처음에는 보드와 USB 데이터 선만 준비하세요. 내 목소리는 다음 단계에서 녹음합니다.

![보드와 마이크, 버튼으로 만든 녹음기에서 폰으로 소리를 보내는 완성 예시](docs/art/cover-ko.svg)

1. [부품 고르는 법](docs/ESP32.md#parts)에서 **ESP32-S3-DevKitC-1 v1.1 N16R8**을 확인하세요. 아직 다른 부품을 연결하지 마세요.
2. 컴퓨터에서 [그림을 보며 설치하기](docs/ESP32.md#browser)를 여세요. 기존 프로그램을 지워도 되는 **실습용 보드**만 사용하세요.
3. 아래 그림처럼 USB 선을 **UART** 쪽에 꽂으세요. [Chrome·Edge 설치 화면](https://pkh31337.github.io/lx-device-kit/#ko)에서 **버튼 녹음기**를 고르면 마이크를 달기 전에도 시험음을 들을 수 있습니다.

![보드의 안테나를 위로 놓았을 때 왼쪽 아래 UART 단자](docs/art/pins-ko.svg)

[폰에서 보드 찾기](docs/ESP32.md#connect)를 따라 **Sample 01**을 가져오세요. 이 소리가 들리면 블루투스와 폰 준비가 끝났습니다.

![보드를 폰에 등록하고 Sample 01 재생하기](docs/art/pair-ko.svg)

<a id="voice"></a>
## 4. 마이크와 버튼으로 내 목소리 녹음하기

**한 번 눌러 시작하고 다시 눌러 끝내세요.** λx에서 말하는 대로 글을 보거나 두 언어로 대화할 수 있습니다. 컴퓨터만 있어도 해 볼 수 있어요.

![왼쪽부터 microSD, ESP32-S3, 버튼과 INMP441](docs/bench/voice-assembly.jpg)

**[연속 녹음과 실시간 AI 따라 하기](docs/LIVE.md)** · [보드 없이 컴퓨터 마이크 쓰기](docs/LIVE.md#pc) · [키 발급과 첫 충전](docs/AI.md#billing)

ESP32-S3는 카드 없이 폰으로 보낼 수 있습니다. 보드에 원본도 남기려면 [카드 모듈과 선 여섯 개](docs/LIVE.md#esp)를 추가하세요. UNO는 컴퓨터에, Pi는 자체 저장공간에 녹음합니다. 처음 배선했다면 아래에서 보드별 3초 점검을 먼저 해 보세요.

[ESP32-S3](docs/ESP32.md#wiring) · [Arduino UNO R3](docs/ARDUINO.md#wiring) · [Raspberry Pi 4B](docs/RASPBERRY_PI.md#wiring)

### ESP32-S3 배선 예시

이미 보드가 있다면 ② 마이크부터 ⑥ 저항까지 준비하세요. 구멍에 선을 꽂는 흰색 판을 **빵판**이라고 합니다. [구매 예시와 수량](docs/ESP32.md#parts)

![보드, 마이크, 버튼, 빵판, 연결선, 저항, USB 선](docs/art/parts-ko.svg)

**USB를 뽑고 표시등이 꺼진 뒤에** 선을 연결하세요. 아래 그림은 완성 모습입니다. [버튼부터 한 줄씩 연결하기](docs/ESP32.md#wiring)에서 크게 볼 수 있습니다.

![버튼, 마이크와 보드 사이의 모든 연결](docs/art/map-ko.svg)

[3초 녹음 따라 하기](docs/ESP32.md#record)에서 먼저 소리 크기를 확인하고 녹음하세요. 빨간불이 켜지면 버튼을 누른 채 “하나, 둘, 셋”이라고 말하고 불이 꺼지면 놓으세요. 주변 사람의 동의를 먼저 받으세요.

![입력 확인, 녹음, Button test 가져오기](docs/art/take-ko.svg)

**USB를 꽂고 창을 열어 둔 채 5분 안에** 같은 폰에서 **Button test**를 가져오세요. 보드를 다시 켜면 임시 녹음이 사라집니다. [소리가 안 들릴 때](docs/ESP32.md#help)

[내 목소리를 재생한 다음 API 키를 만들고 받아쓰기](docs/AI.md#imported)

<a id="develop"></a>
## 5. 나만의 프로그램을 만들고 싶다면

보드에서 실행할 프로그램을 **펌웨어**, 코드를 설치 파일로 만드는 과정을 **빌드**라고 합니다. 보드가 없어도 파일을 만들 수 있습니다.

![Windows에서 파일 만들기, 보드에 설치하기, 대화 열기](docs/art/build-ko.svg)

[Windows에서 직접 만들기](docs/ESP32.md#native) · [Mac과 Linux에서 만들기](docs/ESP32.md#unix) · [Claude Code나 Codex에 맡기기](#agent)

Windows에서는 바로 빌드할 수 있습니다. [WSL 2와 Ubuntu](docs/START.md#wsl)는 전체 개발자 검사를 원하는 분만 쓰세요.

> 앱 화면은 λx 1.23.0 기준입니다. 예제 빌드와 모의 연결은 확인했습니다. 실습용 보드에 직접 쓰기, Windows PC와 폰의 무선 연결, 배선한 마이크로 녹음하기는 실물 확인이 남아 있습니다.

<a id="results"></a>
## λx에서 녹음을 어떻게 활용하나요?

**“견적서를 언제까지 보내기로 했지?”** 긴 상담을 예로 들어 볼게요. **텍스트**에서 문장을 누르면 그 부분이 재생됩니다. **요약**에서 약속한 조건을 확인하고 **문서**에서 상담 확인서를 만들 수 있습니다.

<table>
<thead><tr>
  <th width="33.33%" align="center">다시 듣기</th>
  <th width="33.33%" align="center">결정 사항</th>
  <th width="33.33%" align="center">확인서 만들기</th>
</tr></thead>
<tbody><tr>
  <td><img src="docs/screens/transcript-ko.png" alt="화자와 시간이 표시된 받아쓰기" width="100%"></td>
  <td><img src="docs/screens/summary-ko.png" alt="수량과 결제 조건을 정리한 회의 요약" width="100%"></td>
  <td><img src="docs/screens/minutes-ko.png" alt="같은 대화로 만든 상담 확인서" width="100%"></td>
</tr></tbody>
</table>

**다른 언어로 대화할 때**는 폰 마이크로 **대화 통역**을 켜 보세요. 번역을 상대에게 크게 보여 주거나 **조언**에서 다음에 물어볼 내용을 확인할 수 있습니다.

<table>
<thead><tr>
  <th width="33.33%" align="center">원문과 번역</th>
  <th width="33.33%" align="center">큰 글씨 번역</th>
  <th width="33.33%" align="center">다음 질문</th>
</tr></thead>
<tbody><tr>
  <td><img src="docs/screens/interpret-ko.png" alt="한국어와 영어로 주고받는 대화" width="100%"></td>
  <td><img src="docs/screens/partner-ko.png" alt="상대방이 읽기 편한 큰 글씨 번역" width="100%"></td>
  <td><img src="docs/screens/coach-ko.png" alt="결제 조건을 먼저 확인하라는 AI 조언" width="100%"></td>
</tr></tbody>
</table>

위 화면은 앱의 시연 예시입니다. 실시간 통역에는 폰 마이크나 실시간 전송을 지원하는 기기가 필요합니다. 이번 실습에서는 녹음을 마친 뒤 파일을 가져옵니다.

### AI를 쓰려면 키가 필요한가요?

- **녹음·재생과 폰 안에서 지원하는 AI 기능**은 키 없이 쓸 수 있습니다.
- **OpenAI를 선택하면** 본인이 발급한 API 키를 λx에 직접 입력합니다(BYOK). ChatGPT 구독과 API 요금은 별도입니다. [첫 충전부터 실시간 받아쓰기까지](docs/AI.md)
- 외부 서비스를 쓰면 필요한 소리나 글이 해당 서비스로 전송됩니다. 실제 대화는 참여자의 동의를 받고 녹음하세요.

## 다른 기기를 만드는 분께

카드에 녹음이 많다면 [요약과 문서가 있는 녹음부터 찾는 방법](docs/RECORDER.md#results)을 확인하세요.

[버튼과 다른 마이크 예제](docs/FIELD.md) · [녹음 목록 나눠 받기](docs/PORTING.md#practice) · 다른 칩에도 같은 통신 규격을 적용할 수 있습니다.

[다른 보드에 이식하기](docs/PORTING.md) · [녹음기 설계](docs/RECORDER.md) · [통신 규격](docs/PROTOCOL.md) · [시험 방법](docs/TESTING.md) · [코딩 도구 안내](AGENTS.md) · [외부 구성요소](THIRD_PARTY.md) · [문제 신고](SECURITY.md)

**LX Device Kit 0.8.0**　[버전 기준과 변경 내역](CHANGELOG.md) · [Apache-2.0](LICENSE)
