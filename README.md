# LX Device Kit

**한국어**　[English](README.en.md)　·　[부품 고르기](docs/ESP32.md#parts)　·　[배선도](docs/ESP32.md#wiring)　·　[앱 연결](docs/ESP32.md#connect)

**λx는 대화를 녹음하고 AI로 받아쓰기·통역·요약하는 iPhone·Android 앱입니다.** 회의에서 “견적서를 언제까지 보내기로 했지?” 싶을 때, AI가 정리한 요약에서 날짜를 찾고 받아쓰기의 문장을 눌러 그 대목만 다시 들어 보세요. 같은 대화로 회의록이나 상담 확인서도 만들 수 있습니다.

**LX Device Kit**으로 직접 만든 녹음기를 λx에 연결해 보세요. 앱을 따로 개발할 필요가 없습니다. 부품이 없어도 폰 마이크로 녹음하거나 **기기 없이 둘러보기**로 AI 기능을 미리 볼 수 있습니다.

**λx 앱 설치**　[**Google Play**](https://play.google.com/store/apps/details?id=com.commonsourcelab.lambdax)　·　[**App Store**](https://apps.apple.com/app/id6842183382)

**OpenAI를 쓰려면 본인의 API 키를 λx에 직접 입력합니다(BYOK).** ChatGPT 구독과 API 요금은 별도입니다. 녹음·재생과 폰 안에서 지원하는 AI 기능은 키 없이 쓸 수 있습니다. [OpenAI 키 발급부터 앱 연결까지](docs/AI.md)

<a id="agent"></a>
<details>
<summary><strong>Claude Code나 Codex로 시작하기 · 프롬프트 펼치기</strong></summary>

아래 상자 오른쪽 위의 복사 버튼을 눌러 에이전트에 붙여 넣으세요. 부품이 오기 전에도 빌드까지 해 볼 수 있습니다. 배선, 폰에서 등록 확인, 버튼 누르기는 직접 해 주세요.

```text
ESP32-S3-DevKitC-1 v1.1 N16R8과 INMP441로 버튼 녹음기를 만들어
내 목소리를 3초간 녹음하고 λx 앱에서 재생할 수 있게 한국어로 도와줘.
컴퓨터에서 할 수 있는 작업은 직접 실행하고, 내가 직접 해야 하는 일만 한 단계씩 알려줘.

앞의 두 문서를 먼저 읽고, 마지막 링크의 v0.2.1 소스를 새 폴더에 받아 줘.
https://github.com/pkh31337/lx-device-kit/blob/v0.2.1/AGENTS.md
https://github.com/pkh31337/lx-device-kit/blob/v0.2.1/docs/ESP32.md
https://github.com/pkh31337/lx-device-kit/tree/v0.2.1

1. 운영체제와 Python 3.11 이상, ESP-IDF 5.5.6을 확인해 줘.
   부족한 도구는 준비하고, 보드가 없어도 가능한 검사부터 실행해 줘.
   python3 kit.py doctor
   python3 kit.py check
   python3 kit.py build --mode inmp441 --out ../lx-build
   기존 폴더는 덮어쓰지 말고 오류가 나면 원인을 찾아 고친 뒤 다시 검사해 줘.
2. 내가 보드만 USB로 연결하면 전후 포트를 비교해 줘.
   대상과 덮어쓸 내용을 알려 주고, 내가 실습 전용 빈 보드라고 확인하고
   설치에 동의한 뒤에만 써 줘. 설치 후 status와 help를 확인해 줘.
3. 내가 λx 앱에서 등록할 수 있게 안내해 줘. 두 지문은 내가 직접 대조하고
   승인할게. 마이크를 달기 전에 Sample 01이 10초간 들리는지 확인하자.
4. USB를 뽑은 뒤 내가 배선할 수 있게 안내서의 그림과 핀을 보여 줘.
   내가 연결을 확인하면 meter와 capture 순서로 도와줘. 내 목소리만 쓸게.
   빨간불이 켜질 때마다 내가 버튼을 누르고, 5분 안에 같은 폰으로
   Button test를 가져와 재생할 때까지 전원과 터미널을 유지해 줘.
5. 내가 실제로 확인한 단계와 컴퓨터에서만 확인한 단계, 남은 일을 구분해 줘.
   지문과 녹음은 외부로 보내지 마.
6. 내가 AI 받아쓰기를 원하면 같은 폴더의 docs/AI.md를 보고 안내해 줘.
   API 키를 요청하거나 읽지 마. 로그인과 결제, 키 입력은 내가 직접 할게.
```

</details>

![직접 만든 ESP32-S3 녹음기에서 λx로 가져와 듣고 AI로 요약할 수 있습니다](docs/art/cover-ko.svg)

[ESP32-S3 녹음기 만들기](docs/ESP32.md)　·　[소스 ZIP](https://github.com/pkh31337/lx-device-kit/releases/download/v0.2.1/lx-device-kit-0.2.1.zip)　·　[그림 설명서 내려받기](https://github.com/pkh31337/lx-device-kit/releases/download/v0.2.1/LX-Device-Kit-Guide.html)

## 회의에서 정한 납기일이 기억나지 않을 때

**기록**에서 회의를 열고 **텍스트**에서 궁금한 문장을 눌러 보세요. 그때의 목소리를 다시 들을 수 있습니다. **요약**에서는 합의한 조건을 확인하고, **문서**에서는 상대에게 보낼 상담 확인서를 만들 수 있습니다.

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

위 화면은 긴 상담을 예로 든 앱의 시연 화면입니다. **첫 실습은 3초 녹음과 가져오기**까지입니다. 시험음과 내 목소리를 재생할 때는 AI 설정이 필요 없습니다.

## 처음 만드는 분은 여기서 시작하세요

[**ESP32-S3 녹음기 만들기**](docs/ESP32.md)에서 부품을 고르는 것부터 안내합니다. 보드는 USB로 전원을 공급하고 소리는 블루투스로 보냅니다. SD 카드와 배터리는 필요 없습니다. 마이크가 아직 없어도 3단계에서 시험음을 받을 수 있습니다.

![구입할 보드, 마이크, 버튼, 빵판, 점퍼선, 저항과 USB 케이블](docs/art/parts-ko.svg)

| 순서 | 할 일 | 여기까지 되면 다음으로 |
| --- | --- | --- |
| 1 | [알리익스프레스에서 부품 고르기](docs/ESP32.md#parts) | 보드에 N16R8, 마이크에 INMP441이라고 적혀 있습니다. |
| 2 | [보드에 프로그램 설치하기](docs/ESP32.md#install) | 컴퓨터에서 `status`를 입력하면 보드가 응답합니다. |
| 3 | [폰에 등록하고 시험음 듣기](docs/ESP32.md#connect) | 앱에서 `Sample 01`이 10초간 재생됩니다. |
| 4 | [전원을 빼고 선 연결하기](docs/ESP32.md#wiring) | 빵판의 번호와 마이크 단자 이름이 그림과 같습니다. |
| 5 | [내 목소리 녹음하기](docs/ESP32.md#record) | `Button test`를 폰으로 가져와 재생합니다. |

**시작 전에**　Mac 또는 Linux 컴퓨터와 λx 앱 1.23.0 기준으로 설명합니다. 예제는 컴퓨터에서 빌드하고 입력 변환을 시험했습니다. 구매 링크의 보드와 실제 폰을 연결한 전체 실습은 아직 확인 중입니다. [시험 범위](CHANGELOG.md)와 [문제 해결](docs/ESP32.md#help)을 참고하세요.

## 대화하는 동안에도 써 보세요

다른 언어로 이야기할 때는 폰의 마이크를 켜고 **대화 통역**을 골라 보세요. 번역한 문장을 상대방에게 크게 보여 줄 수 있습니다. 협상 연습을 할 때는 **조언**을 켜서 결제 조건처럼 놓치기 쉬운 질문을 확인해 보세요.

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

이 화면에는 앱의 시연용 대화가 들어 있습니다. 실시간 기능은 폰 마이크나 실시간 음성 전송을 지원하는 기기에서 사용합니다. 이 안내서의 INMP441 예제는 녹음을 마친 뒤 파일로 가져오는 방식입니다.

**AI 기능을 쓸 때**　[AI 설정 안내](docs/AI.md)에서 폰 안에서 처리하는 방법과 OpenAI 키를 직접 넣는 방법을 확인하세요. 외부 서비스를 선택하면 해당 작업에 필요한 소리나 글이 그 서비스로 전송되며 이용료가 발생할 수 있습니다. 실제 대화는 참여자의 동의를 받고 녹음하세요.

## 다음에 해 볼 일

- **배송을 기다리는 동안**　[컴퓨터 한 대로 시험음 주고받기](docs/START.md)를 해 보세요. 마이크를 켜지 않습니다.
- **녹음이 많아지면**　[나머지 목록을 불러오는 방법](docs/PORTING.md#practice)을 컴퓨터에서 시험해 보세요.
- **다른 부품을 갖고 있다면**　[버튼, PDM 마이크와 Arduino 예제](docs/FIELD.md)를 따로 정리했습니다.

## 다른 제품에 적용하는 개발자용 자료

[다른 보드에 이식하기](docs/PORTING.md) · [녹음기 설계](docs/RECORDER.md) · [통신 규격](docs/PROTOCOL.md) · [시험 방법](docs/TESTING.md) · [코딩 도구 안내](AGENTS.md) · [외부 구성요소](THIRD_PARTY.md) · [문제 신고](SECURITY.md)

ESP32-S3는 이 실습에 쓰는 보드입니다. 다른 칩에서도 같은 규격을 구현할 수 있습니다. 실습용 설치 파일은 전용 개발 보드에서만 사용하세요.

**LX Device Kit 0.2.1**　[버전 기준과 변경 내역](CHANGELOG.md) · [Apache-2.0](LICENSE)
