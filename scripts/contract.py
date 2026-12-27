# SPDX-License-Identifier: Apache-2.0
"""Exercise command shapes and rejection rules across three independent runtimes."""
from pathlib import Path
import hashlib
import json
import os
import random
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "reference/python"))
import lxwire as lx


def cases():
    def row(seq, wire, ok):
        return [seq, wire.hex(), ok]
    valid = []
    for op, shape in enumerate(lx.ARGS):
        seq = 2 if op else 1
        args = [{'u':1,'i':bytes(range(16)),'b':b'payload','h':bytes(range(32))}[v] for v in shape]
        valid.append(row(seq, lx.encode([2,seq,op,*args]), True))
    for n in [0, 23, 24, 255, 256, 65535, 65536, 100000, 2**32-1, 2**32, lx.MAX]:
        valid.append(row(3, lx.encode([2,3,2,bytes(16),1,2,n,4096]), True))
    bad = ['83010100', '83020101','841802010001','9f020100ff','8302010011','8302180100',
           '8302021b8000000000000000','8302021b00000001000000','8302021b000000000000ffff',
           '8402020e5f40ff','8402020e79000141','83020220','830202f5','830202c1',
           '830202a0','8402020e5b7fffffffffffffff','8402020ea0','8402020e5a00001001']
    invalid = [row(1 if i < 6 else 2, bytes.fromhex(h), False) for i,h in enumerate(bad)]
    for seq, hx, _ in valid[:len(lx.ARGS)]:
        raw = bytes.fromhex(hx)
        invalid += [row(seq,raw[:-1],False),row(seq,raw+b'0',False),row(seq+1,raw,False)]
    return valid + invalid


def check():
    fixture = ROOT/'protocol/cases.json'
    if '--write' in sys.argv:
        fixture.write_text(json.dumps(cases(),indent=1)+'\n')
    tests = json.loads(fixture.read_text())
    if tests != cases():
        raise ValueError('Frozen fixtures and reference encoding differ')
    if hashlib.sha256((ROOT/'vectors/ten-seconds.opus').read_bytes()).hexdigest() != lx.PROFILE['sample']['sha256']:
        raise ValueError('sample')
    tests += [[2,lx.encode([2,2,15,bytes(4096)]).hex(),True],[2,'ff'*4609,False]]
    rnd = random.Random(20261225)
    for _ in range(500):
        seq,h,_ok = rnd.choice(tests[:31])
        raw = bytearray.fromhex(h)
        raw[rnd.randrange(len(raw))] ^= rnd.randrange(1,256)
        tests.append([seq,raw.hex(),None])
    expected = []
    for i,(seq,h,valid) in enumerate(tests):
        try:
            raw = lx.encode(lx.request(bytes.fromhex(h),seq)).hex()
        except ValueError:
            raw = '-'
        if valid is not None and raw != (h if valid else '-'):
            raise ValueError(('Python', i, h[:50]))
        expected.append(raw)
    stdin = ''.join(f'{seq} {h}\n' for seq,h,_ in tests)
    with tempfile.TemporaryDirectory() as d:
        binary = Path(d)/'wire'
        flags = ['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if '--sanitize' in sys.argv else []
        subprocess.run([os.getenv('CC','cc'),'-std=c11','-Wall','-Wextra','-Werror','-Iinclude',*flags,
                        'tests/wire.c','lx_wire.c','-o',binary],cwd=ROOT,check=True)
        commands = [([binary],ROOT)]
        if '--no-dart' not in sys.argv:
            commands.append((['dart','run','tool/wire.dart'],ROOT/'dart'))
        for cmd, cwd in commands:
            got = subprocess.run(cmd,cwd=cwd,text=True,input=stdin,stdout=subprocess.PIPE,check=True).stdout.splitlines()
            if len(got)!=len(expected):
                raise ValueError('Missing response')
            for i,(left,right) in enumerate(zip(got,expected)):
                if left != right:
                    raise ValueError((cmd[0], i, left[:50], right[:50]))
    clients='C, Python' if '--no-dart' in sys.argv else 'C, Dart, Python'
    print(f'{clients}: {len(tests)} canonical wire/rejection cases OK')


if __name__ == '__main__':
    check()
