# SPDX-License-Identifier: Apache-2.0
import hashlib
import json
from pathlib import Path
import re
import sys
import tempfile
import unittest
import zipfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import review


class Review(unittest.TestCase):
    def test_apache_license_and_source_scope(self):
        license_bytes=(ROOT/'LICENSE').read_bytes().replace(b'\r\n', b'\n')
        self.assertEqual(hashlib.sha256(license_bytes).hexdigest(),
                         'cfc7749b96f63bd31c3c42b5c471bf756814053e847c10f3eb003417bc523d30')
        for name in review.allowed(ROOT):
            data=review.read(ROOT,name)
            if name==review.MEDIA:
                continue
            markers=re.findall(r'(?m)^(?:#|//|/\*) SPDX-License-Identifier: (\S+)',data.decode())
            if markers or name.endswith(('.py','.c','.cpp','.h','.dart','.mjs','.cjs')):
                self.assertEqual(markers,['Apache-2.0'],name)
        pkg=json.loads((ROOT/'bench/package.json').read_text(encoding='utf-8'))
        lock=json.loads((ROOT/'bench/package-lock.json').read_text(encoding='utf-8'))
        self.assertTrue(pkg['private'])
        self.assertEqual(pkg['license'],'Apache-2.0')
        self.assertEqual(lock['packages']['']['license'],pkg['license'])

    def test_manual_and_first_session(self):
        spec=json.loads((ROOT/'protocol/profile.json').read_text(encoding='utf-8'))
        cases=json.loads((ROOT/'protocol/cases.json').read_text(encoding='utf-8'))
        wire=(ROOT/'docs/PROTOCOL.md').read_text(encoding='utf-8')
        for value in [spec['service']]+[x['id'] for x in spec['characteristics']]:
            self.assertIn(value,wire)
        for doc in ('README.md','docs/PROTOCOL.md'):
            self.assertIn(spec['version'],(ROOT/doc).read_text(encoding='utf-8'))
        self.assertEqual(len(cases['groups']),22)
        steps=[x for group in cases['groups'] for x in group['steps']]
        self.assertEqual(len(steps),82)
        self.assertEqual(sum(x['response'] is None for x in steps),16)
        want=[t[key] for t in cases['groups'][0]['steps'][:2] for key in ('request','response')]
        rows=re.findall(r'^[→←] ([0-9a-f]{2} [0-9a-f]{2})   ([0-9a-f]+)$',wire,re.M)
        self.assertEqual([body for _,body in rows],want)
        for prefix,body in rows:
            self.assertEqual(int.from_bytes(bytes.fromhex(prefix),'big'),len(bytes.fromhex(body)))
        tests=(ROOT/'docs/TESTING.md').read_text(encoding='utf-8')
        self.assertIn(spec['sample']['sha256'],tests)
        for i in range(1,13):
            self.assertIn('|T%02d|'%i,tests)

    def test_manual_links(self):
        rows=set(review.allowed(ROOT))
        for name in sorted(s for s in rows if s.endswith('.md')):
            doc=ROOT/name
            source=doc.read_text(encoding='utf-8')
            for line in source.splitlines():
                if not line.startswith('```'):
                    self.assertEqual(line.count('`')%2,0,(name,line))
            for link in re.findall(r'\]\(([^)]+)\)',source):
                if link.startswith('https://'):
                    continue
                target,_,fragment=link.partition('#')
                path=(doc.parent/target).resolve() if target else doc
                local=path.relative_to(ROOT).as_posix()
                if path.is_dir():
                    self.assertTrue(any(f.startswith(local+'/') for f in rows),link)
                    continue
                self.assertIn(local,rows,link)
                if fragment:
                    self.assertIn('id="'+fragment+'"',path.read_text(encoding='utf-8'))

    def test_source_only_reproducible(self):
        with tempfile.TemporaryDirectory() as folder:
            here=Path(folder)
            first=here/'a.zip'
            count,sha=review.export(first)
            second=here/'b.zip'
            self.assertEqual(review.export(second),(count,sha))
            self.assertEqual(first.read_bytes(),second.read_bytes())
            with self.assertRaises(FileExistsError):
                review.export(first)
            with zipfile.ZipFile(first) as archive:
                self.assertEqual(len(archive.namelist()),count+1)
                self.assertIsNone(archive.testzip())
                names=set(review.allowed(ROOT))
                for line in archive.read(review.PREFIX+'SHA256SUMS').decode().splitlines():
                    digest,name=line.split('  ')
                    names.remove(name)
                    data=archive.read(review.PREFIX+name)
                    self.assertEqual(digest,hashlib.sha256(data).hexdigest())
                self.assertFalse(names)

    def test_reject_paths_keys_and_local_address(self):
        with tempfile.TemporaryDirectory() as folder:
            here=Path(folder)
            sample=here/'sample.md'
            for raw in ['/'.join(['','Users','user','secret']),':'.join(['ab']*6),
                        '-----BEGIN '+'PRIVATE KEY-----\n','ghp_'+'z'*40,'v@'+'example.invalid']:
                sample.write_text(raw,encoding='utf-8')
                with self.assertRaises(ValueError):
                    review.read(here,sample.name)
            link=here/'docs'
            link.symlink_to(here,target_is_directory=True)
            with self.assertRaises(ValueError):
                review.read(here,'docs/sample.md')
            for row in ['../file.txt','app/reader.dart','bench/node_modules/src.mjs',
                        'docs/.secrets','tests/serial.key','core/input.bin','docs/out/owner.md']:
                (here/review.LIST).write_text('\n'.join(sorted(review.REQUIRED|{row})),encoding='utf-8')
                with self.assertRaises(ValueError):
                    review.allowed(here)
