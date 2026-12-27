# SPDX-License-Identifier: Apache-2.0
"""Synthetic peripheral stream. No radio, terminal, files or third-party modules."""
import asyncio
import unittest

from apple_pipe import Pipe
from lxwire import HELLO


class PipeTest(unittest.IsolatedAsyncioTestCase):
    def test_bootstrap_then_one_subscription(self):
        pipe = Pipe(lambda _: True)
        self.assertFalse(pipe.subscribe('a', 20))
        with self.assertRaises(PermissionError):
            pipe.bootstrap(None)
        self.assertEqual(pipe.bootstrap('a'), HELLO)
        self.assertEqual(pipe.bootstrap('a'), HELLO)
        with self.assertRaises(PermissionError):
            pipe.bootstrap('b')
        self.assertFalse(pipe.subscribe('b', 20))
        self.assertFalse(pipe.subscribe('a', 19))
        self.assertTrue(pipe.subscribe('a', 514))
        self.assertEqual(pipe.limit, 512)
        self.assertFalse(pipe.subscribe('a', 55))
        pipe.unsubscribe('b')
        self.assertFalse(pipe.ended.is_set())
        pipe.unsubscribe('a')
        self.assertTrue(pipe.ended.is_set())
        self.assertFalse(pipe.subscribe('a', 512))
        with self.assertRaises(PermissionError):
            pipe.bootstrap('a')

    async def test_write_bounds_and_wakeup(self):
        pipe = Pipe(lambda _: True)
        pipe.bootstrap('a')
        with self.assertRaises(PermissionError):
            pipe.accept('a', b'data')
        self.assertTrue(pipe.subscribe('a', 64))
        for central, payload in [('a', b''), ('a', bytes(513)), ('b', b'one')]:
            with self.assertRaises(PermissionError):
                pipe.accept(central, payload)
        self.assertFalse(pipe.ready.is_set())
        packet = bytearray(b'first')
        pipe.accept('a', packet)
        packet[0] = 65
        pipe.accept('a', b'second')
        self.assertTrue(pipe.ready.is_set())
        self.assertEqual(await pipe.receive(), b'first')
        self.assertEqual(await pipe.receive(), b'second')
        self.assertEqual(pipe.buffered, 0)
        waiting = asyncio.create_task(pipe.receive())
        await asyncio.sleep(0)
        pipe.stop()
        pipe.stop()
        with self.assertRaises(ConnectionError):
            await asyncio.wait_for(waiting, 1)

    async def test_stream_is_bounded_by_bytes_and_chunks(self):
        for chunk, limit in [(512, 16), (1, 416)]:
            link = Pipe(lambda _: True)
            link.bootstrap('a')
            link.subscribe('a', 64)
            for _ in range(limit):
                link.accept('a', bytes(chunk))
            with self.assertRaises(BufferError):
                link.accept('a', b'x')
            self.assertTrue(link.ended.is_set())
            with self.assertRaises(ConnectionError):
                await link.receive()

    async def test_indicate_backpressure_and_unsubscribe(self):
        sent = []

        def indicate(data):
            sent.append(data)
            return len(sent) == 2

        link = Pipe(indicate)
        link.bootstrap('a')
        link.subscribe('a', 20)
        for data in (b'', bytes(21)):
            with self.assertRaises(ConnectionError):
                await link.send(data)
        job = asyncio.create_task(link.send(b'one'))
        await asyncio.sleep(0)
        with self.assertRaises(ConnectionError):
            await link.send(b'two')
        self.assertEqual(sent, [b'one'])
        link.writable.set()
        await asyncio.wait_for(job, 1)
        self.assertEqual(sent, [b'one', b'one'])
        job = asyncio.create_task(link.send(b'last'))
        await asyncio.sleep(0)
        link.unsubscribe('a')
        with self.assertRaises(ConnectionError):
            await asyncio.wait_for(job, 1)
        self.assertEqual(sent[-1], b'last')
        self.assertFalse(link.sending)
