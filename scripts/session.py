# SPDX-License-Identifier: Apache-2.0
"""Exercise the file-backed C provider using the Python wire client."""
from contextlib import contextmanager
from pathlib import Path
import argparse
import hashlib
import os
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "reference/python"))
import lxwire as lx

SAMPLE = ROOT / 'vectors/ten-seconds.opus'


@contextmanager
def harness(exe, count=1, fault='normal', grants=32767, sample=SAMPLE):
    with subprocess.Popen([exe, str(count), fault, str(grants), sample],
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE) as p:
        def exchange(body):
            p.stdin.write(len(body).to_bytes(2, 'big') + body)
            p.stdin.flush()
            prefix = p.stdout.read(2)
            assert len(prefix) == 2, (fault, p.poll())
            length = int.from_bytes(prefix, 'big')
            reply = p.stdout.read(length)
            assert length == len(reply)
            return reply
        try:
            yield exchange
        finally:
            p.stdin.close()
            assert p.wait(timeout=8) == 0, fault


def status(code, fn, *args):
    try:
        fn(*args)
    except OSError as error:
        assert error.errno == code, (error, args)
    else:
        raise AssertionError(('unexpected success', code, args))


def pages(exe, counts):
    for count in counts:
        with harness(exe, count) as exchange:
            r = lx.Reader(exchange)
            assert r.count == count and r.medium == bytes([1]) + bytes(15)
            have = 0
            for index, row in r.rows():
                assert index == have and row[0] == (index+1).to_bytes(16, 'little')
                assert row[5] == f'신호 {index}' and row[2] == (1 << 39)
                have += 1
            assert have == count
            assert r.call(8, 37, count, 1) == [37, count, count, []]
            for start, limit in [(count+1, 1), (0, 0), (0, 13), (lx.MAX, 1)]:
                status(5, r.call, 8, 37, start, limit)
            status(5, r.call, 1, 37, count)
            status(4, r.call, 1, 38, 0)
            if count:
                expected, = r.call(1, 37, count-1)
                assert expected == row
                assert r.call(3) == []
                status(4, r.call, 2, *row[:3], 0, 1)
            print('sequential and random access:', have, flush=True)


def faults(exe):
    with harness(exe, 2, 'torn'):
        pass
    for name, code in [('change', 4), ('flip', 13), ('swap', 13), ('invalid-row', 6),
                       ('lose-track', 2), ('track', 2)]:
        with harness(exe, 2, name, 1 if name == 'track' else 32767) as exchange:
            r = lx.Reader(exchange)
            status(code, r.call, 8, r.generation, 0, 2)
    for name, code in [('switch', 4), ('lost', 2), ('recording', 11), ('removed', 12), ('power', 14)]:
        with harness(exe, 1, name) as exchange:
            r = lx.Reader(exchange)
            row, = r.call(1, 37, 0)
            status(code, r.call, 2, *row[:3], 0, 1)
            if name == 'lost':
                assert not exchange(lx.encode([2, 4, 9]))
            else:
                status(4, r.call, 2, *row[:3], 0, 1)
    for name in ('backwards', 'stereo'):
        with harness(exe, 1, name) as exchange:
            r = lx.Reader(exchange)
            assert r.call(4)[:2] == [16000, 320]
            status(6, r.call, 5)
            status(2, r.call, 5)
    with harness(exe, 1, 'wide') as exchange:
        r = lx.Reader(exchange)
        row, = r.call(1, 37, 0)
        for pos in (2**32-2, 2**32, 2**33+23, lx.MAX-1):
            start, data = r.call(2, *row[:3], pos, 4096)
            assert start == pos and data == bytes((i ^ (i >> 32)) & 255
                                                  for i in range(pos, min(pos+4096, lx.MAX)))
        for pos, size in ((lx.MAX, 1), (0, 0), (0, 4097)):
            status(5, r.call, 2, *row[:3], pos, size)
    for first in ([1, 1, 0], [2, 1, 4], [2, 2, 0]):
        with harness(exe) as exchange:
            assert not exchange(lx.encode(first))
            assert not exchange(lx.encode([2, 1, 0]))
    with harness(exe) as exchange:
        lx.Reader(exchange)
        assert not exchange(lx.encode([2, 1, 0]))
    print('stale, corrupt, torn and revoked views rejected, 64-bit offsets verified')


def controls(exe):
    with harness(exe) as exchange:
        r = lx.Reader(exchange)
        status(1, r.call, 65537)
        info = r.describe()
        assert info['model']=='Signal' and info['wake']==9 and info['ranges'][1]==(0,100,5)
        assert info['ranges'][6]==(0,3600,1) and info['suffix']==bytes([17,34])
        assert info['choices']=={7:(1,15,30,45,60,75,90,100)}
        assert r.call(11,7)==[7,10]  # previous value is readable but no longer selectable
        status(5,r.call,12,7,10)
        assert r.call(11,7)==[7,10]
        assert r.call(12,7,30)==[7,30]
        assert r.activity()['available']==r.grants
        card=r.catalog()
        assert card['count']==100000 and card['free']==2**32 and card['newest']==100000
        for offset in (-840,540,840):
            r.local_clock(1767000000000,offset)
            assert r.call(10)[-2]==1767000000000
        status(5,r.call,25,0,840)
        status(5,r.call,25,1,1681)
        status(5, r.call, 12, 1, 73)
        assert r.call(11, 1)==[1,0]
        for key, high in enumerate([100, 8, 100, 1, 2, 3600, 100, 100, 1, 3], 1):
            status(5, r.call, 12, key, high+1)
            assert r.call(12, key, high) == [key, high] == r.call(11, key)
        status(5, r.call, 12, 2, 0)
        status(1, r.call, 11, 11)
        now = 1766631012123
        assert r.call(13, now) == [now]
        assert r.call(10)[-2:] == [now, r.grants]
        assert r.call(4)[-1] == 21
        assert r.catalog()['current']==100001
        live = r.activity()
        assert live['frames']==21 and live['capture'][1]==11 and live['available']==6
        status(3, r.call, 1, 37, 0)
        for i in range(21, 24):
            assert r.call(5) == [i, int(i == 23), [bytes.fromhex('f8ffff')]]
        status(2, r.call, 5)
        assert r.call(6) == []
        row, = r.call(1, 37, 0)
        status(4, r.call, 16, *row[:3], bytes(32))
        assert r.call(1, 37, 0) == [row]
        assert r.call(16, *row[:3], row[4]) == []
        assert r.call(9)[0] == 0
        status(4, r.call, 8, 37, 0, 1)
        assert r.call(7) == []
        assert not exchange(lx.encode([2, r.seq+1, 0]))
    peer=bytes([42])*32
    with harness(exe,grants=65535) as exchange:
        r=lx.Reader(exchange)
        assert r.invite(peer,1)==120000
        status(2,r.call,22,peer,8192)
        status(2,r.call,22,peer,32768)
        status(5,r.call,22,bytes(32),1)
        status(5,r.call,22,peer,0)
        status(5,r.call,22,peer,1<<48)
        status(9,r.call,23,peer)
        assert r.confirm_trial(bytes([70])*32)
    with harness(exe,grants=32769) as exchange:
        r=lx.Reader(exchange)
        status(2,r.call,22,peer,4)
        status(2,r.call,23,peer)
    with harness(exe,grants=32767) as exchange:
        status(2,lx.Reader(exchange).call,22,peer,1)
    with harness(exe, 1, 'minimal') as exchange:
        r=lx.Reader(exchange)
        status(1, r.describe)
        status(1, r.activity)
        status(1, r.catalog)
        status(1, r.local_clock, 1, 0)
        assert r.call(10)[4]==80
    with harness(exe, 1, 'bad-catalog') as exchange:
        status(6, lx.Reader(exchange).catalog)
    with harness(exe, 1, 'bad-activity') as exchange:
        status(6, lx.Reader(exchange).activity)
    with harness(exe, 1, 'local-capture', 4) as exchange:
        r=lx.Reader(exchange)
        a=r.activity()
        status(2,r.catalog)
        status(2,r.call,25,1,840)
        assert a['available']==4 and not any(a['capture']) and a['frames']==0 and a['flags']==1
    for mask in (0, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32767):
        with harness(exe, grants=mask) as exchange:
            r = lx.Reader(exchange)
            assert r.grants == mask and r.count == (mask & 1)
            if not mask & 4:
                status(2, r.describe)
                status(2, r.activity)
            for op, arg, need in ((14, b'\x01', 64), (14, b'\x04', 128),
                                  (14, b'\x08',128), (14,b'\x0d\x00'+bytes(120),64),
                                  (14,b'\x0d\x01'+bytes(120),128), (14,b'\x0d\x02'+bytes(120),128),
                                  (15, b'\x64', 256), (15, b'\x63', 512),
                                  (15, b'\x66'+bytes(48), 2048), (15, b'\x67'+bytes(52), 2048),
                                  (17, b'\x02', 4352), (17, b'\x03', 4608),
                                  (18, b'\x00', 8192), (18, b'\x01', 8192)):
                if need & ~mask:
                    status(2, r.call, op, arg)
                elif op == 17:
                    status(6, r.call, op, arg)
                    status(8, r.call, op, bytes([arg[0] | 128]))
                else:
                    assert r.call(op, arg) == [arg]
                    if op == 18 and arg[0]:
                        if mask == 32767:
                            status(3, r.call, 10)
                        assert r.call(19) == []
            for op, value in ((14, b'\x0f'), (15, b'\x66'+bytes(16)), (15, b''), (17, b'\xff')):
                status(1, r.call, op, value)
            assert r.call(19) == []
    print('live, state, settings, clock, deletion, cancel and independent capability gates verified')


def transfer(exe, sample):
    with sample.open('rb') as f:
        digest = hashlib.file_digest(f, 'sha256').digest()
    with harness(exe, sample=sample) as exchange, tempfile.TemporaryFile() as out:
        r = lx.Reader(exchange)
        _, row = next(r.rows())
        assert row[4] == digest
        length = r.download(0, row, out)
        assert length == sample.stat().st_size
        out.seek(0)
        assert hashlib.file_digest(out, 'sha256').digest() == digest
        print('verified streaming read', length, 'bytes')


def resume(exe):
    from io import BytesIO
    raw, peer = SAMPLE.read_bytes(), bytes(range(32))
    with harness(exe) as exchange:
        r = lx.Reader(exchange)
        _, row = next(r.rows())
        marker = r.checkpoint(peer, row)
    for percent in (0, 10, 50, 90, 100):
        with harness(exe) as exchange:
            r = lx.Reader(exchange)
            staged = BytesIO(raw[:len(raw)*percent//100])
            assert r.download(0, row, staged, device=peer, resume=marker) == len(raw)
            assert staged.getvalue() == raw
    with harness(exe) as exchange:
        r = lx.Reader(exchange)
        for old, version, previous, partial in [
            (bytes(32), row, marker, raw[:1]), (peer, [*row[:2], 2, *row[3:]], marker, b''),
            (peer, row, marker[:-1], b''), (peer, row, marker, raw+b'!'),
            (peer, row, marker, b'bad')]:
            try:
                r.download(0, version, BytesIO(partial), device=old, resume=previous)
            except ValueError:
                pass
            else:
                raise AssertionError('stale checkpoint or damaged bytes accepted')
    print('resumed at 0/10/50/90/100 percent, rejected bad metadata, length and content')


def migration(exe):
    with subprocess.Popen([exe,'pipe'],stdin=subprocess.PIPE,stdout=subprocess.PIPE) as p:
        staged=[]
        def read():
            p.stdin.write(bytes([0]))
            p.stdin.flush()
            return p.stdout.read(88)
        def write(frame):
            assert staged and len(frame)<=20
            p.stdin.write(bytes([len(frame)])+frame)
            p.stdin.flush()
            return p.stdout.read(1)==bytes([1])
        phone=bytes([3])+bytes(31)
        device=lx.previous(read,write,phone=phone,rights=5,
                           persist=lambda *v: staged.append(v) is None,expected=bytes([46])+bytes(31))
        assert device==bytes([12])+bytes(31) and staged[0][:3]==(device,phone,5)
        p.stdin.close()
        assert p.wait(timeout=8)==0

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--dart', action='store_true')
    parser.add_argument('--large', type=Path)
    parser.add_argument('--quick', action='store_true')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'session'
        flags = ['-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-Iinclude', '-Irecorder']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer']
        libraries = [] if sys.platform == 'darwin' else ['-Wno-deprecated-declarations', '-lcrypto']
        subprocess.run([os.environ.get('CC','cc'), *flags, 'tests/session.c', 'lx_device.c',
                        'lx_wire.c', 'lx_catalog.c', '-o', exe, *libraries], check=True, cwd=ROOT)
        old=Path(tmp)/'migrate'
        subprocess.run([os.environ.get('CC','cc'), *flags,'lx_migrate.c','tests/migrate.c','-o',old],
                       check=True,cwd=ROOT)
        subprocess.run([old],check=True)
        migration(old)
        if args.dart:
            subprocess.run(['dart','run','tool/migrate.dart',old],cwd=ROOT / 'dart',check=True)
            subprocess.run(['dart','run','tool/product.dart',exe,SAMPLE],cwd=ROOT / 'dart',check=True)
        faults(exe)
        controls(exe)
        resume(exe)
        transfer(exe, SAMPLE)
        pages(exe, [0,1,32,33,1000] + ([] if args.quick else [10000,65535,65536,100000]))
        if args.large:
            transfer(exe, args.large)


if __name__ == '__main__':
    main()
