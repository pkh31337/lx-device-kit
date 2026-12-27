# SPDX-License-Identifier: Apache-2.0
"""Compile the actual polling helper against a minimal model of the IDF console."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def check():
    with tempfile.TemporaryDirectory(prefix='lx-console-') as tmp:
        folder = Path(tmp)
        (folder / 'driver').mkdir()
        (folder / 'sdkconfig.h').write_text('', encoding='ascii')
        (folder / 'driver/usb_serial_jtag.h').write_text(
            '#define usb_serial_jtag_is_driver_installed() installed\n', encoding='ascii')
        (folder / 'driver/usb_serial_jtag_vfs.h').write_text(
            '#define usb_serial_jtag_vfs_use_nonblocking() (selected=true)\n', encoding='ascii')
        for usb in [0, 1]:
            out = folder / f'run{usb}'
            subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-Wall', '-Wextra', '-Werror',
                            '-I', folder, '-Iesp', f'-DCONFIG_ESP_CONSOLE_USB_SERIAL_JTAG={usb}',
                            'tests/console.c', '-o', out], cwd=ROOT, check=True)
            subprocess.run([out], timeout=5, check=True)
    print('Bounded polling, empty FIFO, CR/LF and UART/USB backends OK')


if __name__ == '__main__':
    check()
