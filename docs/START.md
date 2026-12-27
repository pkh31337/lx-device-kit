# 컴퓨터에서 녹음기와 폰을 함께 시험하기

실제 기기 없이 파일이 잘 전달되는지 확인해 볼 수 있습니다. 컴퓨터에서 프로그램 두 개를 실행합니다. 하나는 녹음기처럼 시험음을 보내고 다른 하나는 폰처럼 받습니다. 이 과정은 마이크를 켜지 않습니다.

**Windows를 쓰시나요?** [Windows에서 시작하기](#windows)에서 먼저 준비한 뒤 여기로 돌아오세요.

<a id="check"></a>
## 시험음 주고받기

Mac이나 Linux에서 Python 3.11 이상과 C11 컴파일러를 준비합니다. Windows에서는 아래 명령을 Ubuntu 창에 입력합니다. 압축을 푼 뒤 `kit.py`가 보이는 폴더에서 다음 명령을 한 줄씩 실행하세요. 마지막 두 줄은 내 프로젝트를 만들어 이름까지 확인하는 과정입니다. 같은 이름의 폴더가 이미 있다면 두 줄 모두 새 폴더 이름으로 바꾸세요.

```sh
python3 kit.py doctor
python3 kit.py sample
python3 kit.py check
python3 kit.py new ../my-recorder --name "첫 녹음기"
python3 kit.py test-project ../my-recorder
```

![도구, 시험음과 최종 결과](art/terminal-ko.svg)

`LX Device Kit checks passed` 뒤에 새 이름이 보이면 성공입니다. 자동 시험에서는 소리가 나지 않습니다.


[한국어 첫 화면](../README.md) · [English](START.en.md) · [실물 보드](ESP32.md) · [문제 해결](#help)

**어디까지 해 보고 싶으세요?** 파일을 주고받는 원리가 궁금하다면 컴퓨터 한 대면 충분합니다. 폰의 기록 탭에서 직접 재생하려면 아래의 Mac 실습을 고르세요. 버튼이나 마이크를 달아 보고 싶을 때 [보드 실습](ESP32.md)을 시작하면 됩니다. Mac을 블루투스 녹음기로 쓰는 예제는 Windows에서는 건너뛰세요.

<a id="windows"></a>
## Windows에서 시작하기

**지금 들어 보기**　GitHub의 [첫 화면](../README.md)에서 **그림 설명서 내려받기**를 누르고, 받은 HTML 파일을 브라우저로 여세요. 첫 장의 ‘어디서 시작할까요?’ 표 아래에서 ▶를 누르면 10초 시험음이 나옵니다. 보드도 개발 도구도 필요 없습니다.

<a id="wsl"></a>
**직접 만들어 보기**　Windows 안에서 Linux를 실행하는 기능이 **WSL 2**입니다. 실습에서는 여기에 Ubuntu라는 운영체제를 설치합니다. Windows 11 기준이며 실제 Windows PC와 보드의 연결은 아직 확인 전입니다.

| 열어 둘 창 | 여기서 할 일 |
| --- | --- |
| Windows의 **PowerShell** | Ubuntu 설치, 나중에 보드 USB 연결 |
| 시작 메뉴의 **Ubuntu** | 파일 검사, 프로그램 만들기, 보드와 통신 |

### 1. PowerShell에서 Ubuntu 준비하기

이미 Ubuntu가 있다면 `wsl -l -v`로 **VERSION**이 **2**인지 확인하세요. Ubuntu에서 `python3 --version`이 3.11 이상이면 바로 2번으로 가세요. 처음이라면 열어 둔 작업을 저장하고 PowerShell을 **관리자 권한으로 실행**하세요.

```powershell
wsl --list --online
```

목록에 `Ubuntu-24.04`가 있으면 다음 명령을 실행하세요. 다른 이름이 보이거나 버전이 1이라면 [Microsoft 설치 안내](https://learn.microsoft.com/ko-kr/windows/wsl/install)를 확인하세요.

```powershell
wsl --install -d Ubuntu-24.04
```

재시작 안내가 나오면 저장 후 다시 시작하세요. 시작 메뉴에서 **Ubuntu 24.04**를 열어 사용자 이름과 암호를 정합니다. 암호를 입력할 때 글자가 보이지 않아도 정상입니다. PowerShell에서 `wsl -l -v`로 **2**를 확인하세요.

### 2. Ubuntu에서 검사 도구와 폴더 준비하기

```sh
sudo apt-get update
sudo apt-get install build-essential python3 git
python3 --version
cd ~
explorer.exe .
```

열린 탐색기는 Ubuntu의 홈 폴더입니다. [첫 화면](../README.md)의 **소스 ZIP**을 Windows에서 풀고, `kit.py`가 들어 있는 폴더를 이곳에 `lx-kit`이라는 이름으로 복사하세요. 이미 같은 버전이 있으면 그대로 씁니다. 다른 작업이 있다면 덮어쓰지 마세요. 에이전트가 소스를 받을 예정이면 복사는 생략하세요.

### 3. Ubuntu에서 파일 위치 확인하기

```sh
cd "$HOME/lx-kit"
ls kit.py
```

`kit.py`가 보이면 [시험음 주고받기](#check)로 돌아갑니다. 파일이 없다면 폴더 안에 폴더가 한 번 더 들어갔는지 확인하세요. `LX Device Kit checks passed`가 보이면 첫 시험을 마쳤습니다. 이 검사는 소리가 나지 않습니다.

보드가 도착하면 같은 Ubuntu 창에서 [ESP32-S3 프로그램 만들기](ESP32.md#install)로 이어 가세요. [USB 연결 도구](ESP32.md#windows-usb)는 보드에 프로그램을 넣을 때 준비해도 됩니다.

## 프로젝트 안에 무엇이 들어 있나요?

[시험음 주고받기](#check)에서 만든 `my-recorder`를 열어 보세요. SDK 폴더와 나란히 있습니다. 복사해 둔 시험음으로 진행하면 사람의 목소리를 녹음할 필요가 없습니다.

| 파일 | 한 번 바꿔 볼 것 | 확인 방법 |
| --- | --- | --- |
| `device.json` | `name` 값을 `책상 위 녹음기`로 변경 | 검사 결과에 새 이름이 표시됩니다. |
| `sample.opus` | 처음에는 제공된 파일을 그대로 사용 | 원본과 받은 파일의 크기와 내용이 모두 같습니다. |
| `source.c` | `view`와 `list`에서 파일 수와 목록을 읽는 부분 찾기 | 한 건을 요청했을 때 `read_file`이 어디부터 읽는지 확인합니다. |

```sh
python3 kit.py test-project ../my-recorder
```

이름을 바꿨는데도 예전 이름이 나온다면 명령 마지막의 폴더를 확인하세요. 프로젝트를 여러 개 만들면 각 폴더에 같은 이름의 파일이 생깁니다. 파일을 여러 건 읽고 싶으면 [저장공간 예제](PORTING.md#practice)를 별도 폴더에 만드세요.

<a id="mac"></a>
## 보드 없이 폰에서 재생하려면

Mac이 블루투스 녹음기처럼 동작합니다. 읽을 수 있는 파일은 합성음 한 건입니다. 호환 앱이 설치된 폰과 블루투스를 켠 Mac을 가까이 두세요. 첫 실습과 달리 여기서는 Python 3.12와 추가 패키지가 필요합니다.

![Mac 터미널과 폰의 기기 지문과 폰 지문을 한 쌍씩 비교하는 그림](art/mac-ko.svg)

**Mac에서 처음 한 번** SDK 폴더에서 실행합니다. 패키지 설치에는 인터넷이 필요합니다. `../lx-test`는 개발 도구를 설치하는 폴더입니다. `../lx-mac-local`은 이 Mac의 등록 정보를 저장하는 폴더입니다. 둘 다 저장소와 동기화 폴더 밖에 두세요.

```sh
python3.12 -m venv ../lx-test
. ../lx-test/bin/activate
python -m pip install -r reference/python/requirements.txt
python kit.py python-port
```

마지막 명령은 컴퓨터 안에서 연결을 시험합니다. 여기까지는 폰에서 Mac을 찾을 수 없습니다. **다음 명령을 실행한 뒤** 폰으로 이동하세요.

```sh
python reference/python/macos.py --home ../lx-mac-local --recorder --pair
```

1. Mac에서 블루투스 사용을 물으면 터미널에 허용하세요. 폰에서는 90초 안에 **기기 → 기기 등록**을 엽니다. 등록된 기기가 있으면 **기기 추가**를 누르세요.
2. 목록에서 시험 기기를 고르고 **본체에서 승인하기**를 누릅니다. 여기서 본체는 Mac입니다. 화면 양쪽에서 기기 지문끼리, 폰 지문끼리 각각 64자를 끝까지 비교하세요. 틀리면 터미널에서 Ctrl+C로 중단합니다.
3. 모두 같으면 폰에서 **둘 다 일치합니다**를 누른 뒤 Mac에서 50초 안에 `YES`를 입력하고 Enter를 누릅니다. 폰에서 읽기 권한을 확인하고 **확인**을 누릅니다.
4. **기기 → 지금 쓰는 기기 → 저장공간**을 엽니다. 필요하면 **모든 파일과 트랙**을 누르세요. `badge_000000001.opus`에 해당하는 항목을 폰으로 가져옵니다. **기록**에서 10초를 끝까지 재생하세요.
5. 한 번의 연결이 끝나거나 3분이 지나면 Mac에서 예제가 종료됩니다. 다시 연결할 때는 같은 폴더로 아래 명령을 실행합니다. **다시 등록할 필요가 없습니다.**

```sh
python reference/python/macos.py --home ../lx-mac-local --recorder
```

처음 받은 파일을 다시 열어 보세요. 같은 판본을 두 번 가져와도 기존 기록 한 건이 열려야 합니다. 실습을 마칠 때에는 Ctrl+C를 누르세요. 다음번에도 같은 등록을 쓰려면 `--home`의 내용을 보관하세요.

<a id="help"></a>
## 막힌 곳에서 다시 시작하기

| 마지막으로 본 현상 | 확인할 것 |
| --- | --- |
| `kit.py`를 찾지 못함 | `pwd`와 `ls`로 현재 위치를 확인하세요. `kit.py`와 `protocol`이 함께 있는 폴더에서 시작합니다. |
| Python 버전이 낮음 | `python3 --version`을 확인하세요. 일부 Mac의 기본 Python은 3.9입니다. 3.12를 설치했다면 `python3.12 kit.py doctor`로 실행합니다. |
| `cc`를 찾지 못함 | Mac은 `xcode-select --install`로 명령줄 도구를 설치합니다. Linux는 배포판의 C 개발 도구를 설치한 뒤 `cc --version`을 확인하세요. |
| `No module named 'OpenSSL'` | 위에서 만든 가상 환경을 다시 켜고 같은 터미널에서 `python -m pip install -r reference/python/requirements.txt`를 실행하세요. |
| 폰에서 기기가 안 보임 | Mac 예제가 끝나지 않았는지 확인합니다. 폰의 블루투스 권한을 확인하고 **다시 찾기**를 누릅니다. |
| 승인 시간이 지남 | 지난 요청을 닫고 처음부터 두 값을 대조하세요. 등록이 이미 끝났다면 `--pair`를 빼고 실행합니다. |
| 파일은 보이는데 저장할 수 없음 | 읽기 전용 예제에서는 정상입니다. 전송 방향과 권한을 확인하세요. 파일을 보내려면 기기에서 사본 저장 기능을 구현해야 합니다. |

<a id="agent"></a>
## 코딩 도구와 함께 실습하기

저장소를 연 뒤 아래처럼 요청해 보세요. 기판을 정했다면 제품명, 판본, 마이크 종류와 저장매체도 알려 주세요.

> AGENTS.md와 docs/PORTING.md를 먼저 읽어 주세요. 새 폴더에 읽기 전용 녹음기 예제를 만들고 제공된 10초 파일 한 건을 보내 주세요. 받은 파일의 길이와 해시를 비교하고, 두 번 가져와도 원본이 바뀌지 않는지 확인해 주세요. 기판 설치나 실제 녹음은 하지 마세요. 컴퓨터에서 확인한 항목과 실물에서 확인할 항목을 나눠 알려 주세요.

그다음에는 [직접 만든 기기에 기능을 한 가지씩 추가](RECORDER.md)해 보세요.
