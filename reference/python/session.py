# SPDX-License-Identifier: Apache-2.0
"""One-user file-only port. All media requests are inside TLS.
Button/terminal approval belongs to the transport owner.
"""
import asyncio
import hashlib
import hmac
import time

from lxwire import Session, decode, encode, label
from tlsio import Channel


def pins(board, phone):
    def show(value):
        return ' '.join(value[i:i+8].upper() for i in range(0, 64, 8))
    print('BOARD  '+show(board))
    print('PHONE  '+show(phone), flush=True)


async def serve(identity, stream, name, deadline, show, approve, fragment=20):
    if not identity.server:
        raise ValueError('need server identity')
    first = identity.pinned() is None
    if first and time.monotonic() >= deadline:
        raise PermissionError('pairing closed')
    tls = Channel(identity, stream, enrollment=first, limit=fragment)
    try:
        async def start():
            await tls.handshake()
            if first:
                show(identity.digest, tls.peer)
            # The app sends OPEN only after its owner compares the fingerprints.
            request = await tls.receive()
            if request != b'\x83\x01\x01\x00':
                raise ValueError('expected OPEN')
            if first:
                if not await asyncio.wait_for(approve(), 50):
                    raise PermissionError('not approved')
                if time.monotonic() >= deadline:
                    raise PermissionError('expired')
                identity.enroll(tls.peer)
            return request
        lifetime = deadline - time.monotonic() if first else 90
        body = await asyncio.wait_for(start(), lifetime)
        provider = Session(label(name), lambda: identity.forget(tls.peer))
        while True:
            if identity.pinned() != tls.peer:
                raise PermissionError('grant ended')
            answer = provider.handle(body)
            await tls.send(answer)
            if provider.finished:
                return
            body = await tls.receive()
    finally:
        await tls.close()


class Reader:
    """A tiny file-only diagnostic client. It accepts only the documented sample."""
    def __init__(self, tls):
        self.tls = tls
        self.seq = 0

    async def ask(self, op, *args):
        self.seq += 1
        request = [1, self.seq, op]
        await self.tls.send(encode([*request, *args]))
        response = decode(await self.tls.receive())
        if len(response) < 4 or response[:3] != request or type(response[3]) is not int:
            raise ValueError('reply mismatch')
        if response[3]:
            raise ValueError('device status %d' % response[3])
        if len(response) != 4 + (4, 6, 2, 0, 2, 3, 0, 0)[op]:
            raise ValueError('unexpected fields')
        return response[4:]

    async def open(self):
        name, caps, size, count = await self.ask(0)
        self.name = label(name)
        if caps not in (1, 3) or not 1 <= count <= 32 or not 1 <= size <= 2048:
            raise ValueError('file read not supported')
        self.limit = size

    async def sample(self, expected, progress=None):
        record, revision, length, digest, title, fmt = await self.ask(1, 0)
        try:
            label(title)
            if (type(record) is not bytes or len(record) != 16 or
                    not 1 <= revision <= 0xffffffff or length != len(expected)
                    or fmt != 1 or digest != hashlib.sha256(expected).digest()):
                raise ValueError('only the bundled synthetic file is accepted')
            result = bytearray()
            while len(result) < length:
                start = len(result)
                at, part = await self.ask(2, record, revision, start, self.limit)
                if (at != start or type(part) is not bytes or
                        len(part) != min(length-start, self.limit)):
                    raise ValueError('chunk')
                result.extend(part)
                if progress:
                    progress(len(result), length)
            if not hmac.compare_digest(result, expected):
                raise ValueError('sample differs')
            return bytes(result)
        finally:
            await self.ask(3)
