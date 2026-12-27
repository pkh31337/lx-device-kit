# 안전하게 시험하고 문제 알리기

이 버전은 개발자를 위한 프리뷰입니다. 합성음으로 시작하고 배포 전에는 실제 하드웨어에서 전원, 승인, 복구와 업데이트를 검증하세요.

- **등록**은 자신이 관리하는 기기로 한정합니다. 두 지문을 모두 대조하고 기기에서도 승인합니다. 이미 등록한 상대의 정보가 달라지면 연결을 중단합니다.
- **녹음**은 주변 사람의 동의와 기기 자체의 분명한 표시를 전제로 합니다. 실시간 수신은 로컬에서 허용한 소리만 전달합니다. 예제에서 합성음은 버튼으로 녹음한 소리와 구분됩니다.
- **키 보관**은 기기마다 따로 합니다. 개발용 Python 키 파일은 폴더 권한으로 제한합니다. 실제 제품은 운영체제나 장치의 보호된 저장소와 초기화·폐기 절차를 마련해야 합니다. SDK에 제품용 키나 공용 암호는 없습니다.
- **읽기와 변경**은 각 작업 전에 다시 허가를 확인합니다. 사본은 원본과 구분하고 파일명은 입력 경로로 사용하지 마세요. 작업 중 기기가 바뀌면 중단합니다.
- **업데이트** 기능은 신뢰할 발행자와 검증된 복구 경로가 있을 때만 사용하세요. 실습용 키나 호스트 시험의 고정 응답 코드를 제품에 쓰지 않습니다.
- **작업 폴더**에는 소스만 둡니다. 명령이 C 또는 Dart 프로그램을 컴파일하고 실행할 수 있습니다. 타인이 보낸 프로젝트는 신뢰 여부와 소스를 먼저 검토하세요. 결과에는 지문, 인증서와 장치 주소, 접속 정보, 사용자의 음성이나 원본 로그를 포함하지 않습니다.

보안 문제는 이 저장소의 **Security → Report a vulnerability**에서 비공개로 알려 주세요. 공개 이슈에 개인정보나 상세 재현 자료를 올리지 마세요. 보고할 때는 SDK 버전과 플랫폼, 영향을 받는 기능과 권한, 기대 동작, 관찰한 동작, 합성 자료로 확인할 수 있는 최소 상황을 구분합니다. 비공개 연락 방법이 표시되지 않으면 공개 채널에는 연락 방법만 문의하세요.

[등록 처리](docs/PAIRING.md) · [저장 및 복구](docs/STORAGE.md) · [업데이트](docs/RELEASE.md) · [시험](docs/TESTING.md)

<a id="english"></a>
## Reporting a security issue

Use **Security → Report a vulnerability** on this repository. Include the kit version, platform, grants, expected behavior, observed behavior and a minimal example using synthetic data. Keep identities, device addresses, private keys, recordings and sensitive logs out of reports and public issues.

Use hardware you control. Compare both full fingerprints before approving pairing. Store distinct identities in protected storage. Recheck access on every request, preserve originals during interrupted writes and require a local recording indicator and consent. Enable updates only with a trusted publisher and a proven recovery path. Review third-party projects before compiling or running their code.
