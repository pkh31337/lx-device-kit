# LX Device Kit

BLE로 오디오 파일을 읽거나 현장에서 승인한 실시간 오디오를 받는 기기를 만들어 보세요. **0.1.0-dev.1 · wire 1 · [Apache-2.0](LICENSE)**

첫 실습은 컴퓨터 한 대면 됩니다. 마이크나 메모리 카드 없이 10초짜리 합성음 한 건을 읽고, 이름을 바꾼 뒤 같은 시험으로 직접 작성한 코드를 확인합니다. ESP32-S3는 예제 보드입니다. 다른 칩이나 운영체제로도 [같은 규격](docs/PROTOCOL.md)을 구현할 수 있습니다.

**English quick start.** Build a BLE audio peripheral in C11, connect a Dart client or try the independent Python reference. Run the commands below on macOS or Linux. The first check runs offline with Python 3.9+ and a C11 compiler. No board, microphone or phone app is required. See the [wire specification](docs/PROTOCOL.md), [agent guide](AGENTS.md) and [test vectors](protocol/cases.json).

> **공개 개발판입니다.** 이 저장소에는 SDK와 실습 자료가 있습니다. 스마트폰 앱과 미리 빌드한 설치 파일은 포함하지 않습니다. 폰으로 연결할 때는 **외부 기기** 메뉴를 지원하는 앱이 필요합니다. 제품 기기에는 예제 펌웨어를 설치하지 마세요.

## 첫 실습

Mac 또는 Linux에서 Git, Python 3.9 이상, C11 컴파일러를 준비하세요. 저장소를 받은 다음 네 명령은 인터넷 없이 실행할 수 있습니다. 이미 소스를 받았다면 `kit.py`가 있는 폴더에서 셋째 줄부터 시작하세요.

```sh
git clone https://github.com/pkh31337/lx-device-kit.git
cd lx-device-kit
python3 kit.py check
python3 kit.py sample
python3 kit.py new out/my-board --name "My Board"
python3 kit.py test-project out/my-board
```

마지막 줄에 `ok  custom source: 20935 bytes`가 보이면 첫 파일을 끝까지 읽은 것입니다. [시험음](vectors/ten-seconds.opus)은 16 kHz에서 160,000샘플입니다. `out/my-board/source.c`의 제목을 고친 뒤 마지막 명령을 한 번 더 실행해 보세요. `new`에는 새 폴더 이름을 사용하세요. `test-project`는 C 코드를 실행하므로 직접 작성했거나 검토한 파일에만 쓰세요.

## 다음 실습

|하고 싶은 일|시작할 곳|확인할 결과|
|---|---|---|
|앱 없이 세 구현 연결하기|[컴퓨터에서 하는 시험](docs/TESTING.md)과 [Python 교차 검사](docs/TESTING.md#cross)|C, Dart, Python에서 같은 요청에 같은 응답과 연결 종료|
|전용 보드 한 장과 USB로 시작하기|[첫 연결과 빵판 그림](docs/START.md)과 [설치 화면 빌드](docs/TESTING.md#bench)|두 지문 확인 → 승인 → 파일 가져오기|
|다른 칩이나 운영체제로 옮기기|[이식 안내](docs/PORTING.md), [C11 인터페이스](core/include/lx_device.h), [Python 예제](reference/python/)|읽기 전용 파일 한 건과 끊김 후 이어받기|
|폰 쪽 수신기 만들기|[Dart 클라이언트](dart/lib/lx_device.dart)와 [실행 예제](dart/tool/interop.dart)|권한 확인 후 내려받기와 해제|
|지원 앱으로 체험하기|**기기 → 외부 기기 → 보드 없이 체험하기**|같은 시험음을 두 번 가져와도 기록 한 건|
|Claude Code나 Codex로 구현하기|[에이전트 지침](AGENTS.md)과 [작업 요청 예시](docs/PORTING.md#agent)|바꾼 코드, 재현 명령, 통과한 시험과 실물 확인이 남은 항목|

### 보드 예제

기본 예제는 USB 데이터 케이블과 **ESP32-S3-DevKitC-1-N16R8 v1.1**만 사용합니다. 버튼과 마이크는 선택 사항입니다. 아래 배선도는 이 보드 전용입니다. 다른 보드는 회로도와 핀 번호를 먼저 확인하세요.

![실습용 ESP32-S3 보드의 버튼과 PDM 마이크 선택 배선](docs/wiring.svg)

### 호환성 확인

[wire 1](docs/PROTOCOL.md)은 BLE GATT 위에서 TLS 1.3과 CBOR를 사용합니다. 공통 `core@1`에 파일 읽기와 실시간 수신 중 하나 이상을 구현하세요. [기능과 한도](protocol/profile.json), [메시지 문법](protocol/lx.cddl), [바이트 사례](protocol/cases.json)를 함께 확인하세요. 실물 등록·해제, 무선 지연, 전력과 초보자 사용성은 [현장 시험](docs/TESTING.md)에서 별도로 확인해야 합니다. [안전한 사용과 문제 신고](SECURITY.md)를 먼저 읽어 주세요.

## 소스 묶음 만들기

`python3 kit.py bundle out/lx-device-kit.zip`은 [선별 목록](SOURCE_FILES.txt)에 있는 파일만 새 로컬 ZIP에 넣습니다. Git 이력, 앱, 설치본, 패키지 캐시, 개인 키와 실험 폴더는 제외합니다. 압축을 풀고 `lx-device-kit` 안에서 `shasum -a 256 -c SHA256SUMS`와 `python3 kit.py check`를 실행하세요. 공개할 때는 파일 내용과 공개 범위도 직접 검토하세요.

## 라이선스

이 키트의 코드, 예제, 문서, 그림과 합성 시험 자료는 [Apache License 2.0](LICENSE)을 따릅니다. 따로 설치하는 도구와 라이브러리는 [외부 구성요소 고지](THIRD_PARTY.md)를 확인하세요. 버전별 변경 사항은 [변경 기록](CHANGELOG.md)에 정리했습니다.

Original code, examples, documentation, diagrams and synthetic test data are licensed under [Apache-2.0](LICENSE). External dependencies retain their own licenses.
