# SPDX-License-Identifier: Apache-2.0
"""Standard input/output only. Synthetic data. Test decisions are never used on a radio."""
import asyncio
import os
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'reference/python'))

from OpenSSL import SSL
from tlsio import Channel, Identity, secure
from tone import Session


class Pipe:
    async def open(self):
        self.data = asyncio.StreamReader(limit=8192)
        loop = asyncio.get_running_loop()
        await loop.connect_read_pipe(lambda: asyncio.StreamReaderProtocol(self.data), sys.stdin)

    async def receive(self):
        return await self.data.read(512)

    async def send(self, value):
        # Both endpoints are bounded request/response peers on local pipes.
        while value:
            n = os.write(1, value)
            if not n:
                raise BrokenPipeError
            value = value[n:]


async def test(folder, caps, mode, limit):
    if (not 1 <= limit <= 512 or caps not in (1, 2, 3, 5, 7)
            or mode not in ('open', 'closed', 'hidden', 'refuse', 'expire', 'deny-live', 'uno-wav', 'pi-wav', 'voice')):
        raise ValueError('use the local interoperability runner')
    secure(folder, True)
    home = Identity(folder, server=True)
    home.grant = folder / 'test.grant'
    print(home.digest, file=sys.stderr, flush=True)
    first = home.pinned() is None
    if first and mode == 'closed':
        print('closed, calls 0', file=sys.stderr)
        return
    pipe = Pipe()
    await pipe.open()
    tls = Channel(home, pipe, enrollment=first, limit=limit)
    count = 0
    try:
        await tls.handshake()
        if mode == 'hidden' or tls.peer == home.digest:
            return
        initial = await tls.receive()
        if initial != b'\x83\x02\x01\x00' or mode == 'refuse':
            return
        if first:
            home.enroll(tls.peer)
        clip = None
        if mode in ('uno-wav', 'pi-wav'):
            from bench import uno_wave, pi_wave
            from test_bench import uno_frame, pi_frame
            clip = uno_wave(uno_frame()) if mode == 'uno-wav' else pi_wave(pi_frame())
        if mode == 'voice':
            import threading
            from studio import Reader, Studio
            from test_studio import pulse
            audio = Studio(folder/'audio', 'PC')
            s = Reader(audio, 'My Device', lambda: home.forget(tls.peer))
            ready, resume = threading.Event(), threading.Event()
            def source():
                yield pulse()
                ready.set()
                if not resume.wait(8):
                    raise TimeoutError('test subscription')
                for _ in range(101):
                    yield pulse()
            worker = threading.Thread(target=audio.record, args=(source(),), daemon=True)
            worker.start()
            assert ready.wait(3)
        else:
            s = Session('My Device', lambda: home.forget(tls.peer), caps=caps, clip=clip,
                        approve_live=lambda: mode != 'deny-live')
        while not s.finished:
            body = initial if count == 0 else await tls.receive()
            if (mode == 'expire' and count >= 2) or home.pinned() != tls.peer:
                return
            count += 1
            await tls.send(s.handle(body))
            if mode == 'voice' and s.following and not resume.is_set():
                resume.set()
                worker.join(5)
                assert not worker.is_alive()
    except (SSL.Error, BrokenPipeError, ConnectionError):
        pass  # Deliberate disconnects and refusals are part of this fixture.
    finally:
        await tls.close()
        print('calls', count, file=sys.stderr)


if __name__ == '__main__':
    if len(sys.argv) != 6 or sys.argv[1] != '--test' or os.isatty(0) or os.isatty(1):
        sys.exit('test pipes only')
    os.umask(0o077)
    asyncio.run(test(Path(sys.argv[2]), int(sys.argv[3]), sys.argv[4], int(sys.argv[5])))
