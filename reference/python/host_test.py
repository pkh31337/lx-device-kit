# SPDX-License-Identifier: Apache-2.0
"""PC only. C device → Python reader and Python device → Dart client.
All links use local child pipes and fresh, private test directories.
This harness has no radio entry point.
"""
import asyncio
import os
from pathlib import Path
import sys
import tempfile
import time

from OpenSSL import SSL
from lxwire import SAMPLE
from session import Reader, serve
from tlsio import Channel, Identity


class Pipe:
    def __init__(self, process):
        self.process=process

    async def send(self, part):
        self.process.stdin.write(part)
        await self.process.stdin.drain()

    async def receive(self):
        return await self.process.stdout.read(20)


class Stdio:
    async def send(self, part):
        if os.write(1, part) != len(part):
            raise ConnectionError("incomplete pipe write")

    async def receive(self):
        return await asyncio.to_thread(os.read, 0, 20)


async def standard(folder):
    # Explicitly synthetic PC test consent. Never used by bluez.py.
    async def test_consent():
        return True
    board=Identity(folder, server=True)
    print(board.digest,file=sys.stderr,flush=True)
    try:
        await serve(board, Stdio(), 'Kit A', time.monotonic()+12, lambda a,b: None,
                    test_consent)
    except (ConnectionError, SSL.ZeroReturnError, BrokenPipeError):
        pass


async def client(exe, board, identity, mode, grant=True, remove=False, fragment=20):
    peer=await asyncio.create_subprocess_exec(str(exe),'--test',str(board),'1',mode,str(fragment),
        stdin=asyncio.subprocess.PIPE,stdout=asyncio.subprocess.PIPE,stderr=asyncio.subprocess.PIPE)
    tls=None
    try:
        pin=(await peer.stderr.readline()).decode('ascii').strip()
        new=identity.pinned() is None
        tls=Channel(identity, Pipe(peer), enrollment=new,limit=fragment)
        await tls.handshake()
        if pin!=tls.peer:
            raise RuntimeError('local fingerprint mismatch')
        if not grant:
            return
        receiver=Reader(tls)
        await receiver.open()
        if new:
            identity.enroll(tls.peer)
        assert await receiver.sample(SAMPLE)==SAMPLE
        if remove:
            assert await receiver.ask(7)==[]
            identity.forget(tls.peer)
    finally:
        if tls:
            await tls.close()
        peer.stdin.close()
        try:
            await asyncio.wait_for(peer.wait(),2)
        except TimeoutError:
            peer.kill()
            await peer.wait()
            raise
        lines=await peer.stderr.read()
        if peer.returncode!=0:
            raise ValueError('C simulator returned %d'%peer.returncode)
        if not grant or mode=='refuse':
            assert b'calls 0' in lines, lines


async def reject(work):
    try:
        await work
    except (SSL.Error,OSError,PermissionError):
        return
    raise AssertionError('should not have connected')


async def main(exe):
    with tempfile.TemporaryDirectory(prefix='lx-python-') as folder:
        base=Path(folder)
        board=base/'board'
        board.mkdir(mode=0o700)
        one=Identity(base/'one',server=False)
        other=Identity(base/'other',server=False)
        await client(exe, board, one, 'open', grant=False)
        await reject(client(exe, board, one, 'refuse'))
        assert one.pinned() is None
        await client(exe, board, one, 'open')
        await reject(client(exe, board, other, 'closed'))
        assert other.pinned() is None
        for fragment in [1,182,244,512]:
            await client(exe, board, Identity(base/'one',server=False), 'closed', fragment=fragment)
        await client(exe, board, one, 'closed', remove=True)
        await client(exe, board, other, 'open')
        print('ok  Python reader ↔ C peer · 10 TLS sessions · sample, refusal, pin, revoke')


if __name__=='__main__':
    if sys.argv[1:2]==['--stdio-test'] and len(sys.argv)==3:
        asyncio.run(standard(Path(sys.argv[2])))
    elif len(sys.argv)==2:
        asyncio.run(asyncio.wait_for(main(Path(sys.argv[1]).resolve()),45))
    else:
        raise SystemExit('host_test.py path/to/peer')
