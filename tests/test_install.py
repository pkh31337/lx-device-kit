# SPDX-License-Identifier: Apache-2.0
"""The guard uses real addresses but never opens a port."""
from pathlib import Path
import hashlib
import json
import sys
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import usb


def parts_at(folder):
    header=bytearray(256)
    header[0]=0xe9
    header[12]=9
    header[80:91]=b'lx_starter\0'
    table=bytes.fromhex(
        'aa50010200900000006000006e76730000000000000000000000000000000000'
        'aa50010100f00000001000007068795f696e6974000000000000000000000000'
        'aa50000000000100007017006c785f7374617274657200000000000000000000'
        'ebebffffffffffffffffffffffffffffc0891cc63d9d14326d39d00ff9251799')
    parts=[]
    for (offset,name,_),data in zip(usb.LAYOUT,[header,table.ljust(3072,b'\xff'),header]):
        (folder/name).write_bytes(data)
        parts.append(dict(offset=offset,path=name,bytes=len(data),sha256=hashlib.sha256(data).hexdigest()))
    return dict(parts=parts)


class Memory:
    def __init__(self):
        self.ram=bytearray(b'\xff'*0x20000)
        self.reset=False

    def read_flash(self, address, length):
        return self.ram[address:address+length]

    def hard_reset(self):
        self.reset=True


class Guard(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder=Path(tmp.name)
        self.manifest=parts_at(self.folder)
        self.images=usb.parts(self.folder,self.manifest)

    def test_blank_nvs_holes_and_unrelated_products(self):
        for place in [0,0x8012,0x8fff,0x9003,0x9701,0xffef,0x10000,0x10fff]:
            with self.subTest(place=place):
                chip=Memory()
                usb.inspect(chip,self.images)
                chip.ram[place]=0
                with self.assertRaises(SystemExit):
                    usb.inspect(chip,self.images)
        chip=Memory()
        chip.ram=chip.ram[:100]
        with self.assertRaises(SystemExit):
            usb.inspect(chip,self.images)

    def test_only_a_kit_can_keep_nvs(self):
        chip=Memory()
        for at, data in self.images:
            chip.ram[at:at+len(data)]=data
        chip.ram[0x9001]=0
        usb.inspect(chip,self.images)
        for place in [0x8000,0x8fff,0x10051,0x1000c]:
            chip.ram[place]^=1
            with self.assertRaises(SystemExit):usb.inspect(chip,self.images)
            chip.ram[place]^=1

    def test_files_may_not_escape_change_or_switch_projects(self):
        f=self.manifest['parts'][-1]
        for change in ({'offset':0x9000},{'path':'../lx_starter.bin'},{'sha256':'0'*64},{'bytes':1}):
            clone=json.loads(json.dumps(self.manifest))
            clone['parts'][-1].update(change)
            with self.assertRaises(SystemExit):usb.parts(self.folder,clone)
        path=self.folder/f['path']
        other=bytearray(path.read_bytes())
        other[81]^=1
        path.write_bytes(other)
        f['sha256']=hashlib.sha256(other).hexdigest()
        with self.assertRaises(SystemExit):usb.parts(self.folder,self.manifest)

    def test_write_retains_checked_bytes_and_verifies_on_same_handle(self):
        chip=Memory()
        class Writer:
            @staticmethod
            def write_flash(ch,opts):
                self.assertIs(ch,chip)
                self.assertFalse(opts.force or opts.erase_all)
                self.assertEqual(ch.WRITE_FLASH_ATTEMPTS,1)
                for at,stream in opts.addr_filename:
                    data=stream.read()
                    ch.ram[at:at+len(data)]=data
        chip.ram[0x9002]=42
        (self.folder/'lx_starter.bin').write_bytes(b'replaced after check')
        usb.write(Writer,chip,self.images)
        self.assertTrue(chip.reset)
        self.assertEqual(chip.ram[0x9002],42)
        self.assertEqual(chip.ram[0x10000],0xe9)
        chip=Memory()
        class Silent:
            @staticmethod
            def write_flash(ch,opts):pass
        with self.assertRaises(SystemExit):usb.write(Silent,chip,self.images)
        self.assertFalse(chip.reset)


if __name__=='__main__':
    unittest.main()
