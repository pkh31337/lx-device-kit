# 외부 구성요소와 배포 범위

이 저장소는 LX Device Kit의 코드, 문서, 예제, 그림과 합성 시험 자료를 [Apache-2.0](LICENSE)으로 제공합니다. 외부 SDK, 패키지 캐시, 앱과 보드 키는 포함하지 않습니다. 버전은 아래에서 시작하고, 실제로 빌드에 쓴 패키지와 고지문을 빌드별로 확인합니다. 따로 설치하는 라이브러리와 도구에는 각 원저작자의 조건이 적용됩니다.

|쓰는 곳|이번에 확인한 구성|배포할 때 확인할 곳|
|---|---|---|
|기본 S3 네 종류|ESP-IDF v5.5.6, NimBLE, Mbed TLS 3.6.7, FreeRTOS와 S3용 구성요소|[Espressif 구성요소별 안내](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/COPYRIGHT.html), 빌드 맵과 각 원본 패키지의 LICENSE·NOTICE·파일 머리글. 칩별 바이너리 조건도 확인합니다.|
|Arduino 선택 예제|[Arduino-ESP32 3.3.7](https://github.com/espressif/arduino-esp32/tree/3.3.7) 소스 경로를 빌드 시에만 지정|[코어의 LGPL 2.1 고지](https://github.com/espressif/arduino-esp32/blob/3.3.7/LICENSE.md)와 하위 구성요소. 이 키트는 Arduino 코어와 그 결합 바이너리를 설치 묶음에 넣지 않습니다.|
|전용 설치 화면|esptool-js 0.7.1, atob-lite 2.0.0, pako 2.2.0. 빌드·검사에는 esbuild와 Playwright Core를 씁니다.|[잠금 파일](bench/package-lock.json)의 실제 버전과 각 패키지의 고지문. 빌드한 폴더의 `third-party.txt`, pako 안의 zlib 원본 표시도 확인합니다.|
|Dart 수신기|basic_utils 5.7.0, pointycastle 3.9.1, crypto. SDK·앱 해석 결과가 다르면 양쪽을 재시험합니다.|[Dart 의존성](dart/pubspec.lock)과 내려받은 패키지의 라이선스. 소스와 함께 앱 바이너리를 배포하지 않습니다.|
|독립 구현|[Python 3.12의 다섯 패키지](reference/python/requirements.txt), 선택 검사 도구 Ruby cddl 0.12.14|pyOpenSSL, cryptography, cbor2, dbus-next, bleak와 설치 환경의 하위 패키지별 안내. Linux 호스트의 BlueZ는 운영체제에서 제공합니다.|
|예제 미디어|10초 합성음 1건. 사람의 음성, 녹음기에서 가져온 파일, 사용자 메타데이터가 없습니다.|[해시와 길이](protocol/profile.json), [형식 검사](tools/fixture.py). 다른 사람이 만든 음원이나 개인 녹음으로 교체해 배포하지 않습니다.|

소스와 미리 빌드한 펌웨어의 공개 여부는 각각 판단합니다. 소스를 검토할 때는 `.git`, 설치된 패키지, 빌드 산출물, 로그, 실물 주소, 경로와 개인 키를 제외합니다. 설치본의 임시 서명은 같은 묶음 안의 변경을 검출하기 위한 것입니다. 공식 배포자를 증명하려면 별도 경로로 신뢰한 공개 키와 검증 절차가 필요합니다.
