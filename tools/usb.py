# SPDX-License-Identifier: Apache-2.0
"""Local esptool 4.14 adapter for the dedicated S3 kit. No automatic port selection."""
import hashlib
import io
import os
from types import SimpleNamespace

TABLE_SHA = '4fd39223680b5ac804af1377f2c78d3c206d3706e41692bb6d190d7f60b60bf5'
LAYOUT = [(0, 'bootloader.bin', 0x8000), (0x8000, 'partition-table.bin', 4096),
          (0x10000, 'lx_starter.bin', 0x177000)]


def blank(data):
    return data == b'\xff' * len(data)


def known_header(data, app=False):
    return (len(data) >= 128 and data[0] == 0xe9 and data[12:14] == b'\x09\0' and
            (not app or data[80:91] == b'lx_starter\0'))


def parts(folder, manifest):
    """Check the actual contents, then retain these exact bytes for USB and verification."""
    if len(manifest['parts']) != len(LAYOUT):
        raise SystemExit('Image layout mismatch')
    images = []
    for f, (address, name, limit) in zip(manifest['parts'], LAYOUT):
        if (f['offset'], f['path']) != (address, name):
            raise SystemExit('Image layout mismatch')
        file = folder / name
        if (file.is_symlink() or not file.is_file() or
                not 0 < file.stat().st_size == f['bytes'] <= limit):
            raise SystemExit('Image file or length mismatch')
        data = file.read_bytes()
        h = hashlib.sha256(data).hexdigest()
        if len(data) != f['bytes'] or h != f['sha256']:
            raise SystemExit('Image integrity failed')
        if address == 0x8000:
            if h != TABLE_SHA:
                raise SystemExit('Wrong partition table')
        elif not known_header(data, address == 0x10000):
            raise SystemExit('Not a kit image')
        images.append((address, data))
    return images


def allowed(table, known, boot, app, nvs):
    if tuple(map(len, (table, known, boot, app, nvs))) != (4096, 3072, 128, 128, 128):
        return False
    if blank(table):
        return all(map(blank, (boot, app, nvs)))
    return (table[:3072] == known and blank(table[3072:]) and
            known_header(boot) and known_header(app, True))


def inspect(esp, images):
    def read(address, length):
        data = esp.read_flash(address, length)
        if len(data) != length:
            raise SystemExit('Incomplete read. No writes performed.')
        return data
    table = read(0x8000, 4096)
    if not allowed(table, images[1][1], read(0, 128), read(0x10000, 128), read(0x9000, 128)):
        raise SystemExit('Unknown existing layout. No writes performed.')
    if blank(table):
        end = 0x10000 + ((len(images[2][1]) + 4095) // 4096) * 4096
        for at in range(0, end, 65536):
            if not blank(read(at, min(end - at, 65536))):
                raise SystemExit('Found existing data. No writes performed.')


def check_port(port):
    from serial.tools.list_ports import comports
    def path(name):
        return os.path.realpath(name)
    if not any(path(p.device) == path(port) and (p.vid, p.pid) == (0x10c4, 0xea60)
               for p in comports()):
        raise SystemExit('Select the local CP210x USB-to-UART port of the dedicated board.')


def write(esptool, esp, images):
    # Never reconnect automatically to a different device after a failed write.
    esp.WRITE_FLASH_ATTEMPTS = 1
    pairs = []
    for (address, data), (_, name, _) in zip(images, LAYOUT):
        body = io.BytesIO(data)
        body.name = name
        pairs.append((address, body))
    options = SimpleNamespace(addr_filename=pairs, compress=True, no_compress=False,
        no_stub=False, flash_size='keep', flash_freq='keep', flash_mode='keep',
        erase_all=False, encrypt=False, encrypt_files=None, force=False,
        ignore_flash_encryption_efuse_setting=False)
    esptool.write_flash(esp, options)
    for address, data in images:
        if esp.read_flash(address, len(data)) != data:
            raise SystemExit('Read-back differs. Stop and check power and cable.')
    esp.hard_reset()


def install(port, images):
    import esptool
    if esptool.__version__.split('.')[:2] != ['4', '14']:
        raise SystemExit('Use esptool 4.14.x or the browser installer.')
    check_port(port)
    rom = esptool.detect_chip(port=port, baud=115200)
    try:
        if rom.CHIP_NAME != 'ESP32-S3' or rom.secure_download_mode:
            raise SystemExit('Incompatible target')
        security = rom.get_security_info()
        if (security['chip_id'] != 9 or security['flash_crypt_cnt'] or security['flags'] & 5
                or rom.get_secure_boot_enabled() or rom.get_flash_encryption_enabled()):
            raise SystemExit('Unsupported target or protection enabled')
        esp = rom.run_stub()
        if esptool.detect_flash_size(esp) != '16MB':
            raise SystemExit('Expected 16 MB')
        esp.flash_set_parameters(16 * 1024 * 1024)
        inspect(esp, images)
        write(esptool, esp, images)
    finally:
        rom._port.close()
