# SPDX-License-Identifier: Apache-2.0
"""Round-trip a synthetic recording, results and phone copy through the C volume."""
from pathlib import Path
from contextlib import contextmanager
import argparse
import base64
import datetime
import hashlib
import io
import os
import subprocess
import sys
import tempfile
from session import ROOT,SAMPLE,lx,status


def build(exe, sanitize=False):
    flags = ['-std=gnu11','-Iinclude','-Irecorder','-O1','-Wall','-Wextra','-Werror',
             '-Wno-missing-field-initializers']
    if sanitize:
        flags.extend(['-fsanitize=address,undefined','-fno-omit-frame-pointer'])
    libs=[] if sys.platform=='darwin' else ['-Wno-deprecated-declarations','-lcrypto']
    timer=exe.with_name('bulk_clock')
    subprocess.run([os.environ.get('CC','cc'),*flags,'tests/bulk_clock.c','lx_bulk.c',
                    'recorder/network_info.c','-o',timer],cwd=ROOT,check=True)
    subprocess.run([timer],check=True)
    subprocess.run([os.environ.get('CC','cc'),*flags,'tests/live.c','lx_live.c','-o',exe.with_name('live')],cwd=ROOT,check=True)
    subprocess.run([exe.with_name('live')],check=True)
    unit=exe.with_name('unit')
    for option in ([], ['-DLX_UNIT_NO_PREVIOUS']):
        subprocess.run([os.environ.get('CC','cc'),*flags,*option,'-Iesp','tests/unit.c',
                        'esp/lx_unit.c','lx_handoff.c','-o',unit],cwd=ROOT,check=True)
        subprocess.run([unit],check=True)
    cache=exe.with_name('fat_cache')
    # The mock supplies the platform types. No IDF installation needed.
    with tempfile.TemporaryDirectory() as headers:
        for name in ('ff.h', 'diskio.h', 'esp_heap_caps.h'):
            (Path(headers)/name).touch()
        subprocess.run([os.environ.get('CC','cc'),*flags,'-I'+headers,'tests/fat_cache.c','-o',cache],
                       cwd=ROOT,check=True)
        subprocess.run([cache],check=True)
    fixture=exe.with_name('existing')
    subprocess.run([os.environ.get('CC','cc'),*flags,'tests/existing.c','lx_folder.c','lx_device.c','lx_wire.c',
        'recorder/analysis_store.c','recorder/deposit_store.c','recorder/record_names.c','-o',fixture,*libs],
        cwd=ROOT,check=True)
    with tempfile.TemporaryDirectory() as tmp:
        (Path(tmp)/'.synthetic').touch()
        subprocess.run([fixture,tmp],check=True)
    for test,program in [('recorder',exe.with_name('recorder')),('volume',exe)]:
        subprocess.run([os.environ.get('CC','cc'),*flags,'tests/'+test+'.c','lx_recorder.c','lx_handoff.c',
            'lx_folder.c','lx_device.c','lx_wire.c','lx_bulk.c','lx_folder_bulk.c','recorder/network_info.c',
            'recorder/analysis_store.c','recorder/deposit_store.c','recorder/record_names.c','-o',program,*libs],
            cwd=ROOT,check=True)
    with tempfile.TemporaryDirectory() as tmp:
        output=subprocess.check_output([exe.with_name('recorder'),tmp],text=True).splitlines()
        prefix=bytes(range(32))+bytes([65])+bytes(31)
        expected=[prefix+rights.to_bytes(4,'big')+image for rights,image in [(5,b''),(65535,bytes([70])+bytes(31))]]
        assert output==['LX2:D:'+base64.urlsafe_b64encode(data).decode().rstrip('=') for data in expected]


@contextmanager
def endpoint(exe, root, mode='resume'):
    with subprocess.Popen([exe,'--synthetic',SAMPLE,root,mode],stdin=subprocess.PIPE,stdout=subprocess.PIPE) as p:
        def exchange(body):
            p.stdin.write(len(body).to_bytes(2,'big')+body)
            p.stdin.flush()
            h=p.stdout.read(2)
            assert len(h)==2
            return p.stdout.read(int.from_bytes(h,'big'))
        try:
            yield lx.Reader(exchange)
        finally:
            p.stdin.close()
            assert p.wait(timeout=10)==0


def u(n):
    return n.to_bytes(4,'little')


def v(data):
    return int.from_bytes(data[:4],'little')


def module(r, data, *, code=0):
    op=15 if 0x60<=data[0]<=0x67 else 14
    def one(body):
        b,=r.call(op,body)
        assert len(b)>=9 and b[0]==code, (data[0], b[:9], code)
        return v(b[1:]),v(b[5:]),b[9:]
    pos,total,out=one(data)
    assert not pos
    while len(out)<total:
        assert data[0] in (9,11)
        pos,same,part=one(bytes([data[0]|128])+u(len(out))+data[1:])
        assert pos==len(out) and total==same and part
        out+=part
    assert len(out)==total
    return out


def test(exe,root):
    (root/'.test-volume').touch()
    (root/'not-an-audio-file').write_bytes(b'unrelated')
    (root/'badge_000999.opus.part').write_bytes(b'unfinished')
    raw=SAMPLE.read_bytes()
    copy_id=bytes(range(1,17))
    digest=hashlib.sha256(raw).digest()
    begin=b'a'+copy_id+u(len(raw))+u(1740000000)+digest+b'\x06sample'
    with endpoint(exe,root,'create') as r:
        assert r.count==1
        index,row=next(r.rows())
        assert row[4]==digest and row[7][:3]==bytes([7,4,1]) and row[10]==500
        assert row[9]==int(datetime.datetime(2026,12,25,12,0,1,tzinfo=datetime.timezone.utc).timestamp()*1000)
        out=io.BytesIO()
        assert r.download(index,row,out)==len(raw) and out.getvalue()==raw
        medium=r.medium
        assert v(module(r,b'\x01')[24:]) & 64
        assert module(r,b'\x15'+medium)==medium+bytes(1024)
        assert not module(r,b'\x15'+bytes(16),code=12)
        status(1,r.call,14,b'\x15')
        assert v(module(r,b'\1')[24:]) & 128
        first=b'\x16'+medium+bytes(16)
        assert module(r,first)==medium+bytes(1040)
        status(1,r.call,14,first[:-1])
        assert not module(r,b'\x16'+bytes(32),code=12)
        assert not module(r,b'\x16'+medium+bytes([1])*16,code=9)
        body=module(r,begin)
        assert body==u(0)+u(len(raw))+bytes([0])
        assert module(r,b'b'+copy_id+u(0)+raw[:1700])==u(1700)
        assert module(r,b'd\0\0\1')[:2]==bytes(2)
        assert module(r,b'd\0\0\2')[:2]==bytes([1,0])
        status(1,r.call,15,b'f'+copy_id)
        status(1,r.call,14,b'\x0f'+bytes(108))
    with endpoint(exe,root,'local') as r:
        _,local=next(r.rows())
        assert local[9]==0 and local[11]&1 and local[:9]==row[:9]
    for mode,code,flag in [('absent',12,4),('recording',11,1)]:
        with endpoint(exe,root,mode) as r:
            assert r.count==0 and r.call(10)[0]==flag
            status(code,r.call,9)
    with endpoint(exe,root) as r:
        assert medium==r.medium and next(r.rows())[1]==row
        assert v(module(r,begin))==1700
        pos=1700
        while pos<len(raw):
            part=raw[pos:pos+4075]
            have=v(module(r,b'b'+copy_id+u(pos)+part))
            assert have==pos+len(part)
            pos=have
        assert v(module(r,b'c'+copy_id))==len(raw)
        assert module(r,b'd\0\0\1')[:2]==bytes([1,0])
        got=b''.join(module(r,b'e'+copy_id+u(n)+u(4087)) for n in range(0,len(raw),4087))
        assert got==raw
        module(r,b'f'+copy_id+bytes(32),code=9)
        assert module(r,b'e'+copy_id+u(0)+u(1))==raw[:1]
        status(5,r.call,15,b'e'+copy_id+u(0)+u(4088))
        assert not module(r,b'f'+copy_id+digest)
        assert module(r,b'd\0\0\1')[:2]==bytes(2)
        name=row[5].encode().ljust(40,b'\0')
        for index in range(32):
            doc,tx=bytes([10+index])*16,bytes([100+index])*16
            head=module(r,b'\x02'+name+doc)
            assert head[:32]==medium+row[0] and head[36:68]==digest and not v(head[84:])
            data=b'example'+doc
            query=b'\x03'+name+medium+row[0]+bytes(16)+tx+u(len(data))+hashlib.sha256(data).digest()+doc+b'\0'
            assert module(r,query)==bytes(8)
            assert v(module(r,b'\x04'+tx+u(0)+data))==len(data)
            committed=module(r,b'\x06'+tx)
            assert committed[68:84]==tx and v(committed[84:])==1
            assert module(r,b'\x07'+name+row[0]+tx+u(0)+u(4087))==data
        bit=int(row[5].split('badge_')[1].split('.')[0])%8192
        assert module(r,b'\x15'+medium)==medium+(1<<bit).to_bytes(1024,'little')
        # The 32nd publication stops the first page, even in one directory.
        more=module(r,first)
        assert len(more)==32 and more[:16]==medium and any(more[16:])
        assert module(r,b'\x16'+more)==medium+bytes(16)+(1<<bit).to_bytes(1024,'little')
        assert not module(r,b'\x16'+more,code=9)
        entries=module(r,b'\x09'+name)
        assert len(entries)==4480
        assert {entries[k:k+16] for k in range(0,len(entries),140)}=={bytes([10+j])*16 for j in range(32)}
        assert r.call(1,r.generation,0)==[row]
        status(4,r.call,16,*row[:3],bytes(32))
        assert (root/row[5]).is_file()
        status(4,r.call,1,r.generation,0)
        r.count,r.medium,r.generation,r.max_object=r.call(9)
        assert r.call(1,r.generation,0)==[row]
        assert r.call(16,*row[:3],digest)==[]
        assert r.call(9)[0]==0
    assert (root/'not-an-audio-file').read_bytes()==b'unrelated'
    assert (root/'badge_000999.opus.part').read_bytes()==b'unfinished'
    print('Verified capture identity, copy interruption/restart, paged 32-document result, verified deletion and unrelated files')


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--sanitize',action='store_true')
    args=parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        exe=Path(tmp)/'volume'
        root=Path(tmp)/'card'
        root.mkdir()
        build(exe,args.sanitize)
        test(exe,root)


if __name__=='__main__':
    main()
