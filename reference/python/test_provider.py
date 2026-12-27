# SPDX-License-Identifier: Apache-2.0
"""Offline invariants. No Bluetooth, key store or external Python packages."""
import io
import unittest

from lxwire import Reader, decode, encode, validate_row, validate_view
from tone import Session, SAMPLE, SHA


class ProviderTest(unittest.TestCase):
    def setUp(self):
        self.endpoint = Session("책상 · 1", lambda: True)
        self.client = Reader(self.endpoint.handle)

    def test_partial_needs_the_same_device_and_view(self):
        n, item = next(self.client.rows())
        for offset in (1, len(SAMPLE)//2, len(SAMPLE)-1, len(SAMPLE)):
            sink = io.BytesIO(SAMPLE[:offset])
            who = bytes(range(32))
            resume = self.client.checkpoint(who, item)
            for other, record in [(bytes(32), item), (who, item[:2]+[2]+item[3:])]:
                with self.assertRaises(ValueError):
                    self.client.download(n, record, sink, device=other, resume=resume)
            self.assertEqual(sink.getvalue(), SAMPLE[:offset])
            self.client.download(n, item, sink, device=who, resume=resume)
            self.assertEqual(sink.getvalue(), SAMPLE)

    def test_read_only_recorder(self):
        provider = Session('Studio', lambda: True, caps=5)
        client = Reader(provider.handle)
        self.assertEqual(client.grants, 5)
        self.assertEqual(client.call(10), [0, 0, len(SAMPLE), 0, 101, 0, 5])
        self.assertEqual(client.describe()['updates'], 0)
        self.assertEqual(client.activity()['available'], 5)
        report = client.catalog()
        self.assertEqual(report['layout'], 1)
        self.assertEqual(report['medium'], client.medium)
        self.assertEqual(report['count'], 1)
        n, item = next(client.rows())
        self.assertEqual(item[5], 'badge_000000001.opus')
        sink = io.BytesIO()
        client.download(n, item, sink, device=SHA)
        self.assertEqual(sink.getvalue(), SAMPLE)
        for op in (10, 20, 21, 24):
            q = self.endpoint.seq + 1
            request = [2, q, op]
            self.assertEqual(decode(self.endpoint.handle(encode(request))), request + [1])

    def test_corrupt_prefix_and_changed_selection(self):
        n, item = next(self.client.rows())
        key = self.client.checkpoint(SHA, item)
        with self.assertRaises(ValueError):
            self.client.download(n, item, io.BytesIO(b'bad'), device=SHA, resume=key)
        self.assertFalse(self.endpoint.selected)
        self.endpoint.item[2] += 1
        with self.assertRaises(ValueError):
            self.client.download(n, item, io.BytesIO())
        self.assertFalse(self.endpoint.selected)

    def test_snapshot_invalidation_and_revocation(self):
        self.client.call(1, 1, 0)
        self.assertTrue(self.endpoint.selected)
        for op, args, error in [(8, (2, 0, 1), 4), (2, (SHA[:16], 0, 1, 0, 32), 4),
                                (8, (1, 0, 13), 5), (12, (1, 2), 1), (0, (), 2)]:
            with self.assertRaises(OSError) as e:
                self.client.call(op, *args)
            self.assertEqual(e.exception.errno, error)
        self.assertFalse(self.endpoint.selected)
        self.client.call(7)
        with self.assertRaises(ValueError):
            self.client.call(1, 1, 0)

    def test_profile_and_record_shapes(self):
        view = self.endpoint.handle(encode([2, 2, 9]))
        valid = ['name', 1, 0, 1, 4096, *decode(view)[4:], 0]
        validate_view(valid)
        for i, bad in [(0, ' '), (0, '\x01'), (0, 'x\u202ey'), (0, '字'*22), (1, 0),
                       (2, 4), (3, 4096), (4, 0), (4, 4097), (5, b'A'), (6, bytes(16)),
                       (7, 0), (8, 0), (9, 2**32)]:
            with self.subTest(i=i), self.assertRaises(ValueError):
                validate_view(valid[:i]+[bad]+valid[i+1:])
        valid = self.endpoint.item
        for i, bad in [(0, '0'*16), (0, bytes(16)), (1, 1), (2, 0), (3, len(SAMPLE)+1),
                       (4, bytes(32)), (5, '\x7f'), (6, 3), (7, b''), (8, '0')]:
            with self.subTest(i=i), self.assertRaises(ValueError):
                validate_row(valid[:i]+[bad]+valid[i+1:], len(SAMPLE), 1)

    def test_live_has_no_implicit_start_and_is_gapless(self):
        receiver = Reader(Session('live', lambda: True, caps=2).handle)
        self.assertEqual(receiver.count, 0)
        with self.assertRaises(OSError) as reason:
            receiver.call(4)
        self.assertEqual(reason.exception.errno, 2)
        sender = Session('live', lambda: False, caps=3, approve_live=lambda: True)
        receiver = Reader(sender.handle)
        self.assertEqual(receiver.call(4), [16000, 320, SHA[16:], 0])
        with self.assertRaises(OSError) as reason:
            next(receiver.rows())
        self.assertEqual(reason.exception.errno, 3)
        n = 0
        while n < 500:
            first, last, packets = receiver.call(5)
            self.assertEqual(n, first)
            self.assertEqual(packets, sender.packets[n:n+8])
            n += len(packets)
            self.assertEqual(last, int(n == 500))
        self.assertEqual(n, 500)
        self.assertIsNone(sender.frame)
        self.assertEqual(receiver.call(6), [])

    def test_invalid_command_ends_session(self):
        for malformed in ([2, 1, 0], [1, 2, 3], [2, 3, 3], [2, 2, 1], [2, 2, 0, 0]):
            s = Session("T", lambda: False)
            Reader(s.handle)
            with self.assertRaises(ValueError):
                s.handle(encode(malformed))
            self.assertTrue(s.finished)


if __name__ == '__main__':
    unittest.main()
