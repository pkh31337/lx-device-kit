# SPDX-License-Identifier: Apache-2.0
"""Check build identity and boundaries. Does not open the device or approve installation."""
import hashlib
import json
from pathlib import Path
import re
import struct


def require(test, why):
    if not test:
        raise ValueError('Inspect the example build: ' + why)


def verify(out, mode, custom=False):
    out = Path(out)
    cfg = dict(l.split('=', 1) for l in (out / 'sdkconfig').read_text('utf-8').splitlines()
               if l.startswith('CONFIG_') and '=' in l)
    desc = json.loads((out / 'project_description.json').read_bytes())
    require(mode in ('basic', 'usb', 'button', 'live', 'pdm', 'inmp441'), 'unknown mode')
    require(not custom or mode in ('basic', 'button'), 'unexpected provider')
    require(desc['target'] == 'esp32s3' and desc['app_bin'] == 'lx_starter.bin'
            and desc['project_name'] == 'lx_starter' and desc['project_version'] == '0.7.0',
            'wrong project, target or release')
    require(cfg.get('CONFIG_IDF_INIT_VERSION') == '"5.5.6"', 'use ESP-IDF v5.5.6')
    require(cfg.get('CONFIG_BT_NIMBLE_MAX_CONNECTIONS') == '1', 'BLE connection count')
    usb = mode == 'usb'
    pdm = mode == 'pdm'
    i2s = mode == 'inmp441'
    mic = pdm or i2s
    button = mode == 'button' or mic
    live = mode == 'live' or usb
    for key, expected in {
        'ESPTOOLPY_FLASHSIZE_16MB': True, 'PARTITION_TABLE_CUSTOM': True,
        'BT_NIMBLE_ENABLED': True, 'BT_NIMBLE_NVS_PERSIST': False,
        'MBEDTLS_SSL_PROTO_TLS1_3': True, 'MBEDTLS_SSL_KEEP_PEER_CERTIFICATE': True,
        'LX_LIVE': live, 'LX_BUTTON': button, 'LX_PDM': pdm, 'LX_INMP441': i2s, 'LX_USB_EXERCISE': usb,
        'ESP_CONSOLE_USB_SERIAL_JTAG': usb, 'ESP_CONSOLE_UART_DEFAULT': not usb,
        'ESP_PHY_CALIBRATION_AND_DATA_STORAGE': not usb,
        'SPIRAM': mic, 'SPIRAM_MODE_OCT': mic,
    }.items():
        require((cfg.get('CONFIG_' + key) == 'y') == expected, key)
    table = (out / 'partition_table/partition-table.bin').read_bytes()
    entries = []
    for pos in range(0, len(table), 32):
        if table[pos:pos + 2] == b'\xeb\xeb':
            break
        magic, typ, sub, offset, size, name, flags = struct.unpack_from('<HBBII16sI', table, pos)
        require(magic == 0x50AA and not flags, 'invalid partition entry')
        entries.append((typ, sub, offset, size, name.rstrip(b'\0')))
    require(entries == [(1, 2, 0x9000, 0x6000, b'nvs'), (1, 1, 0xf000, 4096, b'phy_init'),
                        (0, 0, 0x10000, 1500 * 1024, b'lx_starter')], 'wrong flash layout')
    image = (out / 'lx_starter.bin').read_bytes()
    require(256 < len(image) <= entries[-1][3] and image[0] == 0xe9 and image[12:14] == b'\t\0'
            and image[32:36] == b'2T\xcd\xab' and image[48:80].rstrip(b'\0') == b'0.7.0'
            and image[80:112].rstrip(b'\0') == b'lx_starter', 'unexpected app descriptor')
    require(image[23] == 1 and hashlib.sha256(image[:-32]).digest() == image[-32:],
            'application integrity')
    link = (out / 'lx_starter.map').read_text('utf-8')
    symbols = set(re.findall(r'^[ \t]+0x[0-9a-f]+[ \t]+(\w+)[ \t]*$', link, re.M))
    required = {'lx_link_open', 'lx_link_decide', 'lx_link_shutdown', 'lx_link_forget',
                'lx_nimble_end', 'lx_serve', 'lx_file_source' if custom else 'lx_tone_source'}
    forbidden = {'esp_wifi_init', 'nvs_flash_erase', 'esp_ota_begin', 'esp_vfs_fat_sdmmc_mount',
                 'lx_tone_source' if custom else 'lx_file_source'}
    (required if mic else forbidden).update({'lx_live_begin', 'esp_opus_enc_process',
                                             'esp_vfs_fat_sdspi_mount', 'ogg_opus_last'})
    if usb:
        forbidden.update({'nvs_flash_init', 'nvs_open', 'nvs_set_blob', 'nvs_commit',
                          'gpio_set_direction', 'gpio_config', 'rmt_new_tx_channel'})
        required.update({'usb_serial_jtag_vfs_register', 'usb_serial_jtag_vfs_use_nonblocking'})
    else:
        required.update({'nvs_flash_init', 'nvs_set_blob', 'nvs_open'})
    if button:
        required.add('rmt_new_tx_channel')
    (required if pdm else forbidden).add('i2s_channel_init_pdm_rx_mode')
    (required if i2s else forbidden).add('i2s_channel_init_std_mode')
    (required if mic else forbidden).update({'i2s_new_channel', 'i2s_channel_read'})
    require(not required - symbols, 'missing ' + ', '.join(sorted(required - symbols)))
    require(not forbidden & symbols, 'unexpected ' + ', '.join(sorted(forbidden & symbols)))
    print('Checked', mode, 'provider' if custom else 'example', len(image), 'bytes ·',
          hashlib.sha256(image).hexdigest())
