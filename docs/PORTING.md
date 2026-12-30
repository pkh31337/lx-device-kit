# 다른 기기에 λx 연결하기

[English](PORTING.en.md) · [첫 화면](../README.md) · [보드 고르기](BOARDS.md#cost)

<a id="uno"></a>
<a id="pi"></a>
<a id="arduino"></a>
<a id="listen"></a>
<a id="cost"></a>
<a id="solve"></a>
<a id="agent-voice"></a>

**녹음기를 처음 만든다면**　[보드 고르기](BOARDS.md#cost) · [ESP32-S3](ESP32.md) · [Arduino UNO R3](ARDUINO.md) · [Raspberry Pi 4B](RASPBERRY_PI.md) · [ESP32에서 Arduino 사용](ESP32.md#arduino) · [가져온 녹음 받아쓰기](AI.md#imported)

<a id="custom"></a>
## 다른 기기에 직접 이식하는 분께

[통신 규격](PROTOCOL.md) · [실물 기준](FIELD.md) · [검사 절차](TESTING.md)

**시작 목표는 한 건을 올바르게 읽고 닫는 것입니다.** C로 된 기기 구현, Dart로 된 앱 구현과 Python 송수신 예제 중 필요한 쪽을 골라 쓰세요. ESP32-S3 예제는 BLE와 터미널을 연결하는 한 가지 구현입니다. 다른 칩은 같은 [통신 규격](../protocol/profile.json)을 구현하면 됩니다.

## 1. 내 기기에서 구현할 기능 정하기

| 첫 단계 | 기기에서 할 일 | 앱에서 확인할 일 |
| --- | --- | --- |
| 보드 없이 파일 한 건 | [C 예제](../examples/portable/source.c)의 이름을 정합니다. | Python이 목록을 읽고 10초 음원의 모든 바이트를 대조합니다. |
| 기존 녹음기 | 읽기만 허용해 카드의 마감된 녹음을 제공합니다. | 등록 전에는 파일이 보이지 않습니다. 끊긴 뒤 같은 파일을 이어받습니다. |
| 실시간 수신 | 사용자가 기기에서 시작한 녹음을 구독하게 합니다. | 중간부터 받았거나 빠진 구간을 표시합니다. 기기의 원본은 따로 검증합니다. |
| 전체 기능 | 필요한 아래 행을 하나씩 추가합니다. | 실제 허용한 기능에만 버튼을 표시합니다. 요청할 때 다시 검사합니다. |

보드에서 사용하지 않는 기능은 `caps`에서 빼세요. 각 연결에서 승인한 기능만 `grants`에 포함합니다. 등록이 끝난 후 펌웨어가 새 기능을 추가해도 이미 허용한 권한을 자동으로 늘리지 않습니다.

## 2. C에서 첫 파일 바꾸기

```sh
python3 kit.py new ../my-recorder --name "첫 녹음기"
python3 kit.py test-project ../my-recorder --sanitize
```

- `device.json`에는 `{"name": "첫 녹음기"}`가 들어갑니다. 이름은 빈칸뿐인 값이나 제어 문자를 제외한 UTF-8 1 – 64바이트입니다. 이름을 바꿔 시험을 반복해 보세요.
- `sample.opus`가 기기에 내장될 모노 Ogg Opus입니다. `new`의 `--sample`로 직접 만든 짧은 합성음을 지정할 수 있습니다. 이 예제에는 256 KiB 한도가 있습니다.
- `source.c`는 빌드 과정에서 생성되는 `sample.inc`를 사용합니다. [lx_source](../include/lx_device.h)의 읽기 콜백 네 개와 이름을 돌려줍니다. 사용자 코드를 컴파일하고 실행하므로 신뢰하는 폴더에서만 시험하세요.
- `test-project`가 확인하는 대상은 읽기 전용 파일 **한 건**입니다. 여러 파일의 구현은 [목록과 중단 시험](../scripts/session.py)을 사용하세요. 시험용 고정 승인은 로컬 파이프에만 있으며 실제 보드에서는 [링크 코드](../esp/lx_pair.c)가 인증을 맡습니다.

| 함수 | 필요한 결과 | 실패할 때 |
| --- | --- | --- |
| `view` → `snapshot` | 16바이트 매체 ID, 목록 세대, 보이는 건수, 한 파일의 최대 크기 | 카드가 없으면 `LX_NO_MEDIA`, 녹음 우선이면 `LX_RECORDING` |
| `list` | 순번에 해당하는 정확한 파일 ID, 트랙, 판본, 길이, SHA-256, 형식과 제목 | 마지막을 벗어나면 `LX_RANGE`, 목록이 바뀌면 `LX_STALE` |
| `read_file` → `read` | 선택한 판본의 지정 위치에서 요청 바이트를 모두 읽음 | 매체·판본·파일이 달라지면 읽기를 중단하고 목록을 다시 얻습니다. |
| `close_file` → `close` | 선택 해제와 파일 핸들 반환 | 연결이 끊겨도 같은 정리가 가능해야 합니다. |

고정 합성음은 내용에서 매체 ID를 정합니다. 실제 카드는 고유한 매체 ID를 저장하고 교체를 구분하세요. 각 녹음과 녹음 시작 시점에도 고유한 ID가 필요합니다. 중복 판정에는 기기, 매체, 녹음 ID, 트랙, 판본, 길이와 전체 해시가 들어갑니다. 제목·순번·시각은 화면 표시용입니다.

<a id="practice"></a>

### 녹음이 많을 때 나머지 목록 불러오기

녹음이 많으면 앱은 목록을 나눠서 받습니다. 예를 들어 기기에 녹음이 13개 있고 앱이 한 번에 12개까지 요청한다면, 첫 요청에서는 12개를 받고 다음 요청에서 마지막 1개를 받습니다. 이때 나눠 받는 대상은 제목과 길이 등이 담긴 목록입니다. 녹음 파일은 사용자가 선택했을 때 따로 가져옵니다.

![처음 12개를 받고 같은 목록에서 마지막 한 개를 이어 받는 예](art/list-ko.svg)

마이크와 SD 카드 없이도 여러 건을 읽고, 폰의 사본과 녹음 결과를 따로 관리할 수 있습니다. 새 폴더를 고르고 SDK에서 아래 두 명령을 실행하세요. macOS는 C 컴파일러를 사용합니다. Linux에서는 OpenSSL 개발 헤더와 `libcrypto`도 준비하세요. 직접 검토한 소스만 컴파일하고 실행하세요.

```sh
python3 kit.py new ../practice --name "책상 위 녹음기" --recorder
python3 kit.py test-project ../practice --sanitize
```

첫 명령은 프로젝트를 만듭니다. 두 번째 명령은 프로젝트 밖의 임시 공간에 매번 새 카드를 만듭니다. 같은 합성음이라도 번호, 녹음 ID와 시작 시간이 다른 13건입니다. 두 번째 페이지의 한 건을 지웠을 때 나머지 12건이 남아야 합니다. 카드가 있던 임시 폴더는 시험이 끝나면 사라집니다.

| 터미널의 표시 | 기기와 폰에서 일어나는 일 | 확인할 결과 |
| --- | --- | --- |
| `read` | 양쪽 모두 읽기만 허용 | 목록을 끝까지 불러오고 마지막 녹음을 읽습니다. |
| `device` 또는 `phone` | 한쪽에서만 관리 허용 | 사본을 쓰거나 원본을 지울 수 없습니다. |
| `withdraw` | 연결 직후 기기에서 관리 권한 철회 | 쓰기를 거절합니다. 목록을 새로 읽어 원본을 확인합니다. |
| `both` | 양쪽에서 관리 허용 | 사본 이어 쓰기, 결과 확인, 잘못된 삭제 요청 거절, 선택한 원본 한 건 삭제를 확인합니다. |

마지막 줄에 기기 이름과 `13 originals, 2 pages`가 보이면 성공입니다. 처음에 쓴 이름을 `device.json`에서 바꾼 뒤 두 번째 명령을 다시 실행해 보세요. 출력 이름이 바뀌어도 각 시험에서 권한을 확인하는 과정은 같습니다.

**어디를 수정할까요?** [예제의 source.c](../examples/recorder/source.c)는 카드 연결과 잠금, 기기 상태, 목록 요약을 담당합니다. 먼저 `identity`의 모델명과 판 이름을 바꿔 보세요. 목록을 읽고 사본과 결과를 보관하는 코드는 [공통 녹음기](../lx_recorder.c)에서 가져옵니다. 파일 수는 [로컬 실행기](../tests/recorder_host.c)가 정한 실습 조건입니다. 이 숫자가 저장 한도는 아닙니다.

**실물로 옮길 때**는 [등록 절차](PAIRING.md)를 먼저 구현하세요. 실습은 로컬 프로세스 사이에서 승인과 저장공간을 흉내 냅니다. 예제의 가짜 매체 용량, 단일 스레드용 잠금과 모의 등록을 제품에 사용하지 마세요. `test-project`만 이 프로젝트를 받습니다. 실제 장치에는 아래의 하드웨어별 연결부가 필요합니다. 초기에는 읽기만 열고 양쪽 승인을 철회하는 시험을 마친 다음 쓰기를 추가하세요.

### PC에서 원본 찾기

예를 들어 2026년 12월 29일 9시 30분에 시작한 녹음은 다음 경로에 있습니다.

```text
Recordings/261200_/261229_093000_badge_000156.opus
```

월 폴더에서는 날짜 자리에 00을 넣습니다. 이름순으로 정렬하면 월과 녹음 시작 시각 순으로 보입니다. 예전 카드의 맨 위에 있는 파일도 그대로 읽습니다. 같은 파일을 두 위치에 복사하면 어느 쪽이 원본인지 확인할 수 없으니 옮기거나 복제하지 마세요.

- 공통 녹음기 `lx_take`를 사용하면 보드가 신뢰할 수 있는 시작 시각을 UTC 초 단위로 `start_utc`에 넣을 수 있습니다. 시계가 없으면 0을 넣습니다. 이때는 `Recordings/000000_/`에 저장합니다. 파일명의 숫자는 순번을 보장하지 않습니다.
- 카드를 읽는 동안에는 목록에 실린 녹음 식별자와 구간을 사용합니다. 파일명과 시간만으로 녹음을 연결하지 않습니다. 원본을 받으면 크기와 해시값(SHA-256)을 대조합니다.
- 예전 카드의 색인을 보완하려면 기기에서 카드 쓰기를 허용한 경우에만 유휴 시간에 `analysis_catalog_idle(true)`를 한 번씩 호출합니다. false가 돌아오면 멈춥니다. 녹음이나 카드 분리 전에는 `analysis_pause()`를 호출합니다. 읽기 전용 기기에서는 색인을 만들지 않아도 됩니다.

### 월별 폴더에서 파일을 찾는 시간을 줄이려면

PC에서 카드를 열었을 때 파일 이름 순으로 정렬하면 됩니다. 예를 들어 `261200_`은 2026년 12월, `270100_`은 2027년 1월입니다. 시각을 모르면 `000000_`에 둡니다. 같은 파일을 카드 맨 위와 월별 폴더에 동시에 두면 어느 쪽을 읽거나 지워야 할지 알 수 없습니다. 이때 두 파일을 보존하고 직접 확인하세요. 이름 끝의 `000156`과 `000000156`은 서로 다른 파일을 가리킬 수 있습니다.

ESP-IDF 5.5에서 PSRAM이 있는 보드라면 폴더를 읽은 결과를 잠시 메모리에 두어 같은 폴더를 여러 번 읽는 시간을 줄일 수 있습니다. 기본 예제만 따라 할 때는 이 설정을 건너뛰세요.

1. FatFs에서 파일마다 별도 버퍼를 쓰고 동적 버퍼는 끕니다. 한 섹터가 512바이트인 카드에 적용됩니다. `idf_component_register` 다음에 [빌드 설정](../esp/lx_fat_cache.cmake)을 `include`하고 [헤더](../esp/lx_fat_cache.h)를 추가합니다.
2. 한 작업에서 카드 접근을 전담할 때만 사용하세요. 마운트에 성공한 직후 `lx_fat_cache_start(ff_diskio_get_pdrv_card(card))`를 호출합니다. 메모리가 부족하면 크기를 줄이거나 기본 읽기 방식으로 돌아갑니다.
3. 카드를 분리하거나 포맷하기 전에 모든 파일을 닫고 `lx_fat_cache_stop()`을 호출합니다. 다른 작업이나 USB에서 동시에 카드를 직접 수정할 수 있다면 이 기능을 끄세요.

폴더 목록은 처음에 최대 4섹터씩 읽습니다. 긴 목록을 계속 읽고 있고 메모리에도 여유가 있으면 한 번에 최대 16섹터를 읽습니다. 같은 클러스터 안에서만 미리 읽습니다. 이때 쓰는 임시 메모리는 최대 8 KiB이며, 읽은 즉시 반환합니다. 여유가 없으면 한 섹터씩 읽습니다.

녹음 파일과 해시값을 읽을 때는 매번 카드에서 읽습니다. 쓰기는 미루지 않습니다. 보드에서 속도를 잴 때는 카드를 처음 연 경우와 같은 폴더를 다시 연 경우를 나눠 보세요.

## 3. 보드에 연결하기

1. GPIO, 전원, 카드, 버튼과 표시등은 보드별로 구현합니다. [기준 보드](FIELD.md)를 쓸 때만 해당 핀 표를 사용하세요. 승인된 실장인지 확인되지 않으면 마이크·무선·충전기 같은 주변 장치를 활성화하지 않습니다.
2. [서비스와 특성](../include/lx_ble.h)에 맞춰 순서가 유지되는 읽기·쓰기·indication을 구현합니다. 무선 콜백에서는 짧은 큐 작업만 합니다. [ESP 예제](../esp/lx_radio.c)와 [등록 처리](../esp/lx_pair.c)를 참고하세요.
3. [등록](PAIRING.md)과 [보호된 스트림](../include/lx_secure.h)을 연결합니다. 한 연결에 `lx_serve` 하나만 실행합니다. 기기별로 만든 인증 정보와 승인 목록을 안전하게 영속화하고, 저장에 실패하면 서비스를 잠급니다.
4. 다른 TLS 라이브러리를 쓴다면 같은 상호 인증·등록·프레이밍을 검증한 뒤 한 연결마다 `lx_init`을 호출합니다. 인증이 성립한 요청 본문만 `lx_handle`에 넘기고 0을 반환하면 연결을 종료합니다. 모든 종료 경로에서 `lx_end`를 호출합니다. [통신 예시](PROTOCOL.md)의 원시 요청을 BLE에 직접 쓰지 마세요.
5. `authorize`는 **지금 연결한 상대**의 현재 권한만 돌려줘야 합니다. `cancel`은 중단 지점을 저장하고 대용량 전송을 끝냅니다. `revoke`는 이 상대의 등록만 해제합니다. 다른 사용자의 등록과 원본은 그대로 두세요.

## 4. 기능별로 연결할 코드

아래 비트는 [profile.json](../protocol/profile.json)에서 생성됩니다. 기능이 있다고 선언하기 전에 읽기, 거절, 중간 취소, 재연결을 한 묶음으로 시험하세요.

| 기능 | 기기에서 구현하는 경로 | 앱의 Dart API |
| --- | --- | --- |
| `record.read` | `snapshot/list/read/close`. [고정 크기 인덱스](../include/lx_catalog.h) 또는 기존 데이터베이스 | `LxClient.page`, `pages`, `LxDownload.receive` |
| `track.read` | 권한이 있을 때만 보조 트랙을 목록에 포함. 기본 녹음은 트랙 0 | `LxFile.track`, `format`. 형식 3은 해시를 검증한 바이트로만 취급 |
| `audio.live` | `start/pull/stop`과 [로컬 큐](../include/lx_live.h) | `startLive`, `liveCapture`, `pull`, `stopLive` |
| `state.read` | `state`에서 녹음·전원·용량 상태를 일관되게 읽기 | `state`, `profile.grants` |
| `settings.read`, `settings.write`, `clock.set` | `setting`에서 지원 키와 범위를 확인. `clock`은 UTC 밀리초 | `setting`과 [클라이언트](../dart/lib/src/client.dart)의 시각 설정 |
| `analysis.read`, `analysis.write` | `extension`, 명령 14. 원본 해시와 이전 판본을 대조한 다음 결과 기록 | [LxAnalysis](../dart/lib/src/analysis.dart) |
| `copy.read`, `copy.write`, `copy.delete` | `extension`, 명령 15. 올리던 사본과 확정한 사본을 분리 | [LxCopies](../dart/lib/src/copies.dart) |
| `record.delete` | `remove`에서 대상과 권한을 다시 확인하고 지운 사실을 먼저 남김 | `delete` 호출 전 사용자가 고른 파일 확인 |
| `wifi.bulk` | `wifi`, [일회성 전송](BULK.md)과 별도 네트워크 드라이버 | [LxNetwork·LxBulk](../dart/lib/src/bulk.dart) |
| `firmware.update` | `install`과 [서명·부팅 확인·복구](RELEASE.md) | [LxReleases](../dart/lib/src/release.dart) |

**파일 저장까지 구현한다면** [녹음과 복구 절차](CAPTURE.md), [저장 명령 표](STORAGE.md)를 먼저 읽으세요. `lx_take_begin_linked`를 쓰면 사용자가 기기에서 시작한 한 녹음의 실시간 패킷과 카드 원본이 같은 녹음 번호를 사용합니다. 수신이 느려져도 카드 녹음을 중단하지 않습니다. 실시간으로 받은 파일과 원본은 별도로 보관합니다.

**기존 저장소에 연결한다면** 읽기부터 구현하세요. 읽기 전용 어댑터는 앱이 쓴 사본과 기기가 만든 원본을 구분해야 합니다. 형식이나 권한을 확신할 수 없는 카드에 메타데이터를 새로 만들지 마세요. 세대가 달라지면 목록을 갱신하고, 카드가 빠지면 파일을 닫습니다.

### 기본 녹음기 화면을 지원하는 읽기 전용 기기

1. `record.read`와 `state.read`를 제공하고 앱과 기기에서 각각 승인합니다. 쓰기·삭제·실시간 수신은 구현과 검증을 마친 경우에만 추가하세요. 녹음 시각을 모르면 0을 보냅니다.
2. [기기 설명과 현재 활동](../include/lx_device.h)의 `descriptor`, `activity`에 모델, 실제 펌웨어, 등록 방법과 지금 사용할 수 있는 기능을 적습니다. `activity.available`에는 승인 범위 안의 기능만 돌아갑니다. 승인된 키가 기기의 신원을 확인합니다.
3. `catalog`의 `LX_RECORDER`는 공통 원본 파일명과 번호 규칙을 지킬 때만 선택합니다. 매체 ID와 건수는 같은 목록에서 얻어야 합니다. [공통 폴더](../include/lx_folder.h)의 `lx_folder_snapshot`이 성공하면 `original_bytes`와 `newest`도 함께 준비됩니다. 다른 기기 파일이나 임시 파일을 더하지 마세요. 저장 중에는 이미 확인한 정보만 보여 주세요.
4. 새 ESP 제품에서 이전 무선 등록이 없다면 `LX_UNIT_NO_PREVIOUS`를 정의해 `esp/lx_unit.c`를 빌드합니다. `lx_unit_usb`에 실제로 허용한 권한을 지정하고 실패하면 등록을 중단합니다. 승인 화면에서 확인한 두 지문과 허용 기능이 여전히 같을 때만 `lx_unit_accept`를 호출하세요. [USB 절차](PAIRING.md)에서 쓰는 키와 기록은 계속 유지합니다.

## 5. Dart 또는 Flutter에서 읽기

목록을 화면에 보관할 때는 그 시점의 `client.directoryToken`도 메모리에 두세요. 새로 읽기, 취소, 권한 회수, 실시간 녹음 전환이나 삭제 뒤 `identical(old, client.directoryToken)`이 거짓이면 목록을 다시 읽습니다. 토큰은 한 연결 안에서만 씁니다. 다시 연결한 뒤 원본을 선택할 때는 기기와 카드, 녹음 판본 및 내용이 포함된 `LxFile.key`를 대조하세요. 이름과 크기만으로 이전 화면의 삭제 결정을 재사용하지 마세요.

네이티브 Dart VM을 사용합니다. 먼저 [오프라인 예제](../dart/bin/first_record.dart)로 목록을 읽고 임시 파일에 저장한 뒤 표본 수를 검증합니다.

```sh
cd dart
dart pub get
dart run bin/first_record.dart
cd ..
```

자체 앱의 `pubspec.yaml`에는 SDK의 `dart` 폴더를 `lx_device`의 로컬 경로로 지정합니다. 다음은 이미 구독한 BLE 연결을 여는 함수입니다. `indications`에는 TX 조각만 들어가고 `send`는 RX에 쓴 결과가 확인될 때 완료해야 합니다. `identity`는 이 기기를 위해 만든 폰 인증 정보입니다.

```dart
import 'dart:typed_data';
import 'package:lx_device/lx_device.dart';

Future<LxClient> connect({
  required Stream<List<int>> indications,
  required Future<void> Function(Uint8List) send,
  required List<int> bootstrap,
  required int mtu,
  required LxIdentity identity,
  String? knownFingerprint,
  ComparePins? confirmNewPair,
}) async {
  final channel = await LxTls.connect(
    input: indications,
    send: send,
    fragment: LxGatt.fragment(bootstrap, mtu: mtu),
    identity: identity,
    pinned: knownFingerprint,
    compare: confirmNewPair,
  );
  return LxClient.open(channel);
}
```

- 처음에는 `confirmNewPair`만 넘깁니다. 두 지문을 구분해 끝까지 표시하고 사용자가 비교한 결과를 반환합니다. 기기의 승인과 `open` 성공 후 등록을 확정합니다. 다시 연결할 때는 이전 `identity`와 `knownFingerprint`를 씁니다.
- `client.profile.files`와 `count`를 확인한 뒤 필요한 페이지만 가져옵니다. 재생할 수 있는 음성은 형식 1과 2입니다. 진행량은 `LxDownload.receive`의 `progress`에서 갱신하고, 완료 판정은 반환값과 검증 결과를 사용합니다.
- 인증서가 바뀌면 자동 등록하지 않습니다. 모든 종료 경로에서 `await client.close()`로 닫고 BLE 구독·네트워크·임시 자원도 해제합니다. 저장을 확인한 사용자의 자료는 별도로 보존합니다.
- [Python 수신기와 Linux 제공자](FIELD.md#pc)는 Dart와 독립적으로 첫 연결을 대조하는 예제입니다. 실제 앱의 전체 기능을 구현할 때는 각 행의 명령과 거절 조건을 따로 검증하세요.

<a id="download"></a>
### 목록에서 고른 녹음 한 건 받기

첫 예제는 블루투스만 씁니다. 아래 함수에 연결, 사용자가 고른 목록 항목과 앱 전용 임시 폴더를 넘깁니다. 기기와 앱이 모두 Wi-Fi 전송을 지원하고 사용자가 허용한 경우에만 `network`를 함께 넘깁니다.

```dart
import 'dart:io';
import 'package:lx_device/lx_device.dart';

Future<LxDownload> receiveOriginal(
  LxClient client, LxFile listed, Directory scratch, {LxNetwork? network}
) async {
  if (listed.format != 1 && listed.format != 2) {
    throw const FormatException('Expected Ogg Opus or WAV');
  }
  final download = LxDownload(scratch, listed);
  await download.receive(client, bulk: network == null ? null : LxBulk(network));
  return download;
}
```

1. `LxDownload`가 원본을 선택하고 목록의 판본과 대조합니다. 이어 받을 때도 이 절차를 거칩니다. 수신이 끝나면 파일의 SHA-256과 음성 형식을 검사합니다. 성공한 뒤 `download.file`을 앱에 보관하고, 저장이 끝난 뒤에만 `download.discard()`를 호출하세요.
2. 사용자가 Wi-Fi 연결을 취소하면 기기가 카드를 닫을 수 있습니다. 다시 받기로 했을 때 `await client.refresh()` 후 목록에서 **같은 `key`**를 찾습니다. 이름이나 목록 순번만 보고 이어 받지 마세요.
3. 직접 바이트를 처리할 때는 `await client.info(listed.index)`로 파일을 선택합니다. 반환한 항목의 `key`와 `listed.key`가 같을 때만 `LxBulk.receive`로 넘깁니다. `finally`에서 `await client.closeFile()`로 닫습니다. 이 경로에서는 호출자가 전체 길이와 SHA-256을 직접 대조합니다.

**Wi-Fi 창이 뜨지 않고 `stale`이 뜨면** 마지막으로 목록을 읽은 뒤 파일을 선택했는지 확인하세요. 목록을 다시 읽거나 전송을 취소하면 선택이 풀립니다. `client.isSelected(file)`로 이 연결의 선택 상태를 확인할 수 있습니다. 매체나 판본이 실제로 달라진 경우에는 중단하고 사용자에게 다시 고르도록 안내합니다.

## 선택 기능인 서명 업데이트

두 실행 영역을 모두 교체할 수 있고 부트로더가 시험판 실패 시 복귀할 수 있을 때만 [서명 업데이트](RELEASE.md)를 연결합니다. 순정판을 지켜야 하는 기기는 USB 경로를 유지하세요. [메모리에서 동작하는 예제](../tests/installer.c)는 ESP32 없이도 승인, 중단과 부팅 확인을 시험합니다. 등록 및 녹음 영역은 설치 영역과 분리합니다. 앱과 기기 양쪽에서 발행자와 대상 기판을 독립적으로 확인하고, 해당 기기의 물리적 승인과 폰의 권한이 모두 있어야 합니다.
