# SPDX-License-Identifier: Apache-2.0
"""Align one buffer in an out-of-tree copy of the reviewed IDF provider. Never edit IDF."""
from hashlib import sha256
from pathlib import Path
import argparse

REVIEWED={
    '7217ace503d818cd2f0d83e8be31a187bea58c941bb408316ef2d72ef7327822',  # 5.5.6
    '5fa611586ea6a4f98eb10be6c357c1ae1c1be9bf544d72ff5a8db6c9868e2bb9',  # 6.1
}

def stage(idf,output):
    src=idf.resolve()/'components/protocomm/src/security/security2.c'
    raw=src.read_bytes()
    field=b'    uint8_t iv[AES_GCM_IV_SIZE];'
    if sha256(raw).hexdigest() not in REVIEWED or raw.count(field)!=1:
        raise ValueError('Review the alignment of the new IDF revision before use')
    if output.is_symlink() or output.resolve().is_relative_to(idf.resolve()) or output.name!='lx_aligned_security2.c':
        raise ValueError('Use a separate build directory')
    result=raw.replace(field,b'    _Alignas(aes_gcm_iv_t) '+field.strip())
    if output.exists() and output.read_bytes()==result:
        return
    if output.exists():
        raise ValueError('Unexpected file in the build directory')
    with output.open('xb') as f:
        f.write(result)

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('idf',type=Path)
    cli.add_argument('output',type=Path)
    args=cli.parse_args()
    stage(args.idf,args.output)
