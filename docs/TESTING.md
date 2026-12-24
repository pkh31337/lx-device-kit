# 시험과 인수 기준

보드 없이 재현할 수 있는 일, 칩에 맞게 컴파일한 일, 직접 설치한 일과 사람이 들은 결과를 따로 기록합니다. 모든 명령은 SDK 최상위에서 시작합니다. 실제 기기 조작은 [첫 연결](START.md)에서 별도로 진행합니다.

## A. 도구와 합성 파일

```sh
python3 kit.py check
python3 kit.py check --sanitizers
python3 kit.py sample
```

기본 검사에는 Python 3.9 이상과 C11 컴파일러만 사용합니다. 둘째 명령은 AddressSanitizer와 UndefinedBehaviorSanitizer를 지원하는 컴파일러가 필요합니다. `CC`로 고를 수 있습니다. 실제로 디코딩하려면 `python3 kit.py sample --libopus "$LX_LIBOPUS"`에 신뢰하는 libopus 공유 라이브러리의 절대 경로를 지정합니다. `decoded`가 false이면 구조만 확인한 상태입니다.

시험음은 20,935바이트, 501패킷, 유효 160,000샘플, 10초입니다. SHA-256은 `2b30e9cc0f4baded36fb56dcd4fb8e095d9379f602f972d27a7d05a7a8cb6b67`입니다. 다른 파일로 시험해도 원본과 [기준값](../protocol/profile.json)을 덮어쓰지 마세요.

## B. 보드 없는 연결 시험

ESP-IDF 5.5.6의 환경을 활성화합니다. 다른 MCU에서는 `--mbedtls`에 하위 모듈을 포함한 Mbed TLS 3.6 소스 경로를 지정해도 됩니다. CMake, 빌드 도구, Dart SDK와 패키지 캐시를 준비합니다. 잠금 파일은 Dart 3.9 이상이고 시험 환경은 3.12.2입니다.

```sh
python3 kit.py interop --soak fast
python3 kit.py interop --offline --soak realtime
```

처음 실행할 때 Dart 패키지를 받습니다. 이미 준비했다면 `--offline`을 사용합니다. `out/host/peer`는 데스크톱 C 프로그램입니다. 입력과 출력은 로컬 파이프로 연결합니다. 외부 서버나 USB에 접속하지 않습니다. 첫 명령은 1시간 분량을 가속합니다. 둘째 명령은 1시간 동안 실행합니다. 둘 다 180,000프레임, 7,200,000바이트의 합성 Opus 패킷을 기대합니다. 이 수치는 무선 처리량이나 배터리 측정값이 아닙니다.

- [22개 사례](../protocol/cases.json)의 82단계 중 16개는 응답을 보내지 않고 종료합니다. 같은 순서와 예상 바이트를 C·Dart·Python에서 대조합니다.
- C 서버와 Dart 클라이언트가 19개 연결에서 잘게 나눈 TLS, 거절, 해제, 중단 후 복귀, 손상, 500프레임과 끝 처리를 시험합니다. 시험 조각은 1·20·182·244·512바이트입니다. 1바이트는 스트림 경계 시험용입니다.
- `new`로 만든 프로젝트까지 시험할 때는 `python3 kit.py interop --offline --project out/my-board`를 실행합니다. 기본 세션과 별도로 사용자 파일의 이름과 내용을 세 번의 연결에서 대조합니다.
- 2,100·10,500·18,900바이트에서 중단하고 확인되지 않은 꼬리 바이트가 있어도 마지막 확인 위치로 복귀하는지 봅니다. 재연결하면 같은 판본과 해시를 검증합니다.

<a id="cross"></a>
## C. 독립 구현과 규격 검사

Python 3.12 가상환경과 [고정한 다섯 패키지](../reference/python/requirements.txt)를 사용합니다. 이 경로는 위의 C 프로그램을 먼저 만듭니다. Dart SDK도 PATH에 있어야 합니다.

```sh
python3.12 -m venv out/ports
out/ports/bin/python -m pip install -r reference/python/requirements.txt
out/ports/bin/python kit.py cross
```

[CDDL](../protocol/lx.cddl) 문법까지 대조하려면 Ruby 환경에 `gem install cddl -v 0.12.14 --no-document`로 도구를 준비하고 `out/ports/bin/python kit.py cross --cddl`을 실행합니다. 별도 출력 경로를 썼다면 `--peer`로 그 경로의 실행 파일을 지정합니다.

정상 구조 124개를 명령과 응답 종류별로 17개 규칙에 대조합니다. 한 규칙씩 실행하므로 다른 규칙이 이번 검사에서 사용되지 않았다는 안내가 나올 수 있습니다. 잘못된 바이트와 상태 오류는 CDDL 밖에서 따로 검사합니다. Python 클라이언트와 C 서버 10회, Dart 클라이언트와 Python 서버 3회, 모의 BlueZ·Bleak 연결 시험을 확인합니다. 리눅스 전용 어댑터와 실물 무선 시험은 [이식 문서](PORTING.md)를 따릅니다.

<a id="bench"></a>
## D. 설치 폴더 만들기

ESP-IDF 5.5.6과 Node.js 22를 준비합니다. [소스별 고지](../THIRD_PARTY.md)를 확인하세요. 첫 `npm ci`에는 패키지 다운로드나 캐시가 필요합니다. 아래 명령에는 플래시 쓰기가 없습니다.

```sh
(set -e
for profile in base button live pdm
do
  python kit.py build --profile "$profile"
done)
(cd bench && npm ci && npm test && node build.mjs)
node bench/browser.cjs out/bench
```

`out/bench/index.html`을 포함한 **폴더 전체**가 결과입니다. 브라우저 시험은 로컬 Chrome과 가상 시리얼을 사용합니다. `CHROME`으로 실행 파일을 고를 수 있습니다. 1260·390·320 px에서 오프라인 소리 재생, 지문 대조, 취소, 이름, 배선과 상태 표시를 검사합니다. 브라우저에서 포트를 직접 선택하기 전에는 실물 장치에 연결하지 않습니다.

설치 화면은 [esptool-js](https://github.com/espressif/esptool-js)를 묶어 사용합니다. `node bench/build.mjs out/esp out/bench`처럼 입출력 폴더를 지정해도 됩니다. 빌드마다 검증 키가 새로 만들어지므로 폴더 간 구성 파일을 섞지 마세요. `manifest.json`과 `manifest.p1363`, `verify-key.der` 등도 함께 보관합니다. [서명 범위](../SECURITY.md)를 확인하세요.

## E. 실물에서 확인할 열두 가지

|번호|설정과 동작|통과 조건|
|---|---|---|
|T01|기존 제품과 폰 기록, 마이크, 시연 기능을 먼저 확인|기존 등록·원본·사본·업데이트 대상 유지|
|T02|두 OS에서 ATT MTU 23·185·247·517 조건, 마지막 짧은 조각|실제 허용 길이 준수, 최소 조건에서 등록과 10초 재생|
|T03|처음 등록, 지문 불일치, 취소, 재등록, 두 폰 동시 요청|미승인 측에 파일과 목록 노출 0건|
|T04|두 보드에 같은 이름·ID, 지연 응답, 중간 화면 전환|다른 기기에 섞인 응답 0건, 옛 연결 복귀|
|T05|저장 실패·종료·재시작과 이전 앱 복귀|기록 손실·등록 중복·식별자 변경 0건|
|T06|파일 전용, 실시간 전용, 모르는 규격·기능과 광고 불일치|해석할 수 없는 경로 차단, 지원하는 작업만 노출|
|T07|10·50·90% 중단, 같은 길이의 다른 내용, 공간 부족|같은 판본만 재개, 해시 일치, 기록 한 건|
|T08|10초 음원, pre-skip, 끝 잘림, 손상·리셋|160,000표본, 훼손 파일 성공 처리 0건|
|T09|500프레임, 마지막·누락·순번 한계와 1시간 지속 시험|시간 위치 보존, 누락·지연 분포 기록|
|T10|NimBLE과 다른 스택의 실제 무선 및 세 구현의 공통 사례|같은 결과와 오류, 기기 이름을 앱에 추가할 필요 없음|
|T11|OS 권한 거절·회수, 연결 중단, 오프라인 등록 삭제, 다른 폰|권한 회수 후 새 전송 0건, 두 해제 방법 구분|
|T12|초보자 3명 이상이 개별 지원 없이 한 명씩 재생|준비 후 30분 이내, 설치 포함 전체 시간·막힌 곳·도움 횟수도 기록|

가능한 MTU와 실제 관측값을 구분합니다. 지원 하한 OS에서 시험하지 못한 조합은 미확인으로 유지합니다. 처음에는 인터넷 없이 합성음만 사용합니다. 기존 앱의 실제 사용자 자료로 이전 시험을 하지 마세요.

<a id="trial"></a>
## F. 비식별 수치만 남기기

```sh
python3 kit.py trial out/observations.json --new
python3 kit.py trial out/observations.json
python3 kit.py trial out/observations.json --strict
```

`--new`는 새 파일만 씁니다. 원본 양식을 복제해 모의와 실물을 따로 기록하세요. `--strict`는 미완료일 때 종료 코드 2를 반환합니다. 형식 오류는 1입니다. **ready for human review**는 사람이 근거를 검토할 수 있다는 뜻입니다. 출시나 인증 여부는 자동 결정하지 않습니다.

- `mode`는 `unverified`, `simulation`, `physical` 중 하나입니다. `checks`의 T01~T12는 `unverified`, `blocked`, `failed`, `observed`, `retest`입니다. 실제로 해당 조건 전체를 확인한 경우에만 observed를 씁니다. 모르는 값은 null로 둡니다. `lost_records`와 `unapproved_access`는 관측 건수입니다.
- `connections`의 한 행은 성공 여부를 포함한 한 차례의 연결과 취소 연습입니다. `platform`은 android 또는 ios, `level`은 Android API 수준 또는 iOS 주 버전, `board`는 s3·bluez·other입니다. `played`는 실제 재생 여부입니다. 각 OS에서 최소 5회 확인합니다. 실패한 행을 삭제하지 마세요. 하한 버전의 관측 여부도 따로 표시합니다.
- `prepare_ms`, `confirm_ms`, `transfer_ms`, `validate_ms`, `commit_ms`, `first_play_ms`는 각각 연결 준비, 사용자 확인, 파일 받기, 검증, 로컬 저장, 재생을 누른 뒤 첫 소리까지의 구간별 밀리초입니다. `cancel_ms`는 중단을 누른 뒤 새 데이터 처리가 멈출 때까지입니다. `att_mtu`는 실제 23~517, `retries`는 재시도 횟수입니다.
- S3의 `LX end heap=… largest=… stack=…`에서 내부 힙 최소 여유, 종료 시 가장 큰 연속 블록, 작업 스택 최소 여유를 각각 `min_heap_bytes`, `largest_free_bytes`, `stack_free_bytes`로 옮깁니다. 서로 다른 단위와 시점은 합치지 않습니다.
- `beginners`에서 `minutes`는 준비 후 첫 재생까지 올림한 분, `help`는 개별 도움 횟수, `blocked`는 none·setup·usb·permissions·search·approval·transfer·play·other 중 하나입니다. 설치를 포함한 전체 소요와 세부 지연 분포는 별도의 비식별 실험 기록에 둡니다.
- 양식은 기기 지문, 시리얼 번호, 주소, 계정, 파일 이름, 자유 입력란과 음성을 받지 않습니다. 원본 USB 로그를 그대로 첨부하지 마세요.
