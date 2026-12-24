# SPDX-License-Identifier: Apache-2.0
"""Independent, network-free checks on the transport contract and example."""
import hashlib
import json
from pathlib import Path
import re
import sys
import unittest
import uuid

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
import fixture


class Profile(unittest.TestCase):
    def setUp(self):
        self.profile=json.loads((ROOT/'protocol/profile.json').read_text(encoding='utf-8'))

    def test_uuids(self):
        c=(ROOT/'core/include/lx_ble.h').read_text()
        dart=(ROOT/'dart/lib/gatt.dart').read_text()
        template=re.search(r'#define LX_UUID_LE\(selector\) (.*)',c)[1].split(',')
        for entry in [dict(id=self.profile['service'],name='service')]+self.profile['characteristics']:
            name=entry['name']
            selector=re.search(r'#define LX_'+name.upper()+r' (0x\w+)',c)[1]
            raw=bytes(int(selector if x=='selector' else x,16) for x in template)
            self.assertEqual(uuid.UUID(entry['id']).bytes,raw[::-1])
            self.assertIn("const "+name+" = '"+entry['id']+"'",dart)
        header=bytes(int(x,16) for x in re.search(r'#define LX_BOOT_BYTES (.*)',c)[1].split(','))
        self.assertEqual(header.hex(),self.profile['characteristics'][0]['example_hex'])
        self.assertLessEqual(len(header),20)

    def test_limits(self):
        c=(ROOT/'core/include/lx_device.h').read_text()
        for name in ['message','files','read','packet']:
            self.assertIn('#define LX_MAX_'+name.upper()+' '+str(self.profile['limits'][name]),c)
        self.assertEqual(self.profile['wire'],1)
        self.assertEqual(list(self.profile['commands'].values()),list(range(8)))
        self.assertEqual(list(self.profile['status'].values()),list(range(9)))

    def test_file(self):
        file=fixture.TONE.read_bytes()
        self.assertEqual(hashlib.sha256(file).hexdigest(),self.profile['sample']['sha256'])
        out=fixture.inspect(file)
        self.assertEqual((out['valid_samples'],len(out['packets']),out['pre_skip']),(160000,501,312))
        for sample in (file[1:],file[:-1],file+file,file[:50]+b'\xff'+file[51:]):
            with self.assertRaises(ValueError):
                fixture.inspect(sample)

    def test_offline_setup(self):
        startup=(ROOT/'examples/esp32s3/sdkconfig.defaults').read_text()
        self.assertIn('CONFIG_BT_NIMBLE_MAX_CONNECTIONS=1',startup)
        self.assertIn('CONFIG_MBEDTLS_SSL_PROTO_TLS1_3=y',startup)
        self.assertNotIn('CONFIG_LX_PDM=y',startup)
        self.assertNotIn('CONFIG_LX_LIVE=y',startup)
        self.assertNotIn('CONFIG_LX_BUTTON=y',startup)


if __name__=='__main__':
    unittest.main()
