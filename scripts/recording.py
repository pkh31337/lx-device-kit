# SPDX-License-Identifier: Apache-2.0
"""Local-only recording checks. Never opens BLE, a microphone or a phone."""
from dataclasses import dataclass, replace
from hashlib import sha256
from pathlib import Path
import tempfile
import fixture
import project


@dataclass(frozen=True)
class Origin:
    device: bytes
    medium: bytes
    capture: bytes
    frames: int
    track: int = 0
    part: int = 0
    revision: int = 1
    finished: bool = True


def mapping(source, live, spans):
    """(local start, source start, count) in 20 ms units. No clock guessing."""
    if (not source.finished or source.revision < 1 or source.track or source.part or
            (source.device, source.medium, source.capture) != live or
            any(len(v) != n or not any(v) for v, n in zip(live, (32, 16, 16))) or not spans):
        return False
    local_end = source_end = 0
    for local, first, count in spans:
        if (min(local - local_end, first - source_end) < 0 or count <= 0
                or first + count > source.frames):
            return False
        local_end, source_end = local + count, first + count
    return True


def packet_test(data):
    # Use the real address of each packet. Every nonmatching byte (including
    # Ogg lacing and CRC) is literal. This example is intentionally in memory
    # and for small public test sounds only.
    info = fixture.inspect(data)
    packets = info['packets']
    start = min(5, len(packets) // 4)
    source = Origin(bytes([1])*32, bytes([2])*16, bytes([3])*16, len(packets))
    received = bytearray(data)
    received[14] ^= 1  # synthetic container difference, recompute below
    pos = 0
    while pos < len(data):
        end = pos + 27 + data[pos + 26]
        end += sum(data[pos+27:end])
        received[pos+14] = received[14]
        received[pos+22:pos+26] = bytes(4)
        received[pos+22:pos+26] = fixture.ogg_crc(received[pos:end]).to_bytes(4, 'little')
        pos = end
    fixture.inspect(received)
    out = bytearray()
    reused = 0
    for at, size in packets:
        out.extend(received[len(out):at])
        out.extend(data[at:at+size])
        reused += size
    out.extend(received[len(out):])
    if out != received or sha256(out).digest() != sha256(received).digest():
        raise ValueError('Byte comparison failed')
    print('Opus:', len(packets), 'packets,', reused, 'reusable bytes,',
          len(data)-reused, 'literal bytes before indexing')
    return source, start


def run(folder=None):
    if folder is not None:
        # Run against the generated C provider, not a guessed directory.
        project.test(folder)
        with tempfile.TemporaryDirectory() as d:
            project.stage(folder, Path(d), allow_recorder=True)
            data = (Path(d)/'sample.opus').read_bytes()
    else:
        data = fixture.TONE.read_bytes()
    origin, start = packet_test(data)
    key = origin.device, origin.medium, origin.capture
    cases = 0

    def check(ok, label):
        nonlocal cases
        if not ok:
            raise ValueError('Recording check failed: ' + label)
        cases += 1

    for seconds in (3, 60, 3600, 28800):
        n = seconds*50
        src = replace(origin, frames=n)
        check(mapping(src, key, [(0, 0, n)]), 'whole')
        check(mapping(src, key, [(0, start, n-start)]), 'late')
        check(mapping(src, key, [(0, 0, 25), (28, 28, n-28)]), 'gap')
        check(not mapping(src, key, [(0, 0, 25), (25, 24, 30)]), 'overlap')
        check(not mapping(src, key, [(0, 1, n)]), 'past end')
        check(not mapping(src, key, [(0, 0, 25), (24, 28, 25)]), 'local overlap')
        print(seconds, 's clock:', n, 'frames, late start and gap OK')
    for change in [dict(track=1), dict(part=1), dict(revision=0), dict(finished=False),
                   dict(medium=bytes(16)), dict(capture=bytes([5])*16), dict(device=bytes(32))]:
        check(not mapping(replace(origin, **change), key, [(0, 0, 1)]), str(change))
    print(cases, 'clock checks passed. This is a simulation, not a board measurement.')
    print('automatic   Exact reconstruction AND net space saved. Recheck both local files.')
    print('manual      Equal decoded samples and timeline only. Keep both until the user agrees.')
    print('group-only  Same capture, no safe space saving. Keep both audio files.')
    print('unverified  No unique match or no final file. Do not merge or delete.')
