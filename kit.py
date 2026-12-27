#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""LX Device Kit. Run from any directory. Only install writes a board, after local confirmation."""
import argparse
from pathlib import Path
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / 'scripts'))
sys.dont_write_bytecode = True
import fixture
import project
import native


def sample(library=None):
    body, info = fixture.load_asset(fixture.TONE)
    if info['sha256'] != fixture.SHA or info['valid_samples'] != 160000:
        raise ValueError('Use the supplied synthetic sample')
    if library:
        fixture.decode(body, info, library)
    print('Opus, mono, 16 kHz /', info['bytes'], 'bytes /', info['valid_samples'], 'valid samples')
    print('SHA-256', info['sha256'])


def run(name, *args):
    subprocess.run([sys.executable, '-B', ROOT / 'scripts' / (name + '.py'), *args], cwd=ROOT, check=True)


def preflight():
    if sys.version_info < (3, 11):
        raise ValueError('Use Python 3.11 or newer for kit.py. If ESP-IDF selected an older Python, '
                         'keep IDF active and run kit.py with the full path to a newer Python. See docs/FIELD.md.')
    if not shutil.which(os.environ.get('CC', 'cc')):
        raise ValueError('For the first exercise, install a C11 compiler or set CC to its executable.')


def paths():
    print('Python', sys.version.split()[0], '(3.11 or newer required for the first exercise)')
    name = os.environ.get('CC', 'cc')
    print(name, 'found' if shutil.which(name) else 'not on PATH')
    print('Optional tools for further exercises')
    for name in ['dart', 'cmake', 'idf.py', 'pkg-config']:
        print(name, 'found' if shutil.which(name) else 'not on PATH')
    preflight()


def check(args):
    preflight()
    sample()
    run('generate')
    import recording
    recording.run()
    run('console')
    with tempfile.TemporaryDirectory() as temp:
        exe = Path(temp) / 'inmp441'
        subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-Wall', '-Wextra', '-Werror',
                        'tests/inmp441.c', '-o', exe], cwd=ROOT, check=True)
        subprocess.run([exe], timeout=5, check=True)
    print('INMP441 left channel and signed PCM conversion OK')
    subprocess.run([sys.executable, '-B', 'tests/project_test.py'], cwd=ROOT, check=True)
    subprocess.run([sys.executable, '-B', 'tests/trial_test.py'], cwd=ROOT, check=True)
    subprocess.run([sys.executable, '-B', '-m', 'unittest', 'test_provider', 'test_first_owner',
                    'test_handoff', 'test_apple_pipe', 'test_bench'], cwd=ROOT / 'reference/python', check=True)
    extra = ['--sanitize'] if args.sanitize else []
    run('contract', *extra, *([] if args.dart else ['--no-dart']))
    with tempfile.TemporaryDirectory() as d:
        folder = Path(d) / 'starter'
        project.create(folder, 'My Device', fixture.TONE)
        project.test(folder, args.sanitize)
    if args.dart:
        subprocess.run(['dart', 'run', 'bin/first_record.dart'], cwd=ROOT / 'dart', check=True)
    if args.full:
        with tempfile.TemporaryDirectory() as d:
            folder = Path(d) / 'recorder'
            project.create(folder, 'Practice recorder', fixture.TONE, recorder=True)
            project.test(folder, args.sanitize)
        run('session', *extra, *(['--dart'] if args.dart else []))
        run('volume', *extra)
        run('bulk', *extra)
        run('capture', *extra)
    print('LX Device Kit checks passed')


def python_port():
    import shlex
    examples = ['test_provider', 'test_link', 'test_apple_pipe', 'test_studio', 'test_bench', 'test_desktop']
    if sys.platform == 'darwin':
        examples.append('test_macos')
    subprocess.run([sys.executable, '-B', '-m', 'unittest', '-v', *examples],
                   cwd=ROOT / 'reference/python', check=True)
    if os.name != 'posix':
        raise ValueError('The local TLS fixture requires owner-only POSIX files')
    with tempfile.TemporaryDirectory(prefix='lx-port-') as d:
        launch = Path(d) / 'provider'
        command = [sys.executable, '-B', str(ROOT / 'tests/python_peer.py')]
        launch.write_text('#!/bin/sh\nexec ' + shlex.join(command) + ' "$@"\n', encoding='utf-8')
        launch.chmod(0o700)
        subprocess.run(['dart', 'run', 'tool/interop.dart', launch, '--python'], cwd=ROOT / 'dart', check=True)


def arduino_component(path):
    root = path.resolve()
    version = root / 'cores/esp32/esp_arduino_version.h'
    if root.name != 'arduino' or not (root / 'CMakeLists.txt').is_file() or not version.is_file():
        raise ValueError('Use a local Arduino-ESP32 3.3.7 component in a directory named arduino')
    macros = version.read_text(encoding='utf-8')
    for name, number in zip(('MAJOR', 'MINOR', 'PATCH'), (3, 3, 7)):
        lines = re.findall(r'^#define[ \t]+ESP_ARDUINO_VERSION_' + name + r'[ \t]+([0-9]+)\s*$', macros, re.M)
        if lines != [str(number)]:
            raise ValueError('Use Arduino-ESP32 3.3.7 for this example')
    return root


def board(args):
    profiles = [args.mode] if args.mode != 'basic' else []
    if args.arduino:
        if args.mode not in ('basic', 'inmp441') or args.project:
            raise ValueError('Arduino supports basic or inmp441 on the reference board only')
        args.arduino = arduino_component(args.arduino)
        profiles += ['arduino']
    if args.project and args.mode not in ('basic', 'button'):
        raise ValueError('The generated provider exports one file only')
    if os.name != 'nt' and not shutil.which('idf.py'):
        raise ValueError('Activate the ESP-IDF 5.5.6 environment first')
    src = ROOT / 'examples/esp32s3'
    dest = args.out.absolute()
    if dest.exists() or dest.is_symlink():
        raise ValueError('Use a new build directory. Inputs and artifacts must not overlap.')
    dest.mkdir(mode=0o700, parents=True)
    settings = [src / 'sdkconfig.defaults', *(src / ('sdkconfig.' + item) for item in profiles)]
    entry = native.idf_command() if os.name == 'nt' else ['idf.py']
    cmd = [*entry, '-B', dest, '-DSDKCONFIG=' + (dest / 'sdkconfig').as_posix(),
           '-DSDKCONFIG_DEFAULTS=' + ';'.join(item.as_posix() for item in settings)]
    if args.mode in ('inmp441', 'pdm'):
        import codec
        cmd += ['-DLX_CODEC=' + codec.stage(dest)]
    if args.project:
        project.stage(args.project, dest / 'provider')
        cmd += ['-DLX_PROVIDER=' + str(dest / 'provider')]
    if args.arduino:
        cmd += ['-DLX_ARDUINO=' + str(args.arduino.resolve())]
    subprocess.run([*cmd, 'build'], cwd=src, check=True,
                   env=dict(os.environ, IDF_COMPONENT_MANAGER='0'))
    from board_check import verify
    verify(dest, args.mode, bool(args.project))
    if args.action == 'install':
        native.install(dest, args.port)


def main():
    if not __debug__ or os.environ.get('PYTHONOPTIMIZE', '') not in ('', '0'):
        raise ValueError('Run without -O and unset PYTHONOPTIMIZE so checks stay enabled')
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='action', required=True)
    sub.add_parser('doctor')
    sub.add_parser('python-port', help='Test simulated BlueZ and the independent Python endpoint with Dart')
    sub.add_parser('sample').add_argument('--opus', type=Path, help='Optional trusted libopus for decoding')
    p = sub.add_parser('check')
    p.add_argument('--sanitize', action='store_true')
    p.add_argument('--dart', action='store_true', help='Include Dart protocol checks')
    p.add_argument('--full', action='store_true', help='Also run storage, audio and large catalog (needs Dart and Opus)')
    p = sub.add_parser('new')
    p.add_argument('path', type=Path)
    p.add_argument('--name', default='My Device')
    p.add_argument('--sample', type=Path, default=fixture.TONE)
    p.add_argument('--recorder', action='store_true',
                   help='Start the local multi-file exercise with a disposable practice card')
    p = sub.add_parser('check-recording', help='Compare synthetic capture clocks and reconstruct the test sound')
    p.add_argument('--project', type=Path, help='Also build and test a trusted generated C project')
    p = sub.add_parser('test-project')
    p.add_argument('path', type=Path)
    p.add_argument('--sanitize', action='store_true')
    p = sub.add_parser('interop')
    p.add_argument('--mbedtls', type=Path, required=True)
    p.add_argument('--compiled', type=Path)
    p.add_argument('--project', type=Path)
    p.add_argument('--sanitize', action='store_true')
    p = sub.add_parser('build', help='Build only. Never installs or opens a port.')
    p.add_argument('--mode', choices=['basic','usb','button','pdm','inmp441','live'], default='basic')
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--arduino', type=Path)
    p.add_argument('--project', type=Path)
    p = sub.add_parser('install', help='Windows only. Fresh build, board checks and explicit INSTALL confirmation.')
    p.add_argument('--mode', choices=['basic', 'inmp441'], default='inmp441')
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--port', required=True, type=native.port_name)
    p.add_argument('--arduino', type=Path)
    p.set_defaults(project=None)
    sub.add_parser('monitor', help='Windows serial console, no flash').add_argument('--port', required=True)
    sub.add_parser('ports', help='List connected serial ports, no flash')
    p = sub.add_parser('trial', help='Create or check a local field sheet. No device access or upload.')
    p.add_argument('file', type=Path)
    mode = p.add_mutually_exclusive_group()
    mode.add_argument('--new', action='store_true', help='Create a blank sheet without overwriting a file.')
    mode.add_argument('--strict', action='store_true', help='Exit with an error for incomplete measurements.')
    p = sub.add_parser('audit')
    p = sub.add_parser('bundle')
    p.add_argument('output', type=Path)
    a = parser.parse_args()
    if a.action == 'doctor':
        paths()
    elif a.action == 'python-port':
        python_port()
    elif a.action == 'sample':
        sample(a.opus)
    elif a.action == 'check':
        if a.full:
            a.dart=True
        check(a)
    elif a.action == 'new':
        project.create(a.path, a.name, a.sample, recorder=a.recorder)
    elif a.action == 'check-recording':
        import recording
        recording.run(a.project)
    elif a.action == 'test-project':
        project.test(a.path, a.sanitize)
    elif a.action == 'interop':
        opts = ['--mbedtls', a.mbedtls.resolve()]
        if a.compiled:
            opts += ['--compiled', a.compiled.resolve()]
        if a.project:
            opts += ['--project', a.project.resolve()]
        run('interop', *opts, *(['--sanitize'] if a.sanitize else []))
    elif a.action in ('build', 'install'):
        if a.action == 'install' and (os.name != 'nt' or not sys.stdin.isatty()):
            raise ValueError('Install interactively from ESP-IDF PowerShell on Windows.')
        board(a)
    elif a.action == 'ports':
        subprocess.run([native.idf_command()[0], '-m', 'serial.tools.list_ports'], check=True)
    elif a.action == 'monitor':
        native.console(a.port)
    elif a.action == 'trial':
        import trial
        trial.run(a)
    elif a.action in ('audit', 'bundle'):
        import distribution
        distribution.run(None if a.action == 'audit' else a.output)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError, subprocess.TimeoutExpired) as error:
        sys.exit('LX: ' + str(error))
