# LX Device Kit

**한국어**　[English](README.en.md)　·　[부품 고르기](docs/ESP32.md#parts)　·　[배선도](docs/ESP32.md#wiring)　·　[앱 연결](docs/ESP32.md#connect)

![ESP32-S3와 작은 마이크로 녹음하고 폰에서 재생하는 모습](docs/art/cover-ko.svg)

**개발자 프리뷰 0.2.0-dev.3** · [Apache-2.0](LICENSE)

버튼을 누르고 “하나, 둘, 셋”이라고 말해 보세요. 직접 만든 녹음기에 내 목소리가 3초 동안 담깁니다. 이제 폰에서 λx 앱을 열어 방금 녹음한 소리를 가져와 들어 봅니다.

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

GitHub의 **Releases**에서 소스 ZIP과 `LX-Device-Kit-Guide.html`을 받을 수 있습니다. HTML 파일을 브라우저로 열면 오프라인에서도 그림을 확대하고 본문을 검색할 수 있습니다.

## 다음에 해 볼 일

- **배송을 기다리는 동안**　[컴퓨터 한 대로 시험음 주고받기](docs/START.md)를 해 보세요. 마이크를 켜지 않습니다.
- **녹음이 많아지면**　[나머지 목록을 불러오는 방법](docs/PORTING.md#practice)을 컴퓨터에서 시험해 보세요.
- **다른 부품을 갖고 있다면**　[버튼, PDM 마이크와 Arduino 예제](docs/FIELD.md)를 따로 정리했습니다.

## 다른 제품에 적용하는 개발자용 자료

[다른 보드에 이식하기](docs/PORTING.md) · [녹음기 설계](docs/RECORDER.md) · [통신 규격](docs/PROTOCOL.md) · [시험 방법](docs/TESTING.md) · [코딩 도구 안내](AGENTS.md) · [외부 구성요소](THIRD_PARTY.md) · [문제 신고](SECURITY.md)

ESP32-S3는 이 실습에 쓰는 보드입니다. 다른 칩에서도 같은 규격을 구현할 수 있습니다. 실습용 설치 파일은 전용 개발 보드에서만 사용하세요.
