# 변경 내역

[한국어 첫 화면](README.md) · [English](#english)

## 0.2.0-dev.2 · wire 2 개발자 프리뷰

처음 만드는 기기라면 이 버전의 예제에서 시작하세요. 기존 wire 1 구현은 별도 태그에 남아 있습니다. 두 버전은 서로 연결되지 않습니다. 이전 버전의 등록 정보를 새 예제에 복사하지 마세요. 기존 기기를 쓰고 있다면 원본과 등록을 보존하고 별도 시험 기기에서 먼저 확인하세요.

- C 기기와 Dart 앱, 독립 Python 구현으로 파일을 읽습니다. 기본 읽기에 실시간 음성, 기기 상태, 설정, 편집 결과, 폰 사본, 대용량 전송과 서명 업데이트를 선택해 추가할 수 있습니다.
- 승인한 기능만 사용할 수 있습니다. USB 전용 기기에는 무선 설치를 켜지 않아도 됩니다.
- 폰 실습은 λx 1.23.0 기준입니다. 예전 실습의 별도 설치 화면은 이 버전에 포함하지 않습니다. [기준 보드 설치 순서](docs/FIELD.md)를 확인하세요.

**확인한 범위**　컴퓨터에서 합성음과 통신 사례, 잘린 전송의 복구, 임시 저장공간을 검사합니다. 10만 행은 가상의 목록입니다. 무선 전송 속도와 실제 카드 용량은 기기마다 다릅니다.

**남은 시험**　독립 제작 보드의 무선 연결, 최신 구성의 Android와 iPhone 반복 시험, 실제 전원 차단 복구와 처음 쓰는 사람의 실습은 모두 완료되지 않았습니다. 제품에 넣기 전 [시험표](docs/TESTING.md#field-sheet)에 직접 확인한 결과를 남기세요.

공개 범위는 소스, 그림, 설명서와 합성 시험음입니다. 앱 설치 파일과 제품 펌웨어, 실제 등록 자료는 포함하지 않습니다.

<a id="english"></a>
## 0.2.0-dev.2 · wire 2 developer preview

Start new projects from this version. Wire 1 remains on its original tag for reference. The two protocols cannot connect. Do not copy old pairing material into a new example. Preserve existing data and registrations while evaluating a separate test device.

- Read a file with the C device, Dart client or independent Python implementation. Add live audio, status, controls, results, copies, Wi-Fi and signed delivery as needed.
- Grants limit access. A USB-only device can leave wireless updates disabled.
- The phone guide uses λx 1.23.0. The earlier browser installer is not part of this preview. See [flashing a reference board](docs/FIELD.en.md).

**Coverage.** Host exercises use synthetic audio, protocol cases, interrupted transfers and disposable storage. The 100,000-row catalog is simulated. Measure your own storage capacity and radio performance.

**Still to test.** Independent hardware, repeated Android and iPhone trials with the latest builds, physical power-loss recovery and unaided first-time setup remain open. Use the [field sheet](docs/TESTING.en.md#field-sheet) before making product claims.

The release contains source, guides, illustrations and a synthetic clip. It excludes app installers, product firmware images and real enrollment data.
