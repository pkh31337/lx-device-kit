# SPDX-License-Identifier: Apache-2.0
"""Small independent wire 2 reference. No platform BLE or third-party CBOR dependency."""
from pathlib import Path
import json
import hashlib
import re

ROOT = Path(__file__).resolve().parents[2]
PROFILE = json.loads((ROOT/'protocol/profile.json').read_text(encoding='utf8'))
LIMITS = PROFILE['limits']
ARGS = ('', 'uu', 'iuuuu', '', '', '', '', '', 'uuu', '', '', 'u', 'uu', 'u',
        'b', 'b', 'iuuh', 'b', 'b', '', '', '', 'hu', 'h', '', 'uu')
MAX = (1 << 63)-1
SERVICE = PROFILE['service']
BOOT, RX, TX = [entry['id'] for entry in PROFILE['characteristics']]
HELLO = bytes.fromhex(PROFILE['characteristics'][0]['example_hex'])


def label(text):
    if (type(text) is not str or not text.strip() or len(text.encode('utf8')) > LIMITS['label']
            or re.search(r'[\x00-\x1f\x7f-\x9f\u061c\u200b-\u200f\u2028-\u202e\u2066-\u2069\ufeff]', text)):
        raise ValueError('invalid label')
    return text


def validate_view(view):
    check(type(view) is list and len(view) == 10)
    name, caps, required, grants, block, count, medium, generation, maximum, settings = view
    label(name)
    check(all(type(v) is int and 0 <= v <= 0xffffffff for v in (caps, required, grants, settings)))
    check(caps and not required & ~caps and not required & ~0xffff and not grants & ~caps)
    check(type(block) is int and 1 <= block <= LIMITS['read'])
    check(type(count) is int and (not count or grants & 1))
    check(type(medium) is bytes and len(medium) == 16 and (not count or any(medium)))
    check(type(generation) is int and generation > 0 and type(maximum) is int and maximum > 0)
    return view


def validate_row(row, maximum, grants):
    check(type(row) is list and len(row) == 12)
    for i, n in ((0, 16), (4, 32), (7, 16)):
        check(type(row[i]) is bytes and len(row[i]) == n and (i == 7 or any(row[i])))
    check(all(type(row[i]) is int for i in (1, 2, 3, 6, 8, 9, 10, 11)))
    check(0 < row[3] <= maximum and row[2] > 0 and row[6] in (1, 2, 3))
    check((not row[1] or grants & 16384) and (row[1] or row[6] != 3))
    label(row[5])
    return row


def check(ok):
    if not ok:
        raise ValueError('invalid LX body')


def encode(value):
    def header(tag, n):
        check(0 <= n <= MAX)
        if n < 24:
            return bytes([tag*32+n])
        index = 0 if n < 256 else 1 if n < 65536 else 2 if n < 2**32 else 3
        return bytes([tag*32+24+index]) + n.to_bytes(1 << index, 'big')

    def field(x, depth):
        if type(x) is int:
            return header(0, x)
        if type(x) is bytes:
            check(len(x) <= 4096)
            return header(2, len(x)) + x
        if type(x) is str:
            body = x.encode()
            check(len(body) <= 64)
            return header(3, len(body)) + body
        check(type(x) is list and len(x) <= 16 and depth <= 2)
        return header(4, len(x)) + b''.join(field(y, depth+1) for y in x)
    check(type(value) is list)
    encoded = field(value, 0)
    check(len(encoded) <= 4608)
    return encoded


def decode(data):
    check(0 < len(data) <= 4608)
    at = 0

    def take(count):
        nonlocal at
        check(count <= len(data) - at)
        at += count
        return bytes(data[at-count:at])

    def field(depth=0):
        tag, n = divmod(take(1)[0], 32)
        if n >= 24:
            check(n <= 27)
            n = int.from_bytes(take(1 << (n-24)), 'big')
        if tag == 0:
            check(n <= MAX)
            return n
        if tag == 4:
            check(depth <= 2 and n <= 16)
            return [field(depth+1) for _ in range(n)]
        check((tag == 2 and n <= 4096) or (tag == 3 and n <= 64))
        raw = take(n)
        return raw if tag == 2 else raw.decode('utf8')
    result = field()
    check(at == len(data) and encode(result) == data)
    return result


def request(data, expected):
    result = decode(data)
    check(len(result) >= 3 and result[:2] == [2, expected] and 0 < expected < 0xffffffff)
    check(expected != 1 or result == [2, 1, 0])
    op = result[2]
    check(type(op) is int)
    shape = ARGS[op] if op < len(ARGS) else ''
    check(len(result) == len(shape) + 3)
    for kind, x in zip(shape, result[3:]):
        check(type(x) is int if kind == 'u' else type(x) is bytes)
        if kind in 'ih':
            check(len(x) == {'i':16,'h':32}[kind])
    return result


class Reader:
    """Pass a TLS-protected function with signature exchange(bytes) -> bytes."""
    def __init__(self, exchange):
        self.exchange, self.seq = exchange, 0
        (self.name, self.caps, required, self.grants, self.block, self.count,
         self.medium, self.generation, self.max_object, self.settings) = validate_view(self.call(0))

    def call(self, op, *values):
        self.seq += 1
        check(self.seq <= LIMITS['sequence'])
        query = [2, self.seq, op, *values]
        result = decode(self.exchange(encode(query)))
        check(result[:3] == query[:3] and len(result) >= 4 and type(result[3]) is int)
        if result[3]:
            check(len(result) == 4 and result[3] in PROFILE['status'].values())
            raise OSError(result[3], 'LX operation failed')
        return result[4:]

    def invite(self, phone, rights):
        check(type(phone) is bytes and len(phone)==32 and any(phone) and self.grants & 32768)
        check(type(rights) is int and rights>0 and not rights & (~self.grants | 32768 | 8192))
        target, granted, ttl=self.call(22,phone,rights)
        check(target==phone and granted==rights and type(ttl) is int and 0<ttl<=120000)
        return ttl

    def confirm_trial(self, image):
        check(type(image) is bytes and len(image)==32 and any(image) and self.grants & 4)
        check(self.call(23,image)==[image])
        return True

    def describe(self):
        model, board, firmware, suffix, enrollment, controllers, wake, updates, ranges = self.call(20)
        for text in (model, board, firmware):
            label(text)
        check(type(suffix) is bytes and len(suffix) <= 6)
        check(all(type(n) is int for n in (enrollment, controllers, wake, updates)))
        check(0 < enrollment <= 31 and 0 < controllers < 256 and wake <= 15 and updates <= 2)
        check((updates == 2) == bool(self.caps & 8192) and (not wake & 8 or self.settings & 32))
        check(type(ranges) is list)
        values, choices, last, seen = {}, {}, 0, 0
        for row in ranges:
            check(type(row) is list and len(row) in (4,5) and all(type(n) is int for n in row[:4]))
            k, lo, hi, step = row[:4]
            check(last < k <= 10 and int(k == 2) <= lo <= hi and 0 < step <= 65535)
            check(hi <= [0,100,8,100,1,2,3600,100,100,1,3][k] and (hi-lo) % step == 0)
            if len(row)==5:
                raw = row[4]
                check(type(raw) is bytes and 2 <= len(raw) <= 64 and len(raw)%2 == 0)
                allowed = tuple(int.from_bytes(raw[i:i+2], 'little') for i in range(0,len(raw),2))
                check(allowed == tuple(sorted(set(allowed))) and
                      all(lo <= v <= hi and (v-lo)%step==0 for v in allowed))
                choices[k] = allowed
            values[k] = (lo, hi, step)
            last, seen = k, seen | (1 << (k-1))
        check(seen == self.settings)
        return dict(model=model, board=board, firmware=firmware, suffix=suffix, enrollment=enrollment,
                    controllers=controllers, wake=wake, updates=updates, ranges=values, choices=choices)

    def catalog(self):
        layout,state,n,total,free,used,current,newest,medium = self.call(24)
        check(all(type(v) is int for v in (layout,state,n,total,free,used,current,newest)))
        check(type(medium) is bytes and len(medium)==16 and layout<=1 and state<=5 and max(free,used)<=total)
        check(max(current,newest)<=0xffffffff and (not current or state==3) and (layout or not(current or newest)))
        check(state!=1 or not(n or total or newest or any(medium)))
        return dict(layout=layout,state=state,count=n,capacity=total,free=free,recordings=used,
                    current=current,newest=newest,medium=medium)

    def local_clock(self,utc_ms,minutes):
        check(type(utc_ms) is int and 0<utc_ms<=253402300799999 and type(minutes) is int and abs(minutes)<=840)
        check(self.call(25,utc_ms,minutes+840)==[utc_ms,minutes+840])

    def activity(self):
        flags, change, capture, frames, lease, available, trial = self.call(21)
        check(all(type(n) is int for n in (flags, change, frames, lease, available, trial)))
        check(type(capture) is bytes and len(capture) == 16 and flags <= 0xffffffff)
        check((not frames or any(capture)) and (not any(capture) or (flags & 1 and self.grants & 3)))
        check(lease <= 3600 and not available & ~self.grants and trial <= 1)
        return dict(flags=flags, change=change, capture=capture, frames=frames, lease=lease,
                    available=available, trial=bool(trial))

    def rows(self, limit=12):
        check(1 <= limit <= 12 and self.grants & 1)
        start = 0
        while start < self.count:
            generation, pos, after, rows = self.call(8, self.generation, start, limit)
            check(generation == self.generation and pos == start)
            check(type(rows) is list and len(rows) == min(limit, self.count-start) and after == start+len(rows))
            for i, row in enumerate(rows):
                yield pos+i, validate_row(row, self.max_object, self.grants)
            start = after

    def checkpoint(self, device, record):
        """Save with a private partial file. device is the authenticated peer's full SHA-256."""
        check(type(device) is bytes and len(device) == 32)
        return encode([2, device, self.medium, record])

    def download(self, index, record, sink, *, device=None, resume=None):
        """Use an empty staging file, or an existing one with its matching checkpoint.
        On any error keep the staged bytes private. Publish only after the call returns.
        """
        check(self.grants & 1 and type(index) is int and 0 <= index < self.count)
        validate_row(record, self.max_object, self.grants)
        if resume is not None:
            check(self.checkpoint(device, record) == resume)
        pos, digest = 0, hashlib.sha256()
        if resume is not None:
            length = sink.seek(0, 2)
            check(0 <= length <= record[3] and sink.seek(0) == 0)
            while pos < length:
                chunk = sink.read(min(length-pos, 65536))
                check(0 < len(chunk) <= length-pos)
                digest.update(chunk)
                pos += len(chunk)
        elif sink.seekable():
            check(sink.seek(0, 2) == 0)
        (expected,) = self.call(1, self.generation, index)
        try:
            check(expected == record)
            while pos < record[3]:
                offset, data = self.call(2, record[0], record[1], record[2], pos, self.block)
                check(offset == pos and type(data) is bytes and len(data) == min(self.block, record[3]-pos))
                check(sink.write(data) == len(data))
                digest.update(data)
                pos += len(data)
            check(digest.digest() == record[4])
        finally:
            self.call(3)
        return pos


def previous(read, write, *, phone, rights, persist, expected=None):
    """Synchronous handoff on a prior authenticated transport. Close on any error.
    persist(device,phone,rights,image) must durably stage the phone key before returning True.
    The trusted installer supplies expected independently when there is a trial.
    """
    check(type(phone) is bytes and len(phone)==32 and any(phone))
    check(type(rights) is int and 0<rights<=0xffff)
    offer=read()
    check(type(offer) is bytes and len(offer)==88 and offer[:4]==b'LXM2')
    allowed=int.from_bytes(offer[4:8],'big')
    device,image,nonce=offer[8:40],offer[40:72],offer[72:]
    check(any(nonce) and any(device) and device!=phone and allowed<=0xffff and not rights&~allowed)
    check((expected is None and not any(image)) or
          (type(expected) is bytes and image==expected and any(image)))
    grant=rights.to_bytes(4,'big')
    check(persist(device,phone,rights,expected) is True)
    payload=nonce+device+phone+grant
    for i in range(5):
        check(write(bytes([77,i])+payload[17*i:17*i+17]) is True)
    check(read()==b'LXR2'+grant+device+phone+nonce)
    check(write(bytes([77,5])+nonce) is True)
    return device
