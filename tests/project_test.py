# SPDX-License-Identifier: Apache-2.0
"""The local exercise can fail usefully without touching hardware or user files."""
import contextlib
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import fixture
import project


sys.path.insert(0, str(ROOT))
import kit


class FirstRun(unittest.TestCase):
    def test_python_selected_by_idf_gets_actionable_advice(self):
        with patch.object(kit.sys, 'version_info', (3, 9, 6)), self.assertRaisesRegex(ValueError, 'ESP-IDF'):
            kit.preflight()

    def test_optional_tools_are_not_required_for_the_first_exercise(self):
        output = io.StringIO()
        with patch.dict(os.environ, CC='my-cc'), patch.object(kit.shutil, 'which',
                side_effect=lambda name: name == 'my-cc'), contextlib.redirect_stdout(output):
            kit.paths()
        self.assertIn('my-cc found', output.getvalue())
        self.assertIn('idf.py not on PATH', output.getvalue())
        with patch.object(kit.shutil, 'which', return_value=None), self.assertRaisesRegex(ValueError, 'C11'):
            kit.preflight()


class StarterTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name)
        self.src = self.base / 'My recorder'
        with contextlib.redirect_stdout(io.StringIO()):
            project.create(self.src, '가"\\' + '0' * 59, fixture.TONE)
        self.dest = self.base / 'out'

    def test_name_and_sample(self):
        info = project.stage(self.src, self.dest)
        self.assertEqual(info['sha256'], fixture.SHA)
        self.assertIn(r'\x22\x5c', (self.dest/'factory.h').read_text())
        self.assertEqual(len(project.validate('가' * 21 + 'a').encode()), 64)
        for value in ([], None, 7, '', ' \t ', '가' * 22, 'a\nb', 'a\u2067', '\ud800', '\x7f'):
            with self.subTest(value=value), self.assertRaises(ValueError):
                project.validate(value)

    def test_short_config_and_existing_projects(self):
        path = self.src / "device.json"
        current = json.loads(path.read_text())
        self.assertEqual(set(current), {"name"})
        for profile in (False, True):
            item = dict(current, wire=2)
            if profile:
                item["profile"] = "recorder"
            path.write_text(json.dumps(item))
            info = project.stage(self.src, self.base / str(profile), allow_recorder=True)
            self.assertEqual(info["name"], current["name"])
            self.assertEqual(info["recorder"], profile)

    def test_confusing_configuration(self):
        for text in ('{"name":"A","wire":2,"wire":2}', '[]', '{}', '{"name":"ok","extra":true}',
                     *(json.dumps({'name': 'ok', 'wire': value}) for value in (True, 1, '2', 2.0)),
                     '{"wire":2,"name":"name","path":"local"}'):
            (self.src/'device.json').write_text(text)
            with self.subTest(text=text), self.assertRaises(ValueError):
                project.stage(self.src, self.dest)
            self.assertFalse(self.dest.exists())

    def test_files_stay_separate(self):
        with self.assertRaises(ValueError):
            project.create(self.src, 'Another', fixture.TONE)
        with self.assertRaises(ValueError):
            project.stage(self.src, self.src)
        self.dest.mkdir()
        held = self.dest / 'factory.h'
        held.write_bytes(b'existing')
        with self.assertRaises(FileExistsError):
            project.stage(self.src, self.dest)
        self.assertEqual(held.read_bytes(), b'existing')

    def test_no_links(self):
        for path in (self.src, self.src / 'sample.opus', self.src / 'source.c', self.src / 'device.json'):
            original = path.with_suffix('.held')
            path.rename(original)
            path.symlink_to(original)
            with self.subTest(path=path), self.assertRaises(ValueError):
                project.stage(self.src, self.dest)
            path.unlink()
            original.rename(path)
        os.link(self.src / 'source.c', self.base / 'other.c')
        with self.assertRaises(ValueError):
            project.stage(self.src, self.dest)

    def test_missing_broken_or_stalled_replies(self):
        for action, problem in (
            ("print('bad reply')", ValueError),
            (r"import os; os.write(1,b'\x00\x06a')", ValueError),
            ("import time; time.sleep(30)", TimeoutError),
        ):
            code = "import sys; sys.stdin.buffer.read(2); " + action
            with self.subTest(action=action), subprocess.Popen(
                    [sys.executable, '-I', '-S', '-c', code], stdin=subprocess.PIPE,
                    stdout=subprocess.PIPE) as peer:
                with self.assertRaises(problem):
                    project.exercise(peer, 'test', b'', timeout=0.8)
                self.assertIsNotNone(peer.poll())

    def test_recorder_is_explicit_and_only_used_by_the_local_exercise(self):
        other = self.base / 'Local practice'
        with contextlib.redirect_stdout(io.StringIO()):
            project.create(other, '시험 기기', fixture.TONE, recorder=True)
        self.assertEqual(json.loads((other / 'device.json').read_text()),
                         dict(name='시험 기기', profile='recorder'))
        self.assertEqual((other / 'source.c').read_bytes(),
                         (ROOT / 'examples/recorder/source.c').read_bytes())
        # The radio and single-file builds both use the default stage().
        with self.assertRaisesRegex(ValueError, 'host'):
            project.stage(other, self.dest)
        self.assertFalse(self.dest.exists())
        info = project.stage(other, self.dest, allow_recorder=True)
        self.assertTrue(info['recorder'])
        self.assertEqual(info['name'], '시험 기기')
        self.assertTrue((self.dest / 'sample.opus').read_bytes() == fixture.TONE.read_bytes())

    def test_unknown_profiles_and_overrides_are_rejected(self):
        for extra in ({'profile': False}, {'profile': None}, {'profile': ['recorder']},
                      {'profile': 'recorder', 'grant': 'all'}, {'profile': 'unknown'},
                      {'profile': 'recorder', 'path': '.'}):
            config = dict(name='test', wire=2, **extra)
            (self.src/'device.json').write_text(json.dumps(config))
            with self.subTest(config=config), self.assertRaises(ValueError):
                project.stage(self.src, self.dest, allow_recorder=True)
            self.assertFalse(self.dest.exists())

    def test_optimized_mode_does_not_report_success(self):
        result = subprocess.run([sys.executable, '-O', '-B', ROOT/'kit.py', 'check'],
                                capture_output=True, timeout=10)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b'PYTHONOPTIMIZE', result.stderr)


if __name__ == '__main__':
    unittest.main()
