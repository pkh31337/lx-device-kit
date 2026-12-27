# LX Device Kit

**한국어**　[English](README.en.md)　·　[부품 고르기](docs/ESP32.md#parts)　·　[배선도](docs/ESP32.md#wiring)　·　[앱 연결](docs/ESP32.md#connect)

![버튼을 누르면 ESP32-S3가 녹음하고 람다엑스 앱으로 가져와 듣습니다](docs/art/cover-ko.svg)

직접 만든 녹음기를 **람다엑스(λx)** 앱에 연결해 보세요. 버튼을 누르고 “목요일까지 견적서 보내기”라고 말한 뒤, 폰에서 방금 한 말을 다시 듣는 게 첫 목표입니다. 휴대폰 앱은 따로 만들 필요가 없습니다.

**람다엑스 설치**　[**Google Play**](https://play.google.com/store/apps/details?id=com.commonsourcelab.lambdax)　·　[**App Store**](https://apps.apple.com/app/id6842183382)

[ESP32-S3 녹음기 만들기](docs/ESP32.md)　·　[소스 ZIP](https://github.com/pkh31337/lx-device-kit/releases/download/v0.2.0/lx-device-kit-0.2.0.zip)　·　[그림 설명서 내려받기](https://github.com/pkh31337/lx-device-kit/releases/download/v0.2.0/LX-Device-Kit-Guide.html)

## 회의에서 정한 납기일이 기억나지 않을 때

**기록**에서 회의를 열고 **텍스트**에서 궁금한 문장을 눌러 보세요. 그때의 목소리를 다시 들을 수 있습니다. **요약**에서는 합의한 조건을 확인하고, **문서**에서는 상대에게 보낼 상담 확인서를 만들 수 있습니다.

| 말한 부분 다시 듣기 | 결정한 내용만 확인하기 | 상담 확인서 만들기 |
| --- | --- | --- |
| ![화자와 시간이 표시된 받아쓰기](docs/screens/transcript-ko.png) | ![수량과 결제 조건을 정리한 회의 요약](docs/screens/summary-ko.png) | ![같은 대화로 만든 상담 확인서](docs/screens/minutes-ko.png) |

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

| 원문과 번역 함께 보기 | 상대방에게 보여 주기 | 다음 질문 떠올리기 |
| --- | --- | --- |
| ![한국어와 영어로 주고받는 대화](docs/screens/interpret-ko.png) | ![상대방이 읽기 편한 큰 글씨 번역](docs/screens/partner-ko.png) | ![결제 조건을 먼저 확인하라는 AI 조언](docs/screens/coach-ko.png) |

이 화면에는 앱의 시연용 대화가 들어 있습니다. 실시간 기능은 폰 마이크나 실시간 음성 전송을 지원하는 기기에서 사용합니다. 이 안내서의 INMP441 예제는 녹음을 마친 뒤 파일로 가져오는 방식입니다.

**AI 기능을 쓸 때**　요약, 문서 작성과 조언을 쓰려면 앱 설정에서 지원하는 AI를 선택하세요. 기종과 기능에 따라 별도의 API 키가 필요합니다. 외부 서비스를 선택하면 해당 작업에 필요한 소리나 글이 그 서비스로 전송되며 이용료가 발생할 수 있습니다. 실제 대화는 참여자의 동의를 받고 녹음하세요.

## 다음에 해 볼 일

- **배송을 기다리는 동안**　[컴퓨터 한 대로 시험음 주고받기](docs/START.md)를 해 보세요. 마이크를 켜지 않습니다.
- **녹음이 많아지면**　[나머지 목록을 불러오는 방법](docs/PORTING.md#practice)을 컴퓨터에서 시험해 보세요.
- **다른 부품을 갖고 있다면**　[버튼, PDM 마이크와 Arduino 예제](docs/FIELD.md)를 따로 정리했습니다.

## 다른 제품에 적용하는 개발자용 자료

[다른 보드에 이식하기](docs/PORTING.md) · [녹음기 설계](docs/RECORDER.md) · [통신 규격](docs/PROTOCOL.md) · [시험 방법](docs/TESTING.md) · [코딩 도구 안내](AGENTS.md) · [외부 구성요소](THIRD_PARTY.md) · [문제 신고](SECURITY.md)

ESP32-S3는 이 실습에 쓰는 보드입니다. 다른 칩에서도 같은 규격을 구현할 수 있습니다. 실습용 설치 파일은 전용 개발 보드에서만 사용하세요.

**LX Device Kit 0.2.0**　[버전 기준과 변경 내역](CHANGELOG.md) · [Apache-2.0](LICENSE)
