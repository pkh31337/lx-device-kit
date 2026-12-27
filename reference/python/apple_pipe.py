# SPDX-License-Identifier: Apache-2.0
"""Bounded, one-central GATT stream for Core Bluetooth. No native dependencies."""
import asyncio

from lxwire import HELLO


class Pipe:
    def __init__(self, indicate):
        self.indicate = indicate
        self.owner = None
        self.limit = 0
        self.incoming = asyncio.Queue(maxsize=416)
        self.buffered = 0
        self.ready = asyncio.Event()
        self.ended = asyncio.Event()
        self.writable = asyncio.Event()
        self.sending = False

    def _current(self, peer):
        return peer and not self.ended.is_set() and self.owner == peer

    def bootstrap(self, peer):
        if self.owner is None and peer and not self.ended.is_set():
            self.owner = peer
        if not self._current(peer):
            raise PermissionError('invalid reader')
        return HELLO

    def subscribe(self, peer, size):
        if not self._current(peer) or size < 20 or self.limit:
            return False
        self.limit = min(size, 512)
        return True

    def unsubscribe(self, peer):
        if self._current(peer):
            self.stop()

    def accept(self, peer, data):
        if not self._current(peer) or not self.limit or not 1 <= len(data) <= 512:
            raise PermissionError('invalid input')
        if self.incoming.full() or self.buffered + len(data) > 8192:
            self.stop()
            raise BufferError('input full')
        self.incoming.put_nowait(bytes(data))
        self.buffered += len(data)
        self.ready.set()

    def stop(self):
        if not self.ended.is_set():
            self.ended.set()
            self.ready.set()
            self.writable.set()
            self.limit = 0
            if self.incoming.empty():
                self.incoming.put_nowait(b'')

    async def receive(self):
        if self.ended.is_set():
            raise ConnectionError('closed')
        data = await self.incoming.get()
        if not data or self.ended.is_set():
            raise ConnectionError('closed')
        self.buffered -= len(data)
        return data

    async def send(self, data):
        if self.sending or not 1 <= len(data) <= self.limit:
            raise ConnectionError('not ready')
        self.sending = True
        try:
            # The OS acknowledges indications. A false return means the
            # queue was full. Retry exactly the same fragment on readiness.
            async with asyncio.timeout(9):
                while not self.ended.is_set():
                    self.writable.clear()
                    if self.indicate(data):
                        return
                    await self.writable.wait()
                raise ConnectionError('closed')
        finally:
            self.sending = False
