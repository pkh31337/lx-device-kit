# SPDX-License-Identifier: Apache-2.0
"""Install a digest-pinned Espressif component only inside a new microphone build."""
import hashlib
import os
from pathlib import Path
import urllib.request
from zipfile import ZipFile

URL = ('https://components-file.espressif.com/components/espressif/esp_audio_codec/'
       '2.6.2/espressif__esp_audio_codec-v2.6.2.zip')
SHA = '6f9f06958b195bc3631cc092120ac00e21fa54594ef47c60950503f237bd809e'


def stage(out):
    if os.environ.get('ESP_AUDIO_CODEC_ZIP'):
        raw = Path(os.environ['ESP_AUDIO_CODEC_ZIP']).read_bytes()
    else:
        print('Downloading esp_audio_codec 2.6.2 from Espressif for ESP32-S3')
        with urllib.request.urlopen(URL, timeout=90) as response:
            raw = response.read(25 * 1024**2)
    if hashlib.sha256(raw).hexdigest() != SHA:
        raise ValueError('Check ESP_AUDIO_CODEC_ZIP. Unexpected Espressif component.')
    import io
    root = out / 'esp_audio_codec'
    root.mkdir()
    with ZipFile(io.BytesIO(raw)) as z:
        for item in z.namelist():
            if item.startswith(('lib/esp32s3/', 'src/', 'include/')) or item in (
                    'CMakeLists.txt', 'LICENSE', 'Kconfig'):
                z.extract(item, root)
    return root.as_posix()
