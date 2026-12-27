# SPDX-License-Identifier: Apache-2.0
"""Compile the synthetic TLS endpoint and test on local pipes. No network or device."""
from pathlib import Path
import argparse
import os
import re
import shlex
import subprocess
import tempfile
from fixture import HERE, c_include


def build(src, out, sanitize=False, compiled=None, project_dir=None):
    src = Path(src).resolve()
    out = Path(out).resolve()
    out.mkdir(exist_ok=True, parents=True)
    header = src/'include/mbedtls/build_info.h'
    version = re.search(r'^#define\s+MBEDTLS_VERSION_MAJOR\s+(\d+)', header.read_text(), re.M)
    if not version or int(version[1]) not in (3,4):
        raise ValueError('Supply a complete Mbed TLS 3.6 or 4.1 release tree')
    v4 = int(version[1]) == 4
    provider='examples/tone/tone.c'
    if project_dir:
        import project
        project.stage(project_dir,out)
        c_include(out/'sample.inc',out/'sample.opus',live=False)
        provider=out/'source.c'
    else:
        c_include(out/'sample.inc')
    libs = Path(compiled).resolve() if compiled else out/'mbed'
    if not compiled:
        cfg = ['cmake', '-S', src, '-B', libs, '-DENABLE_TESTING=OFF','-DENABLE_PROGRAMS=OFF',
               '-DCMAKE_BUILD_TYPE=Release','-DMBEDTLS_FATAL_WARNINGS=OFF','-DCMAKE_POLICY_VERSION_MINIMUM=3.5']
        if v4:
            cfg.append('-DGEN_FILES=OFF')
        subprocess.run(cfg,check=True)
        subprocess.run(['cmake','--build',libs,'-j','4'],check=True)
    exe = out/'peer'
    flags = shlex.split(os.environ.get('CC','cc')) + [
        '-std=c11','-Wall','-Wextra','-Werror','-O1','-g','-Iinclude','-Iexamples/tone',
        '-I',out,'-I',src/'include']
    if v4:
        flags += ['-I',src/'tf-psa-crypto/include','-I',src/'tf-psa-crypto/drivers/builtin/include']
    if sanitize:
        flags += ['-fsanitize=address,undefined','-fno-omit-frame-pointer']
    subprocess.run([*flags,'lx_access.c','tests/access.c','-o',out/'access'],check=True,cwd=HERE)
    subprocess.run([out/'access'],check=True)
    if project_dir:
        flags+=['-DLX_CUSTOM_PROVIDER']
    subprocess.run([*flags,'lx_device.c','lx_secure.c','lx_wire.c',provider,'tests/peer.c',
                    '-L',libs/'library','-lmbedtls','-lmbedx509','-lmbedcrypto','-o',exe],
                   check=True,cwd=HERE)
    subprocess.run([*flags,'lx_device.c','lx_wire.c','lx_release.c','tests/release.c',
                    '-L',libs/'library','-lmbedcrypto','-o',out/'release'],check=True,cwd=HERE)
    subprocess.run([out/'release'],check=True)
    subprocess.run([*flags,'lx_device.c','lx_wire.c','lx_release.c','lx_slot.c','lx_installer.c',
                    'tests/installer.c','-L',libs/'library','-lmbedcrypto','-o',out/'installer'],
                   check=True,cwd=HERE)
    subprocess.run([out/'installer'],check=True)
    return exe


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--mbedtls',required=True,type=Path,help='Release source directory')
    parser.add_argument('--compiled',type=Path,help='Reuse an existing matching CMake build')
    parser.add_argument('--sanitize',action='store_true')
    parser.add_argument('--project',type=Path,help='Trusted generated read-only project')
    args=parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        exe=build(args.mbedtls,tmp,args.sanitize,args.compiled,args.project)
        subprocess.run(['dart','run','tool/release.dart',exe.parent/'release'],check=True,cwd=HERE/'dart',timeout=90)
        extra=['--project',args.project.resolve()] if args.project else []
        subprocess.run(['dart','run','tool/interop.dart',exe,*extra],check=True,cwd=HERE/'dart',timeout=240)


if __name__=='__main__':
    main()
