# SPDX-License-Identifier: Apache-2.0
"""Single local writer, one authenticated read-only subscriber. No remote mic control."""
from collections import deque
from fractions import Fraction
import hashlib
import os
from pathlib import Path
import secrets
import shutil
import sqlite3
import threading
import time

from lxwire import LIMITS, check, request, encode, label

CAPS = 1 | 2 | 4
SEGMENT = 8 * 3600 * 50
RESERVE = 64 << 20


class Studio:
    def __init__(self, directory, board, segment=SEGMENT):
        check(0 < segment <= SEGMENT)
        self.dir = Path(directory)
        self.dir.mkdir(mode=0o700, parents=True, exist_ok=True)
        if self.dir.is_symlink() or (os.name == 'posix' and self.dir.stat().st_mode & 0o077):
            raise PermissionError('Use a private local folder')
        self.board, self.segment = label(board), segment
        self.lock = threading.RLock()
        self.db = sqlite3.connect(self.dir/'studio.sqlite', check_same_thread=False)
        with self.db:
            self.db.execute('CREATE TABLE IF NOT EXISTS volume (n INTEGER PRIMARY KEY, id BLOB)')
            self.db.execute('INSERT OR IGNORE INTO volume VALUES (1,?)', (secrets.token_bytes(16),))
            self.db.execute('CREATE TABLE IF NOT EXISTS take (n INTEGER PRIMARY KEY, uid BLOB UNIQUE, '
                            'capture BLOB UNIQUE, stamp INTEGER, frames INTEGER, size INTEGER, sha BLOB, flags INTEGER)')
        self.medium, = self.db.execute('SELECT id FROM volume WHERE n=1').fetchone()
        self.count, self.size = self.db.execute('SELECT COUNT(*),COALESCE(SUM(size),0) FROM take').fetchone()
        self.capture = self.reader = None
        self.change, self.frame = 1, 0
        self.writer = threading.Lock()

    def path(self, uid):
        check(type(uid) is bytes and len(uid) == 16)
        return self.dir / (uid.hex() + '.opus')

    def view(self):
        return [self.count, self.medium, self.count + 1, 512 << 20]

    def row(self, index):
        n, uid, cap, stamp, frames, size, sha, flags = self.db.execute(
            'SELECT * FROM take WHERE n=?', (index + 1,)).fetchone()
        return [uid, 0, 1, size, sha, f'badge_{n:09d}.opus', 1, cap, 0, stamp, frames, flags]

    def _packet(self, blob):
        check(0 < len(blob) <= 240)
        with self.lock:
            reader = self.reader
            if reader is not None:
                # Keep the newest 2.56 seconds. Absolute indices expose gaps to the phone.
                reader.queue.append((self.frame, blob))
                reader.end = self.frame + 1
            self.frame += 1

    def _close_live(self):
        with self.lock:
            if self.reader is not None:
                self.reader.ended = True
            self.reader = self.capture = None
            self.frame = 0
            self.change += 1

    def record(self, frames):
        """Run only on the local worker. Every block contains 320 mono signed samples."""
        if not self.writer.acquire(False):
            raise RuntimeError('Already recording')
        try:
            source = iter(frames)
            for first in source:
                try:
                    self._segment(first, source)
                finally:
                    self._close_live()
        finally:
            self.writer.release()

    def _segment(self, first, source):
        import av
        if self.count >= 999999999 or shutil.disk_usage(self.dir).free < RESERVE:
            raise OSError('Free up space for recordings')
        uid, cap = secrets.token_bytes(16), secrets.token_bytes(16)
        path = self.path(uid)
        stamp = int(time.time()*1000)
        interrupted = None
        with path.open('xb') as f:
            with av.open(f, mode='w', format='ogg') as container:
                stream = container.add_stream('libopus', rate=16000)
                stream.layout = 'mono'
                stream.bit_rate = 24000
                stream.codec_context.format = 's16'
                stream.codec_context.options = {'frame_duration': '20', 'application': 'voip', 'vbr': 'off'}
                with self.lock:
                    self.capture, self.frame = cap, 0
                    self.change += 1
                block = first
                while True:
                    check(len(block) == 640)
                    frame = av.AudioFrame(format='s16', layout='mono', samples=320)
                    frame.sample_rate, frame.time_base, frame.pts = 16000, Fraction(1, 16000), self.frame * 320
                    frame.planes[0].update(block)
                    packets = stream.encode(frame)
                    check(len(packets) == 1)
                    packet, = packets
                    data = bytes(packet)
                    container.mux(packet)
                    self._packet(data)
                    if self.frame == self.segment:
                        break
                    if self.frame % 250 == 0:
                        f.flush()
                        os.fsync(f.fileno())
                        if shutil.disk_usage(self.dir).free < RESERVE:
                            interrupted = OSError('Storage almost full')
                            break
                    try:
                        block = next(source)
                    except StopIteration:
                        break
                    except Exception as error:
                        interrupted = error
                        break
                # The extra packet carries encoder lookahead, never an extra live frame.
                for packet in stream.encode(None):
                    container.mux(packet)
            f.flush()
            os.fsync(f.fileno())
        with path.open('rb') as f:
            digest = hashlib.file_digest(f, 'sha256').digest()
            size = os.fstat(f.fileno()).st_size
        with self.lock, self.db:
            self.db.execute('INSERT INTO take VALUES (?,?,?,?,?,?,?,?)',
                            (self.count + 1, uid, cap, stamp, self.frame, size, digest, 2 if interrupted else 0))
            self.count += 1
            self.size += size
        if interrupted:
            raise interrupted


class Reader:
    def __init__(self, studio, name, revoke):
        self.s, self.name, self.revoke = studio, label(name), revoke
        self.seq, self.finished, self.selected = 0, False, None
        self.generation = 0
        self.queue = deque(maxlen=128)
        self.following = self.ended = False

    def reset(self):
        with self.s.lock:
            self.selected = None
            if self.s.reader is self:
                self.s.reader = None
            self.following = False
            self.queue.clear()

    def handle(self, body):
        with self.s.lock:
            return self._handle(body)

    def _handle(self, body):
        check(not self.finished)
        self.seq += 1
        _, seq, op, *args = request(body, self.seq)
        self.finished = seq == LIMITS['sequence']
        def answer(status, *values):
            if status in (2, 4, 6, 7):
                self.reset()
            return encode([2, seq, op, status, *values])
        s = self.s
        active = int(s.capture is not None)
        if op == 0:
            if seq != 1:
                return answer(2)
            self.generation = s.count + 1
            return answer(0, self.name, CAPS, 0, CAPS, LIMITS['read'], *s.view(), 0)
        if op == 20:
            return answer(0, self.name, s.board, '0.6.0', b'', 1, 1, 0, 0, [])
        if op == 21:
            return answer(0, active, s.change, s.capture or bytes(16), s.frame, 0, CAPS, 0)
        if op in (10, 24):
            total, _, free = shutil.disk_usage(s.dir)
            if op == 10:
                return answer(0, active, free, total, 0, 101, 0, CAPS)
            return answer(0, 1, 3 if active else 2, s.count, total, free, s.size,
                          s.count + 1 if active else 0, s.count, s.medium)
        if self.following and op not in (5, 6, 7, 19):
            return answer(3)
        if op == 4:
            if not active or s.reader is not None:
                return answer(3)
            self.reset()
            s.reader = self
            self.following, self.ended, self.end = True, False, s.frame
            return answer(0, 16000, 320, s.capture, s.frame)
        if op == 5:
            if not self.following:
                return answer(2)
            first = self.queue[0][0] if self.queue else self.end
            packets = []
            while self.queue and len(packets) < LIMITS['packets'] and self.queue[0][0] == first + len(packets):
                packets.append(self.queue.popleft()[1])
            last = self.ended and not self.queue
            if last:
                self.reset()
            return answer(0, first, int(last), packets)
        if op in (3, 6, 7, 19):
            self.reset()
            if op == 7:
                self.finished = True
                if not self.revoke():
                    return answer(7)
            return answer(0)
        if op == 9:
            self.selected = None
            self.generation = s.count+1
            return answer(0, *s.view())
        if op in (1, 8):
            self.selected = None
            generation, cursor = args[:2]
            if generation != self.generation or generation != s.count+1:
                return answer(4)
            if op == 8:
                if cursor > s.count or not 1 <= args[2] <= LIMITS['page']:
                    return answer(5)
                return answer(0, generation, cursor, s.count,
                              [s.row(i) for i in range(cursor, min(s.count, cursor+args[2]))])
            if cursor >= s.count:
                return answer(5)
            self.selected = s.row(cursor)
            return answer(0, self.selected)
        if op == 2:
            row = self.selected
            if not row or args[:3] != row[:3] or self.generation != s.count+1:
                return answer(4)
            at, n = args[3:]
            if at >= row[3] or not 0 < n <= LIMITS['read']:
                return answer(5)
            try:
                path = s.path(row[0])
                if path.is_symlink() or not path.is_file():
                    return answer(7)
                with path.open('rb') as f:
                    f.seek(at)
                    piece = f.read(min(n, row[3]-at))
                if len(piece) != min(n, row[3]-at):
                    return answer(7)
                return answer(0, at, piece)
            except OSError:
                return answer(7)
        return answer(1)
