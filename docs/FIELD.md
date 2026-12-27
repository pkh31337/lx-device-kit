# 고급 실습과 다른 보드 구성

**[대화를 길게 녹음하고 실시간으로 받아쓰려면 →](LIVE.md#esp)**　아래 3초 녹음은 배선과 연결을 확인할 때 씁니다.

**내 목소리로 시험하려면** [보드 선택](BOARDS.md#cost) 후 [키 발급과 녹음 분석](AI.md#imported)을 따라 하세요. 아래 합성음은 통신 점검용입니다.

처음 만드는 분은 [ESP32-S3와 INMP441 실습](ESP32.md)을 따라가세요. 이 장은 마이크가 없는 보드, 별도 PDM 마이크와 컴퓨터 수신기를 위한 보충 설명입니다. 아래 PDM 배선은 INMP441에 사용할 수 없습니다.


[English](FIELD.en.md) · [시작으로](../README.md) · [통신 순서](PROTOCOL.md) · [다른 보드로 이식](PORTING.md) · [검사 기준](TESTING.md)

## 1. 보드만 준비하기

기준은 **ESP32-S3-DevKitC-1 v1.1, N16R8**입니다. 플래시 16 MiB, 옥탈 PSRAM 8 MiB 보드입니다. 처음에는 데이터 케이블 하나면 됩니다. 안테나를 위로 두고 **USB-UART**라고 적힌 왼쪽 커넥터를 사용합니다. 기본 예제는 SD 카드나 마이크를 초기화하지 않습니다.

![안테나를 위로 둔 개발 보드의 앞면과 USB 위치](board.svg)

[Espressif 핀 표와 보드 버전](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html)을 확인하세요. v1.1은 RGB 표시등이 GPIO38에 있습니다. 버전, 메모리나 핀 구성이 다르면 [보드 어댑터](PORTING.md)를 먼저 바꾸세요. 특히 배터리·모터·다른 주변 장치가 연결된 완제품에 아래 플래시 구성을 사용하면 안 됩니다.

[ESP-IDF v5.5.6](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/get-started/index.html)을 준비합니다. SDK 루트에서 Python 3.11 이상인 활성 IDF 환경으로 실행하세요. 빌드 경로에는 공백을 피하고 매번 새 폴더를 지정합니다.

```sh
idf.py --version
python kit.py check
python kit.py build --mode basic --out ../out-basic
```

**IDF를 켠 뒤 Python 버전 경고가 뜬다면**　IDF 터미널에서 `python --version`을 확인하세요. 3.11보다 낮으면 다음처럼 새 터미널에서 키트용 Python 경로를 먼저 저장합니다. IDF 설치 경로를 `IDF_PATH`에 지정한 Mac 또는 Linux의 예입니다. IDF 도구는 자체 환경에서 계속 실행됩니다. 이후 명령에서도 `python kit.py` 대신 `"$KIT_PYTHON" kit.py`를 사용합니다.

```sh
KIT_PYTHON="$(python3 -c 'import sys; assert sys.version_info >= (3,11); print(sys.executable)')"
. "$IDF_PATH/export.sh"
"$KIT_PYTHON" kit.py doctor
"$KIT_PYTHON" kit.py check
"$KIT_PYTHON" kit.py build --mode basic --out ../out-basic-retry
```

마지막에 `Checked basic`과 크기·SHA-256이 표시됩니다. 빌드 도구는 설치를 수행하지 않습니다. 파티션, 대상 칩, 프로젝트·버전, 필수·금지 기능과 이미지 자체를 [검사](../scripts/board_check.py)합니다.

### 빈 개발 보드에 설치하기

이 단계는 부트로더와 파티션 표까지 씁니다. **원본을 보관해야 하는 기기에서는 중단하세요.** 설치할 보드 외의 시리얼 장치를 분리하고 실제 장치 경로를 확인합니다. 잠금·보호 설정을 바꾸거나 플래시 전체를 지울 필요는 없습니다. IDF 환경에서 아래 `PORT` 값만 자신의 경로로 바꿉니다.

```sh
PORT=/dev/your-development-board
(cd ../out-basic && python -m esptool --chip esp32s3 -p "$PORT" -b 460800 write_flash "@flash_args")
python -m serial.tools.miniterm "$PORT" 115200
```

터미널에서 `status`와 Enter를 누릅니다. `LX Device Kit mode=0 caps=1 controllers=0 serving=0`이면 첫 등록 준비가 됐습니다. `help`는 지원하는 명령만 표시합니다. miniterm은 Ctrl+]로 닫습니다. 시리얼 포트를 다시 열면 보드가 재시작될 수 있습니다.

<a id="phone"></a>
## 2. 폰으로 첫 파일 받기

폰에서 λx 1.23.0의 **기기** 탭을 여세요. 둘러보는 중이라면 먼저 둘러보기를 끝냅니다. 이 안내는 기본 예제가 실행 중인 보드를 기준으로 합니다. 앱을 아직 설치할 수 없다면 [컴퓨터에서 받기](#pc)로 이동하세요. Mac을 녹음기로 쓰는 경우에는 [Mac 실습](START.md#mac)을 따르세요. 승인 명령이 다릅니다.

![기기 추가, 지문 확인, 권한 확인과 가져오기 화면을 간략하게 그린 예시](art/pair-ko.svg)

1. **보드에서** 터미널에 `pair`를 입력하세요. 120초 동안 새 폰을 받을 수 있습니다. 이미 등록한 폰이라면 이 단계는 건너뜁니다.
2. **폰에서** 처음이면 **기기 등록**, 이미 다른 기기를 쓰고 있으면 **기기 추가**를 누릅니다. 자동으로 검색합니다. `LX · …`로 보이는 항목을 선택하고 **본체에서 승인하기**를 누르세요. 뒤에 붙은 글자는 검색을 돕는 표시라서 폰마다 다를 수 있습니다. 여러 보드가 있다면 시험할 한 대만 등록 대기로 두세요.
3. **보드에서** `pins`를 입력합니다. 보드의 `device`는 폰 화면의 기기 지문과, `phone`은 폰 지문과 비교하세요. 두 줄 모두 각각 **64자리 전체**가 일치해야 합니다. 한 글자라도 다르거나 모르는 요청이면 `reject`를 입력하고 중단하세요. 지문이 담긴 화면이나 로그는 공유하지 마세요.
4. **폰에서** **둘 다 일치합니다**를 누릅니다. 보드에서 `status`가 모드 3을 표시하면 `match`를 입력합니다. 지문 확인 시간은 최대 60초입니다. 등록 대기가 먼저 끝났다면 지난 요청은 닫고 1번부터 다시 시작하세요.
5. **기기 연결**에서 사용할 기능을 확인하고 **확인**을 누르세요. 기본 예제는 읽기만 제공합니다. 다른 기기에서 실시간 수신을 허용하면 앱 설정에 따라 소리가 AI 서비스로 전송될 수 있습니다. **세부 설정**에서 허용할 기능을 고를 수 있습니다. **현재 기기 유지**를 선택했다면 새 기기를 쓸 때 **등록한 다른 기기**에서 카드를 눌러 전환하세요.
6. **기기** 탭에서 지금 쓰는 기기 카드를 누르고 **저장공간**을 엽니다. 파일 목록이 바로 열리면 그곳에서 시작하세요. **모든 파일과 트랙**이 보이면 눌러 `Sample 01`을 찾습니다. **폰으로 가져오기**를 누른 뒤 **기록 열기** 또는 **기록** 탭에서 재생합니다. 20,935바이트, 16 kHz 모노, 재생 시간 10초입니다.

**같은 파일을 한 번 더 받아 보세요.** 보드와 폰을 다시 연결하고 같은 파일을 엽니다. 기존 기록 한 건이 열려야 합니다. 연결이 안 되면 보드의 `status`와 폰의 **연결 관리**부터 확인하세요. 저장한 주소가 달라져도 지문이 다르면 승인하지 마세요.

**시험을 마쳤을 때** 다음에도 쓸 기기라면 등록을 그대로 두세요. 일회성 실습이라면 해당 보드에 연결한 채 양쪽에서 등록을 해제합니다. 폰에서만 지우면 보드에는 그 폰의 권한이 남습니다. 폰을 잃어버린 경우 보드의 `controllers`에서 해당 폰을 확인하고 `forget` 뒤에 공백과 그 폰의 지문 64자리를 입력합니다. 다른 폰을 고르지 않도록 주의하세요.

### 언어별 메뉴 찾기

| 할 일 | 한국어 | English |
| --- | --- | --- |
| 처음 등록 | 기기 등록 | Add device |
| 등록한 기기가 있을 때 | 기기 추가 | Add device |
| 검색을 마친 뒤 다시 검색 | 다시 찾기 | Scan again |
| 직접 승인 | 본체에서 승인하기 | Confirm on device |
| 두 지문 확인 | 둘 다 일치합니다 | Both match |
| 사용 범위 확인 | 세부 설정 | Details |
| 연결 확정 | 확인 | Confirm |
| 파일 보기 | 저장공간 | Storage |
| 트랙 선택 | 모든 파일과 트랙 | All files and tracks |
| 선택한 파일 받기 | 폰으로 가져오기 | Import |
| 재생할 기록 열기 | 기록 열기 | Open record |
| 기기 전환 | 등록한 다른 기기 | Other paired devices |
| 권한 보기 | 연결된 폰과 권한 | Phone access |
| 연결 문제 해결 | 연결 관리 | Manage connection |
| 양쪽 등록 정리 | 양쪽에서 등록 해제 | Unpair on both sides |
| 이 폰의 등록만 정리 | 이 폰에서 지우기 | Forget on this phone |

### 보드 터미널의 상태 번호

| 모드 | 의미 | 다음 동작 |
| --- | --- | --- |
| 0 | 대기 | 등록한 상대가 연결하거나 `pair`로 새 등록을 시작합니다. |
| 1 | 등록 가능 | 앱에서 검색합니다. |
| 2 | 지문 표시 | `pins`와 앱을 대조합니다. |
| 3 | 앱 확인 완료 | 기기에서도 `match` 또는 `reject`를 입력합니다. |
| 4 | 연결 | 파일을 읽고 사용자가 허용한 기능을 확인합니다. |
| 5 | 잠금 | 원인을 확인합니다. 실패한 저장소나 등록을 자동으로 지우지 않습니다. |

## 3. 용도별로 빌드하기

아래 예제는 하나씩 골라 별도 폴더에서 빌드합니다. `--mode`만 바꾸고 이미 설치한 폴더를 재사용하면 잘못된 보드 설정을 쓸 수 있습니다. 기본 구성에서 예제를 바꿔도 이미 허용한 권한은 자동으로 늘어나지 않습니다. 새 권한이 필요하면 전용 시험 보드에서만 해당 시험 등록을 양쪽에서 해제하고 다시 등록하세요.

```sh
python kit.py build --mode button --out ../out-button
python kit.py build --mode live --out ../out-live
python kit.py build --mode pdm --out ../out-pdm
python kit.py build --mode usb --out ../out-usb
python kit.py build --project ../my-recorder --out ../out-provider
```

- **live**는 기본 파일과 합성 실시간 음성을 제공합니다. 연결 후 기기에서 `tone`을 입력하고 30초 안에 앱에서 실시간 수신을 시작하세요. 한 번에 500개 패킷만 보냅니다. 다음 요청에는 다시 허용해야 합니다.
- **usb**는 UART 대신 오른쪽 네이티브 USB Serial/JTAG를 콘솔로 씁니다. 합성음 실험만 허용합니다. 등록과 기기 키를 RAM에만 두므로 `pause` 후 `start` 또는 재부팅하면 앱에서도 이전 등록을 정리하고 다시 등록해야 합니다. GPIO·SD·NVS에 의존하지 않습니다. 이 모드라도 설치 명령은 플래시에 씁니다.
- **project**는 [내 폴더](../README.md)의 `source.c`와 `sample.opus`로 읽기 전용 파일 한 건을 제공합니다. 기본 또는 버튼 구성과 함께 사용합니다.

<a id="button"></a>
## 4. 버튼을 추가하기

전원을 빼고 평소에는 연결되지 않는 순간 누름 버튼의 두 다리를 빵판 e2와 e4에 꽂습니다. J1-6(GPIO6)을 a2, J1-22(GND)를 a4에 연결합니다. 4핀 스위치는 평소에 연결된 두 다리를 한 쌍으로 잘못 고르기 쉽습니다. 누를 때에만 두 줄이 연결되는지 확인하세요. 내부 풀업을 씁니다.

![GPIO6과 GND를 잇는 버튼, 선택 PDM 마이크 네 선의 위치](wiring.svg)

`button` 빌드를 실행하고 버튼을 한 번 눌렀다 떼면 등록 대기가 열립니다. 버튼을 계속 누른 상태에서는 반복해서 열리지 않습니다. 지문은 터미널에서 확인합니다.

<a id="pdm"></a>
## 5. PDM 마이크로 녹음하기

주변 사람에게 시험을 알리고 동의를 받은 환경에서 진행하세요. `pdm` 빌드를 사용합니다. [마이크 4346](https://www.adafruit.com/product/4346), [케이블 4209](https://www.adafruit.com/product/4209)와 위 버튼을 준비합니다. 전원을 분리합니다. 선의 색보다 [신호 이름](https://learn.adafruit.com/adafruit-pdm-microphone-breakout/pinouts)을 확인합니다. 3.3 V로 공급하며 이 예제는 왼쪽 채널입니다.

| 보드 | 빵판 | 마이크 |
| --- | --- | --- |
| J1-1 · 3V3 | a8 ↔ e8 | 3V |
| J3-1 · G | a10 ↔ e10 | GND |
| J1-5 · GPIO5 | a12 ↔ e12 | DAT |
| J1-4 · GPIO4 | a14 ↔ e14 | CLK |

1. 호환 앱 하나를 등록하고 연결을 끊습니다. 시험용 보드에 등록된 폰은 한 대여야 합니다. 다른 사용자의 등록이 있는 보드라면 이 실습을 멈추세요. USB는 유지합니다.
2. `meter`를 입력하고 **빨간 표시등을 확인한 뒤** 버튼을 3초간 누릅니다. 표시가 없으면 멈추세요. 터미널에 레벨이 나오고 저장한 음성은 없어야 합니다.
3. `capture`로 같은 절차를 반복합니다. 동작 중 손을 떼면 중단됩니다. 성공하면 16 kHz 모노 WAV 96,044바이트가 임시 메모리에 생깁니다. 바로 전송하지 않으려면 `clear`로 지웁니다.
4. 5분 안에 같은 앱으로 다시 연결해 `Button test`를 가져옵니다. 최초로 데이터를 읽은 뒤 파일을 닫거나 연결이 끊기면 기기의 임시 사본이 사라집니다. 도중에 중단했다면 다시 동의를 받고 새로 녹음합니다.

<a id="pc"></a>
## 6. 전용 앱 없이 컴퓨터에서 받기

먼저 컴퓨터에서 기본 합성음 예제를 써 보세요. 이 수신기는 표준 시험 파일 한 건을 메모리에서 대조합니다. 사용자의 녹음이나 다른 시험음은 받지 않습니다. 아래 명령은 SDK 최상위 폴더에서 시작합니다. ESP-IDF 환경과 별도 터미널을 사용하세요.

```sh
python3.12 -m venv ../lx-port
. ../lx-port/bin/activate
python -m pip install -r reference/python/requirements.txt
python reference/python/reader.py --home ../lx-reader-local --pair
```

1. 보드에서 `pair`를 먼저 실행합니다. 컴퓨터에 블루투스 권한을 허용하고 검색 결과에서 시험 보드의 번호를 고릅니다. 가까운 순서나 이름만으로는 등록을 승인하지 않습니다.
2. 컴퓨터의 `BOARD`와 `PHONE`을 보드에서 `pins`로 확인합니다. 두 줄 **각각** 64자리가 모두 같을 때 컴퓨터에서 `YES`를 입력한 뒤 보드에서 `match`를 입력하세요.
3. `Received` 옆의 수가 늘어나고 `verified 20935 sample bytes`가 나오면 성공입니다. 시간은 파일을 확인하는 데 걸린 값입니다. 검색과 최초 등록은 제외합니다.
4. 다음 두 명령으로 다시 연결한 뒤 시험 등록을 해제합니다. 두 번째는 기기와 컴퓨터 양쪽에서 해제하므로 `REVOKE`를 입력해 확인합니다.

```sh
python reference/python/reader.py --home ../lx-reader-local
python reference/python/reader.py --home ../lx-reader-local --revoke
```

`--home`은 실행 계정만 읽고 쓸 수 있는 로컬 폴더입니다. 예제는 개인 키를 권한이 제한된 파일에 저장하며 상대 하나만 기억합니다. 동기화 폴더나 저장소 안에 두지 마세요. 기기를 잃어버린 경우 `--forget`은 컴퓨터 쪽만 정리합니다. 자세한 내용은 [등록과 해제](PAIRING.md)를 보세요.

<a id="linux"></a>
## 7. Linux 컴퓨터를 예제 기기로 쓰기

BlueZ에 연결된 별도 BLE 어댑터가 로컬 GATT 서비스와 광고를 지원해야 합니다. 여기서는 켜져 있는 시험용 어댑터가 `hci1`이라고 가정합니다. 업무에 사용하는 어댑터의 설정을 변경하지 마세요. 위의 Python 환경에서 실행합니다.

```sh
python reference/python/bluez.py --adapter hci1 --home ../lx-board-local --pair
```

- 다른 기기의 앱이나 위 수신기를 연결합니다. 기기와 수신기의 `--home`은 분리합니다. 합성음 한 건만 제공합니다.
- 등록 시작은 90초 안에 합니다. 기기와 수신기 양쪽에서 두 지문 전체를 확인합니다. 수신기에서 먼저 승인하고 Linux 터미널의 질문에 50초 안에 `YES`를 입력합니다.
- 한 번의 연결이 끝나면 프로그램이 종료됩니다. 다시 연결할 때 같은 터미널에서 `--pair`만 빼고 실행합니다. `Ctrl+C`로 중지할 수도 있습니다.
- BlueZ D-Bus 동작은 모의 시험으로 확인했습니다. 실제 Linux에서 사용할 때는 광고·구독·쓰기 응답·indication 확인·끊김을 [시험표](TESTING.md)에 따라 따로 확인하세요.

<a id="mac"></a>
### Mac을 읽기 전용 기기로 쓰기

Mac과 폰을 준비합니다. [앞에서 설치한 Python 환경](#pc)에서 다음 명령을 실행하세요. 이 예제에서는 Mac이 기기 역할을 하고 폰이 기기를 찾습니다. 별도 보드나 SD 카드는 필요 없습니다. 첫 실행 때 macOS에서 블루투스 사용을 물으면 해당 터미널 앱에 허용합니다.

```sh
python reference/python/macos.py --home ../lx-mac-local --recorder --pair
```

1. 기기 등록을 지원하는 폰 앱에서 주변 기기를 찾습니다. 90초 안에 연결을 시작합니다. 목록의 이름은 연결할 기기를 찾을 때만 씁니다.
2. 터미널과 폰에 표시되는 기기 지문과 폰 지문 두 개를 끝까지 대조합니다. 일치할 때만 폰에서 승인하고 터미널에 50초 안에 `YES`를 입력합니다. 중단하려면 `Ctrl+C`를 누릅니다.
3. 상태와 원본 읽기 권한을 확인합니다. 녹음기 형식의 원본 한 건이 보입니다. 파일 이름은 `badge_000000001.opus`입니다. 폰으로 가져와 10초 합성음을 재생하세요. 용량은 예제 파일 한 건의 크기입니다. 이 예제는 사용자의 파일을 열거나 마이크를 켜지 않습니다.
4. 한 번의 연결이 끝나거나 3분이 지나면 예제가 종료됩니다. 폰 앱이 기기를 다시 연결할 때는 같은 폴더에서 아래 명령을 사용합니다. 새로 등록할 필요가 없습니다.

```sh
python reference/python/macos.py --home ../lx-mac-local --recorder
```

- `--recorder`를 생략하면 상태와 기기 정보가 없는 최소 파일 예제로 실행합니다. [Linux 예제](#linux)도 같은 옵션을 지원합니다. 재연결 때는 처음 선택한 구성을 유지하세요.
- `--home`은 이 예제에만 쓰는 비공개 폴더입니다. 배포할 코드 바깥에 두고 다른 기기로 복사하지 마세요. 등록은 폰에서 해제합니다. 이전 폰을 사용할 수 없다면 같은 터미널에서 `--pair` 대신 `--forget`으로 실행한 뒤 삭제할 대상을 확인하세요.
- 전송 중 다른 폰이 구독해도 해당 폰으로는 전송하지 않습니다. 승인된 한 연결만 사용하고 전송 대기열이 가득 차면 운영체제가 다시 쓸 수 있다고 알릴 때까지 기다립니다. [Core Bluetooth 주변 기기 구현 안내](https://developer.apple.com/library/archive/documentation/NetworkingInternetWeb/Conceptual/CoreBluetooth_concepts/PerformingCommonPeripheralRoleTasks/PerformingCommonPeripheralRoleTasks.html)에서 요청 응답과 전송 대기열을 확인할 수 있습니다.

<a id="arduino"></a>
## 8. Arduino의 setup과 loop 사용하기

[Arduino-ESP32 3.3.7](https://github.com/espressif/arduino-esp32/releases/tag/3.3.7)을 [ESP-IDF 컴포넌트](https://docs.espressif.com/projects/arduino-esp32/en/latest/esp-idf_component.html)로 빌드합니다. ESP-IDF 5.5.6 환경에서 시작합니다. SDK와 나란히 `arduino`라는 폴더에 해당 버전의 소스를 두세요.

```sh
git clone --branch 3.3.7 --depth 1 https://github.com/espressif/arduino-esp32.git ../arduino
git -C ../arduino rev-parse HEAD
python kit.py build --arduino ../arduino --mode inmp441 --out ../out-arduino
```

대조한 리비전은 `c94a9a59dfc294e99a0637cb39a855b8d3e472b5`입니다. [Arduino 실습](ESP32.md#arduino)에 따라 버튼으로 녹음하고 [λx로 가져와 받아쓰기](AI.md#imported)까지 확인하세요. `--mode inmp441`을 생략하면 합성음만 보냅니다. [UNO R3](ARDUINO.md)는 별도 스케치를 사용합니다.

## 9. 막히면 한 단계씩 확인하기

| 보이는 현상 | 먼저 볼 곳 |
| --- | --- |
| 포트가 열리지 않음 | 데이터 케이블과 커넥터를 확인하고 이미 열린 모니터를 닫습니다. |
| `status`에 응답 없음 | 빌드한 모드의 단자와 115200 설정을 확인합니다. USB 전용 예제는 네이티브 USB를 씁니다. |
| 기기는 보이지만 확인 창이 사라짐 | 등록 시간과 기존 등록 여부를 봅니다. 오래된 등록을 지우기 전에는 양쪽 지문을 대조합니다. |
| 읽던 파일을 이어받지 못함 | 매체나 판본이 바뀌었는지 확인하고 목록을 다시 읽습니다. 임시 마이크 파일은 재시도 시 남아 있지 않을 수 있습니다. |
| Python 수신기가 파일을 거절함 | 기본 합성음용 수신기입니다. 만든 프로젝트는 `kit.py test-project`로 확인합니다. |
| 전원이나 카드에 문제가 있음 | 기록을 멈추고 기존 파일을 보존합니다. 이 예제에는 저장매체 포맷이나 전체 지우기 단계가 없습니다. |
