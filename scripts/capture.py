# SPDX-License-Identifier: Apache-2.0
"""Exercise mono capture with libopus, SDK validation, storage and optional independent decoding."""
from pathlib import Path
import argparse
import hashlib
import os
import shlex
import subprocess
import sys
import tempfile

from fixture import inspect

ROOT=Path(__file__).resolve().parents[1]
SOURCES=['tests/capture.c','lx_capture.c','lx_take.c','lx_live.c','lx_folder.c','lx_device.c','lx_wire.c',
         *['recorder/'+f+'.c' for f in ('pcm','agc','ogg_opus','analysis_store','deposit_store','record_names')]]


def compile_test(output,sanitize):
    flags=['-std=gnu11','-Iinclude','-Irecorder','-O2','-Wall','-Wextra','-Werror',
           '-Wno-missing-field-initializers']
    if sanitize:
        flags+=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all']
    libs=shlex.split(subprocess.check_output(['pkg-config','--cflags','--libs','opus'],text=True))
    if sys.platform!='darwin':
        libs+=['-Wno-deprecated-declarations','-lcrypto']
    subprocess.run([*shlex.split(os.getenv('CC','cc')),*flags,*SOURCES,*libs,'-lm','-o',output],
                   cwd=ROOT,check=True)


def decode_file(path,samples,tone):
    import av
    import numpy as np
    total=0
    head=[]
    with av.open(str(path)) as f:
        for frame in f.decode(audio=0):
            if frame.sample_rate!=48000 or len(frame.layout.channels)!=1:
                raise AssertionError('Output format')
            if total<24000 and tone:
                head.append(frame.to_ndarray().ravel())
            total+=frame.samples
    if total!=samples*3:
        raise AssertionError((total,samples*3))
    if tone:
        waveform=np.concatenate(head)[2400:21600]
        peak=np.argmax(np.abs(np.fft.rfft(waveform)))*48000/len(waveform)
        if abs(peak-tone)>3:
            raise AssertionError(('Unexpected input pair',peak,tone))


def check(folder,output,tone=0,decode=True):
    args=[]
    total=0
    for line in output.splitlines():
        if not line.startswith('file '):
            continue
        _,name,amount,packets,length,digest=line.split()
        path=next((folder/'Recordings').glob('*/'+name))
        if path.stat().st_size!=int(length) or hashlib.sha256(path.read_bytes()).hexdigest()!=digest:
            raise AssertionError('Card digest or size')
        if decode:
            decode_file(path,int(amount),tone)
        args.extend([str(path),amount,packets])
        total+=int(amount)
    if not args:
        raise AssertionError('No recordings returned')
    subprocess.run(['dart','run','tool/capture.dart',*args],cwd=ROOT/'dart',check=True)
    print(folder.name,len(args)//3,'files,',total,'samples',flush=True)
    return total


def run(folder,sanitize=False,long=False,decode=False):
    exe=folder/'record'
    compile_test(exe,sanitize)
    def record(name,lanes,first,mode):
        return subprocess.check_output([exe,folder/name,str(lanes),str(first),str(mode)],text=True)
    for lanes in (2,4):
        print(record(f'failure{lanes}',lanes,0,'faults').strip())
        name=f'split{lanes}'
        check(folder/name,record(name,lanes,0,'roll'),decode=decode)
        for mode in ('linked','late','drop'):
            name = mode + str(lanes)
            output = record(name, lanes, 0, mode)
            if check(folder/name,output,decode=decode) != 12 * 320:
                raise AssertionError('Live view must not change the recording')
            raw = next((folder/name).rglob('*.opus')).read_bytes()
            complete = [raw[at:at+n] for at,n in inspect(raw)['packets']]
            received = [(int(row[1]),bytes.fromhex(row[2])) for row in
                        map(str.split,output.splitlines()) if row and row[0]=='packet']
            expected = list(enumerate(complete))
            if mode=='late':
                expected = expected[received[0][0]:]
            if mode=='drop':
                expected = expected[:3]
            if len(complete)!=13 or not received or received!=expected:
                raise AssertionError('Live packets differ from the sealed file')
    frames=360000 if long else 500
    for name,lanes,first in [('single',2,0),('dual',4,2)]:
        got=check(folder/name,record(name,lanes,first,frames),500 if not first else 1000,decode)
        if got!=frames*320:
            raise AssertionError('Missing samples')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out',type=Path,help='New folder to keep test data')
    for flag in ('sanitize','long','decode'):
        p.add_argument('--'+flag,action='store_true')
    args=p.parse_args()
    with tempfile.TemporaryDirectory() as t:
        folder=Path(t) if not args.out else args.out.resolve()
        if args.out:
            folder.mkdir()
        run(folder,args.sanitize,args.long,args.decode)
