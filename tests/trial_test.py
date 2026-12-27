# SPDX-License-Identifier: Apache-2.0
"""Only generated data. Nothing here represents a field observation."""
import json
import os
from pathlib import Path
import stat
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import distribution
import trial


def filled():
    sheet = trial.blank()
    sheet.update(lost_records=0, unapproved_access=0)
    for case in sheet['checks']:
        sheet['checks'][case] = 'observed'
    for platform, rows in sheet['connections'].items():
        for i, row in enumerate(rows):
            row.update(mode='physical', level=trial.MINIMUM[platform],
                       board='independent' if i == 0 else 'example',
                       stack='bluez' if i == 0 else 'nimble', att_mtu=185,
                       registered=True, rejected=True, reconnected=True, sample_ok=True)
            row.update({name: 10 + i for name in trial.METRICS})
    for row in sheet['beginners']:
        row.update(mode='physical', platform='ios', seconds=1800, help=0, played=True, blocked='none')
    return sheet


class Trial(unittest.TestCase):
    def test_empty(self):
        sheet = trial.blank()
        report = trial.summary(sheet)
        self.assertEqual(report['decision'], 'incomplete')
        self.assertEqual(report['beginners_within_target'], 0)
        self.assertEqual(report['observations']['ios']['incomplete'], 5)
        self.assertTrue(set(sheet['checks']).issubset(report['missing']))
        self.assertNotEqual(id(sheet['connections']['ios'][0]), id(sheet['connections']['ios'][1]))

    def test_complete_is_only_for_review(self):
        sheet = filled()
        report = trial.summary(sheet)
        self.assertEqual(report['decision'], 'ready for human review')
        self.assertEqual(report['beginners_within_target'], 3)
        self.assertEqual(report['missing'], [])
        self.assertTrue(report['observations']['android']['minimum_observed'])
        self.assertEqual(report['observations']['ios']['metrics']['transfer_ms'],
                         dict(min=10, median=12, max=14))

    def test_simulation_or_incomplete_row_cannot_substitute_for_a_phone(self):
        for k, value in [('mode', 'simulation'), ('level', 25), ('att_mtu', None),
                         ('sample_ok', False), ('registered', False), ('rejected', None),
                         ('reconnected', False), ('min_heap_bytes', 0), ('transfer_ms', 0)]:
            with self.subTest(key=k):
                sheet = filled()
                sheet['connections']['android'][2][k] = value
                self.assertIn('android connections', trial.summary(sheet)['missing'])
        sheet = filled()
        sheet['connections']['ios'].pop()
        self.assertIn('ios connections', trial.summary(sheet)['missing'])
        sheet = filled()
        sheet['connections']['ios'].append(dict(sheet['connections']['ios'][0], sample_ok=False))
        result = trial.summary(sheet)
        self.assertEqual(result['observations']['ios']['failed'], 1)
        self.assertEqual(result['decision'], 'incomplete')

    def test_independent_stack_and_beginner_trials(self):
        for k, value in [('mode', 'simulation'), ('seconds', 1801), ('help', 1),
                         ('played', False), ('blocked', 'approval')]:
            sheet = filled()
            sheet['beginners'][0][k] = value
            self.assertEqual(trial.summary(sheet)['decision'], 'incomplete')
        for key, value in [('board', 'example'), ('stack', 'nimble')]:
            sheet = filled()
            for rows in sheet['connections'].values():
                rows[0][key] = value
            self.assertIn('independent stack', trial.summary(sheet)['missing'])

    def test_real_measurements_and_simulation_never_share_statistics(self):
        sheet = filled()
        rows = sheet['connections']['android']
        rows[0].update(mode='simulation', transfer_ms=123456, sample_ok=False)
        rows[1].update(mode='unverified', transfer_ms=765432)
        result = trial.summary(sheet)['observations']['android']
        self.assertEqual((result['completed'], result['failed'], result['simulated'], result['incomplete']),
                         (3, 0, 1, 1))
        self.assertEqual(result['metrics']['transfer_ms'], dict(min=12, median=13, max=14))

    def test_the_trial_sheet_is_bound_to_the_exact_source_zip(self):
        sheet = trial.blank()
        sdk = distribution.archive(distribution.collect(ROOT))
        self.assertEqual(sheet['sdk_sha256'], distribution.digest(sdk))
        self.assertEqual(sheet['wire'], 2)
        self.assertEqual(set(sheet['checks']), {f'T{i:02d}' for i in range(1, 13)})

    def test_unverified_outcomes_do_not_pass(self):
        for k, value in [('lost_records', 1), ('unapproved_access', None)]:
            sheet = filled()
            sheet[k] = value
            self.assertIn(k, trial.summary(sheet)['missing'])
        for state in ('unverified', 'failed', 'blocked', 'simulation', 'retest'):
            sheet = filled()
            sheet['checks']['T10'] = state
            self.assertIn('T10', trial.summary(sheet)['missing'])

    def test_reject_stale_or_unexpected_values(self):
        for k, value in [('wire', 1), ('schema', 2.0), ('sdk_sha256', '0' * 64),
                         ('sample_sha256', 'other'), ('lost_records', False), ('notes', 'private')]:
            with self.subTest(key=k), self.assertRaises(ValueError):
                trial.summary(dict(filled(), **{k: value}))
        for k, value in [('att_mtu', 22), ('att_mtu', 518), ('registered', 1),
                         ('confirm_ms', -1), ('retries', False), ('level', 15.0), ('name', 'private')]:
            sheet = filled()
            sheet['connections']['ios'][0][k] = value
            with self.subTest(key=k), self.assertRaises(ValueError):
                trial.summary(sheet)

    def test_file_is_local_exclusive_and_bounded(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / 'out' / 'sheet.json'
            trial.create(path)
            if os.name == 'posix':
                self.assertEqual(stat.S_IMODE(path.stat().st_mode) & 0o077, 0)
            original = path.read_bytes()
            with self.assertRaises(FileExistsError):
                trial.create(path)
            self.assertEqual(original, path.read_bytes())
            self.assertEqual(trial.load(path), trial.blank())
            if os.name == 'posix':
                link = path.with_name('link.json')
                link.symlink_to(path)
                with self.assertRaises(ValueError):
                    trial.load(link)
            for raw in (b'{', b'{"wire":1,"wire":2}', b'{"wire":NaN}', b'\xff',
                        b'[' * 5000, b' ' * (trial.MAX_BYTES + 1)):
                path.write_bytes(raw)
                with self.assertRaises(ValueError):
                    trial.load(path)

    def test_output_stays_out_of_bundles(self):
        for path in ('out/observations.json', 'out/notes.md', 'logs/field.json'):
            with self.assertRaises(ValueError):
                distribution.check_name(path)

    def test_cli_reports_missing_without_echoing_unexpected_input(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / 'review.json'
            def cli(*opts):
                return subprocess.run([sys.executable, '-I', '-B', ROOT / 'kit.py', 'trial', path, *opts],
                                      cwd=d, capture_output=True, text=True, timeout=15)
            self.assertEqual(cli('--new').returncode, 0)
            self.assertNotEqual(cli('--new').returncode, 0)
            self.assertEqual(json.loads(cli().stdout)['decision'], 'incomplete')
            self.assertNotEqual(cli('--strict').returncode, 0)
            path.write_text(json.dumps(filled()), encoding='utf-8')
            self.assertEqual(cli('--strict').returncode, 0)
            path.write_text('{"wire":"PRIVATE-SENTINEL"}', encoding='utf-8')
            result = cli('--strict')
            self.assertNotEqual(result.returncode, 0)
            self.assertNotIn('PRIVATE-SENTINEL', result.stdout + result.stderr)


if __name__ == '__main__':
    unittest.main()
