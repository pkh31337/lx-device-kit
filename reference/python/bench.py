# SPDX-License-Identifier: Apache-2.0
"""One button, three seconds, one read-only transfer. No persistent voice file."""
import argparse
import asyncio
import binascii
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import time
from types import SimpleNamespace

from pc_audio import header, validate


def wave(raw):
    if len(raw) != 96000:
        raise ValueError('Incomplete recording')
    clip = header(len(raw)) + raw
    validate(clip)
    return clip


def uno_wave(frame):
    if len(frame) != 24002 or binascii.crc_hqx(frame[:-2], 65535) != int.from_bytes(frame[-2:], 'big'):
        raise ValueError('Short or damaged USB recording. Close Serial Monitor and try again.')
    # Remove the MAX4466 bias. Linear interpolation from 8 kHz to 16 kHz.
    data = frame[:-2]
    mean = round(sum(data)/len(data))
    gain = min(768, 32000 // max(1, max(data)-mean, mean-min(data)))
    out = bytearray()
    for a, b in zip(data, data[1:]+data[-1:]):
        out += struct.pack('<hh', (a-mean)*gain, (a+b-2*mean)*gain//2)
    return wave(bytes(out))


def uno_input(port):
    port.write(b'LX?\n')
    if port.readline(24).strip() != b'LX UNO 1':
        raise ValueError('Check UnoMic, USB port and cable')
    port.write(b'LX ARM!\n')
    if port.readline(24).strip() != b'PRESS':
        raise ValueError('Release the button and check D2')
    print('PRESS within 20 s. Speak while L is on.', flush=True)
    port.timeout = 22
    if port.readline(24).strip() != b'LX8 24000':
        raise TimeoutError('No button press')
    print('Recording 3 s', flush=True)
    port.timeout = 6
    return uno_wave(port.read(24002))


def uno(port_name):
    import serial
    from serial.tools.list_ports import comports
    if not port_name or port_name not in {p.device for p in comports()}:
        raise ValueError('Select the Uno port from python -m serial.tools.list_ports')
    with serial.Serial(port_name, 115200, timeout=2, write_timeout=1) as port:
        time.sleep(2)  # USB can reset the Uno
        port.reset_input_buffer()
        return uno_input(port)


def pi_wave(data):
    # Stereo, 32-bit slots. L/R grounded. Ignore the right channel and low padding.
    if len(data) != 48000*8:
        raise ValueError('Check the I2S clock and capture format')
    raw = bytearray(96000)
    raw[::2], raw[1::2] = data[2::8], data[3::8]
    return wave(bytes(raw))


def pi_input(button, card, run=subprocess.run):
    if not re.fullmatch('[0-9]{1,3}', card):
        raise ValueError('Use the numeric adau7002 card index from arecord -l')
    if button.is_pressed:
        raise ValueError('Release the button and check pins 11 and 9')
    print('PRESS within 20 s. Speak when Recording appears.', flush=True)
    if not button.wait_for_press(timeout=20):
        raise TimeoutError('No button press')
    print('Recording 3 s', flush=True)
    capture = run(['arecord', '-q', '--fatal-errors', '-D', 'hw:'+card+',0',
                   '-t', 'raw', '-f', 'S32_LE', '-c', '2', '-r', '16000', '-d', '3', '-'],
                  capture_output=True, check=True, timeout=7)
    if capture.stderr:
        raise OSError('Check arecord -l and close other audio apps')
    return pi_wave(capture.stdout)


def pi(card):
    from gpiozero import Button
    with Button(17, pull_up=True, bounce_time=0.03) as button:
        return pi_input(button, card)


async def windows_approve():
    import msvcrt
    while msvcrt.kbhit():
        msvcrt.getwch()
    print('After comparing BOTH IDs and approving on the phone, type YES then Enter.', flush=True)
    typed = ''
    while True:
        if not msvcrt.kbhit():
            await asyncio.sleep(.05)
            continue
        ch = msvcrt.getwch()
        if ch == '\r':
            print()
            return typed == 'YES'
        if ch not in 'YES' or len(typed) == 3:
            return False
        typed += ch
        print(ch, end='', flush=True)


def share(args, clip):
    from session import pins
    from tlsio import Identity
    name = {'uno':'LX Uno USB', 'pi':'LX Pi', 'pc':'LX Computer'}[args.board]
    if sys.platform == 'win32':
        from win_store import WindowsIdentity
        home = Path(os.environ['LOCALAPPDATA']) / 'LX Device Kit' / ('bench-'+args.board)
        identity = WindowsIdentity(home)
    else:
        home = Path.home() / ('.lx-bench-'+args.board)
        identity = Identity(home, server=True)
    first = identity.pinned() is None
    if args.forget:
        if not first and input('Remove the local phone registration? Type FORGET: ') == 'FORGET':
            identity.forget(identity.pinned())
            print('Remove the same registration on your phone.')
        return
    print('Open λx within 90 s.', 'Compare both IDs.' if first else 'Use the paired phone.', flush=True)
    if sys.platform == 'darwin':
        from macos import peripheral
        asyncio.run(peripheral(identity, name, clip=clip))
    elif sys.platform == 'win32':
        import winrt.runtime as rt
        from windows_ble import peripheral
        rt.init_apartment(rt.ApartmentType.MULTI_THREADED)
        try:
            asyncio.run(peripheral(identity, name, pins, windows_approve, clip=clip))
        finally:
            rt.uninit_apartment()
    else:
        import bluez
        options = SimpleNamespace(home=home, name=name, adapter=args.adapter, pair=first,
                                  forget=False, recorder=False)
        asyncio.run(bluez.main(options, clip=clip))


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('board', choices=['uno', 'pi', 'pc'])
    action = p.add_mutually_exclusive_group(required=True)
    action.add_argument('--mic', action='store_true', help='Record after consent and a button press')
    action.add_argument('--sample', action='store_true', help='No microphone, ten-second tone')
    action.add_argument('--forget', action='store_true', help='Remove the local phone grant only')
    p.add_argument('--port', help='Uno USB port')
    p.add_argument('--card', help='Pi adau7002 card number from arecord -l')
    p.add_argument('--adapter', default='hci0', help='Linux Bluetooth adapter')
    a = p.parse_args(argv)
    if not sys.stdin.isatty():
        p.error('Use a local terminal')
    if a.board == 'pi' and sys.platform != 'linux':
        p.error('Run this command in Raspberry Pi OS')
    if a.mic and a.board != 'pc' and not (a.port if a.board == 'uno' else a.card):
        p.error('Supply --port for Uno or --card for Pi')
    if a.forget:
        return share(a, None)
    clip = None
    if a.mic:
        if input('Everyone agrees to a 3 s microphone recording? Type RECORD: ') != 'RECORD':
            return
        if a.board == 'pc':
            import sounddevice as sd
            print('Recording 3 s', flush=True)
            with sd.RawInputStream(channels=1, samplerate=16000, dtype='int16') as stream:
                samples, lost = stream.read(48000)
                if lost:
                    raise OSError('Missing samples')
                clip = wave(bytes(samples))
        else:
            clip = uno(a.port) if a.board == 'uno' else pi(a.card)
        peak = max(abs(value) for value, in struct.iter_unpack('<h', clip[44:]))
        print('WAV', len(clip), 'bytes. Peak', peak, '/ 32768.')
        if peak == 0:
            raise ValueError('No signal. Check wiring and input.')
        print('Only this 3 s clip will be offered to one approved phone.')
    if input('Type SHARE to open Bluetooth or Enter to discard: ') == 'SHARE':
        share(a, clip)


if __name__ == '__main__':
    try:
        main()
    except (KeyboardInterrupt, EOFError):
        print('Stopped')
    except Exception as error:
        print('Stopped:', str(error) if type(error) in (ValueError, TimeoutError)
              else type(error).__name__ + '. See docs/PORTING.md.', file=sys.stderr)
        sys.exit(1)
