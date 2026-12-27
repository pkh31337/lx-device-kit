# LX Device Kit을 이용한 작업 순서

[연속 녹음과 실시간 AI](docs/LIVE.md)는 기기에서 직접 시작합니다. 등록만으로 마이크를 켜지 마세요.

UNO R3, Raspberry Pi 4B 또는 Arduino 방식 ESP32-S3는 [목소리 실습](docs/BOARDS.md#cost)을 따릅니다. 마지막에 [키 발급과 받아쓰기](docs/AI.md#imported)까지 안내하세요. 키는 사용자가 λx에 직접 입력하며 에이전트가 읽거나 저장하지 않습니다.

첫 보드는 [ESP32-S3와 INMP441 실습](docs/ESP32.md)에서 시작하세요. [ESP32-S3 walkthrough](docs/ESP32.en.md).

이 지침은 이 키트의 소스와 예제에 적용합니다. 첫 목표는 컴퓨터에서 합성음을 온전히 읽는 것입니다. 실제 기기 이름, 인증 정보, 녹음과 식별 가능한 로그는 예제로 쓰지 않습니다.

**Windows는 여기서 시작하세요.** [직접 빌드](docs/ESP32.md#native)에서는 ESP-IDF 5.5.6 PowerShell과 `python kit.py sample`을 쓰고 아래의 Unix 전용 doctor와 check를 건너뜁니다. [웹 설치](docs/ESP32.md#browser)와 [보드 없는 PC](docs/START.md#pc)도 가능합니다. 설치, 포트 선택과 쓰기, 마이크, 폰과 PC의 승인은 사용자에게 맡기세요.

## 1. 대상을 정하기

1. [시작 안내](README.md)를 읽고 Python 3.11 이상에서 `python3 kit.py doctor`와 `python3 kit.py check`를 실행합니다. 컴퓨터와 C11 컴파일러만으로 시작합니다.
2. [이식 안내](docs/PORTING.md)에서 필요한 기능과 파일을 고릅니다. 새 C 기기는 `python3 kit.py new ../my-recorder --name "첫 녹음기"`로 만들고 `python3 kit.py test-project ../my-recorder`로 확인합니다. 실행할 소스는 먼저 검토합니다.
3. [실습](docs/FIELD.md)에서 보드, 배선과 도구 버전을 확인합니다. `build`는 새 출력 폴더에 컴파일만 합니다. 기기를 바꾸는 작업은 대상 보드의 연결, 복구 방법과 사용자 지시를 먼저 확인합니다.

여러 파일을 다루려면 [저장공간 실습](docs/PORTING.md#practice)으로 이어갑니다. 새 폴더에 `python3 kit.py new ../practice --recorder`를 실행한 뒤 `python3 kit.py test-project ../practice --sanitize`로 확인합니다. 이 폴더는 컴퓨터에서만 쓰세요. 실물 기기의 등록과 승인을 모의 코드로 대체하지 마세요.

## 2. 바꿀 곳 찾기

- **규격**은 [profile.json](protocol/profile.json)의 명령·권한·한도와 [lx.cddl](protocol/lx.cddl)의 자료형을 함께 따릅니다. [cases.json](protocol/cases.json)은 공통 예시입니다. 차이가 있으면 [필드와 오류 규칙](docs/PROTOCOL.md) 및 각 구현을 대조하고, 재현 시험을 추가한 뒤 바로잡습니다.
- **규격을 고칠 때**는 `python3 -B scripts/generate.py --write`로 C와 Dart 상수를 만듭니다. 생성된 파일만 따로 고치지 않습니다. C, Dart, 독립 Python의 동일 사례와 잘못된 입력을 함께 검증합니다.
- **기기**는 [C 콜백](include/lx_device.h)과 [파일 한 건 예제](examples/portable/source.c)로 시작합니다. 보드별 입출력과 공통 저장·전송을 분리합니다. 기기가 실제 지원하는 기능만 알리고 매 요청에서 승인 범위를 확인합니다. 연결이 끝날 때 파일, 대기 중인 작업과 임시 네트워크를 닫습니다.
- **앱**은 [Dart API](dart/lib/lx_device.dart), [첫 파일](dart/bin/first_record.dart), [등록](docs/PAIRING.md) 순으로 확인합니다. 미지원 기능을 감추고, 실패나 취소 뒤에 원본과 기존 등록을 보존합니다.
- **상호운용**은 [Python 제공자와 수신기](reference/python/)로 대조합니다. 저장, 음성, Wi-Fi와 업데이트는 [기능별 시험](docs/TESTING.md)의 해당 행을 실행합니다.

## 3. 완료 확인

- `python3 kit.py check`가 20,935바이트와 160,000표본을 확인해야 합니다. Dart를 바꿨으면 `(cd dart && dart pub get && dart analyze)`와 `python3 kit.py check --dart`를 실행합니다.
- 저장과 전송을 바꾼 경우 `python3 kit.py check --full --sanitize` 및 관련 상호운용 시험을 실행합니다. 보드 빌드, 모의 연결과 실제 기기 시험은 구분해 보고합니다. 실패한 단계와 시험하지 못한 항목도 남깁니다.
- 배포에 필요한 새 파일은 [소스 목록](SOURCE_FILES.txt)에서 한 경로씩 검토합니다. `python3 kit.py audit` 후 별도 폴더에 푼 ZIP에서 예제를 다시 실행합니다. 이 과정은 로컬에서 끝납니다. 사용자 확인 없이 배포하거나 하드웨어의 보호 설정을 바꾸지 않습니다.

<a id="english"></a>

[Live recording](docs/LIVE.en.md) starts locally. Never start a microphone on pairing.
## Working with LX Device Kit

For Uno R3, Raspberry Pi 4B and Arduino on ESP32-S3, follow the [voice labs](docs/BOARDS.en.md#cost). Finish with [key setup and transcription](docs/AI.en.md#imported). Leave key entry to the phone owner. Never read or store a key.

**Windows:** Use [native build](docs/ESP32.en.md#native), [browser install](docs/ESP32.en.md#browser) or [PC pairing](docs/START.en.md#pc). In ESP-IDF 5.5.6 PowerShell run `python kit.py sample` and skip the Unix-only doctor and check. Leave software installation, port choice, writes, microphone access and approvals to the user.

1. Read [the English guide](README.en.md). Run `python3 kit.py doctor` and `python3 kit.py check` from the SDK root. Confirm 20,935 bytes and 160,000 valid samples.
2. Start a new workspace with `python3 kit.py new ../my-recorder --name "Desk recorder"`. Inspect it before `python3 kit.py test-project ../my-recorder`. Keep the [storage exercise](docs/PORTING.en.md#practice) on the host.
3. Read the [protocol format](docs/PROTOCOL.en.md) alongside the profile, CDDL and cases. After changing the contract run `python3 -B scripts/generate.py --write` and retest C, Dart and Python. Keep grants and local consent checks on the device.
4. For Dart run `(cd dart && dart pub get && dart analyze)` and `python3 kit.py check --dart`. For capture, storage or transfer changes run `python3 kit.py check --full --sanitize`. Follow the [test guide](docs/TESTING.en.md) for hardware and independent checks.
5. Use synthetic material only. Never commit identities, addresses, private keys, field logs or recordings. Review each source path, run `python3 kit.py audit` and test a fresh export. Distinguish host tests, builds and physical observations. Obtain explicit authorization before flashing hardware, changing protections or publishing.

## 녹음 두 파일 확인 / Recording identity

[녹음 확인](docs/LIVE.md#duplicate)을 읽고 `python3 kit.py check-recording`을 실행합니다. 직접 만든 프로젝트라면 검토 후 `python3 kit.py check-recording --project ../my-recorder`도 실행하세요. 같은 시각이나 이름만으로 파일을 지우지 마세요. 합성음으로 확인한 것과 사람이 실물에서 확인할 일을 구분해 알려 주세요.

Read the [recording checks](docs/LIVE.en.md#duplicate), run `python3 kit.py check-recording`, and use `--project ../my-recorder` only for a trusted project. Never remove files based on names or timestamps. Separate synthetic checks from hardware observations.
