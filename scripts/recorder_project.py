# SPDX-License-Identifier: Apache-2.0
"""Build a local port over the shared recorder, then use the Python wire reader."""
import hashlib
import io
import os
import shlex
import subprocess
import sys
import fixture
import project
from volume import module, u, v
from session import status, lx, ROOT

CAP = lx.PROFILE['capabilities']
STATUS = lx.PROFILE['status']
READ = CAP['record.read'] | CAP['analysis.read'] | CAP['copy.read'] | CAP['state.read']
MANAGE = CAP['record.delete'] | CAP['analysis.write'] | CAP['copy.write'] | CAP['copy.delete']


def example(out, sanitize=False):
    """Prepare the same editable project for a host app's integration tests."""
    base = out.resolve()
    src, staged = base / 'practice-source', base / 'practice-build'
    project.create(src, 'Practice recorder', fixture.TONE, recorder=True)
    project.stage(src, staged, allow_recorder=True)
    fixture.c_include(staged / 'sample.inc', staged / 'sample.opus', live=False)
    return build(staged, sanitize)


def build(out, sanitize=False):
    """Only compile the audited host driver and the explicitly staged project."""
    core = ['lx_access.c', 'lx_recorder.c', 'lx_folder.c', 'lx_device.c', 'lx_wire.c',
            'lx_bulk.c', 'lx_folder_bulk.c', 'recorder/network_info.c',
            'recorder/analysis_store.c', 'recorder/deposit_store.c', 'recorder/record_names.c']
    flags = ['-std=gnu11', '-Wall', '-Wextra', '-Werror', '-O1', '-DLX_PRACTICE_HOST',
             '-Iinclude', '-Irecorder', '-I', out]
    if sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    libs = [] if sys.platform == 'darwin' else ['-Wno-deprecated-declarations', '-lcrypto']
    exe = out / 'practice'
    subprocess.run([*shlex.split(os.environ.get('CC', 'cc')), *flags, *core, out/'source.c',
                    'tests/recorder_host.c', *libs, '-o', exe], cwd=ROOT, check=True, timeout=120)
    return exe


def check(r, info, sample, mode):
    active = mode in ('both', 'withdraw')
    assert r.caps == READ | MANAGE and r.grants == (r.caps if active else READ)
    assert r.name == info['name'] and r.count == 13 and any(r.medium)
    digest = hashlib.sha256(sample).digest()
    copy_id = bytes(range(1, 17))
    # The device treats a phone copy as opaque. These temporary bytes are
    # deliberately not an importable phone archive.
    begin = b'a' + copy_id + u(len(sample)) + u(1740000000) + digest + b'\x06sample'
    if mode == 'withdraw':
        status(STATUS['denied'], r.call, 15, begin)
        status(STATUS['denied'], r.call, 15, begin)
        assert r.activity()['available'] == READ
        assert r.call(9)[0] == 13
        assert module(r, b'd\0\0\2')[:2] == bytes(2)
        return

    assert r.activity()['available'] == r.grants and r.describe()['updates'] == 0
    catalog = r.catalog()
    assert catalog['layout'] == 1 and catalog['state'] == 2 and catalog['count'] == 13
    assert catalog['medium'] == r.medium and catalog['recordings'] == len(sample) * r.count
    rows = list(r.rows())
    assert len(rows) == len({row[0] for _, row in rows}) == 13
    assert len({row[7] for _, row in rows}) == 13
    assert all(row[4] == digest and row[10] == len(info['packets']) for _, row in rows)
    index, row = rows[-1]
    sink = io.BytesIO()
    assert r.download(index, row, sink) == len(sample) and sink.getvalue() == sample
    if mode != 'both':
        status(STATUS['denied'], r.call, 15, begin)
        status(STATUS['denied'], r.call, 16, *row[:3], digest)
        # A denial drops the old snapshot, even when read access remains.
        assert r.call(9)[0] == 13
        assert module(r, b'd\0\0\2')[:2] == bytes(2)
        return

    assert v(module(r, begin)) == 0
    for offset in range(0, len(sample), 384):
        chunk = sample[offset:offset + 384]
        assert v(module(r, b'b' + copy_id + u(offset) + chunk)) == offset + len(chunk)
        if not offset:
            assert module(r, b'd\0\0\2')[:2] == bytes([1, 0])
            assert v(module(r, begin)) == len(chunk)
    assert v(module(r, b'c' + copy_id)) == len(sample)
    assert module(r, b'd\0\0\1')[:2] == bytes([1, 0])
    got = b''.join(module(r, b'e' + copy_id + u(n) + u(4087)) for n in range(0, len(sample), 4087))
    assert got == sample
    module(r, b'f' + copy_id + bytes(32), code=9)
    assert not module(r, b'f' + copy_id + digest)
    assert module(r, b'd\0\0\1')[:2] == bytes(2)

    # Write a separate result and verify the edition and bytes before removal.
    name = row[5].encode().ljust(40, b'\0')
    doc, tx = bytes([4]) * 16, bytes([5]) * 16
    data = b'synthetic result'
    head = module(r, b'\x02' + name + doc)
    assert head[:32] == r.medium + row[0] and head[36:68] == digest
    start = (b'\x03' + name + r.medium + row[0] + bytes(16) + tx +
             u(len(data)) + hashlib.sha256(data).digest() + doc + b'\0')
    assert module(r, start) == bytes(8)
    assert v(module(r, b'\x04' + tx + u(0) + data)) == len(data)
    assert module(r, b'\x06' + tx)[68:84] == tx
    assert module(r, b'\x07' + name + row[0] + tx + u(0) + u(4087)) == data
    assert r.call(1, r.generation, index) == [row]
    status(STATUS['stale'], r.call, 16, *row[:3], bytes(32))
    r.count, r.medium, r.generation, r.max_object = r.call(9)
    assert r.count == 13 and r.call(1, r.generation, index) == [row]
    assert r.call(16, *row[:3], digest) == []
    r.count, r.medium, r.generation, r.max_object = r.call(9)
    assert r.count == r.catalog()['count'] == 12
    assert {it[0] for _, it in r.rows()} == {it[0] for _, it in rows[:-1]}


def test_recorder(out, info, sanitize):
    if not __debug__:
        raise ValueError('Run with checks enabled')
    exe = build(out, sanitize)
    sample = (out/'sample.opus').read_bytes()
    for mode in ('read', 'device', 'phone', 'withdraw', 'both'):
        with subprocess.Popen([exe, '--practice', mode], cwd=out,
                              stdin=subprocess.PIPE, stdout=subprocess.PIPE) as peer:
            project.with_reader(peer, lambda r: check(r, info, sample, mode))
        print('OK', mode, '·', 'copy, result and verified removal' if mode == 'both' else 'writes denied')
    print('OK', info['name'], '13 originals, 2 pages,', len(sample), 'bytes each, host only')
