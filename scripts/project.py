# SPDX-License-Identifier: Apache-2.0
"""Create and test an editable C provider. No implicit radio access."""
import io
import json
import sys
import os
from pathlib import Path
import select
import time
import shlex
import subprocess
import tempfile

import fixture
sys.path.insert(0,str(fixture.HERE/"reference/python"))
try:
    from lxwire import Reader, label
finally:
    # Keep the optional BLE/TLS session separate from scripts/session.py.
    sys.path.pop(0)

ROOT = fixture.HERE


def validate(name):
    try:
        return label(name)
    except ValueError as problem:
        raise ValueError('name must be 1..64 UTF-8 bytes, with visible text and no controls') from problem


def unique(fields):
    if len(dict(fields)) != len(fields):
        raise ValueError('Duplicate JSON property')
    return dict(fields)


def create(dst, name, audio, *, recorder=False):
    name=validate(name)
    if dst.exists() or dst.is_symlink():
        raise ValueError('Choose a new project directory. Existing paths are never overwritten.')
    if Path(audio).is_symlink() or Path(audio).stat().st_nlink != 1:
        raise ValueError('Use a regular, unlinked audio file')
    data,info=fixture.load_asset(audio)
    dst.mkdir(parents=True,exist_ok=False)
    config = dict(name=name)
    if recorder:
        config['profile'] = 'recorder'
    (dst/'device.json').write_text(json.dumps(config,ensure_ascii=False,indent=2)+'\n',
                                   encoding='utf-8')
    (dst/'sample.opus').write_bytes(data)
    example = 'recorder' if recorder else 'portable'
    (dst/'source.c').write_bytes((ROOT/'examples'/example/'source.c').read_bytes())
    intro = (
        '# 컴퓨터에서 저장공간 시험하기\n\n'
        '이 폴더의 `device.json`에서 기기 이름을, `source.c`에서 카드 연결과 상태 보고를 바꿀 수 있습니다. '
        '한 번 실행할 때마다 별도 임시 공간에서 `sample.opus`를 녹음 13건으로 만듭니다. '
        '실제 카드와 무선 연결은 쓰지 않습니다. 이 시험의 승인은 모의 동작입니다. '
        '제품에 설치하지 마세요. 실물에서는 양쪽 승인과 보호된 연결이 필요합니다.\n\n'
        if recorder else
        '# 파일 한 건으로 시작하기\n\n'
        '`device.json`에서 처음 표시할 이름을 정합니다. '
        '이름은 인증에 쓰지 않습니다. `sample.opus`는 기기에 넣을 모노 시험 파일입니다. '
        '`source.c`에서 목록과 읽기, 닫기를 수정할 수 있습니다.\n\n'
    )
    (dst/'README.md').write_text(
        intro +
        ('This is a host-only storage exercise. It creates 13 temporary recordings. '
         'The approvals are simulated. Do not flash this project. ' if recorder else
         'Edit the display name in `device.json`. The source of the file list and reads is `source.c`. ') +
        'From the SDK root, run `python3 kit.py test-project <project-folder>` on reviewed code only. '
        'See `docs/PORTING.en.md`. Keep keys, recordings and binaries out of Git.\n\n' +
        'SDK의 `kit.py`가 있는 곳에서 `python3 kit.py test-project <프로젝트 폴더>`로 확인합니다. '
        '해당 C 코드를 컴퓨터에서 컴파일하고 실행하므로 신뢰하는 소스에만 사용하세요. '
        '다음 단계는 SDK의 `docs/PORTING.md`를 읽으세요. 시험 키, 개인 녹음과 생성된 바이너리는 커밋하지 마세요.\n',
        encoding='utf-8')
    (dst/'.gitignore').write_text('out/\n*.key\n*.pem\n*.der\n*.bin\n*.elf\n*.log\n',encoding='utf-8')
    print('Created local provider:',dst,'·',info['valid_samples'],'samples')


def stage(src,dst, *, allow_recorder=False):
    """Use regular files only. Generate the label as escaped bytes, never pasted C/CMake."""
    if not src.is_dir() or src.is_symlink() or dst.is_symlink() or src.resolve() == dst.resolve():
        raise ValueError('Use separate project and output directories without links')

    def file(name, limit):
        path=src/name
        if (path.is_symlink() or not path.is_file() or path.stat().st_nlink != 1
                or not 0 < path.stat().st_size <= limit):
            raise ValueError('Missing, linked or oversized file: '+name)
        return path
    config=json.loads(file('device.json',4096).read_text(encoding='utf-8'),object_pairs_hook=unique)
    recorder = isinstance(config, dict) and config.get('profile') == 'recorder'
    if recorder and not allow_recorder:
        raise ValueError('Use test-project for this host-only recorder')
    # Older generated projects carry an explicit protocol number. Never
    # silently reinterpret a foreign format, a boolean or a string.
    keys = {'name','profile'} if recorder else {'name'}
    if not isinstance(config, dict) or set(config) not in (keys, keys | {'wire'}):
        raise ValueError('Check device.json. Use name and, for a recorder, profile.')
    if 'wire' in config and (type(config['wire']) is not int or config['wire'] != 2):
        raise ValueError('This project uses an incompatible protocol. Check the SDK version.')
    name=validate(config['name'])
    audio,info=fixture.load_asset(file('sample.opus',256*1024))
    source=file('source.c',256*1024).read_bytes()
    dst.mkdir(exist_ok=True,parents=True)
    def put(name, val):
        path=dst/name
        with path.open('xb') as output:
            output.write(val)
    text=''.join('\\x%02x'%b for b in name.encode('utf-8'))
    put('factory.h',('#define LX_FACTORY_NAME "'+text+'"\n').encode('ascii'))
    put('sample.opus', audio)
    put('source.c', source)
    return dict(info, name=name, recorder=recorder)


def with_reader(peer, check, timeout=10):
    """One bounded response at a time. A faulty callback must not hang the first exercise."""
    def exchange(data):
        # All requests here fit in one atomic pipe write, with no queued requests.
        if len(data) > 510:
            raise ValueError('Unexpected local request size')
        if not select.select([], [peer.stdin], [], timeout)[1]:
            raise TimeoutError('The local provider stopped reading requests')
        peer.stdin.write(len(data).to_bytes(2, 'big') + data)
        peer.stdin.flush()
        end = time.monotonic() + timeout

        def take(n):
            buf = bytearray()
            while len(buf) < n:
                wait = end - time.monotonic()
                if wait <= 0 or not select.select([peer.stdout], [], [], wait)[0]:
                    raise TimeoutError('No complete response from source.c within the time limit')
                block = os.read(peer.stdout.fileno(), n - len(buf))
                if not block:
                    raise ValueError('Missing or incomplete response from source.c')
                buf.extend(block)
            return bytes(buf)

        size = int.from_bytes(take(2), 'big')
        if not 0 < size <= 4608:
            raise ValueError('Invalid reply length')
        return take(size)

    try:
        check(Reader(exchange))
        peer.stdin.close()
        if peer.wait(timeout=timeout):
            raise ValueError('Provider failed')
    finally:
        if peer.poll() is None:
            peer.kill()
            peer.wait()


def exercise(peer, name, expected, timeout=10):
    def check(reader):
        if reader.caps != 1 or reader.grants != 1 or reader.count != 1 or reader.name != name:
            raise ValueError('Unexpected profile')
        [(index, row)] = reader.rows()
        sink = io.BytesIO()
        reader.download(index, row, sink)
        if sink.getvalue() != expected:
            raise ValueError('Wrong sample')
        try:
            reader.call(4)
        except OSError as error:
            if error.errno != 1:
                raise
        else:
            raise ValueError('Unexpected live access')
    with_reader(peer, check, timeout)


def test(src, sanitizers=False):
    with tempfile.TemporaryDirectory(prefix='lx-port-') as temp:
        out=Path(temp)
        info=stage(src,out,allow_recorder=True)
        fixture.c_include(out/'sample.inc',out/'sample.opus',live=False)
        if info['recorder']:
            from recorder_project import test_recorder
            test_recorder(out, info, sanitizers)
            return
        core=ROOT
        cmd=shlex.split(os.environ.get('CC','cc'))+[
            '-std=c11','-Wall','-Wextra','-Werror','-O1','-I',str(out),'-I',str(core/'include'),
            str(core/'lx_device.c'),str(core/'lx_wire.c'),str(out/'source.c'),str(ROOT/'tests/portable.c'),
            '-o',str(out/'test')]
        if sanitizers:
            cmd+=['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer']
        name = info['name']
        subprocess.run(cmd, cwd=out, check=True, timeout=120)
        with subprocess.Popen([out/'test', '--test'], cwd=out, stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE) as peer:
            exercise(peer, name, (out/'sample.opus').read_bytes())
        print('OK',name,info['bytes'],'bytes',info['valid_samples'],'samples',info['sha256'])
