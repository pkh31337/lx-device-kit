# SPDX-License-Identifier: Apache-2.0
"""Independent Python provider for the published profile. No C or Dart code.
Give Session.handle only authenticated, locally authorized records.
The Linux example exposes a read-only synthetic file. Contract tests also
use the deterministic live source, with an explicit local test decision.
"""
from pathlib import Path
import hashlib
import json
import re

import cbor2

ROOT = Path(__file__).resolve().parents[2]
SPEC = json.loads((ROOT / 'protocol/profile.json').read_text(encoding='utf-8'))
SAMPLE = (ROOT / SPEC['sample']['file']).read_bytes()
HASH = hashlib.sha256(SAMPLE).digest()
if HASH.hex() != SPEC['sample']['sha256'] or len(SAMPLE) != SPEC['sample']['bytes']:
    raise ValueError('sample mismatch')
MAX = 2304
SERVICE = SPEC['service']
BOOT, RX, TX = [char['id'] for char in SPEC['characteristics']]
HELLO = bytes.fromhex(SPEC['characteristics'][0]['example_hex'])


def encode(values):
    return cbor2.dumps(values, canonical=True)


def label(text):
    if (type(text) is not str or not text.strip() or len(text.encode()) > 64
            or re.search(r'[\x00-\x1f\x7f-\x9f\u061c\u200b-\u200f\u2028-\u202e\u2066-\u2069\ufeff]', text)):
        raise ValueError('invalid label')
    return text


def decode(data):
    """Check the tiny, bounded subset before handing it to the general codec.
    No semantic tags, expansion, unlimited nesting or surplus objects.
    """
    if not 0 < len(data) <= MAX or data[0] >> 5 != 4:
        raise ValueError('not a bounded array')
    at = 0

    def take(size):
        nonlocal at
        if size > len(data) - at:
            raise ValueError('truncated')
        at += size
        return data[at-size:at]

    def field(depth):
        header = take(1)[0]
        major, n = divmod(header, 32)
        if n > 26 or major not in (0, 2, 3, 4):
            raise ValueError('unsupported type')
        if n >= 24:
            n = int.from_bytes(take(1 << (n - 24)), 'big')
        if major == 0:
            return
        if major == 4 and depth < 2 and n <= 10:
            for _ in range(n):
                field(depth + 1)
        elif (major == 2 and n <= 2048) or (major == 3 and n <= 64):
            take(n)
        else:
            raise ValueError('shape')
    field(0)
    if at != len(data):
        raise ValueError('trailing bytes')
    try:
        value = cbor2.loads(data, max_depth=3, allow_indefinite=False)
    except (cbor2.CBORDecodeError, UnicodeError) as e:
        raise ValueError('invalid CBOR') from e
    if encode(value) != data:
        raise ValueError('not preferred encoding')
    return value


def request(body, expected):
    """Shape errors close the channel. Valid requests with bad ranges get errors."""
    q = decode(body)
    if (len(q) < 3 or q[:2] != [1, expected] or not 1 <= expected < 0xffffffff
            or type(q[2]) is not int or (expected == 1 and q != [1, 1, 0])):
        raise ValueError('sequence or first request')
    op = q[2]
    if len(q) != {1: 4, 2: 7}.get(op, 3):
        raise ValueError('arity')
    for i, arg in enumerate(q[3:]):
        if op == 2 and i == 0:
            if type(arg) is not bytes or len(arg) != 16:
                raise ValueError('object')
        elif type(arg) is not int:
            raise ValueError('integer required')
    return q


def test_packets():
    """Read only the known, integrity-checked 40-byte synthetic packets."""
    pos = 0
    packets = []
    while pos < len(SAMPLE):
        count = SAMPLE[pos + 26]
        lace = SAMPLE[pos+27:pos+27+count]
        pos += 27 + count
        for n in lace:
            if n == 255:
                raise ValueError('unexpected sample layout')
            packets.append(SAMPLE[pos:pos+n])
            pos += n
    if len(packets) != 503 or any(len(p) != 40 for p in packets[2:]):
        raise ValueError('sample frames changed')
    return packets[2:502]


class Session:
    def __init__(self, name, revoke, *, caps=1, approve_live=None):
        if caps not in (1, 2, 3) or (caps & 2 and approve_live is None):
            raise ValueError('local consent and a known capability required')
        self.name = label(name)
        self.caps = caps
        self.revoke = revoke
        self.approve_live = approve_live
        self.selected = self.playing = self.finished = False
        self.next = 1
        self.frame = 0
        self.audio = test_packets() if caps & 2 else None

    def handle(self, body):
        if self.finished:
            raise ValueError('closed')
        q = request(body, self.next)
        self.next += 1
        op = q[2]

        def answer(status, *fields):
            raw = encode(q[:3] + [status, *fields])
            if len(raw) > MAX:
                raise ValueError('internal size')
            return raw

        if op == 0:
            return (answer(0, self.name, self.caps, 2048, self.caps & 1)
                    if q[1] == 1 else answer(6))
        if ((1 <= op <= 3 and not self.caps & 1) or
                (4 <= op <= 6 and not self.caps & 2)):
            return answer(1)
        if self.playing and op not in (5, 6):
            return answer(3)
        if op == 1:
            if q[3] != 0:
                return answer(5)
            self.selected = True
            return answer(0, HASH[:16], 1, len(SAMPLE), HASH, 'Sample 01', 1)
        if op == 2:
            if not self.selected or q[3:5] != [HASH[:16], 1]:
                return answer(4)
            start, limit = q[5:]
            if start >= len(SAMPLE) or not 1 <= limit <= 2048:
                return answer(5)
            return answer(0, start, SAMPLE[start:start+limit])
        if op == 3:
            self.selected = False
            return answer(0)
        if op == 4:
            self.selected = False
            if not self.approve_live():
                return answer(2)
            self.playing = True
            self.frame = 0
            return answer(0, 16000, 320)
        if op == 5:
            if not self.playing:
                return answer(2)
            start = self.frame
            batch = self.audio[start:start+8]
            self.frame += len(batch)
            self.playing = self.frame < len(self.audio)
            return answer(0, start, int(not self.playing), batch)
        if op == 6:
            self.playing = False
            return answer(0)
        if op == 7 and self.revoke:
            self.selected = False
            if not self.revoke():
                return answer(7)
            self.finished = True
            return answer(0)
        return answer(1)
