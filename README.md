# LX Device Kit

**한국어**　[English](README.en.md)　·　[보드 연결](docs/FIELD.md)　·　[내 기기에 이식하기](docs/PORTING.md)　·　[통신 규격](docs/PROTOCOL.md)　·　[시험](docs/TESTING.md)

![LX Device Kit. 보드가 보낸 10초짜리 시험음을 폰에서 재생하는 모습](docs/art/cover-ko.svg)

직접 만든 녹음기에 저장된 소리를 폰으로 가져오고 싶다면, 먼저 이 키트에 들어 있는 10초짜리 소리로 해 보세요. 첫 실습에서는 컴퓨터 한 대가 녹음기와 폰 역할을 모두 맡습니다. 마이크를 켜거나 기기에 프로그램을 설치할 필요가 없습니다.

**개발자 프리뷰 0.2.0-dev.2** · wire 2 · [Apache-2.0](LICENSE)

이 버전부터 기기와 앱이 모두 wire 2를 사용해야 합니다. 초기 wire 1 예제와는 연결되지 않습니다. 휴대폰 실습은 λx 앱 1.23.0의 화면을 기준으로 했습니다. 앱을 아직 받을 수 없어도 [컴퓨터 수신기](docs/FIELD.md#pc)로 보드에서 파일을 받을 수 있습니다. 독립 제작 기기와 휴대폰 조합별 시험은 진행 중입니다. [확인한 범위와 남은 시험](CHANGELOG.md)도 읽어 주세요.

## 1. 처음 한 번은 여기까지만 해 보세요

Mac이나 Linux에서 Python 3.11 이상과 C11 컴파일러를 준비하세요. 압축을 풀었다면 터미널에서 `kit.py`가 보이는 폴더로 이동합니다. 첫 세 명령에는 추가 Python 패키지가 필요 없습니다.

```sh
python3 kit.py doctor
python3 kit.py sample
python3 kit.py check
```

![터미널 예시. Python과 cc를 찾고 20,935바이트 파일의 160,000표본을 확인하면 검사가 끝납니다.](docs/art/terminal-ko.svg)

- **doctor**가 `cc found`를 표시하면 C 예제를 빌드할 준비가 됐습니다. Dart나 ESP-IDF가 없어도 괜찮습니다.
- **sample**은 [시험음](vectors/ten-seconds.opus)의 형식, 길이와 내용을 대조합니다. `20935 bytes`와 `160000 valid samples`가 나오면 맞습니다. 초당 16,000개씩 10초 분량입니다.
- **check**는 C로 만든 기기에서 Python으로 파일을 읽습니다. 마지막 줄이 `LX wire 2 checks passed`이면 성공입니다.

소리가 들리지 않아도 정상입니다. 위 명령은 파일을 검사합니다. 직접 들어 보려면 `vectors/ten-seconds.opus`를 Opus를 지원하는 재생기로 열어 보세요. 막혔다면 [첫 실행 문제 해결](docs/START.md#help)에서 마지막으로 본 문구를 찾아보세요.

## 2. 내 이름으로 녹음기 만들기

```sh
python3 kit.py new ../my-recorder --name "첫 녹음기"
python3 kit.py test-project ../my-recorder
```

마지막 줄에 **첫 녹음기**가 보이나요? 이번에는 직접 만든 프로젝트가 파일을 보냈습니다. `../my-recorder/device.json`에서 이름을 바꾸고 두 번째 명령만 다시 실행해 보세요. 폴더가 이미 있으면 새 이름을 선택하세요. 이 예제는 직접 만든 C 코드를 컴파일해 실행합니다.

## 3. 가지고 있는 장비로 이어 가세요

![기기는 원본과 권한을 관리하고 폰은 파일을 확인한 뒤 재생합니다.](docs/art/roles-ko.svg)

| 준비물 | 다음 실습 | 성공하면 |
| --- | --- | --- |
| 컴퓨터 한 대 | [13건을 두 페이지로 읽기](docs/PORTING.md#practice) | 양쪽에서 허용할 때만 사본을 저장합니다. |
| Mac과 폰 | [Mac을 녹음기처럼 쓰기](docs/START.md#mac) | 폰에서 합성음 한 건을 재생합니다. |
| ESP32-S3와 USB 케이블 | [보드에 첫 예제 설치하기](docs/FIELD.md) | 마이크와 SD 카드 없이 파일을 보냅니다. |
| 빵판, 버튼, PDM 마이크 | [버튼 연결](docs/FIELD.md#button) · [마이크 시험](docs/FIELD.md#pdm) | 입력을 확인한 뒤 동의를 받고 3초만 녹음합니다. |
| Linux와 BLE 어댑터 | [BlueZ로 예제 기기 실행하기](docs/FIELD.md#linux) | 다른 컴퓨터나 폰에서 파일을 읽습니다. |
| 직접 만든 기판, 다른 칩 | [기기별로 구현할 기능 고르기](docs/PORTING.md) | 먼저 원본 한 건을 읽고 필요한 기능을 추가합니다. |

## 4. 폰에 연결하기

![기기를 선택하고 두 지문을 대조한 뒤 권한을 확인하고 폰으로 가져오는 네 단계](docs/art/pair-ko.svg)

[실습 안내](docs/FIELD.md#phone)에서 폰과 보드를 번갈아 조작하는 순서를 확인하세요. 등록한 기기가 없으면 **기기 등록**, 이미 한 대를 쓰고 있으면 **기기 추가**를 누릅니다. 같은 이름이 여러 개 보일 때는 기기 이름만 보고 승인하지 마세요.

## 5. 실제 제품에 적용하기

[한국어 구현 안내](docs/RECORDER.md)에서 녹음과 복구, 저장공간, 실시간 수신, Wi-Fi, 업데이트를 순서대로 살펴볼 수 있습니다. 칩은 자유롭게 고르세요. ESP32-S3는 바로 따라 해 볼 수 있도록 준비한 예시입니다.

| 개발 대상 | 시작할 파일 |
| --- | --- |
| 기기용 C 코드 | [기능과 콜백](include/lx_device.h) · [파일 한 건을 제공하는 코드](examples/portable/source.c) |
| Dart 앱 | [패키지](dart/lib/lx_device.dart) · [첫 파일 받기](dart/bin/first_record.dart) |
| 독립 Python 구현 | [송수신 예제](reference/python/) · [다른 구현과 대조하기](docs/TESTING.md) |
| 새 도구와 다른 언어 | [명령과 한도](protocol/profile.json) · [CBOR 자료형](protocol/lx.cddl) · [공통 예시](protocol/cases.json) |
| AI 도구와 함께 개발 | [그대로 써 볼 요청 예시](docs/START.md#agent) · [작업 순서](AGENTS.md) |

[문제 신고](SECURITY.md) · [외부 구성요소](THIRD_PARTY.md) · [배포하는 소스 목록](SOURCE_FILES.txt) · [변경 내역](CHANGELOG.md)
