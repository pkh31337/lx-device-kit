# LX Device Kit

[English](README.en.md) · [준비물](docs/ESP32.md#parts) · [만들기](#make) · [앱 화면](#app) · [도움말](docs/ESP32.md#help)

**내 손으로 만드는 3초 녹음기** · 버튼을 누르고 “하나, 둘, 셋”이라고 말한 뒤 λx 앱에서 들어 보세요.

<a id="agent"></a>
<details>
<summary><strong>Claude Code · Codex 프롬프트 열기</strong></summary>

아래 상자를 통째로 복사해 새 대화에 붙여 넣으세요. 부품이 없어도 컴퓨터에서 설치 파일을 만들 수 있습니다. 보드 연결과 배선, 등록 확인, 버튼 누르기는 직접 합니다.

```text
ESP32-S3-DevKitC-1 v1.1 N16R8과 INMP441로 버튼 녹음기를 만들어
내 목소리 3초를 λx에서 듣고 싶어. 한국어로 한 단계씩 도와줘.
보드가 아직 없어도 컴퓨터에서 가능한 단계는 지금 직접 실행해 줘.

https://github.com/pkh31337/lx-device-kit/blob/v0.3.0/AGENTS.md
https://github.com/pkh31337/lx-device-kit/blob/v0.3.0/docs/ESP32.md
https://github.com/pkh31337/lx-device-kit/tree/v0.3.0

Windows에서는 docs/ESP32.md#native를 우선 읽어 줘. WSL 2와 Ubuntu는 설치하지 마.
1번을 마친 뒤 ESP-IDF 5.5.6 PowerShell에서 python kit.py sample을 실행하고
python kit.py build --mode inmp441 --out ../lx-build로 만든 뒤 3번으로 가 줘.
보드가 있고 소스를 바꾸지 않을 때는 docs/ESP32.md#browser도 안내해 줘.
내가 PC 자체를 폰에 연결하려는 경우에만 빌드 대신 docs/START.md#pc를 따라 줘.
설치, USB 쓰기, 블루투스 공개, 마이크와 등록 승인은 내가 직접 확인할게.

1. 마지막 링크의 공개 저장소에서 태그 v0.3.0만 새 폴더 lx-kit에 받아 줘.
   같은 이름이 있으면 다른 작업 폴더를 써 줘. 태그와 커밋을 확인하고
   위 두 문서를 내려받은 폴더에서 먼저 읽어 줘. 기존 INMP441 예제를 써 줘.
2. 운영체제와 도구를 확인해 줘. 키트용 Python 3.11 이상의 경로를 저장하고
   ESP-IDF 5.5.6을 활성화해 줘. Python 환경을 찾지 못하면
   docs/ESP32.md의 Python 문제 해결을 봐 줘. 마이크 모드는 inmp441이야.
   부족한 도구는 준비하되 시스템 변경이나 관리자 권한이 필요하면 먼저 물어봐 줘.
   lx-kit 폴더에서 아래 명령의 python3 자리에 키트용 Python을 써 줘.
   python3 kit.py doctor
   python3 kit.py check
   python3 kit.py build --mode inmp441 --out ../lx-build
   오류는 원인을 찾아 고치고 새 출력 폴더에서 재시도해 줘. 기존 파일은 보존해 줘.
3. Checked inmp441 example 문구와 lx-build 안의 lx_starter.bin,
   bootloader/bootloader.bin, partition_table/partition-table.bin, flash_args를
   확인해 줘. 폴더 위치와 파일 크기, 통과한 검사와 남은 실물 단계를 알려 줘.
4. 여기서 멈추고 보드만 USB로 연결할 수 있게 안내해 줘.
   연결 전후 포트를 비교하고 대상과 덮어쓸 내용을 알려 줘. 내가 빈 실습용
   보드라고 확인하고 설치에 동의한 뒤에만 써 줘. 설치 후 status와 help를 확인해 줘.
5. λx에서 내가 두 지문을 직접 대조하고 승인한 뒤 Sample 01을 10초간 듣도록 도와줘.
   USB를 뺀 뒤 배선 그림과 핀을 보여 줘. 내가 배선을 확인하면 meter와 capture
   순으로 안내해 줘. 빨간불이 켜질 때마다 내가 버튼을 누르고 내 목소리만 쓸게.
   5분 안에 같은 폰으로 Button test를 가져올 때까지 전원과 터미널을 유지해 줘.
6. 지문과 녹음은 외부로 보내지 마. 내가 AI를 원하면 docs/AI.md로 안내해 줘.
   API 키를 요청하거나 읽지 마. 로그인과 결제, 키 입력은 직접 할게.
```

</details>

![버튼과 마이크를 보드에 연결하고 녹음을 λx로 가져오는 모습](docs/art/cover-ko.svg)

**λx**는 AI로 녹음을 받아쓰고 요약하며 대화를 통역하는 iPhone·Android 앱입니다. **LX Device Kit**에는 블루투스로 이 앱에 녹음을 보내는 프로그램과 배선도가 들어 있습니다.

**λx 앱 설치**　[**Google Play**](https://play.google.com/store/apps/details?id=com.commonsourcelab.lambdax)　·　[**App Store**](https://apps.apple.com/app/id6842183382)

[AI 설정 안내](docs/AI.md) · 첫 녹음과 재생은 키 없이 가능합니다.

[ESP32-S3 녹음기 만들기](docs/ESP32.md)　·　[소스 ZIP](https://github.com/pkh31337/lx-device-kit/releases/download/v0.3.0/lx-device-kit-0.3.0.zip)　·　[그림 설명서 내려받기](https://github.com/pkh31337/lx-device-kit/releases/download/v0.3.0/LX-Device-Kit-Guide.html)

<a id="make"></a>
## 어디서 시작할까요?

| 지금 가진 것 | 먼저 해 볼 일 |
| --- | --- |
| 폰만 있어요 | λx에서 **기기 없이 둘러보기**를 열거나 [앱 화면](#app)을 보세요. |
| Windows PC가 있어요 | [PC를 폰에 연결](docs/START.md#pc) · [설치 없이 시험음 듣기](docs/START.md#windows) |
| Mac이나 Linux 컴퓨터가 있어요 | [Mac을 폰에 연결](docs/START.md#mac) · [Linux 실습](docs/FIELD.md#linux) |
| 보드와 USB 선이 있어요 | [브라우저로 설치](docs/ESP32.md#browser) · [설치 화면 열기](https://pkh31337.github.io/lx-device-kit/#ko) |
| 소스를 직접 바꾸고 싶어요 | [직접 빌드](docs/ESP32.md#native) · [Mac과 Linux](docs/ESP32.md#install) |

[전체 개발자 검사](docs/START.md#wsl)는 선택 사항입니다. 첫 실습에는 Ubuntu가 필요 없습니다.

### 1. 그림과 같은 부품 고르기

**보드**는 녹음 프로그램을 실행하는 작은 컴퓨터입니다. 주문할 때 ① 보드에 **v1.1 N16R8**, ② 마이크에 **INMP441** 표시가 있는지 확인하세요.

![① ESP32-S3 보드 ② 마이크 ③ 버튼 ④ 빵판 ⑤ 연결선 ⑥ 저항 ⑦ USB 데이터 케이블](docs/art/parts-ko.svg)

[부품별 구매 예시와 필요한 수량 보기](docs/ESP32.md#parts) · USB로 전원을 공급합니다. 배터리와 SD 카드는 필요 없습니다.

### 2. 마이크 없이 보드부터 켜기

**처음이라면**　[브라우저 설치](docs/ESP32.md#browser)에서 **버튼 녹음기**를 고르세요. 마이크를 연결하기 전에도 시험음을 들을 수 있습니다. 아래의 터미널 검사는 직접 빌드하는 경우에만 필요합니다.

보드에서 돌아가는 프로그램을 **펌웨어**, 컴퓨터에서 설치 파일을 만드는 과정을 **빌드**라고 합니다. [직접 빌드하기](docs/ESP32.md#install) · [에이전트에 맡기기](#agent)

![명령을 입력하는 터미널 창에서 도구를 찾고 시험 파일을 검사한 모습](docs/art/terminal-ko.svg)

명령을 입력하는 창을 **터미널**이라고 합니다. 검사 후 빌드까지 마치면 `Checked inmp441 example`이 보입니다.

![안테나를 위로 놓은 보드의 왼쪽 아래 UART 단자와 표시등 위치](docs/art/pins-ko.svg)

아래쪽 단자 두 개 중 **UART**라고 적힌 쪽에 USB 데이터 선을 꽂으세요. [설치 순서](docs/ESP32.md#install)에 따라 **빈 실습용 보드**에만 씁니다. `status`를 입력했을 때 보드가 답하면 성공입니다.

### 3. 폰에서 10초짜리 시험음 듣기

![기기 검색, 두 지문 비교, 연결 확인, Sample 01 재생 순서](docs/art/pair-ko.svg)

[폰에 보드 등록하기](docs/ESP32.md#connect)를 따라 두 화면의 **기기 지문**과 **폰 지문**을 각각 대조하세요. 지문은 연결 상대를 확인하는 64자리 코드입니다. **저장공간 → Sample 01 → 폰으로 가져오기 → 기록 열기**에서 시험음이 들리면 다음 단계로 넘어가세요.

### 4. USB를 빼고 선 연결하기

**빵판**은 선을 꽂는 것만으로 부품을 연결할 수 있는 판입니다. 왼쪽의 a8과 e8은 안에서 이어져 있습니다. 숫자가 바뀌거나 가운데 홈을 건너면 서로 떨어집니다.

![같은 줄에서 이어지는 구멍과 위아래 또는 홈 건너편의 떨어진 구멍](docs/art/rows-ko.svg)

[큰 배선도와 한 줄씩 연결하는 순서](docs/ESP32.md#wiring)를 열어 두세요. 그림 왼쪽은 보드에 인쇄된 번호, 가운데는 빵판의 구멍, 오른쪽은 버튼과 마이크입니다.

![보드에서 빵판을 거쳐 버튼과 마이크로 이어지는 선의 색과 구멍 번호](docs/art/map-ko.svg)

마이크 전원은 **3V3**에 연결하고 **5V**는 비워 두세요. 전원을 넣기 전에 줄 번호와 각 단자 이름을 한 번 더 확인하세요.

### 5. 내 목소리 3초 듣기

![meter로 소리 크기를 확인하고 capture로 녹음한 뒤 Button test를 가져오는 과정](docs/art/take-ko.svg)

[녹음 순서](docs/ESP32.md#record)에 따라 먼저 `meter`로 목소리가 들어오는지 보고, 다음에 `capture`로 녹음합니다. 매번 표시등이 빨갛게 바뀌면 버튼을 누르고, 꺼지면 놓으세요.

**USB를 꽂고 터미널을 열어 둔 채 5분 안에** 같은 폰에서 **Button test**를 가져오세요. 보드를 다시 켜면 임시 녹음이 사라집니다.

[소리가 안 들릴 때](docs/ESP32.md#help) · [확인한 범위](CHANGELOG.md)

> 컴퓨터에서 예제를 빌드하고 시험했습니다. 위 부품을 조립해 폰으로 가져오는 전체 과정은 실물 확인이 남아 있습니다. 앱 화면은 λx 1.23.0 기준입니다.

<a id="app"></a>
## λx에서 녹음을 어떻게 활용하나요?

**“견적서를 언제까지 보내기로 했지?”** 긴 상담을 예로 들어 볼게요. **텍스트**에서 문장을 누르면 그 부분이 재생됩니다. **요약**에서 약속한 조건을 확인하고 **문서**에서 상담 확인서를 만들 수 있습니다.

<table>
<thead><tr>
  <th width="33.33%" align="center">다시 듣기</th>
  <th width="33.33%" align="center">결정 사항</th>
  <th width="33.33%" align="center">확인서 만들기</th>
</tr></thead>
<tbody><tr>
  <td><img src="docs/screens/transcript-ko.png" alt="화자와 시간이 표시된 받아쓰기" width="100%"></td>
  <td><img src="docs/screens/summary-ko.png" alt="수량과 결제 조건을 정리한 회의 요약" width="100%"></td>
  <td><img src="docs/screens/minutes-ko.png" alt="같은 대화로 만든 상담 확인서" width="100%"></td>
</tr></tbody>
</table>

**다른 언어로 대화할 때**는 폰 마이크로 **대화 통역**을 켜 보세요. 번역을 상대에게 크게 보여 주거나 **조언**에서 다음에 물어볼 내용을 확인할 수 있습니다.

<table>
<thead><tr>
  <th width="33.33%" align="center">원문과 번역</th>
  <th width="33.33%" align="center">큰 글씨 번역</th>
  <th width="33.33%" align="center">다음 질문</th>
</tr></thead>
<tbody><tr>
  <td><img src="docs/screens/interpret-ko.png" alt="한국어와 영어로 주고받는 대화" width="100%"></td>
  <td><img src="docs/screens/partner-ko.png" alt="상대방이 읽기 편한 큰 글씨 번역" width="100%"></td>
  <td><img src="docs/screens/coach-ko.png" alt="결제 조건을 먼저 확인하라는 AI 조언" width="100%"></td>
</tr></tbody>
</table>

위 화면은 앱의 시연 예시입니다. 실시간 통역에는 폰 마이크나 실시간 전송을 지원하는 기기가 필요합니다. 이번 실습에서는 녹음을 마친 뒤 파일을 가져옵니다.

### AI를 쓰려면 키가 필요한가요?

- **녹음·재생과 폰 안에서 지원하는 AI 기능**은 키 없이 쓸 수 있습니다.
- **OpenAI를 선택하면** 본인이 발급한 API 키를 λx에 직접 입력합니다(BYOK). ChatGPT 구독과 API 요금은 별도입니다. [키 만들기부터 앱에서 시험하기까지](docs/AI.md)
- 외부 서비스를 쓰면 필요한 소리나 글이 해당 서비스로 전송됩니다. 실제 대화는 참여자의 동의를 받고 녹음하세요.

## 다른 기기를 만드는 분께

[버튼과 다른 마이크 예제](docs/FIELD.md) · [녹음 목록 나눠 받기](docs/PORTING.md#practice) · 다른 칩에도 같은 통신 규격을 적용할 수 있습니다.

[다른 보드에 이식하기](docs/PORTING.md) · [녹음기 설계](docs/RECORDER.md) · [통신 규격](docs/PROTOCOL.md) · [시험 방법](docs/TESTING.md) · [코딩 도구 안내](AGENTS.md) · [외부 구성요소](THIRD_PARTY.md) · [문제 신고](SECURITY.md)

**LX Device Kit 0.3.0**　[버전 기준과 변경 내역](CHANGELOG.md) · [Apache-2.0](LICENSE)
