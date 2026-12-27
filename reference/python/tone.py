# SPDX-License-Identifier: Apache-2.0
"""A one-record LX provider. No radio, microphone or local file enumeration.
Call handle() only from an authenticated, authorized single-owner session.
"""
import hashlib
from lxwire import ROOT, PROFILE, LIMITS, check, request, encode, label

SAMPLE = (ROOT / PROFILE['sample']['file']).read_bytes()
SHA = hashlib.sha256(SAMPLE).digest()
check(SHA.hex() == PROFILE['sample']['sha256'] and len(SAMPLE) == PROFILE['sample']['bytes'])


def tone_packets():
    """Independent of the C asset generator. The input is the digest-pinned test file."""
    packets = []
    start = 0
    while start < len(SAMPLE):
        check(SAMPLE[start:start+5] == b'OggS\0')
        count = SAMPLE[start+26]
        sizes = SAMPLE[start+27:start+27+count]
        start += 27 + count
        for n in sizes:
            check(0 < n < 255 and start + n <= len(SAMPLE))
            packets.append(SAMPLE[start:start+n])
            start += n
    check(packets[0][:8] == b'OpusHead' and packets[1][:8] == b'OpusTags')
    audio = packets[2:502]
    check(len(audio) == 500 and all(len(a) == 40 for a in audio))
    return audio


class Session:
    def __init__(self, name, revoke, *, caps=1, approve_live=None, clip=None):
        check(caps in (1, 2, 3, 5))
        self.name, self.revoke, self.caps = label(name), revoke, caps
        self.approve_live = approve_live
        self.selected = self.finished = False
        self.frame = None
        self.seq = 0
        self.packets = tone_packets() if caps & 2 else ()
        self.view = [1, SHA[16:], 1, len(SAMPLE)] if caps & 1 else [0, bytes(16), 1, (1 << 63)-1]
        self.item = [SHA[:16], 0, 1, len(SAMPLE), SHA, 'Sample 01', 1, SHA[16:], 0, 0, 500, 0]

        self.payload = SAMPLE
        if clip is not None:
            check(caps == 1)
            from pc_audio import validate
            validate(clip)
            self.payload = clip
            digest = hashlib.sha256(clip).digest()
            self.view = [1, SHA[16:], int.from_bytes(digest[:7], 'big') + 2, len(clip)]
            self.item = [digest[:16], 0, 1, len(clip), digest, 'PC audio', 2,
                         digest[16:], 0, 0, 0, 1]
        if caps == 5:
            # One finalized synthetic original, fixed nine-digit number.
            # No write, settings, microphone or firmware operations.
            self.item[5] = 'badge_000000001.opus'

    def reset(self):
        self.selected = False
        self.frame = None

    def handle(self, body):
        check(not self.finished)
        self.seq += 1
        try:
            _, seq, op, *args = request(body, self.seq)
        except ValueError:
            self.reset()
            self.finished = True
            raise
        self.finished = seq == LIMITS['sequence']

        def answer(status, *values):
            if status in (2, 4, 6, 7):
                self.reset()
            return encode([2, seq, op, status, *values])

        if op in (1, 2, 8, 9) and not self.caps & 1:
            return answer(1)
        if op in (4, 5) and not self.caps & 2:
            return answer(1)
        if self.caps == 5:
            if op == 10:
                return answer(0, 0, 0, len(SAMPLE), 0, 101, 0, self.caps)
            if op == 20:
                return answer(0, 'LX Sample', 'Python', '0.3.0', b'', 1, 1, 0, 0, [])
            if op == 21:
                return answer(0, 0, 1, bytes(16), 0, 0, self.caps, 0)
            if op == 24:
                return answer(0, 1, 2, 1, len(SAMPLE), 0, len(SAMPLE), 0, 1, self.view[1])
        if op not in (*range(10), 19):
            return answer(1)
        if self.frame is not None and op not in (5, 6, 7, 19):
            return answer(3)
        if op == 0:
            if seq != 1:
                return answer(2)
            return answer(0, self.name, self.caps, 0, self.caps, LIMITS['read'], *self.view, 0)
        if op in (1, 8, 9):
            self.selected = False
            if op == 9:
                return answer(0, *self.view)
            generation, cursor = args[:2]
            if generation != self.view[2]:
                return answer(4)
            if op == 8:
                if cursor > 1 or not 1 <= args[2] <= LIMITS['page']:
                    return answer(5)
                return answer(0, generation, cursor, 1, [] if cursor else [self.item])
            if cursor != 0:
                return answer(5)
            self.selected = True
            return answer(0, self.item)
        if op == 2:
            if not self.selected or args[:3] != self.item[:3]:
                return answer(4)
            at, n = args[3:]
            if at >= len(self.payload) or not 0 < n <= LIMITS['read']:
                return answer(5)
            return answer(0, at, self.payload[at:at+n])
        if op == 3:
            self.selected = False
            return answer(0)
        if op == 4:
            self.selected = False
            if not self.approve_live or not self.approve_live():
                return answer(2)
            self.frame = 0
            return answer(0, 16000, 320, SHA[16:], self.frame)
        if op == 5:
            if self.frame is None:
                return answer(2)
            at = self.frame
            packets = self.packets[at:at+LIMITS['packets']]
            after = at + len(packets)
            self.frame = None if after == len(self.packets) else after
            return answer(0, at, int(self.frame is None), packets)
        if op == 6:
            self.frame = None
            return answer(0)
        self.reset()
        if op == 7:
            if not self.revoke():
                return answer(7)
            self.finished = True
        return answer(0)
