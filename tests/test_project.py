# SPDX-License-Identifier: Apache-2.0
import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import board
import fixture
import project
import wiring


class Project(unittest.TestCase):
    def setUp(self):
        folder=tempfile.TemporaryDirectory(prefix='lx-project-')
        self.addCleanup(folder.cleanup)
        self.work=Path(folder.name)
        self.src=self.work/'테스트 보드'
        self.out=self.work/'out'

    def create(self,name='My board'):
        with contextlib.redirect_stdout(io.StringIO()):
            project.create(self.src,name,fixture.TONE)

    def test_utf8_and_standalone_source(self):
        self.create('첫 보드 " \\ °')
        with self.assertRaises(ValueError):
            self.create('Replace')
        staged=project.stage(self.src,self.out)
        self.assertEqual(staged['sha256'],fixture.SHA)
        self.assertEqual(staged['valid_samples'],160000)
        self.assertNotIn('첫 보드',(self.out/'factory.h').read_text())
        self.assertEqual(json.loads((self.src/'device.json').read_text())['name'],'첫 보드 " \\ °')
        project.test(self.src)

    def test_invalid_name_and_config(self):
        for label in ['','  ','\u3000\u00a0','ABC\nDEF','A\u200b','\u202eBBB','x\0y','한'*22]:
            with self.assertRaises(ValueError):
                self.create(label)
            self.assertFalse(self.src.exists())
        self.create('1'*64)
        config=self.src/'device.json'
        for doc in ['{}','{"wire":2,"name":"A"}','{"wire":true,"name":"A"}',
                    '{"wire":1,"name":"A","name":"B"}','{"wire":1,"name":"A","id":"1"}']:
            config.write_text(doc)
            with self.assertRaises(ValueError):
                project.stage(self.src,self.out)

    def test_bounds_and_links(self):
        self.create()
        asset=self.src/'sample.opus'
        asset.unlink()
        asset.symlink_to(fixture.TONE)
        with self.assertRaises(ValueError):
            project.stage(self.src,self.out)
        asset.unlink()
        asset.write_bytes(b'a'*(256*1024+1))
        with self.assertRaises(ValueError):
            fixture.load_asset(asset)

    def test_opustags_body(self):
        # CRC is correct even on these malformed vendor lengths.
        raw=bytearray(fixture.TONE.read_bytes())
        page=raw.index(b'OggS',5)
        top=raw.index(b'OpusTags',page)
        end=raw.index(b'OggS',top)
        raw[top+8:top+12]=bytes([255])*4
        raw[page+22:page+26]=bytes(4)
        raw[page+22:page+26]=fixture.ogg_crc(raw[page:end]).to_bytes(4,'little')
        with self.assertRaisesRegex(ValueError,'OpusTags vendor'):
            fixture.inspect(raw)

    def test_drawings(self):
        for name,source in [('board',board.board()),('wiring',wiring.wires())]:
            self.assertEqual((ROOT/'docs'/(name+'.svg')).read_text(encoding='utf-8'),source)
            ET.fromstring(source)
        for bank,idx,signal in [(1,1,'3V3'),(1,4,'4'),(1,5,'5'),(1,6,'6'),(1,22,'G'),(3,1,'G')]:
            self.assertEqual((board.LEFT if bank==1 else board.RIGHT)[idx-1],signal)
            self.assertIn('J%d-%d'%(bank,idx),wiring.wires())


if __name__=='__main__':
    unittest.main()
