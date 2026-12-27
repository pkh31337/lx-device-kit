# SPDX-License-Identifier: Apache-2.0
"""Synthetic input only. No sound hardware, AI connection or local recordings."""
import binascii
import hashlib
import io
import math
from pathlib import Path
import struct
import tempfile
from types import SimpleNamespace
import unittest
from threading import Event
from unittest.mock import patch
import av
from studio import Studio, Reader
from voice import usb_blocks, pi_blocks, Controls
from lxwire import encode, decode


def pulse():
    return struct.pack('<320h', *(round(math.sin(i*math.pi/20)*8000) for i in range(320)))


def usb(i, raw):
    data = i.to_bytes(2, 'big') + raw
    return bytes([int(bool(raw))]) + data + binascii.crc_hqx(data, 65535).to_bytes(2, 'big')


class StudioTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.s = Studio(folder.name, 'PC')
        self.addCleanup(self.s.db.close)
        self.r = Reader(self.s, 'LX Voice', lambda: True)
        self.ask(0)

    def ask(self, op, *args, code=0):
        n = self.r.seq + 1
        answer = decode(self.r.handle(encode([2, n, op, *args])))
        self.assertEqual(answer[:4], [2, n, op, code])
        return answer[4:]

    def verify(self, k, n):
        r = self.s.row(k)
        self.assertEqual(r[10], n)
        file = self.s.path(r[0])
        self.assertEqual(hashlib.sha256(file.read_bytes()).digest(), r[4])
        with av.open(str(file)) as audio:
            self.assertEqual(sum(f.samples for f in audio.decode(audio=0)), 960*n)
        return r

    def test_cannot_start_mic_and_late_follow(self):
        self.ask(4, code=3)
        self.assertIsNone(self.s.capture)
        def take():
            yield pulse()
            self.assertEqual(self.ask(4)[3], 1)
            for _ in range(400):
                yield pulse()
        self.s.record(take())
        first, last, packets = self.ask(5)
        self.assertEqual(first, 273)
        self.assertEqual(last, 0)
        self.assertEqual(len(packets), 8)
        self.verify(0, 401)

    def test_roll_reopen_cancel_and_short_tail(self):
        self.s.segment = 20
        self.s.record([pulse()]*41)
        self.assertEqual(len({self.verify(k,n)[7] for k,n in enumerate([20,20,1])}), 3)
        self.ask(8, 1, 0, 1, code=4)
        self.ask(9)
        row, = self.ask(1, 4, 1)
        self.assertEqual(len(self.ask(2, *row[:3], 0, 50)[1]), 50)
        self.ask(19)
        self.ask(2, *row[:3], 0, 50, code=4)
        also = Studio(self.s.dir, 'PC')
        self.addCleanup(also.db.close)
        self.assertEqual(also.row(1), row)
        self.assertEqual(also.view(), self.s.view())

    def test_source_loss_marks_partial(self):
        def interrupted():
            yield pulse()
            self.ask(4)
            self.r.reset()
            yield pulse()
            raise OSError('Unplugged')
        with self.assertRaises(OSError):
            self.s.record(interrupted())
        self.assertEqual(self.verify(0, 2)[11], 2)
        self.assertIsNone(self.s.reader)
        self.assertIsNone(self.s.capture)

    def test_no_space_and_empty_capture(self):
        self.s.record([])
        with patch('studio.shutil.disk_usage', return_value=SimpleNamespace(free=1)), self.assertRaises(OSError):
            self.s.record([pulse()])
        self.assertEqual(self.s.count, 0)

    def test_input_consent(self):
        c = Controls(self.s)
        c.command('YES')
        self.assertFalse(c.approved.is_set())
        self.assertFalse(c.start.is_set())
        c.command('s')
        self.assertTrue(c.start.is_set())
        c.running.set()
        c.command('s')
        self.assertTrue(c.stop.is_set())

    def test_pi_and_uno(self):
        raw = bytes(range(160))
        good = usb(0,raw) + usb(1,raw) + usb(2,b'')
        def fake(blob):
            return SimpleNamespace(read=io.BytesIO(blob).read,write=lambda *_: None)
        self.s.record(usb_blocks(fake(good), Event()))
        self.verify(0,2)
        for bad in [good[:-1],good[165:],good[:10]+bytes(40)+good[50:],b'']:
            with self.assertRaises(OSError):
                list(usb_blocks(fake(bad),Event()))
        button = SimpleNamespace(is_pressed=False)
        stream = SimpleNamespace(stdout=io.BytesIO(b''.join(struct.pack('<ii',x<<16,-1)
                                  for x in struct.unpack('<320h',pulse()))))
        source = pi_blocks(stream,button,Event())
        self.assertEqual(next(source),pulse())
        button.is_pressed=True
        self.assertEqual(list(source),[])
        button.is_pressed=False
        with self.assertRaises(OSError):
            next(pi_blocks(stream,button,Event()))
