# SPDX-License-Identifier: Apache-2.0
"""The export boundary has no wildcard, discovery or release command."""
import io
import os
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import distribution as package


class ExportTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name) / 'test'
        self.root.mkdir()

    def test_relative_paths(self):
        for invalid in ['../file.py', '.git/info/data.c', '/tmp/data.c', 'a//b.c', 'C:\\notes.md',
                        'a/../valid.c', 'a/./doc.md', 'a/notes.md.', 'AUX.c', 'a.b/nul.md',
                        'a /.c', 'probe.elf', '.dart_tool/credentials.json', 'vectors/another.opus',
                        'foo/../LICENSE', 'lib/secret.pem', 'app.py\n', 'test.py:stream', '∕code.c']:
            with self.subTest(name=invalid), self.assertRaises(ValueError):
                package.check_name(invalid)

    def test_no_links(self):
        parent = self.root.parent
        external = parent / 'outside.c'
        external.write_text('int x;\n')
        os.symlink(external, self.root / 'a.c')
        os.symlink(parent, self.root / 'via')
        os.link(external, self.root / 'b.c')
        for name in ['a.c', 'via/outside.c', 'b.c']:
            with self.subTest(name=name), self.assertRaises(ValueError):
                package.get_file(self.root, name)

    def test_reject_identifiers_and_unexpected_bytes(self):
        for value in ['-----BEGIN ' + 'PRIVATE KEY-----', 'ghp' + '_' + 'a'*25,
                      '/Us' + 'ers/name/file', ':'.join(['aa']*6), 'bad\x00file', 'bidi\u202e',
                      '', 'x' * (package.LIMIT + 1)]:
            (self.root / 'test.py').write_text(value, encoding='utf-8')
            with self.assertRaises(ValueError):
                package.get_file(self.root, 'test.py')
        (self.root / 'vectors').mkdir()
        (self.root / package.TONE).write_bytes(b'OggS')
        with self.assertRaises(ValueError):
            package.get_file(self.root, package.TONE)
        for text in ('<svg><script/></svg>', '<svg onload="x"/>', '<svg><image/></svg>'):
            (self.root / 'a.svg').write_text(text)
            with self.assertRaises(ValueError):
                package.get_file(self.root, 'a.svg')

    def test_archive_is_source_only_and_reproducible(self):
        original = package.collect(package.ROOT)
        data = package.archive(original)
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            self.assertIsNone(archive.testzip())
            self.assertEqual(archive.namelist(), sorted(original))
            archive.extractall(self.root)
        (self.root / '.env').write_text('local only')
        (self.root / 'extra.c').write_text('int private;')
        self.assertEqual(data, package.archive(package.collect(self.root)))
        out = self.root.parent / 'candidate.zip'
        package.emit(out, data)
        with self.assertRaises(FileExistsError):
            package.emit(out, b'')
        self.assertEqual(out.read_bytes(), data)
        (self.root / 'kit.py').unlink()
        with self.assertRaises(FileNotFoundError):
            package.collect(self.root)

    def test_offline_references(self):
        data = {'docs/intro.md': b'<a id="start"></a>\n![demo](a.svg)', 'docs/a.svg': b'<svg/>'}
        def links(text):
            package.check_links(dict(data, **{'README.md': text.encode()}))
        links('[start](docs/intro.md#start)')
        links('[examples](docs/)')
        for text in ['[A](docs/missing.md)', '[A](docs/intro.md#missing)', '[A](../outside)',
                     '![external](https://example.org/a.svg)', '[A](//example.org)', '[A](file:///docs/)']:
            with self.subTest(text=text), self.assertRaises(ValueError):
                links(text)

    def test_only_reviewed_app_images(self):
        with self.assertRaises(ValueError):
            package.check_name("docs/screens/user.png")
        name = "docs/screens/summary-ko.png"
        for src in (name, 'docs/screens/other.png', 'https://example.org/image'):
            tag = f'<img src="{src}" alt="Summary" width="100%">'.encode()
            gallery = {'README.md': tag, name: b'image'}
            if src == name:
                package.check_links(gallery)
            else:
                with self.assertRaises(ValueError):
                    package.check_links(gallery)
        raw = package.get_file(package.ROOT, name)
        (self.root / name).parent.mkdir(parents=True)
        (self.root / name).write_bytes(raw + b'extra')
        with self.assertRaises(ValueError):
            package.get_file(self.root, name)

    def test_manifest_ambiguity(self):
        content = (package.ROOT / package.MANIFEST).read_text()
        for bad in (content + 'kit.py\n', 'A.c\na.c\n' + content,
                    content.replace('LICENSE\n', ''), 'z.c\na.c\n' + content):
            (self.root / package.MANIFEST).write_text(bad)
            with self.assertRaises(ValueError):
                package.collect(self.root)


if __name__ == '__main__':
    unittest.main()
