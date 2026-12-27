# SPDX-License-Identifier: Apache-2.0
"""Local controls and microphone adapters. A phone cannot arm or start a microphone."""
import argparse
import asyncio
import binascii
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import threading
import time
from types import SimpleNamespace

from studio import Studio, RESERVE


def usb_blocks(port, stop):
    sequence = 0
    bias = previous = None
    while True:
        tag = port.read(1)
        if tag not in (b'\0', b'\1'):
            raise OSError('UNO disconnected or lost data')
        length = 4 if tag == b'\0' else 164
        data = port.read(length)
        if (len(data) != length or int.from_bytes(data[:2], 'big') != sequence or
                binascii.crc_hqx(data[:-2], 65535) != int.from_bytes(data[-2:], 'big')):
            raise OSError('Incomplete USB recording')
        if length == 4:
            return
        if stop.is_set():
            port.write(b'-')
        elif sequence % 25 == 0:
            port.write(b'+')
        sequence = (sequence + 1) & 65535
        pcm = bytearray()
        for sample in data[2:-2]:
            if bias is None:
                bias, previous = float(sample), 0
            bias += (sample-bias)/64
            value = max(-32768, min(32767, round((sample-bias)*512)))
            pcm += struct.pack('<hh', (previous+value)//2, value)
            previous = value
        yield bytes(pcm)


def pi_blocks(proc, button, stop):
    released = False
    while not stop.is_set():
        if not button.is_pressed:
            released = True
        elif released:
            return
        data = proc.stdout.read(2560)
        if len(data) != 2560:
            raise OSError('Check I2S microphone, card number and arecord output')
        pcm = bytearray(640)
        pcm[::2], pcm[1::2] = data[2::8], data[3::8]
        yield bytes(pcm)


def pc_blocks(stop):
    import av
    import sounddevice as sd
    rate = int(sd.query_devices(kind='input')['default_samplerate'])
    if not 8000 <= rate <= 96000:
        raise ValueError('Unsupported microphone sample rate')
    convert = av.AudioResampler(format='s16', layout='mono', rate=16000)
    pending = bytearray()
    with sd.RawInputStream(channels=1, samplerate=rate, dtype='int16') as stream:
        while not stop.is_set():
            raw, lost = stream.read(rate//50)
            if lost:
                raise OSError('Microphone overflow')
            frame = av.AudioFrame(format='s16', layout='mono', samples=len(raw)//2)
            frame.sample_rate = rate
            frame.planes[0].update(bytes(raw))
            for out in convert.resample(frame):
                pending.extend(bytes(out.planes[0])[:out.samples*2])
            while len(pending) >= 640:
                yield bytes(pending[:640])
                del pending[:640]
    for out in convert.resample(None):
        pending.extend(bytes(out.planes[0])[:out.samples*2])
    while pending:
        yield bytes(pending[:640]).ljust(640, b'\0')
        del pending[:640]


class Controls:
    def __init__(self, studio):
        self.studio = studio
        self.stop, self.exit = threading.Event(), threading.Event()
        self.start, self.pending, self.approved = (threading.Event() for _ in range(3))
        self.running = threading.Event()

    def command(self, line):
        if line == 'q':
            self.exit.set()
            self.stop.set()
        elif line == 'YES' and self.pending.is_set():
            self.approved.set()
        elif line == 's':
            if self.running.is_set():
                self.stop.set()
            elif self.studio.board == 'PC':
                self.start.set()

    def terminal(self):
        for line in sys.stdin:
            self.command(line.strip())
            if self.exit.is_set():
                return
        self.command('q')

    async def approve(self):
        self.approved.clear()
        print('Check BOTH fingerprints and accept in λx. Match? Type YES and Enter.', flush=True)
        self.pending.set()
        try:
            while not self.approved.is_set() and not self.exit.is_set():
                await asyncio.sleep(.05)
            return not self.exit.is_set()
        finally:
            self.pending.clear()

    def save(self, frames):
        self.running.set()
        print('● 녹음 중 / Recording. Press again to stop.', flush=True)
        before = self.studio.count
        try:
            self.studio.record(frames)
            print('Saved / 저장 완료' if self.studio.count > before else 'Cancelled / 취소', flush=True)
        finally:
            frames.close()
            self.running.clear()
            self.stop.clear()

    def computer(self):
        print('s + Enter = start / stop · q + Enter = quit', flush=True)
        while not self.exit.is_set():
            if self.start.wait(.15):
                self.start.clear()
                if not self.exit.is_set():
                    self.save(pc_blocks(self.stop))

    def pi(self, card):
        from gpiozero import Button
        with Button(17, pull_up=True, bounce_time=.05) as button:
            while not self.exit.is_set():
                if button.is_pressed:
                    button.wait_for_release(timeout=.2)
                    continue
                if not button.wait_for_press(timeout=.25) or self.exit.is_set():
                    continue
                command = ['arecord', '-q', '--fatal-errors', '-D', 'hw:'+card+',0',
                           '-t', 'raw', '-f', 'S32_LE', '-c', '2', '-r', '16000', '-']
                with subprocess.Popen(command, stdout=subprocess.PIPE) as proc:
                    try:
                        self.save(pi_blocks(proc, button, self.stop))
                    finally:
                        proc.terminate()

    def uno(self, port):
        import serial
        from serial.tools.list_ports import comports
        if port not in {p.device for p in comports()}:
            raise ValueError('Check the UNO port')
        with serial.Serial(port, 115200, timeout=2, write_timeout=1) as device:
            time.sleep(2)
            device.reset_input_buffer()
            device.write(b'LX?\n')
            if device.readline(24).strip() != b'LX UNO 1':
                raise ValueError('Check UnoMic and close Serial Monitor')
            while not self.exit.is_set():
                device.timeout = 2
                device.write(b'LX LIVE\n')
                result = device.readline(24).strip()
                if result == b'RELEASE':
                    time.sleep(.25)
                    continue
                if result != b'PRESS':
                    raise ValueError('Install UnoMic 0.5.0 or newer')
                device.timeout = .4
                while not self.exit.is_set():
                    if not device.in_waiting:
                        time.sleep(.01)
                        continue
                    result = device.readline(24).strip()
                    if result == b'TIMEOUT':
                        break
                    if result != b'LX8 LIVE':
                        raise OSError('Unexpected UNO reply')
                    device.timeout = 2
                    try:
                        self.save(usb_blocks(device, self.stop))
                    except Exception:
                        device.write(b'-')
                        raise
                    break

    def run(self, args):
        try:
            if args.board == 'pc':
                self.computer()
            elif args.board == 'pi':
                self.pi(args.card)
            else:
                self.uno(args.port)
        except Exception as error:
            print('Recording interrupted. Check local files. / 녹음 중단', error, flush=True)
            self.exit.set()
            self.failed = True


async def broadcast(control, args, home, identity):
    from session import pins
    name = 'LX Voice ' + control.studio.board
    initial = identity.pinned() is None
    while not control.exit.is_set():
        first = identity.pinned() is None
        if first and not initial:
            print('Phone removed. Restart locally to share again.')
            return
        if first:
            print('Pair in λx within 90 seconds.', flush=True)
        try:
            if sys.platform == 'darwin':
                from macos import peripheral
                await peripheral(identity, name, pins, control.approve, studio=control.studio)
            elif sys.platform == 'win32':
                from windows_ble import peripheral
                await peripheral(identity, name, pins, control.approve, studio=control.studio)
            else:
                import bluez
                options = SimpleNamespace(home=home, name=name, adapter=args.adapter, pair=first,
                                          forget=False, recorder=False)
                await bluez.main(options, studio=control.studio, confirm=control.approve)
        except Exception as error:
            print('Bluetooth session ended. Local capture is independent.', error, flush=True)
        if first and identity.pinned() is None:
            print('No pairing. Restart locally for a new window.', flush=True)
            return
        initial = False
        await asyncio.sleep(2)


async def run(args, control, home, identity):
    control.failed = False
    worker = threading.Thread(target=control.run, args=(args,))
    worker.start()
    threading.Thread(target=control.terminal, daemon=True).start()
    task = asyncio.create_task(broadcast(control, args, home, identity)) if identity else None
    try:
        while not control.exit.is_set():
            await asyncio.sleep(.1)
    finally:
        control.command('q')
        if task:
            task.cancel()
            await asyncio.gather(task, return_exceptions=True)
        worker.join()
    if control.failed:
        raise SystemExit(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('board', choices=['pc', 'uno', 'pi'])
    parser.add_argument('--card')
    parser.add_argument('--port')
    parser.add_argument('--adapter', default='hci0')
    parser.add_argument('--local', action='store_true', help='No Bluetooth')
    parser.add_argument('--forget', action='store_true')
    args = parser.parse_args()
    if not sys.stdin.isatty():
        parser.error('Use a local terminal')
    if not args.forget and ((args.board == 'uno' and not args.port) or (args.board == 'pi' and
            (sys.platform != 'linux' or not re.fullmatch('[0-9]{1,3}', args.card or '')))):
        parser.error('Supply --port for UNO or --card for Pi')
    if os.name != 'nt':
        os.umask(0o077)
    base = Path(os.environ['LOCALAPPDATA'])/'LX Device Kit' if os.name == 'nt' else Path.home()
    home = base/('.lx-voice-'+args.board)
    home.mkdir(mode=0o700, parents=True, exist_ok=True)
    identity = None
    if not args.local or args.forget:
        if os.name == 'nt':
            from win_store import WindowsIdentity
            identity = WindowsIdentity(home)
        else:
            from tlsio import Identity
            identity = Identity(home, server=True)
    if args.forget:
        peer = identity.pinned()
        if peer and input('Remove this phone? Type FORGET: ') == 'FORGET':
            identity.forget(peer)
        return
    import av
    av.Codec('libopus', 'w')
    folder = home/'audio'
    print('Local recordings / 녹음 폴더', folder)
    if shutil.disk_usage(home).free < RESERVE:
        parser.error('Not enough disk space')
    if input('Everyone agrees to recording? 동의를 받았다면 RECORD: ') != 'RECORD':
        return
    if identity and input('Share ALL recordings here and live audio with one approved phone? '
                          '이 폴더의 모든 녹음과 실시간 소리를 공유하려면 SHARE: ') != 'SHARE':
        return
    if sys.platform == 'win32' and identity:
        import winrt.runtime as rt
        rt.init_apartment(rt.ApartmentType.MULTI_THREADED)
    studio = Studio(folder, args.board.upper())
    try:
        print('Ready. Press the button to start or stop. q + Enter = quit.', flush=True)
        asyncio.run(run(args, Controls(studio), home, identity))
    finally:
        studio.db.close()


if __name__ == '__main__':
    main()
