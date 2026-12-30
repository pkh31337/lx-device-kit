# 변경 내역

[한국어 첫 화면](README.md) · [English](#english)

## 0.8.0 · 글이 있는 녹음 찾기와 원본 보호

새 폰에 녹음기 한 대를 연결했습니다. 카드에는 녹음이 5천 건이고 그중 257건에 회의록이 있습니다. 이제 녹음기가 [글이 있는 녹음을 나눠서 찾습니다](docs/RECORDER.md#results). 처음부터 끝까지 확인하면 폰이 해당 녹음의 요약과 문서를 요청합니다. 이 기능을 쓰려면 폰과 녹음기가 모두 지원해야 합니다.

카드 맨 위와 월별 폴더에 이름이 같은 녹음이 있으면 자동으로 하나를 고르지 않습니다. 같은 이름의 임시 파일만 남았을 때도 이전 목록에서 누른 삭제 요청으로 그 파일을 지울 수 없습니다. 전원이 꺼져 복구가 필요한 파일은 카드에 남겨 둡니다.

저장을 마친 직후 전원이 꺼졌다면 복구할 때 녹음 길이와 저장된 해시값(SHA-256)을 대조합니다. 끝이 잘렸거나 내용이 다르면 파일을 그대로 둡니다. 저장 도중 끊겼을 때는 이전처럼 정상적으로 읽히는 구간까지 복구합니다.

파일 이름에 들어간 날짜와 번호 앞의 0을 그대로 구분합니다. ESP-IDF와 외부 RAM을 쓰는 보드에서는 [폴더를 다시 읽는 시간](docs/PORTING.md)을 줄이는 기능도 선택할 수 있습니다.

기존 카드와 등록 정보는 그대로 두세요. 녹음 중이거나 카드가 바뀌면 조회를 멈춥니다. 결과 목록을 끝까지 읽지 못하면 파일을 몇 건씩 직접 확인합니다.

## 0.7.0 · 녹음이 많아도 원본을 먼저 찾기

카드에 녹음하는 예제는 새 녹음을 [월별 폴더](docs/PORTING.md)에 저장합니다. 예전 녹음은 옮기지 않아도 됩니다. PC에 백업할 때는 하위 폴더를 포함해 카드 전체를 복사하세요.

기기는 녹음마다 고유한 번호를 남깁니다. 같은 소리를 폰이 실시간으로 받았다면, 이 번호로 카드에서 원본 후보를 먼저 찾습니다. 기기와 폰의 녹음 구간이 다르거나 같은 번호가 여러 건이면 파일을 자동으로 합치지 않습니다. 예전 카드에서 번호를 찾는 목록을 만들려면 쓰기를 허용한 뒤 기기가 한가할 때 진행하세요.

## 0.6.0 · 실시간으로 받은 소리와 녹음 원본 대조

[녹음 확인 방법](docs/LIVE.md#duplicate)과 프로젝트 검사 명령을 추가했습니다. Dart에서 같은 녹음의 식별자를 대조할 수 있습니다. 블루투스 명령, 기기 등록과 파일 형식은 그대로입니다. 폰에서 한 장으로 보려면 앱 업데이트가 필요합니다.

## 0.5.0 · 버튼으로 시작하고 끝내는 녹음

[연속 녹음과 실시간 AI](docs/LIVE.md)를 추가했습니다. ESP32-S3는 단독 전송 또는 카드 저장, UNO는 USB로 연결한 컴퓨터, Pi와 PC는 자체 저장공간을 씁니다. 새 녹음기는 시험음과 따로 등록합니다. 기존 3초 점검은 유지합니다. 실제 조립품과 폰에서의 확인 항목은 설명서에 표시했습니다.

## 0.4.0 · 직접 만든 녹음기로 받아쓰기

[Arduino UNO R3와 Raspberry Pi 4B](docs/BOARDS.md#cost), Arduino 기반 ESP32-S3에서 버튼을 눌러 목소리를 녹음합니다. Mac과 Linux의 마이크 예제도 추가했습니다. [키 발급과 받아쓰기](docs/AI.md#imported)까지 안내합니다. 기존 기기의 통신 규격과 등록 절차는 그대로입니다. 새 보드와 실제 폰에서의 확인은 남았습니다.

## 0.3.4 · 처음 쓰는 분을 위한 OpenAI 결제 안내

[카드 등록과 첫 충전](docs/AI.md#billing)을 실제 화면 다섯 장으로 안내합니다. 잔액이 있으면 바로 키 만들기로 넘어가세요. 앱과 기기는 그대로 쓰세요.

## 0.3.3 · 폰에서 OpenAI 키 만들기

[실시간 받아쓰기 안내](docs/AI.md)에서 키를 만들 때 누를 버튼과 λx에 붙여넣는 화면을 순서대로 볼 수 있습니다. 앱과 녹음기를 다시 설치할 필요가 없습니다.

## 0.3.2 · 폰으로 직접 녹음하고 부품값 확인하기

[폰 마이크로 실시간 받아쓰기](README.md#app)를 먼저 해 보세요. [부품 목록](docs/ESP32.md#parts)에 상품 사진과 묶음 가격, 배송비를 넣고 조립 모습을 세 방향에서 그렸습니다. 설치 파일은 그대로입니다.

## 0.3.1 · 하고 싶은 일부터 고르세요

[다섯 가지 시작 방법](README.md#make) 중 하나를 고르세요. 처음 여는 앱, 컴퓨터와 폰, USB 설치 화면, 버튼과 마이크를 연결하는 순서에 그림을 더했습니다. 개발자용 명령은 각 실습 뒤에 있습니다. 설치 화면과 예제 프로그램은 0.3.0 그대로입니다. 이미 쓰고 있다면 다시 설치할 필요가 없습니다.

## 0.3.0 · 컴퓨터에서 바로 시작하기

[브라우저로 설치](docs/ESP32.md#browser)하거나 [Windows에서 직접 빌드](docs/ESP32.md#native)할 수 있습니다. 보드가 없다면 [PC에 있는 소리 하나를 폰으로 가져와 보세요](docs/START.md#pc). Windows에서 두 예제 빌드와 PC 창, 등록 저장, 모의 전송을 확인했습니다. 실제 USB 설치와 Windows에서 폰으로 보내는 무선 시험은 남아 있습니다. 앱 통신 규격을 유지했습니다. 기존 기기에 재설치할 필요가 없습니다.

## 0.2.3 · Windows에서 시작하기

[Windows 안내](docs/START.md#windows)에서 브라우저로 시험음을 들어 보세요. 프로그램을 만들 때는 WSL 2의 Ubuntu를 쓰고, 실제 보드는 [USB 연결 순서](docs/ESP32.md#windows-usb)에 따라 연결합니다. PowerShell과 Ubuntu에서 할 일을 나눴습니다. Windows 실물 시험은 남아 있습니다. 0.2.2의 앱과 기기 연결 방식은 그대로입니다.

## 0.2.2 · 그림으로 따라 하는 첫 녹음

[첫 화면](README.md#make)에서 지금 가진 부품에 맞춰 시작하세요. 보드의 USB 단자부터 빵판과 녹음 버튼까지 그림으로 짚어 봅니다. [에이전트용 프롬프트](README.md#agent)는 실습용 프로그램을 만든 뒤 설치에 필요한 파일 네 개를 확인합니다. [Python 문제 해결](docs/ESP32.md#python)도 추가했습니다. 0.2.1로 만든 녹음기와 앱은 그대로 쓸 수 있습니다.

## 0.2.1 · 에이전트와 함께 첫 녹음기 만들기

[AI 설정 안내](docs/AI.md)에 OpenAI에서 키를 만드는 순서와 λx의 설정 화면을 담았습니다. [첫 화면](README.md#agent)에 Claude Code와 Codex에 복사할 프롬프트를 넣었습니다. 컴퓨터에서 실행할 명령과 직접 배선하고 폰에서 확인할 단계를 나눴습니다. 앱 이름은 λx로 통일하고 시연 화면을 같은 너비로 맞췄습니다. 0.2.0을 쓰고 있다면 앱을 다시 설치하거나 보드에 프로그램을 다시 쓸 필요가 없습니다.

## 0.2.0 · λx 앱과 첫 녹음

앱을 받을 수 있는 두 스토어와 시연 화면을 첫 페이지에 넣었습니다. 배선도는 앱의 색에 맞추고, 빵판 번호가 삭제선으로 보이던 표기를 바로잡았습니다. 0.2.0-dev.3에서 만든 기기 설정과 앱 통신 형식을 그대로 사용합니다.

### 버전은 언제 바뀌나요?

키트 버전은 앱, 제품 펌웨어, 통신 규격의 번호와 별개입니다. GitHub 태그에는 `v`를 붙이고, 소스와 문서에는 세 숫자를 점으로 구분해 씁니다.

- **0.2.1**처럼 마지막 숫자는 기존 프로젝트를 그대로 쓸 수 있는 오류 수정이나 설명서 수정본을 배포할 때 올립니다.
- **0.3.0**처럼 가운데 숫자는 새 기능이나 보드 지원을 추가할 때 올립니다. 1.0.0 전에는 기존 코드 변경이 필요한 경우에도 이 숫자를 올리고 기존 프로젝트를 옮기는 방법을 함께 적습니다.
- **1.0.0**은 독립 제작 기기와 두 모바일 운영체제에서 실물 검증을 마치고 공개 API의 호환성을 약속할 때 씁니다. 그 뒤 호환성이 깨지면 첫 숫자를 올립니다.

## 0.2.0-dev.3 · ESP32-S3로 첫 녹음 만들기

- [처음 만드는 분을 위한 안내](docs/ESP32.md)를 추가했습니다. 부품 고르기, USB 설치, λx 앱 등록, 시험음, 빵판 배선, 입력 확인과 3초 녹음을 한 순서로 설명합니다.
- `--mode inmp441`로 INMP441 I²S 마이크를 사용할 수 있습니다. 버튼을 누르고 표시등을 확인하며 사용하는 실습입니다. 기존 PDM 예제는 `--mode pdm`을 그대로 사용합니다.
- 새 단일 파일 프로젝트는 `device.json`에 이름만 넣습니다. 직전 개발판에서 만든 설정도 읽습니다. 기기와 앱이 주고받는 형식은 그대로입니다.
- 통신 규격을 부르는 이름을 LX Device Kit으로 통일했습니다. 현재 앱 화면을 기준으로 설명하며, 처음 공개한 실험용 예제는 저장소의 이전 커밋에서 볼 수 있습니다.

**확인 범위**　컴퓨터에서 빌드와 파일 전송, 입력 데이터 변환을 시험했습니다. 판매처의 실제 발송 옵션과 기판별 핀 구성, 마이크 음량과 표시등, 전원 차단 뒤 복귀, 독립 기기와 Android·iPhone의 반복 연결은 현장에서 확인해야 합니다. [실물 시험표](docs/TESTING.md#field-sheet)를 이용하세요.

## 0.2.0-dev.2 · 기기와 앱 연결

C 기기, Dart 앱과 독립 Python 예제에서 파일을 읽습니다. 기기가 지원하고 양쪽에서 승인한 범위 안에서 실시간 음성, 상태, 설정, 편집 결과, 사본, Wi-Fi와 서명 업데이트를 추가할 수 있습니다. 소스와 실습 자료, 합성 시험음만 배포합니다. 기존 제품의 설치 파일이나 등록 정보는 포함하지 않습니다.

<a id="english"></a>
## 0.8.0 · Find meeting notes on a large card and protect the original

Suppose you pair a new phone with a recorder that holds 5,000 recordings. Only 257 have meeting notes. The recorder can now [search in batches](docs/STORAGE.md#results). Once the search completes, the phone can request the relevant summaries and documents. Both the phone and recorder must support this optional feature.

If the same recording name exists at the top of the card and in a monthly folder, the recorder refuses to choose between them. A delete request from an outdated list cannot remove the only remaining temporary recording. A power loss can leave this file as the only copy of the sound.

If power failed just after the recording closed, recovery checks the frame count and any saved SHA-256 hash. It leaves truncated or changed files untouched. For a recording interrupted before it closed, the recorder can still recover complete audio pages.

Filenames keep their date and all digits in the recording number. Boards with ESP-IDF and external RAM can [cache directory reads](docs/PORTING.en.md) to speed up repeated access.

Keep existing cards and pairings. Stop the search when a recording starts or the card changes. If a search cannot finish, check individual files in small batches.

## 0.7.0 · Find the original in a large collection

The card recorder now groups new files in [monthly folders](docs/PORTING.en.md). Leave older files where they are. When backing up the card on a computer, copy all folders, including their contents.

When a phone receives live audio, the recorder can use the capture ID to look for the original on the card. A matching ID alone is insufficient. Duplicate IDs and conflicting recording ranges block automatic matching. Devices with write access can index older recordings a little at a time while idle.

## 0.6.0 · Match the live file with its original

[Check a recording](docs/LIVE.en.md#duplicate) with a local tone or a generated project. Dart now exposes a capture key. No change to Bluetooth commands, registration or file format. Grouping on the phone requires an app update.

## 0.5.0 · Press once to start and again to stop

[Continuous capture and live AI](docs/LIVE.en.md) for ESP32-S3 with optional SD, Uno via USB, Pi and computers. Separate pairing protects live audio. The three-second wiring test remains available. See the guide for hardware checks that remain open.

## 0.4.0 · Transcribe your own recording

[Arduino Uno R3, Raspberry Pi 4B and Arduino on ESP32-S3](docs/BOARDS.en.md#cost) now have voice labs. Mac and Linux can use their default microphone too. [Create a key and transcribe the imported clip](docs/AI.en.md#imported). Existing devices use the same protocol and pairing procedure. Physical board and phone checks remain pending.

## 0.3.4 · Your first OpenAI API credits

Five screenshots show [how to add a card and make a one-time purchase](docs/AI.en.md#billing). If you have credits, skip to creating a key. No app or firmware update is needed.

## 0.3.3 · Create an OpenAI key on your phone

The [live transcription guide](docs/AI.en.md) shows which buttons to tap to create a key and where to paste it in λx. No app or firmware update is needed.

## 0.3.2 · Try live transcription and price the parts

[Start with your phone microphone](README.en.md#app). Check the [photos, pack prices and shipping](docs/ESP32.en.md#parts) and compare three 3D views as you wire the board. The installer is unchanged.

## 0.3.1 · Pick a goal

Choose [one of five starting points](README.en.md#make). Follow the new pictures from the app tour through computer pairing, USB setup and wiring. Developer commands come after the walkthrough. The installer and example programs remain at 0.3.0. Existing users can keep their installations.

## 0.3.0 · Start from your computer

[Install in a browser](docs/ESP32.en.md#browser), [build on Windows](docs/ESP32.en.md#native), or [send a clip from a PC](docs/START.en.md#pc) without a board. Both builds, the desktop window, registration storage and simulated transfers passed on Windows. Physical USB flashing and over-the-air phone tests on Windows remain open. The protocol is unchanged. Keep your existing app and device installation.

## 0.2.3 · Start on Windows

[Listen in a browser](docs/START.en.md#windows) or build the example in Ubuntu on WSL 2. The [USB instructions](docs/ESP32.en.md#windows-usb) show which commands to run in PowerShell and which to run in Ubuntu. Testing with a physical Windows PC and board is pending. The app and device protocol are unchanged from 0.2.2.

## 0.2.2 · A visual guide to your first recording

[Start with what you have](README.en.md#make). Follow the pictures from the USB socket to the breadboard and record button. The [agent prompt](README.en.md#agent) now checks all four files needed for installation. See [Python troubleshooting](docs/ESP32.en.md#python) if ESP-IDF uses a different interpreter. Keep your existing app and 0.2.1 board installation.

## 0.2.1 · Build your first recorder with a coding agent

The new [AI guide](docs/AI.en.md) walks you through creating an OpenAI key and setting up λx with screenshots. The [copyable prompt](README.en.md#agent) tells Claude Code or Codex which checks to run and when to pause for wiring and phone approval. The guides use the name λx throughout and display the app screenshots at equal widths. If you use 0.2.0, you can keep your existing app and board installation.

## 0.2.0 · Your first recording with λx

The home page now links to both stores and shows the app with sample conversations. The drawings follow the app palette, and breadboard ranges display correctly in Markdown viewers. Projects from 0.2.0-dev.3 use the same settings and message format.

### How versions work

The kit has its own version, independent of the app, product firmware and protocol. Tags start with `v`. Package and documentation versions use three numbers.

- **0.2.1** is an example of a patch for a compatible fix or a new documentation release.
- **0.3.0** adds a feature or board. Before 1.0.0 we also increment the middle number for breaking changes and publish migration instructions.
- **1.0.0** marks the compatibility commitment for the public API after testing independent hardware on both mobile platforms. From then on, breaking changes increment the first number.

## 0.2.0-dev.3 · Record with an ESP32-S3

- The [beginner walkthrough](docs/ESP32.en.md) covers ordering, USB installation, pairing in λx, playing the sample, breadboard wiring, a level check and a three-second recording.
- Build with `--mode inmp441` for the INMP441 I²S module. The exercise requires a button press and a visible indicator. The existing PDM example still uses `--mode pdm`.
- New single-file projects need only a name in `device.json`. Existing configurations from the previous preview still work. The messages exchanged by the phone and board are unchanged.
- The guides use one name, LX Device Kit. The first experimental examples are in the repository history.

**Test coverage.** Builds, transfers and sample conversion were checked on a computer. Verify the shipped board and its pinout, light, audio, power-loss recovery and repeated pairing with physical Android and iOS devices. Independent builds remain to be tested. See the [field checklist](docs/TESTING.en.md#field-sheet).

## 0.2.0-dev.2 · Connecting devices and apps

Read files with a C device, Dart client and independent Python examples. Add live audio, status, settings, edited results, copies, Wi-Fi or signed updates according to device support and grants. The release includes source, guides and synthetic audio. It excludes product images and real enrollment data.
