# 변경 내역

[한국어 첫 화면](README.md) · [English](#english)

## 0.2.0-dev.3 · ESP32-S3로 첫 녹음 만들기

- [처음 만드는 분을 위한 안내](docs/ESP32.md)를 추가했습니다. 부품 고르기, USB 설치, λx 앱 등록, 시험음, 빵판 배선, 입력 확인과 3초 녹음을 한 순서로 설명합니다.
- `--mode inmp441`로 INMP441 I²S 마이크를 사용할 수 있습니다. 버튼을 누르고 표시등을 확인하며 사용하는 실습입니다. 기존 PDM 예제는 `--mode pdm`을 그대로 사용합니다.
- 새 단일 파일 프로젝트는 `device.json`에 이름만 넣습니다. 직전 개발판에서 만든 설정도 읽습니다. 기기와 앱이 주고받는 형식은 그대로입니다.
- 통신 규격을 부르는 이름을 LX Device Kit으로 통일했습니다. 현재 앱 화면을 기준으로 설명하며, 처음 공개한 실험용 예제는 과거 태그에서만 제공합니다.

**확인 범위**　컴퓨터에서 빌드와 파일 전송, 입력 데이터 변환을 시험했습니다. 판매처의 실제 발송 옵션과 기판별 핀 구성, 마이크 음량과 표시등, 전원 차단 뒤 복귀, 독립 기기와 Android·iPhone의 반복 연결은 현장에서 확인해야 합니다. [실물 시험표](docs/TESTING.md#field-sheet)를 이용하세요.

## 0.2.0-dev.2 · 개발자 프리뷰

C 기기, Dart 앱과 독립 Python 예제에서 파일을 읽습니다. 기기가 지원하고 양쪽에서 승인한 범위 안에서 실시간 음성, 상태, 설정, 편집 결과, 사본, Wi-Fi와 서명 업데이트를 추가할 수 있습니다. 소스와 실습 자료, 합성 시험음만 배포합니다. 기존 제품의 설치 파일이나 등록 정보는 포함하지 않습니다.

<a id="english"></a>
## 0.2.0-dev.3 · Record with an ESP32-S3

- The [beginner walkthrough](docs/ESP32.en.md) covers ordering, USB installation, pairing in λx, playing the sample, breadboard wiring, a level check and a three-second recording.
- Build with `--mode inmp441` for the INMP441 I²S module. The exercise requires a button press and a visible indicator. The existing PDM example still uses `--mode pdm`.
- New single-file projects need only a name in `device.json`. Existing configurations from the previous preview still work. The messages exchanged by the phone and board are unchanged.
- The guides use one name, LX Device Kit. The first experimental examples remain on their original tag.

**Test coverage.** Builds, transfers and sample conversion were checked on a computer. Verify the shipped board and its pinout, light, audio, power-loss recovery and repeated pairing with physical Android and iOS devices. Independent builds remain to be tested. See the [field checklist](docs/TESTING.en.md#field-sheet).

## 0.2.0-dev.2 · Developer preview

Read files with a C device, Dart client and independent Python examples. Add live audio, status, settings, edited results, copies, Wi-Fi or signed updates according to device support and grants. The release includes source, guides and synthetic audio. It excludes product images and real enrollment data.
