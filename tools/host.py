# SPDX-License-Identifier: Apache-2.0
"""Build the C core test and an optional private stdio TLS peer. Never opens a port."""
import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys

from fixture import HERE, c_include


def run(*args):
    subprocess.run([str(x) for x in args], check=True)


def build(out, tls=False, sanitizers=False, source=None, provider=None):
    out = out.resolve()
    out.mkdir(exist_ok=True, parents=True)
    c_include(out/'sample.inc')
    core = HERE/'core'
    tone = HERE/'examples'/'tone'
    flags = shlex.split(os.environ.get('CC', 'cc')) + [
        '-std=c11', '-Wall', '-Wextra', '-Werror', '-O1', '-g',
        '-I', out, '-I', core/'include', '-I', tone, core/'lx_device.c', tone/'tone.c',
    ]
    if sanitizers:
        flags += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer']
    if not tls:
        run(*flags, HERE/'tests'/'test_core.c', '-o', out/'core_test')
        run(out/'core_test')
        run(*flags, HERE/'tests'/'contract.c', '-o', out/'contract')
        cases=json.loads((HERE/'protocol'/'cases.json').read_text(encoding='utf-8'))
        count=0
        for group in cases['groups']:
            expected=[s['response'] or 'disconnect' for s in group['steps']]
            data=''.join(s['request']+'\n' for s in group['steps'])
            got=subprocess.run([str(out/'contract'),str(group['caps']),
                                'yes' if group['approve_live'] else 'no'],
                               text=True,input=data,stdout=subprocess.PIPE,check=True).stdout.splitlines()
            if got!=expected:
                raise ValueError('C contract: '+group['name'])
            count+=len(got)
        print('ok  C provider: %d exact requests, replies and disconnects'%count,flush=True)
        return
    if source is None:
        if 'IDF_PATH' not in os.environ:
            sys.exit('Source ESP-IDF export.sh or supply --mbedtls /path/to/mbedtls-3.6')
        source = Path(os.environ['IDF_PATH'])/'components'/'mbedtls'/'mbedtls'
    if not (source/'include'/'mbedtls'/'ssl.h').exists():
        sys.exit('Need Mbed TLS 3.6 source with submodules')
    mbed = out/'mbed'
    run('cmake', '-S', source, '-B', mbed, '-DENABLE_TESTING=OFF', '-DENABLE_PROGRAMS=OFF',
        '-DCMAKE_BUILD_TYPE=Release', '-DMBEDTLS_FATAL_WARNINGS=OFF', '-DCMAKE_POLICY_VERSION_MINIMUM=3.5')
    run('cmake', '--build', mbed, '-j', '4')
    run(*flags, '-I', source/'include', core/'lx_secure.c', HERE/'tests'/'peer.c',
        '-L', mbed/'library', '-lmbedtls', '-lmbedx509', '-lmbedcrypto', '-o', out/'peer')
    print(out/'peer')
    if provider is not None:
        import project
        custom=out/'project-peer-source'
        project.stage(provider,custom)
        c_include(custom/'sample.inc',custom/'sample.opus',live=False)
        args=[flag for flag in flags if flag!=tone/'tone.c']
        run(*args, '-I', custom, '-DLX_CUSTOM_PROVIDER=1', custom/'source.c',
            '-I', source/'include', core/'lx_secure.c', HERE/'tests'/'peer.c',
            '-L', mbed/'library', '-lmbedtls', '-lmbedx509', '-lmbedcrypto', '-o', out/'project-peer')



if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('out', type=Path)
    p.add_argument('--tls', action='store_true')
    p.add_argument('--sanitizers', action='store_true')
    p.add_argument('--mbedtls', type=Path)
    a = p.parse_args()
    build(a.out, a.tls, a.sanitizers, a.mbedtls)
