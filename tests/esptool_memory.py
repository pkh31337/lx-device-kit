# SPDX-License-Identifier: Apache-2.0
"""Run the reference esptool 4.14 write path with in-memory SPI only.
Usage: python3 tests/esptool_memory.py out/esp/base/image
Never opens a port. The fake ROM implements just the calls this driver makes.
"""
from pathlib import Path
import hashlib
import json
import sys
import zlib

import esptool
from esptool.targets.esp32s3 import ESP32S3ROM
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import usb


class Stub:
    CHIP_NAME=ESP32S3ROM.CHIP_NAME
    IMAGE_CHIP_ID=ESP32S3ROM.IMAGE_CHIP_ID
    BOOTLOADER_FLASH_OFFSET=ESP32S3ROM.BOOTLOADER_FLASH_OFFSET
    FLASH_SECTOR_SIZE=4096
    FLASH_WRITE_SIZE=0x4000
    IS_STUB=True
    secure_download_mode=False
    reset=False

    def __init__(self):
        self.flash=bytearray(b'\xff'*(2*1024*1024))

    def get_chip_revision(self): return 2
    def get_major_chip_version(self): return 0
    def get_encrypted_download_disabled(self): return False
    def get_flash_encryption_enabled(self): return False
    def get_secure_boot_enabled(self): return False
    def flash_id(self): return 0x1840ef
    def flash_defl_begin(self,n,compressed,address,**opts):
        self.out=zlib.decompressobj()
        self.offset=address
        self.end=address+n
        return (compressed+self.FLASH_WRITE_SIZE-1)//self.FLASH_WRITE_SIZE

    def flash_defl_block(self,data,seq,timeout):
        block=self.out.decompress(data)
        self.flash[self.offset:self.offset+len(block)]=block
        self.offset+=len(block)

    def flash_defl_finish(self,reboot,timeout):
        assert not reboot and self.offset==self.end

    def read_flash(self,a,n):
        return bytes(self.flash[a:a+n])

    def flash_md5sum(self,a,n):
        # The driver requests the same legacy checksum as a ROM. The installation
        # then compares every byte with the already SHA-256-checked files.
        return hashlib.md5(self.read_flash(a,n)).hexdigest()

    def hard_reset(self):
        self.reset=True


if __name__=='__main__':
    directory=Path(sys.argv[1])
    manifest=json.loads((directory/'manifest.json').read_text(encoding='utf-8'))
    images=usb.parts(directory,manifest)
    chip=Stub()
    usb.inspect(chip,images)
    usb.write(esptool,chip,images)
    assert chip.reset
    usb.inspect(chip,images)
    print('ok  esptool %s · memory only · %s'%(esptool.__version__,manifest['profile']))
