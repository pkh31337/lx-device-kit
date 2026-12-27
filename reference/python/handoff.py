# SPDX-License-Identifier: Apache-2.0
"""Carry a public phone fingerprint over a local cable. Never approve it."""
import argparse
import base64
from dataclasses import dataclass
import getpass
import os
from pathlib import Path
import re
import stat
import sys
import time

# Never send free-form commands, raw serial output, or first-owner labels.
FRAMES = {'plain': (b'', b'KIT '), 'console': (b'kit prepare ', b'Kit reply ')}
KNOWN = 0xffff


def decode(code, kind, size):
    if (len(code) != 6 + (4 * size + 2) // 3 or code[:6] != b'LX2:' + kind + b':' or
            not re.fullmatch(rb'[a-zA-Z0-9_-]+', code[6:])):
        raise ValueError('Invalid public handoff')
    body = base64.urlsafe_b64decode(code[6:] + b'=' * (-len(code[6:]) % 4))
    if len(body) != size or base64.urlsafe_b64encode(body).rstrip(b'=') != code[6:]:
        raise ValueError('Non-canonical handoff')
    return body


def request(code):
    phone = decode(code, b'P', 32)
    if not any(phone):
        raise ValueError('Empty public fingerprint')
    return phone


@dataclass(frozen=True, repr=False)
class Reply:
    text: bytes
    phone: bytes
    device: bytes
    rights: int


def verify(proposal, response, *, image=None, device=None, ceiling=KNOWN):
    phone = request(proposal)
    data = decode(response, b'D', 68 if image is None else 100)
    board = data[32:64]
    rights = int.from_bytes(data[64:68], 'big')
    if (phone != data[:32] or phone == board or not any(board) or
            (device is not None and device != board)):
        raise ValueError('Different controller or device')
    if not 0 < ceiling <= KNOWN or not rights or rights & ~ceiling:
        raise ValueError('Unexpected permission scope')
    if image is not None and (len(image) != 32 or not any(image) or data[68:] != image):
        raise ValueError('Unexpected measured image')
    return Reply(response, phone, board, rights)


def exchange(port, proposal, *, frame='plain', seconds=8, **binding):
    request(proposal)
    send, receive = FRAMES[frame]
    line = send + proposal + b'\n'
    if port.write(line) != len(line):
        raise OSError('USB write incomplete')
    end = time.monotonic() + seconds
    pending = bytearray()
    discard = False
    while time.monotonic() < end:
        for byte in port.read(192):
            if byte == 10:
                candidate = bytes(pending).removesuffix(b'\r')
                pending.clear()
                if not discard and candidate.startswith(receive):
                    return verify(proposal, candidate[len(receive):], **binding)
                discard = False
            elif len(pending) < 192:
                pending.append(byte)
            else:
                discard = True
    raise TimeoutError('No complete USB reply')


def read_public(path):
    if path.is_symlink() or not path.is_file():
        raise ValueError('Use a local regular file')
    with path.open('rb') as f:
        line = f.read(143)
    if len(line) > 142:
        raise ValueError('Public code too long')
    return line.removesuffix(b'\n').removesuffix(b'\r')


def pin(value):
    if value is None:
        return None
    if not re.fullmatch(r'[0-9a-fA-F]{64}', value) or not any(bytes.fromhex(value)):
        raise ValueError('Supply an independently verified SHA-256 digest')
    return bytes.fromhex(value)


def connect(port):
    import serial
    if os.name == 'nt':
        if not re.fullmatch('COM[1-9][0-9]*', port, re.I):
            raise ValueError('Choose a local COM port')
    elif (not re.fullmatch(r'/dev/(?:cu\.(?:usbmodem|usbserial)[\w.-]*|tty(?:USB|ACM)\d+)', port)
          or not stat.S_ISCHR(os.lstat(port).st_mode)):
        raise ValueError('Choose a direct USB serial port')
    usb = serial.Serial(baudrate=115200, timeout=.15, write_timeout=2)
    usb.dtr, usb.rts = True, False
    usb.port = port
    usb.open()
    return usb


def show(reply, qr=None):
    print(f'Phone {reply.phone.hex()}\nDevice {reply.device.hex()}\nScope 0x{reply.rights:04x}')
    if qr is None:
        print(reply.text.decode('ascii'))
    else:
        qr.make_qr(reply.text, error='m').terminal(compact=False)
    print('Check both identities and approve locally before the registration window closes.')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--request', type=Path, help='public phone request file, otherwise prompt without echo')
    src = p.add_mutually_exclusive_group(required=True)
    src.add_argument('--port')
    src.add_argument('--reply', type=Path, help='public reply from an already attached local installer')
    p.add_argument('--frame', choices=FRAMES, default='plain')
    p.add_argument('--device', help='expected device fingerprint in hex')
    p.add_argument('--ceiling', default='ffff', help='maximum permitted grant as a hex mask')
    p.add_argument('--image', help='digest from the trusted installer for a measured trial')
    p.add_argument('--qr', action='store_true', help='render a public response with Segno')
    a = p.parse_args()
    if not sys.stdout.isatty() or (a.request is None and not sys.stdin.isatty()):
        p.error('Use a private interactive terminal. Do not log handoffs.')
    if a.image and not a.reply:
        p.error('Keep the installer attached. Use its saved reply.')
    if a.qr:
        import segno
    binding = dict(image=pin(a.image), device=pin(a.device), ceiling=int(a.ceiling, 16))
    if not 0 < binding['ceiling'] <= KNOWN:
        p.error('Invalid grant ceiling')
    proposal = read_public(a.request) if a.request else getpass.getpass('Public phone request only ').encode('ascii')
    request(proposal)
    if a.reply:
        reply = verify(proposal, read_public(a.reply), **binding)
        show(reply, segno if a.qr else None)
    else:
        with connect(a.port) as usb:
            reply = exchange(usb, proposal, frame=a.frame, **binding)
            show(reply, segno if a.qr else None)
            input('Press Return after completing or cancelling on the device. ')


if __name__ == '__main__':
    try:
        main()
    except (KeyboardInterrupt, EOFError, ImportError, OSError, ValueError):
        sys.exit('Handoff stopped. Check the public codes, dependencies and attached device.')
