#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""LX Device Kit. Start with python3 kit.py check. No commands run implicitly."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / 'tools'))
import fixture
import host
import project
import field
import review

BOARD = 'ESP32-S3-DevKitC-1-N16R8-v1.1'
PROFILES = ('base', 'button', 'live', 'pdm')
PROJ = ROOT / 'examples' / 'esp32s3'


def run(args, working=ROOT):
    subprocess.run([str(x) for x in args], check=True, cwd=working)


def sample():
    try:
        body,info=fixture.load_asset(options.file)
        if options.libopus:
            fixture.decode(body,info,options.libopus)
    except (OSError,AttributeError,ValueError) as e:
        sys.exit('Sample rejected: '+str(e))
    info['decoded']=bool(options.libopus)
    info['seconds']=info['valid_samples']/16000
    info['packets']=len(info['packets'])
    info['id']=info['sha256'][:32]
    info['revision']=1
    print(json.dumps(info,indent=2))


def verify():
    profile = json.loads((ROOT/'protocol/profile.json').read_text(encoding='utf-8'))
    tone = fixture.inspect(fixture.TONE.read_bytes())
    for key, field in [('bytes','bytes'),('sha256','sha256'),('valid_samples','samples16k')]:
        if tone[key] != profile['sample'][field]:
            raise ValueError('sample mismatch: ' + key)
    if profile['sample']['duration_ms']*16 != tone['valid_samples']:
        raise ValueError('duration mismatch')
    print('ok  Sample 01: %d bytes, %d packets, %d valid samples (16 kHz)'
          % (tone['bytes'],len(tone['packets']),tone['valid_samples']), flush=True)
    with tempfile.TemporaryDirectory(prefix='lx-test-') as out:
        host.build(Path(out), sanitizers=options.sanitizers)
    run([sys.executable, '-B', '-m', 'unittest', 'discover', '-s', 'tests', '-p', 'test_*.py'])


def integration():
    host.build(options.out, tls=True, source=options.mbedtls, provider=options.project)
    run(['dart', 'pub', 'get'] + (['--offline'] if options.offline else []), ROOT/'dart')
    run(['dart','analyze'], ROOT/'dart')
    run(['dart','run','tool/contract.dart'], ROOT/'dart')
    run(['dart','run','tool/interop.dart',options.out.resolve()/'peer'], ROOT/'dart')
    if options.project:
        run(['dart','run','tool/interop.dart',options.out.resolve()/'project-peer',
             '--project', options.project.resolve()], ROOT/'dart')
    if options.soak:
        run(['dart','run','tool/soak.dart',options.out.resolve()/'peer']+
            (['--realtime'] if options.soak=='realtime' else []), ROOT/'dart')


def cross():
    peer=options.peer.resolve()
    if not peer.is_file():
        sys.exit('Run kit.py interop first or specify --peer path/to/peer')
    port=ROOT/'reference'/'python'
    python=os.path.abspath(sys.executable)
    run([python,'-B',port/'vectors.py'])
    if options.cddl:
        run([python,'-B',port/'validate_cddl.py'])
    run([python,'-B',port/'test_link.py','-v'])
    run([python,'-B',port/'host_test.py',peer])
    run(['dart','run','tool/independent.dart',python], ROOT/'dart')


def build():
    if not os.environ.get('IDF_PATH') or not shutil.which('idf.py'):
        sys.exit('Activate ESP-IDF 5.5.6 first. See docs/START.md.')
    if options.project and (options.profile not in ('base','button') or options.sample):
        sys.exit('--project supports base or button with sample.opus from the project')
    asset = options.sample or fixture.TONE
    if options.profile=='live' and asset.resolve()!=fixture.TONE.resolve():
        sys.exit('The live-only profile always plays the synthetic tone. Use --profile base for a file.')
    arduino = options.arduino.resolve() if options.arduino else None
    if arduino and (arduino.name != 'arduino' or not (arduino/'cores/esp32/Arduino.h').is_file()):
        sys.exit('Point --arduino to an Arduino-ESP32 3.3.7 checkout named arduino')
    tag = ('custom-' if options.project else '') + ('arduino-' if arduino else '')
    out = options.out.resolve() / (tag + options.profile)
    custom = None
    if options.project:
        custom = out/'provider'
        project.stage(options.project,custom)
        asset = custom/'sample.opus'
    fixture.load_asset(asset)
    out.mkdir(parents=True, exist_ok=True)
    defaults = [PROJ/'sdkconfig.defaults']
    if options.profile!='base':
        defaults.append(PROJ/('sdkconfig.'+options.profile))
    if arduino:
        defaults.append(PROJ/'sdkconfig.arduino')
        # Manual core only. Do not download optional Arduino libraries.
        os.environ['IDF_COMPONENT_MANAGER'] = '0'
    args = ['idf.py', '-B', out/'idf', '-DSDKCONFIG='+str(out/'sdkconfig'),
            '-DSDKCONFIG_DEFAULTS='+';'.join(map(str,defaults)),
            '-DLX_ARDUINO='+str(arduino or ''),
            '-DLX_PROVIDER='+str(custom or ''),
            '-DLX_SAMPLE='+str(asset.resolve())]
    run(args + ['build'], PROJ)
    settings = (out/'sdkconfig').read_text(encoding='utf-8').splitlines()
    if arduino and ('CONFIG_ARDUINO_SELECTIVE_COMPILATION=y' not in settings or
                    'CONFIG_AUTOSTART_ARDUINO=y' in settings or
                    'CONFIG_FREERTOS_HZ=1000' not in settings):
        sys.exit('Unexpected Arduino configuration. Use a fresh --out directory.')
    active = [p for p in ('FILES','BUTTON','LIVE','PDM') if 'CONFIG_LX_'+p+'=y' in settings]
    if active != {'base':['FILES'],'button':['FILES','BUTTON'],'live':['LIVE'],
                  'pdm':['FILES','BUTTON','PDM']}[options.profile]:
        sys.exit('Unexpected board configuration. Use a fresh --out directory.')
    bundle = out/'image'
    bundle.mkdir(exist_ok=True)
    parts = []
    for at, rel in [(0,'bootloader/bootloader.bin'), (32768,'partition_table/partition-table.bin'),
                    (65536,'lx_starter.bin')]:
        file = out/'idf'/rel
        target = bundle/file.name
        shutil.copyfile(file, target)
        parts.append(dict(path=file.name, offset=at, bytes=target.stat().st_size,
                          sha256=hashlib.sha256(target.read_bytes()).hexdigest()))
    manifest = dict(board=BOARD,profile=options.profile,chip='esp32s3',parts=parts)
    (bundle/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n',encoding='utf-8')
    print('USB image:',bundle)


def install():
    if not options.confirm_board or options.confirm_board!=BOARD or not options.port:
        sys.exit('Explicit --port and --confirm-board '+BOARD+' required')
    folder = options.image.resolve()
    m = json.loads((folder/'manifest.json').read_text(encoding='utf-8'))
    if m['board']!=BOARD or m['chip']!='esp32s3' or m['profile'] not in PROFILES:
        sys.exit('Wrong hardware profile')
    # Trust the source of this package before use. Digests check integrity only.
    import usb
    images=usb.parts(folder,m)
    print('Dedicated development board only. This replaces existing firmware on',options.port)
    if input('Type FLASH to continue: ')!='FLASH':
        sys.exit('Cancelled')
    usb.install(options.port,images)


def console():
    import usb
    usb.check_port(options.port)
    run([sys.executable,'-m','serial.tools.miniterm',options.port,'115200','--echo','--eol','LF'])


def main():
    global options
    p=argparse.ArgumentParser(description=__doc__)
    commands=p.add_subparsers(dest='cmd',required=True)
    export=commands.add_parser('bundle',help='export only reviewed original sources to a new, local ZIP')
    export.add_argument('file',type=Path)
    export.set_defaults(action=lambda:review.build(options.file))
    trial=commands.add_parser('trial',help='create or check a local, non-identifying field sheet')
    trial.add_argument('file',type=Path)
    mode=trial.add_mutually_exclusive_group()
    mode.add_argument('--new',action='store_true')
    mode.add_argument('--strict',action='store_true',help='return 2 while evidence is incomplete')
    trial.set_defaults(action=lambda:field.create(options.file) if options.new else field.show(options.file,options.strict))
    new=commands.add_parser('new',help='create an editable portable C file provider in a new directory')
    new.add_argument('directory',type=Path)
    new.add_argument('--name',required=True)
    new.add_argument('--sample',type=Path,default=fixture.TONE)
    new.set_defaults(action=lambda:project.create(options.directory,options.name,options.sample))
    demo=commands.add_parser('test-project',help='compile and run your trusted local C provider, no board')
    demo.add_argument('directory',type=Path)
    demo.add_argument('--sanitizers',action='store_true')
    demo.set_defaults(action=lambda:project.test(options.directory,options.sanitizers))
    media=commands.add_parser('sample',help='inspect a custom 20 ms mono Ogg Opus asset locally')
    media.add_argument('file',type=Path,nargs='?',default=fixture.TONE)
    media.add_argument('--libopus',type=Path,help='also decode every packet using this trusted local library')
    media.set_defaults(action=sample)
    check=commands.add_parser('check' , help='offline C11 and Python tests, no hardware')
    check.add_argument('--sanitizers',action='store_true')
    check.set_defaults(action=verify)
    tls=commands.add_parser('interop',help='Dart + Mbed TLS, no radio or Internet required with cached packages')
    tls.add_argument('--out',type=Path,default=ROOT/'out/host')
    tls.add_argument('--mbedtls',type=Path)
    tls.add_argument('--soak',choices=['fast','realtime'])
    tls.add_argument('--offline',action='store_true')
    tls.add_argument('--project',type=Path,help='also exercise a trusted kit.py new provider through TLS and Dart')
    tls.set_defaults(action=integration)
    other=commands.add_parser('cross',help='independent Python, Dart and C port tests, no radio')
    other.add_argument('--peer',type=Path,default=ROOT/'out/host/peer')
    other.add_argument('--cddl',action='store_true',help='also check CDDL using the optional Ruby cddl tool')
    other.set_defaults(action=cross)
    esp=commands.add_parser('build',help='compile one ESP32-S3 USB image. No flashing.')
    esp.add_argument('--profile',choices=PROFILES,default='base')
    esp.add_argument('--arduino',type=Path,help='optional Arduino-ESP32 3.3.7 source directory named arduino')
    esp.add_argument('--sample',type=Path)
    esp.add_argument('--project',type=Path,help='custom file provider from kit.py new')
    esp.add_argument('--out',type=Path,default=ROOT/'out/esp')
    esp.set_defaults(action=build)
    write=commands.add_parser('install',help='install an image on an explicitly named dedicated board')
    write.add_argument('--image',type=Path,required=True)
    write.add_argument('--port',required=True)
    write.add_argument('--confirm-board',choices=[BOARD],required=True)
    write.set_defaults(action=install)
    uart=commands.add_parser('console',help='trusted local serial console for enrollment')
    uart.add_argument('--port',required=True)
    uart.set_defaults(action=console)
    options=p.parse_args()
    try:
        options.action()
    except (ValueError, OSError) as err:
        sys.exit(str(err))


if __name__=='__main__':
    main()
