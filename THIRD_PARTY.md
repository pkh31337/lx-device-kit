# 구성 요소와 출처

이 키트의 직접 작성한 소스와 문서, 도해 및 10초 합성 시험음은 [Apache-2.0](LICENSE)으로 제공합니다. [원문](https://www.apache.org/licenses/LICENSE-2.0)과 함께 확인하세요. 소스 ZIP은 외부 런타임, 플랫폼 도구, 설치 파일, 폰트나 제조사 바이너리를 포함하지 않습니다.

`docs/screens/`의 이미지는 λx 앱에서 예시 대화로 만든 화면입니다. 사용자 녹음이나 실제 상담 내용은 들어 있지 않습니다.

The screenshots in `docs/screens/` show the λx app with scripted conversations and sample data.

[결제 안내](docs/AI.md#billing)의 OpenAI 화면은 출처를 표시한 외부 이미지입니다. 각 이미지의 권리는 원 소유자에게 있으며 소스 ZIP에는 링크만 들어 있습니다.

The [OpenAI billing walkthrough](docs/AI.en.md#billing) links to credited third-party screenshots. Their owners retain the rights. The ZIP includes links only.

아래 항목은 개발 환경에서 별도로 설치합니다. 제품에 넣을 때는 실제로 선택한 버전의 라이선스, 파일별 표시와 배포 조건을 확인하세요.

| 범위 | 용도 | 원본과 조건 |
| --- | --- | --- |
| Dart | TLS, 파일 시스템, 비동기 I/O | [Dart SDK](https://github.com/dart-lang/sdk/blob/main/LICENSE) |
| Dart 라이브러리 | 해시, 인증서, 서명 확인 | [기본 목록](dart/pubspec.yaml) · [고정 의존성](dart/pubspec.lock) · [crypto](https://pub.dev/packages/crypto/license) · [pointycastle](https://pub.dev/packages/pointycastle/license) · [basic_utils](https://pub.dev/packages/basic_utils/license) |
| Mbed TLS, TF-PSA-Crypto | C의 TLS 및 서명 API | [Mbed TLS](https://github.com/Mbed-TLS/mbedtls/blob/development/LICENSE) · [TF-PSA-Crypto](https://github.com/Mbed-TLS/TF-PSA-Crypto) |
| libopus | 선택적인 인코딩과 독립 디코딩 | [Xiph.Org · Opus](https://opus-codec.org/license/) |
| ESP-IDF | ESP32-S3, NimBLE, NVS와 RTOS | [ESP-IDF 5.5.6](https://github.com/espressif/esp-idf/blob/v5.5.6/LICENSE)와 각 컴포넌트의 조건 |
| Arduino-ESP32 | 선택적인 C++ 시작 코드 | [3.3.7 · LGPL 2.1](https://github.com/espressif/arduino-esp32/blob/3.3.7/LICENSE.md) |
| Python | 선택적인 BLE, TLS와 독립 구현 | [버전](reference/python/requirements.txt) · [Bleak](https://github.com/hbldh/bleak) · [dbus-next](https://github.com/altdesktop/python-dbus-next) · [cbor2](https://github.com/agronholm/cbor2) · [cryptography](https://github.com/pyca/cryptography) · [pyOpenSSL](https://github.com/pyca/pyopenssl) |
| 컴퓨터 검증 | 시스템 저장소 API, 오디오 대조 | [OpenSSL](https://www.openssl.org/) 또는 macOS 시스템 라이브러리 · [PyAV](https://pyav.org/) · [FFmpeg](https://ffmpeg.org/legal.html) · [NumPy](https://numpy.org/) |

사용한 표준은 [CBOR](https://www.rfc-editor.org/rfc/rfc8949), [TLS 1.3](https://www.rfc-editor.org/rfc/rfc8446), [Ogg Opus](https://www.rfc-editor.org/rfc/rfc7845)입니다. BLE 특성, 등록 과정과 메시지 의미는 [LX 규격](docs/PROTOCOL.md)에서 정합니다.

## USB 설치 페이지와 PC 실습 · USB installer and desktop exercise

브라우저 설치 파일은 별도로 배포합니다. ESP-IDF 5.5.6으로 만든 두 실습 이미지, [esptool-js](https://github.com/espressif/esptool-js), esp-flasher-stub, pako와 atob-lite를 포함합니다. 페이지 아래의 Credits에서 라이선스를 확인할 수 있습니다. [버전과 무결성 값](web/package-lock.txt), [생성 코드](web/bundle.mjs), [Windows 패키지](reference/python/windows.txt)를 따로 확인할 수 있습니다. Windows 패키지는 사용자 PC에 설치합니다.

The standalone installer embeds both ESP-IDF builds and bundles esptool-js, esp-flasher-stub, pako and atob-lite. See Credits in the installer for notices. The Windows Python packages are installed separately.

**설치 페이지 재현 / Rebuild the installer**　Node 22와 ESP-IDF 5.5.6을 준비합니다. 키트 루트에서 basic과 inmp441을 각각 ../basic과 ../inmp441에 빌드한 뒤 복사한 키트의 web 폴더에서 실행하세요. Use Node 22. Build basic and inmp441 in separate folders beside a disposable copy of the kit. Run from its web folder with IDF_PATH set.

```sh
cp package-lock.txt package-lock.json
node -e "require('fs').writeFileSync('package.json',JSON.stringify(require('./package-lock.json').packages['']))"
npm ci --ignore-scripts --no-audit --no-fund
node test.mjs
node bundle.mjs ../../basic ../../inmp441 "$IDF_PATH" ../../LX-Device-Kit-USB.html
```

## Microphone examples

ESP32-S3 microphone builds use Espressif's [esp_audio_codec 2.6.2](https://components.espressif.com/components/espressif/esp_audio_codec/versions/2.6.2). Its Espressif Modified MIT License limits use to Espressif products. The USB installer includes the license. The kit source ZIP does not contain the codec binary. Keep the license with redistributed device images.

The computer and Pi adapters use [PyAV](https://pyav.org/) with the libopus encoder in FFmpeg. The Python packages are installed separately.
