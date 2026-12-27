# SPDX-License-Identifier: Apache-2.0
"""Compile the actual writer and run bounded Dart validation and optional PyAV decode."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def run(long=False, decode=False):
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        tool = folder/'lengths'
        subprocess.run([os.environ.get('CC','cc'), '-std=c11','-Wall','-Wextra','-Werror','-O2',
                        '-Irecorder','tests/lengths.c','recorder/ogg_opus.c','-o',tool], cwd=ROOT, check=True)
        examples = [1,49,50,51,500,501]
        if long:
            examples.append(8*60*60*50)
        files = [folder/f'{n}.opus' for n in examples]
        for n, path in zip(examples,files):
            subprocess.run([tool,path,str(n)],check=True)
        subprocess.run(['dart','run','tool/media.dart',*files],cwd=ROOT/'dart',check=True)
        if decode:
            import av
            for n, path in zip(examples,files):
                with av.open(str(path)) as audio:
                    samples = sum(frame.samples for frame in audio.decode(audio=0))
                    if samples != n*960-312:
                        raise ValueError('unexpected decoded length')
                    print('48 kHz decoded samples',samples)


if __name__=='__main__':
    run('--long' in sys.argv, '--decode' in sys.argv)
