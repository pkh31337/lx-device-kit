# SPDX-License-Identifier: Apache-2.0
"""Transfer synthetic data over real loopback TCP. The control link uses pipes.
This does not benchmark or claim to exercise the Wi-Fi radio on any device.
"""
from concurrent.futures import ThreadPoolExecutor
import argparse
from hashlib import sha256
from pathlib import Path
import socket
import subprocess
import struct
import tempfile
import time

from volume import ROOT, SAMPLE, build, endpoint, module, status, u, v


def body(direction, medium, identity, hash_, size, at=0, track=0, revision=0):
    return struct.pack('<B16s16s32sQQQQ', direction, medium, identity, hash_, size, at, track, revision)


def receive(sock, size):
    data=bytearray()
    while len(data)<size:
        b=sock.recv(min(size-len(data),65536))
        if not b:
            raise OSError('closed early')
        data.extend(b)
    return data


def exchange(r, q, data, *, error=0, bad_ticket=False, cut=0):
    direction=q[0]
    at=int.from_bytes(q[73:81],'little')
    offer,=r.call(17,q)
    assert offer[:3]==b'\x0a\x01\x09' and offer[-22:-18]==bytes((127,0,0,1))
    with ThreadPoolExecutor(1) as worker:
        with socket.create_connection(('127.0.0.1', int.from_bytes(offer[-18:-16],'little')),timeout=3) as sock:
            run=worker.submit(r.call,17,bytes([128|direction]))
            try:
                sock.sendall(b'LXB\x02'+(bytes(16) if bad_ticket else offer[-16:]))
                assert receive(sock,1)==bytes([direction])
                if direction==3:
                    sock.sendall(memoryview(data)[at:cut or None])
                else:
                    got=receive(sock,(cut or len(data))-at)
                    assert got==data[at:cut or None]
                if not cut:
                    assert receive(sock,1)==b'\xa5'
                    sock.sendall(b'\x5a')
            except OSError:
                if not error:
                    raise
        if error:
            status(error,run.result,4)
        else:
            assert run.result(timeout=4)==[struct.pack('<Q',len(data))]


def test(exe, root, loops):
    (root/'.test-volume').touch()
    sample=SAMPLE.read_bytes()
    with endpoint(exe,root,'create') as r:
        row,=r.call(1,r.generation,0)
        raw=body(1,r.medium,row[0],row[4],len(sample),39,0,1)
        exchange(r,raw,sample)
        status(8,r.call,17,b'\x81')
    with endpoint(exe,root) as r:
        row,=r.call(1,r.generation,0)
        status(4,r.call,17,raw[:-8]+bytes(8))
        status(4,r.call,17,raw)
    for name,err in [('interrupt',11),('flat',14),('remove',12),('lost',8),('revoke',2),('resume',2)]:
        with endpoint(exe,root,name) as r:
            row,=r.call(1,r.generation,0)
            exchange(r,raw,sample,error=err,bad_ticket=name=='resume')
    for size in [3,11,22]:
        base=bytes(range(256))*4096
        data=base*size
        hash_=sha256(data).digest()
        t=time.monotonic()
        for i in range(loops):
            uid=bytes([size,i])+bytes(14)
            begin=b'a'+uid+u(len(data))+u(1764000000)+hash_+b'\x04test'
            with endpoint(exe,root) as r:
                assert v(module(r,begin))==0
                put=body(3,r.medium,uid,hash_,len(data))
                get=body(2,r.medium,uid,hash_,len(data))
                if i==0:
                    other=put[:33]+bytes([1])*32+put[65:]
                    exchange(r,other,data,error=9)
            if i==0:
                for percent in (10,50,90):
                    cut=len(data)*percent//100
                    with endpoint(exe,root) as r:
                        start=v(module(r,begin))
                        assert start<cut
                        exchange(r,body(3,r.medium,uid,hash_,len(data),start),data,error=7,cut=cut)
                    with endpoint(exe,root) as r:
                        offset=v(module(r,begin))
                        assert start<offset<=cut and cut-offset<16384
                        assert module(r,b'd\0\0\1')[:2]==bytes(2)
            with endpoint(exe,root) as r:
                offset=v(module(r,begin))
                exchange(r,body(3,r.medium,uid,hash_,len(data),offset),data)
                assert v(module(r,b'c'+uid))==len(data)
                assert module(r,begin)[-1]==1
                assert v(module(r,b'c'+uid))==len(data)
                exchange(r,get,data)
                if i==0:
                    for percent in (10,50,90):
                        at=len(data)*percent//100
                        exchange(r,body(2,r.medium,uid,hash_,len(data),at),data)
                assert not module(r,b'f'+uid+hash_)
        print('Loopback TCP',size,'MiB',loops,'round trips, exact bytes + commit + resume,',
              round(time.monotonic()-t,3),'s including setup',flush=True)


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--sanitize',action='store_true')
    parser.add_argument('--loops',default=5,type=int,choices=range(1,21))
    args=parser.parse_args()
    with tempfile.TemporaryDirectory() as name:
        root=Path(name)
        exe=root/'bulk'
        build(exe,args.sanitize)
        test(exe,root,args.loops)
        fixture=root/'dart'
        fixture.mkdir()
        (fixture/'.test-volume').touch()
        subprocess.run(['dart','run','tool/volume.dart',exe,SAMPLE.resolve(),fixture],
                       check=True,cwd=ROOT/'dart',timeout=90)


if __name__=='__main__':
    main()
