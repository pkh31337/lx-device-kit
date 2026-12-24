# 내 기기 만들기

먼저 **읽기 전용 파일 한 건**을 앱에서 열어 보세요. 기기의 이름을 바꾸거나 다른 칩을 써도 파일을 읽는 순서와 시험은 같습니다. 구현하려는 쪽을 고르세요.

|목적|시작 코드|직접 정할 것|
|---|---|---|
|USB 실습 예제 사용|[첫 연결](START.md)|전용 보드 확인, 설치할 예제|
|이름과 파일을 바꿔 첫 펌웨어 만들기|[C11 파일 예제](../examples/portable/source.c)|기기 이름, 합성 파일 한 개|
|RTOS 또는 다른 MCU에 이식|[C 헤더](../core/include/lx_device.h)와 [보안 입출력](../core/include/lx_secure.h)|저장소 어댑터, GATT, 키 저장과 물리 승인|
|Arduino API와 함께 사용|[setup과 loop](../examples/arduino/starter.cpp)|ESP-IDF에 코어를 구성요소로 연결|
|Linux나 다른 언어로 독립 구현|[Python 서버와 클라이언트](../reference/python/)|BlueZ 어댑터, 로컬 터미널, 인증서 보관 위치|
|폰 쪽 수신기 개발|[Dart 공개 인터페이스](../dart/lib/lx_device.dart)|검색·연결·전송·해제 수명, 키 저장, 사용자 동의, 재생|

## 1. 컴퓨터에서 작게 시작

SDK 최상위에서 시작합니다. `out`은 로컬 실습 공간입니다. 다음 명령은 새 폴더만 만들고 어떤 USB 장치에도 쓰지 않습니다.

```sh
python3 kit.py check
python3 kit.py new out/my-board --name "내 첫 보드"
python3 kit.py test-project out/my-board
```

기본 출력의 마지막에는 `custom source: 20935 bytes, 47 reads, no radio`가 있습니다. 기존 폴더에는 덮어쓰지 않습니다. 이미 만들었다면 `new`를 건너뜁니다.

- `device.json`에는 `{"wire":1,"name":"내 첫 보드"}` 두 필드만 둡니다. 이름은 공백만으로 구성할 수 없고 제어문자를 제외한 UTF-8 1~64바이트입니다. 템플릿은 이를 C 문자열용 바이트로 변환합니다. 보드에서 `name`으로 바꾼 값은 NVS에 남아 새 기본 이름보다 우선합니다.
- `sample.opus`는 단일 모노 Ogg Opus입니다. 이 템플릿은 플래시에 넣을 **256 KiB 이하**의 파일만 받습니다. [wire의 객체 한도](PROTOCOL.md)는 별개입니다. `python3 kit.py sample out/my-board/sample.opus`로 형식·크기·샘플 수·해시를 봅니다. `--libopus`에 신뢰하는 로컬 라이브러리 파일을 지정하면 디코딩도 검사합니다. 개인 녹음은 사용하지 마세요.
- `source.c`가 제작자의 코드입니다. 첫 수정은 `Sample 01`을 다른 짧은 제목으로 바꾸는 정도면 충분합니다. 다시 `test-project`를 실행합니다. 실제 파일, 판본, 읽기 범위를 대조합니다. `--sanitizers`는 지원하는 Clang 또는 GCC에서 사용합니다.
- 생성되는 `factory.h`와 `sample.inc`를 직접 고치지 않습니다. 파일 원본이나 `device.json`을 고치고 다시 빌드합니다. 다른 사람이 보낸 C 코드, 라이브러리나 빌드 스크립트는 검토한 뒤 실행하세요.

### 직접 만든 코드를 앱 수신기와 대조

[연결 시험](TESTING.md)의 도구가 준비됐다면 `python3 kit.py interop --project out/my-board`를 실행합니다. 의존성 캐시가 있으면 `--offline`을 붙입니다. 신뢰하는 프로젝트의 `source.c`만 사용하세요. 기본 시험 후 사용자 코드와 Dart가 세 번 연결합니다. 첫 연결에서 실제 이름·목록을 확인하고 두 번째 연결에서 중단합니다. 세 번째 연결에서 나머지를 받아 모든 바이트와 유효 표본 수를 대조하고 권한을 회수합니다. `custom C provider ↔ Dart`가 보이면 이 과정이 끝난 것입니다. 승인 동작은 컴퓨터 모의 시험 전용입니다.

### 필수 콜백 세 개와 정리 한 개

[예제](../examples/portable/source.c)는 `lx_file_source(const char *name)`에서 `lx_source`를 값으로 반환합니다. 참조가 끝날 때까지 이름과 `ctx`의 수명을 유지합니다.

|호출|구현 방법|오류일 때|
|---|---|---|
|`count(ctx)`|현재 연결에서 바뀌지 않는 스냅샷의 항목 수, 0~32|열 수 없으면 열기 자체를 중단하고 다시 연결|
|`list(ctx, index, out)`|0부터 시작하는 항목을 열고 `lx_record`를 완전히 채움|범위를 벗어나면 `LX_BAD_RANGE`, 목록이 바뀌면 `LX_STALE`|
|`read(ctx, record, offset, out, length)`|ID와 판본을 대조하고 지정 범위의 바이트를 **정확한 개수**만큼 채움|판본 변경은 `LX_STALE`, 읽기 실패는 `LX_IO`. 일부만 채운 뒤 성공을 반환하지 않음|
|`close(ctx, record)`|파일, 버퍼와 잠금 해제|여러 정리 경로가 겹쳐도 안전하게 구현|

기본 예제는 합성 파일 해시 앞 16바이트를 ID로, 1을 판본으로 씁니다. 실제 저장소는 파일마다 지속되는 고유 ID를 두고 편집할 때 판본을 올리세요. 목록 순번과 파일명은 ID가 될 수 없습니다. 단일 파일 템플릿의 시험은 해당 파일 그대로를 기대합니다. 항목 수나 파일 출처를 확장하면 같은 검사를 자신의 고정된 합성 자료로 추가하세요.

<a id="s3"></a>
## 2. 전용 ESP32-S3에서 실행

[ESP-IDF 5.5.6](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/get-started/index.html)과 대상 도구를 설치한 다음 저장소 경로에 맞게 `export.sh`를 실행합니다. `idf.py --version`과 `python --version`을 확인합니다. SDK 경로에 빌드 도구에서 해석할 수 없는 특수문자가 없도록 합니다.

```sh
python kit.py build --profile base
python kit.py build --profile base --project out/my-board
```

첫째 결과는 `out/esp/base/image`, 둘째는 `out/esp/custom-base/image`입니다. `manifest.json`에 정확한 대상, 플래시 위치, 바이트 수와 SHA-256이 있습니다. 기본 파일은 0x0 부트로더, 0x8000 파티션 표, 0x10000 앱 세 개입니다. 빈 보드나 같은 예제인지 반드시 확인합니다. 직접 만든 예제는 [명령행 설치](START.md#usb)의 `--image` 경로를 둘째 경로로 바꾸세요.

|선택|기능|추가 조건|
|---|---|---|
|`base`|파일 한 건, USB에서 승인|`--project` 사용 가능|
|`button`|파일과 GPIO6 순간 버튼|`--project` 사용 가능|
|`live`|실시간 전용 10초 합성음|기본 음원만 허용. 재생할 때마다 현장 승인|
|`pdm`|내장 파일과 3초 RAM WAV|버튼, PDM 마이크, 현장 동의와 신호 확인 후 사용|

기본 파일만 바꿀 때는 `--sample out/my-board/sample.opus`를 사용합니다. `--project`와 조합할 수 없습니다. 설정을 바꿨다면 새 `--out` 폴더에서 빌드하세요. 생성된 이미지나 `sdkconfig`를 다른 기판에 재사용하지 않습니다.

### Arduino 사용

[Arduino-ESP32 3.3.7 소스](https://github.com/espressif/arduino-esp32/tree/3.3.7)를 `arduino`라는 디렉터리에 준비합니다. [ESP-IDF 구성요소 방식](https://docs.espressif.com/projects/arduino-esp32/en/latest/esp-idf_component.html)입니다. `setup`과 `loop`에서 같은 C 코어를 사용합니다. 이 예제는 Arduino IDE 보드 메뉴와 별개입니다.

```sh
python kit.py build --profile base --arduino "$ARDUINO_SRC"
```

`ARDUINO_SRC`는 위 소스 폴더의 절대 경로입니다. 결과는 `out/esp/arduino-base/image`입니다. 코어 자동 시작과 선택 라이브러리 다운로드를 끕니다. NVS 초기화에 실패하면 작업을 중단합니다. 커스텀 스케치에서 키 저장소를 자동으로 지우지 마세요. 기본 설치 묶음은 ESP-IDF 예제 네 개만 사용합니다.

## 3. 다른 칩에 이식

1. [profile.json](../protocol/profile.json)과 [PROTOCOL.md](PROTOCOL.md)를 먼저 읽습니다. `core/lx_device.c`는 C11, 표준 헤더만 씁니다. `lx_init`으로 연결마다 별도 세션을 만들고, 인증·승인이 끝난 뒤 **복호화된 CBOR 본문**만 `lx_handle`에 넘깁니다. 반환 길이 0은 즉시 종료입니다. 모든 종료 경로에서 `lx_end`를 호출합니다.
2. [파일 예제](../examples/portable/source.c)에서 저장소 부분만 옮깁니다. 장치 ID, 시리얼 번호, 회원 정보가 필요 없습니다. 기본 `caps = LX_CAP_FILES`로 시작합니다.
3. TLS 1.3이 준비된 플랫폼은 [Mbed TLS 어댑터](../core/lx_secure.c)를 참고합니다. `lx_make_identity`는 기기마다 처음 한 번만 호출하고 저장 실패 시 등록을 열지 않습니다. `lx_serve`는 길이, 승인, 세션 종료와 메모리 정리를 담당합니다. `rx/tx`는 제한 시간과 순서를 지키는 바이트 스트림입니다. `candidate`에서 신원을 걸러 내고 `approve`에서 현장 대조 후 접근 권한을 확정합니다. `active`에서 회수와 중단을 확인합니다.
4. [GATT 예제](../examples/esp32s3/main/radio.c)처럼 RX write with response와 TX indicate를 직렬화합니다. 무선 콜백에서는 전달과 통지만 하고 TLS·저장·사용자 대기는 작업 스레드에 둡니다. 읽기 제한 2,048과 패킷 조각 20은 서로 다릅니다. 큐가 넘칠 때는 연결을 끝냅니다.
5. 파일만 되는 보드의 시험을 통과한 뒤에만 실시간 기능을 검토합니다. 실시간 전용이면 `LX_CAP_LIVE`와 `start, pull, stop` 세 개로 시작해도 됩니다. [합성음 제공자](../examples/tone/tone.c)에서 승인, 표시, 최대 8패킷 묶음, 절대 프레임 번호와 정리 방식을 확인하세요.
6. 배터리, 실제 마이크, 메모리 카드, 외장 PSRAM과 제품별 핀은 이식 대상에 맞게 별도 검토합니다. 작은 MCU에서 TLS와 승인 UX를 감당할 수 없으면 전용 게이트웨이를 별도 기기로 설계하고, 인증 절차를 그대로 유지합니다.

## 4. Python으로 첫 독립 기기 만들기

[교차 시험](TESTING.md#cross)으로 패키지와 호스트 연결부터 확인하세요. Linux에서는 주변기기 광고와 GATT 서버 역할을 지원하는 전용 BlueZ 어댑터를 준비합니다. 아래 `hci1`은 예시입니다. 공유 중인 어댑터와 기존 등록을 변경하지 마세요. 로컬 개인 폴더는 키를 담으므로 소스 밖에 둡니다.

```sh
python reference/python/bluez.py --adapter hci1 --home "$HOME/.lx-lab-server" --pair --name "내 리눅스 보드"
```

첫 연결에서 로컬 터미널과 폰의 지문 두 개를 비교하고 폰에서 먼저 승인합니다. 터미널에서 승인 요청이 뜨면 `YES`를 입력합니다. 단일 연결의 합성 파일 한 건만 제공합니다. 한 세션이 끝나면 서버가 종료됩니다. 등록 후 다시 실행할 때는 `--pair`를 뺍니다. 소유자가 `--forget`을 선택하면 해당 로컬 권한 한 개만 회수합니다.

다른 컴퓨터에서 **합성 파일 예제만** 검사하려면 [Bleak 클라이언트](../reference/python/reader.py)를 사용합니다. 실습 장치에 이미 폰이 등록된 경우 다른 소유자로 덮어쓸 수 없습니다. 기존 기록이 없는 별도 실습 장치로 진행하세요.

```sh
python reference/python/reader.py --home "$HOME/.lx-lab-reader" --pair
```

목록에서 실습 보드를 고릅니다. 표시된 두 지문이 맞을 때만 `YES`를 입력하고 보드에서 승인합니다. 성공하면 20,935바이트 전부를 비교합니다. 다시 연결할 때 `--pair`를 빼세요. `--revoke`는 확인 뒤 양쪽 권한을 해제하고 `--forget`은 컴퓨터 쪽만 해제합니다. [BlueZ GATT 인터페이스](https://github.com/bluez/bluez/blob/master/doc/org.bluez.GattCharacteristic.rst)의 indication 확인과 [Bleak 클라이언트](https://bleak.readthedocs.io/en/latest/api/client.html)의 write response가 필요합니다. 운영체제별 무선 동작은 실측 대상입니다.

## 5. Dart에서 연결하는 순서

1. 로컬 경로 패키지 `dart`를 사용하고 `package:lx_device/lx_device.dart`를 가져옵니다. `LxGatt.service`로 검색하고 세 특성의 속성, bootstrap, TX 구독을 확인합니다. `LxGatt.fragment`에 실제 MTU를 지정합니다.
2. 신규 등록은 기기마다 `LxIdentity.generate()`로 한 번 생성합니다. `identity.secret`은 플랫폼 보안 저장소에서만 보관합니다. 재등록은 `LxIdentity.restore`로 같은 키를 사용합니다.
3. `LxTls.connect`에 순서가 보장되는 입력 스트림, 완료를 기다리는 `send`, `fragment`, `identity`를 넘깁니다. 처음에는 두 지문을 보여 주는 `compare`를, 다음부터는 보관한 `pinned`를 사용합니다. 두 옵션 중 하나만 넘깁니다.
4. `LxClient.open`을 기다리고 승인 뒤에만 등록을 확정합니다. `profile.files`이면 `list`로 나열하고 [다운로드 구현](../dart/lib/src/download.dart)을 사용합니다. `profile.live`이면 `startLive`와 `pull`을 호출합니다. 지원하지 않는 메뉴를 노출하지 않습니다.
5. 중단·앱 종료·연결 오류에서 동시 요청을 피하고 활성 세션과 구독을 정리합니다. 완료된 파일은 해시와 재생 길이를 검증하고 로컬 저장이 끝난 뒤 성공을 표시합니다. [실제로 실행되는 예제](../dart/tool/interop.dart)를 참조하세요.

<a id="agent"></a>
## 에이전트에 보내는 작업 예시

> 이 폴더의 AGENTS.md를 읽고 wire 1의 파일 전용 기기를 만들어 주세요. 먼저 kit.py check를 실행하고 새 폴더에 이름이 ‘내 첫 보드’인 프로젝트를 만드세요. Sample 01을 짧은 한국어 제목으로 바꾸고 test-project로 모든 바이트를 대조하세요. 보드는 ESP32-S3-DevKitC-1-N16R8 v1.1입니다. 가능하면 base 펌웨어를 컴파일하고 대상, 산출물 해시, 실행한 시험, 미확인 실물 절차를 남겨 주세요. 실제 쓰기, 등록 해제, 외부 배포는 진행하지 마세요.

다른 기판이라면 정확한 기판 차수, MCU와 플래시·RAM, BLE 스택, 전원, 저장 방식, 현장 승인과 표시 장치, 선택한 기능을 알려 주세요. 자료가 없는 핀은 추정하지 않고 호스트 시험까지 진행합니다. [인수 기준](TESTING.md)을 재사용하면 팀마다 성공의 의미가 바뀌지 않습니다.
