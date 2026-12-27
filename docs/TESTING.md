# 기능별 검증과 실물 시험

Windows에서 보드에 [직접 설치](ESP32.md#native)하거나 [PC와 연결](START.md#pc)할 때는 Ubuntu를 생략합니다. Windows의 Python 3.12 환경에서 `reference/python/windows.txt`를 설치하고 해당 폴더에서 `python -m unittest test_desktop test_apple_pipe test_provider`를 실행하세요. 웹 설치기는 루트에서 `node web/test.mjs`로 모의 시험합니다.

[English](TESTING.en.md) · [처음으로](../README.md) · [이식](PORTING.md) · [보드 실습](FIELD.md) · [규격](PROTOCOL.md)

아래 명령은 SDK 최상위 폴더에서 실행합니다. 검증에 쓸 데이터는 합성음과 직접 만든 예시입니다. 기기에서 얻은 키, 실제 녹음, 민감한 로그는 결과물로 보관하지 않습니다. 모든 시험은 일반 Python 모드에서 실행하세요. `-O`와 `PYTHONOPTIMIZE`는 일부 검사를 생략합니다.

## 1. 보드 없이 파일 전송 시험하기

전체 개발자 검사를 Windows에서 실행할 때만 [Ubuntu 준비](START.md#windows)를 먼저 마치고 Ubuntu 창에서 실행하세요. Mac 또는 Linux에서 Python 3.11 이상과 C11 컴파일러를 준비하세요. 별도의 무선 장치나 서비스가 필요 없습니다. 첫 명령이 도구를 찾고 두 번째 명령이 파일과 기기 코드를 시험합니다.

```sh
python3 kit.py doctor
python3 kit.py check
python3 kit.py new ../first-board --name "나의 첫 기기"
python3 kit.py test-project ../first-board
```

정상 결과는 `20935 bytes`와 `160000 valid samples`, `LX Device Kit checks passed`입니다. 마지막 명령에서 지정한 이름과 파일 해시가 보입니다. [고정 시험음](../vectors/ten-seconds.opus)은 모노 Opus 501패킷입니다. 파일 앞의 지연과 끝의 잘린 부분을 처리하면 유효 길이는 정확히 10초입니다. 실시간 합성 신호는 20 ms 패킷 500개로 보냅니다.

## 2. Dart 앱과 공통 코드

Dart SDK 3.12.2로 대조했습니다. 잠긴 의존성은 Dart 3.9 이상을 요구합니다. `--full`에는 `pkg-config`와 libopus의 개발 헤더가 필요합니다. Linux 호스트에서는 OpenSSL의 개발 헤더와 `libcrypto`도 필요합니다. `--sanitize`는 주소·정의되지 않은 동작 검사기를 갖춘 C 컴파일러에서 켜세요.

```sh
(cd dart && dart pub get && dart analyze && dart run bin/first_record.dart)
python3 kit.py check --dart
python3 kit.py check --full --sanitize
```

| 명령 | 확인할 사실 |
| --- | --- |
| `python3 -B scripts/generate.py` | 규격과 C·Dart 상수가 일치합니다. |
| `python3 -B scripts/contract.py --sanitize` | 세 언어가 같은 요청을 승인하거나 거절합니다. 길이·자료형·순번 오류를 거릅니다. |
| `python3 -B scripts/session.py --sanitize` | 0→1, 32→33, 65,535→65,536과 10만 행을 읽습니다. 중간에 바뀐 목록은 이어 쓰지 않습니다. |
| `python3 -B scripts/volume.py --sanitize` | 결과와 사본, 복구와 중단, 원본 보존, 권한을 검사합니다. |
| [저장공간 실습](PORTING.md#practice) | `check --full`에서 새 프로젝트를 만들고 승인 조건 다섯 가지와 두 페이지에 걸친 불러오기, 저장, 삭제를 확인합니다. |
| `python3 -B scripts/bulk.py --sanitize --loops 5` | 로컬 소켓에서 한 번 쓰는 전송 요청을 검증하고 양방향 중단과 재개를 대조합니다. |
| `python3 -B scripts/capture.py --sanitize` | 2·4채널 녹음, 분할·복구·공간 부족, 실시간과 원본의 패킷 일치를 확인합니다. |

10만 행 시험은 하나의 신호를 서로 다른 식별자로 가리킵니다. 큰 오프셋도 합성 데이터로 검사합니다. 실제 카드에 10만 개의 음원을 쓴 결과와 구분하세요.

## 3. 독립적으로 다시 읽기

Python 3.12 가상 환경을 사용합니다. `python-port`는 BlueZ와 Bleak의 연결, Core Bluetooth에 쓰는 전송 대기열을 모의 시험하고 Python 기기와 Dart의 TLS 구현을 연결합니다. Mac에서는 PyObjC 요청 응답까지 확인합니다. 읽기 전용 녹음기 예제에서는 파일명·상태·목록·권한을 대조합니다. 이 명령은 블루투스 어댑터를 열지 않습니다. 실물 연결에는 [보드 실습](FIELD.md#pc)의 단계를 사용합니다.

```sh
python3.12 -m venv ../lx-test
. ../lx-test/bin/activate
python -m pip install -r reference/python/requirements.txt
python kit.py python-port
python -m pip install av numpy
python -B scripts/capture.py --long --decode
python -B scripts/media.py --long --decode
```

`capture.py --long`은 입력 조합마다 2시간, 16 kHz에서 115,200,000표본을 인코딩한 뒤 Dart와 별도 디코더에서 검증합니다. `media.py --long`은 20 ms 패킷 1,440,000개를 포함해 Ogg 끝과 프리 스킵을 확인합니다. `kit.py sample --opus`에 신뢰할 수 있는 로컬 libopus 라이브러리 경로를 넘기면 기본 시험음도 직접 디코딩합니다.

## 4. 등록, 서명 확인과 재연결

CMake와 완전한 Mbed TLS 소스 폴더가 필요합니다. 여기서는 바로 옆에 `mbedtls`가 있다고 가정합니다. 3.6.7과 4.1.0을 따로 빌드해 확인했습니다. 4.x에는 같은 릴리스의 `tf-psa-crypto`도 있어야 합니다. `--compiled`로 빌드 결과를 재사용할 때는 반드시 같은 소스로 컴퓨터용으로 빌드한 폴더를 정합니다.

```sh
python3 kit.py interop --mbedtls ../mbedtls --sanitize
python3 kit.py interop --mbedtls ../mbedtls --project ../first-board --sanitize
```

첫 명령은 등록·불일치·거절·만료, 조각 크기, 10·50·90% 부근에서 멈춘 파일, 손상 파일 폐기, 실시간 권한과 해제를 확인합니다. 두 번째는 직접 만든 읽기 전용 제공자를 검증합니다. 시험용 서명은 휘발성 키를 사용하고 [업데이트 엔진](RELEASE.md)의 성공·거절·복구 조건을 검사합니다. 어떤 기기에도 설치하지 않습니다.

## 5. 제품에 넣기 전

| 시험 | 기대하는 결과 |
| --- | --- |
| 승인하지 않은 폰·다른 신원·타임아웃 | 파일을 볼 수 없습니다. 기존 등록은 유지됩니다. |
| 지원 기능과 현재 권한이 다름 | 권한 없는 작업이 표시되지 않고 기기도 거절합니다. |
| 같은 이름의 기기 두 개와 카드 교체 | 등록과 수신본이 섞이지 않습니다. 이전 선택을 취소합니다. |
| 작은 파일을 두 번 요청 | 같은 판본의 기록은 한 건입니다. 파일 내용으로 확인합니다. |
| 중단과 재시작 | 확인된 위치부터 다시 받습니다. 판본이 바뀌면 먼저 새로 조회합니다. |
| 녹음 중 접속·화면 잠금·출력 지연 | 로컬 녹음을 우선합니다. 수신이 느리면 빠진 프레임 수를 표시합니다. |
| 전송률 100% 이후 | 기기에서 길이와 전체 해시를 확인한 뒤에만 완료로 표시합니다. |
| 사본 교체 중 연결 끊김·전원 손실 | 이전 완성본 또는 새 완성본 하나와 이어받기 상태를 복구합니다. |
| 로컬 등록 해제·양쪽 등록 해제 | 기기에서 철회한 상대는 다시 연결할 수 없고 다른 등록은 유지됩니다. |
| 펌웨어 선택과 복귀 | 지원하지 않는 보드는 업데이트를 거절합니다. 지원하는 보드는 원래 부팅 경로를 보존합니다. |

기판명·실장 판본, 펌웨어 빌드, 앱 빌드·OS, 승인한 기능, 매체 종류, 합성음 길이, 실패 단계와 회복 방법을 기록합니다. BLE와 Wi-Fi는 따로 측정하세요. 준비·접속·전송·기기 해시 확인·해제를 나눠 잽니다. 각 조건의 반복 수, 중앙값과 범위를 남깁니다. 모의 시험과 실제 하드웨어 결과는 구분합니다.

<a id="field-sheet"></a>

## 6. 현장에서 관찰한 결과 기록하기

처음 실습하는 사람은 [첫 파일 받기](FIELD.md)부터 진행하세요. 아래 명령은 실습을 지켜보는 사람이 사용합니다. 작성한 파일은 공유하거나 SDK에 넣지 마세요. 개인 이름, 기기 주소, 로그, 녹음이나 인증 정보는 기록하지 않습니다.

```sh
python3 kit.py trial out/observations.json --new
python3 kit.py trial out/observations.json
python3 kit.py trial out/observations.json --strict
```

첫 명령은 기존 파일을 덮어쓰지 않습니다. 두 번째는 현재 결과와 남은 항목(`missing`)을 보여 줍니다. 빈 양식이면 `incomplete`가 정상입니다. 마지막 명령은 빠진 항목이 있으면 0이 아닌 종료 코드로 끝납니다. 파일 맨 위의 규격과 SDK·시험음의 SHA-256은 바꾸지 마세요. SDK가 달라졌으면 그 판본에서 새 파일을 만드세요. 이전 판본은 원래 SDK로 읽습니다.

**연결 한 행을 채우는 법**

1. `connections.android` 또는 `connections.ios`에서 빈 행을 고르세요. 한 행은 한 번의 등록 시도부터 의도한 거절, 재연결과 10초 시험음 재생까지입니다. 실패한 행도 남기고, 더 시도했다면 행을 추가하세요. 기본 다섯 행은 각기 다른 시도입니다.
2. 실제 폰과 보드로 확인했을 때만 `mode`를 `physical`로 바꾸세요. 모의 시험은 `simulation`, 시작 전에는 `unverified`입니다. 알 수 없는 수치는 `null`로 둡니다. 값은 모두 정수입니다.
3. `level`은 Android API 수준 또는 iOS 주 버전입니다. `board`는 예제 보드면 `example`, 별도로 설계한 보드면 `independent`입니다. 기기 쪽 `stack`은 `nimble`, `bluez`, `bluedroid`, `corebluetooth`, `zephyr`, `other` 가운데 고릅니다. `att_mtu`는 실제 협상한 바이트 수입니다.
4. 등록에 성공했으면 `registered`, 거절한 요청이 실제로 차단됐으면 `rejected`, 다시 연결했으면 `reconnected`에 `true`를 넣습니다. 고정 시험음이 20,935바이트이고 해시와 160,000표본이 일치하며 끝까지 재생됐을 때만 `sample_ok`를 `true`로 합니다. 실패는 `false`입니다.
5. 준비, 승인, 전송, 무결성 확인과 저장에 각각 걸린 시간을 순서대로 `prepare_ms`, `confirm_ms`, `transfer_ms`, `validate_ms`, `commit_ms`에 적습니다. `first_play_ms`는 시작부터 첫 소리까지, `cancel_ms`는 취소부터 대기 복귀까지입니다. 시간은 밀리초로, 재시도 횟수는 `retries`에 적습니다. 기기의 최소 여유 힙, 할당할 수 있는 가장 큰 블록과 남은 스택은 각각 `min_heap_bytes`, `largest_free_bytes`, `stack_free_bytes`에 바이트로 적습니다.

**처음 실습하는 사람이 막힌 곳**

`beginners`에는 처음 사용하는 사람마다 한 행만 씁니다. `mode`, `platform`(`android` 또는 `ios`), 빈 환경에서 시작해 첫 재생까지 걸린 `seconds`, 재생 성공 여부 `played`, 받은 도움 횟수 `help`를 적습니다. 진행이 막혔다면 `blocked`에 `setup`, `usb`, `permissions`, `search`, `approval`, `transfer`, `play`, `other` 중 하나를 적고 막히지 않았다면 `none`을 적습니다.

**기능별 확인**

`checks`의 값은 `unverified`(미확인), `simulation`(모의), `blocked`(진행 불가), `failed`(실패), `retest`(재시험 필요), `observed`(실물 확인)입니다.

| 항목 | 확인할 내용 |
| --- | --- |
| T01 · T02 | 기존 앱의 기록과 등록 보존 · 다양한 MTU에서 조각 크기 준수 |
| T03 · T04 | 등록 거부와 불일치 차단 · 활성 기기 전환 후 옛 응답 무시 |
| T05 · T06 | 중단한 이전을 재개한 뒤 중복 검사 · 지원하는 기능만 표시 |
| T07 · T08 | 10·50·90% 지점에서 읽기 재개와 매체 변경 감지 · 정확한 길이와 재생 |
| T09 · T10 | 실시간 누락·종료와 한 시간 수신 · 독립 구현과 서로 다른 무선 스택 |
| T11 · T12 | 권한 철회와 오프라인 동작 · 도움 없이 새로 시작한 사람의 첫 재생 |

잃은 기록 수는 `lost_records`, 승인 없이 접근한 횟수는 `unapproved_access`입니다. 두 값 모두 확인한 0이어야 합니다. 전체 검토 기준은 Android API 26 이상과 iOS 15 이상에서 각각 다섯 번 이상, 별도 제작 보드와 기기 쪽 스택 두 종류 이상, 처음 사용하는 세 명 이상이 각각 도움 없이 1,800초 이내 재생, 모든 항목의 실물 확인입니다. 하한 OS 관찰 여부는 따로 표시합니다. 실제로 완료한 행만 시간·메모리 통계에 들어갑니다. 보고한 실패나 미완료가 있으면 전체 검토를 보류합니다.

도구가 확인할 수 있는 범위는 기록한 값과 판본의 일치 여부까지입니다. `ready for human review`는 사람이 재검토할 수 있는 상태입니다. 실습자의 독립성이나 입력한 관찰의 진위는 직접 확인하세요. 어떤 결과에서도 설치, 인증, 업로드나 공개를 실행하지 않습니다.

## 7. 배포용 소스만 분리하기

[소스 목록](../SOURCE_FILES.txt)에 넣을 파일을 경로별로 검토하세요. 하위 폴더 전체를 복사하거나 인증 정보와 로그를 추가하지 않습니다. `audit`과 `bundle`은 같은 목록을 읽습니다. 대상 ZIP은 SDK 밖의 **새 파일**이어야 합니다.

```sh
python3 -B tests/distribution_test.py
python3 kit.py audit
python3 kit.py bundle ../lx-kit-review.zip
```

같은 소스의 두 번 생성 결과는 SHA-256이 일치해야 합니다. 별도 폴더에 풀고 1 – 4단계를 다시 실행하세요. 시험에 쓰는 키·다운로드 캐시·빌드 결과가 목록에 포함되지 않았는지 확인합니다. 이 명령은 파일을 게시하지 않습니다.
