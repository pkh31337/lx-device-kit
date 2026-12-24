# SPDX-License-Identifier: Apache-2.0
"""Create and test an editable, single-file C provider. No implicit radio access."""
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile

import fixture

ROOT = fixture.HERE
RULE = re.compile(r'[\x00-\x1f\x7f-\x9f\u061c\u200b-\u200f\u2028-\u202e\u2066-\u2069\ufeff]')


def validate(name):
    if (not isinstance(name,str) or not name.strip() or len(name.encode('utf-8'))>64 or
            RULE.search(name)):
        raise ValueError('name must be 1..64 UTF-8 bytes, with visible text and no controls')
    return name


def unique(fields):
    if len(dict(fields)) != len(fields):
        raise ValueError('Duplicate JSON property')
    return dict(fields)


def create(dst, name, audio):
    name=validate(name)
    if dst.exists() or dst.is_symlink():
        raise ValueError('Choose a new project directory. Existing paths are never overwritten.')
    data,info=fixture.load_asset(audio)
    dst.mkdir(parents=True,exist_ok=False)
    (dst/'device.json').write_text(json.dumps(dict(wire=1,name=name),ensure_ascii=False,indent=2)+'\n',
                                   encoding='utf-8')
    (dst/'sample.opus').write_bytes(data)
    (dst/'source.c').write_bytes((ROOT/'examples/portable/source.c').read_bytes())
    (dst/'README.md').write_text(
        '# 파일 한 건으로 시작하기\n\n'
        '`device.json`에서 처음 표시할 이름을 정합니다. 보드에 직접 저장한 이름이 우선입니다. '
        '이름은 인증에 쓰지 않습니다. `sample.opus`는 기기에 넣을 모노 시험 파일입니다. '
        '`source.c`에서 목록과 읽기, 닫기를 수정할 수 있습니다.\n\n'
        'SDK의 `kit.py`가 있는 곳에서 `python3 kit.py test-project <프로젝트 폴더>`로 확인합니다. '
        '해당 C 코드를 컴퓨터에서 컴파일하고 실행하므로 신뢰하는 소스에만 사용하세요. '
        '다음 단계는 SDK의 `docs/PORTING.md`를 읽으세요. 시험 키, 개인 녹음과 생성된 바이너리는 커밋하지 마세요.\n',
        encoding='utf-8')
    (dst/'.gitignore').write_text('out/\n*.key\n*.pem\n*.der\n*.bin\n*.elf\n*.log\n',encoding='utf-8')
    print('Created local provider:',dst,'·',info['valid_samples'],'samples')


def stage(src,dst):
    """Use regular files only. Generate the label as escaped bytes, never pasted C/CMake."""
    def file(name, limit):
        path=src/name
        if path.is_symlink() or not path.is_file() or not 0<path.stat().st_size<=limit:
            raise ValueError('Missing, linked or oversized file: '+name)
        return path
    config=json.loads(file('device.json',4096).read_text(encoding='utf-8'),object_pairs_hook=unique)
    if (not isinstance(config,dict) or set(config)!={'wire','name'} or
            type(config['wire']) is not int or config['wire']!=1):
        raise ValueError('Expected wire 1 and name')
    name=validate(config['name'])
    audio,info=fixture.load_asset(file('sample.opus',256*1024))
    source=file('source.c',256*1024).read_bytes()
    dst.mkdir(exist_ok=True,parents=True)
    def put(name, val):
        path=dst/name
        if path.is_symlink():
            raise ValueError('Output must not be a symbolic link')
        if not path.exists() or path.read_bytes()!=val:
            path.write_bytes(val)
    text=''.join('\\x%02x'%b for b in name.encode('utf-8'))
    put('factory.h',('#define LX_FACTORY_NAME "'+text+'"\n').encode('ascii'))
    put('sample.opus', audio)
    put('source.c', source)
    return info


def test(src, sanitizers=False):
    with tempfile.TemporaryDirectory(prefix='lx-port-') as temp:
        out=Path(temp)
        info=stage(src,out)
        fixture.c_include(out/'sample.inc',out/'sample.opus',live=False)
        core=ROOT/'core'
        cmd=shlex.split(os.environ.get('CC','cc'))+[
            '-std=c11','-Wall','-Wextra','-Werror','-O1','-I',str(out),'-I',str(core/'include'),
            str(core/'lx_device.c'),str(out/'source.c'),str(ROOT/'tests/file_smoke.c'),
            '-o',str(out/'test')]
        if sanitizers:
            cmd+=['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer']
        subprocess.run(cmd,cwd=out,check=True)
        subprocess.run([str(out/'test')],cwd=out,timeout=20,check=True)
        print('First file SHA-256:',info['sha256'])
