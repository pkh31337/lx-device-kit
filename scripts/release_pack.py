# SPDX-License-Identifier: Apache-2.0
"""Offline LXFW2 packaging. Never takes a signing key or contacts a device."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import struct


def fixed(value, size):
    if not isinstance(value, bytes) or len(value) != size or not any(value):
        raise ValueError(f'Expected {size} nonempty bytes')
    return value


def number(n):
    if type(n) is not int or not 0 < n <= 0xffffffff:
        raise ValueError('Expected a positive uint32')
    return struct.pack('<I', n)


def identity(maker, project, board, public, layout, boot_api):
    if not re.fullmatch(rb'[a-zA-Z0-9_.-]{1,31}', project) or fixed(public, 65)[0] != 4:
        raise ValueError('Invalid project or public point')
    return (b'LXFW2\0\0\0' + fixed(maker, 16) + project.ljust(32, b'\0') + fixed(board, 32)
            + sha256(public).digest() + number(layout) + number(boot_api))


def header(target, release, image):
    if fixed(target, 128)[:8] != b'LXFW2\0\0\0' or len(image) < 1024:
        raise ValueError('Invalid target or truncated image')
    return target + number(release) + number(len(image)) + sha256(image).digest()


def verify(public, expected, signed):
    # Optional workstation dependency, imported only when needed.
    from cryptography.hazmat.primitives import hashes
    from cryptography.hazmat.primitives.asymmetric import ec, utils
    if (fixed(signed, 232)[:168] != fixed(expected, 168)
            or sha256(fixed(public, 65)).digest() != expected[88:120]):
        raise ValueError('Different package or publisher')
    key = ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), public)
    r, s = (int.from_bytes(signed[i:i+32], 'big') for i in (168, 200))
    key.verify(utils.encode_dss_signature(r, s), expected, ec.ECDSA(hashes.SHA256()))


def approval(device, phone, running, verified_header, retired, version, address):
    """Local only. The caller must independently verify the signature and spare snapshot."""
    if (device == phone or not 0 < len(version) < 32 or b'\0' in version
            or fixed(verified_header, 168)[:8] != b'LXFW2\0\0\0'):
        raise ValueError('Invalid local authorization')
    return (fixed(device, 32) + fixed(phone, 32) + fixed(running, 32)
            + sha256(verified_header).digest() + fixed(retired, 32)
            + version.ljust(32, b'\0') + number(address) + verified_header[128:132])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('policy', type=Path)
    parser.add_argument('release', type=int)
    parser.add_argument('image', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--signature', type=Path, help='64-byte raw signature from the offline signer')
    args = parser.parse_args()
    data = json.loads(args.policy.read_text(encoding='utf-8'))
    if set(data) != {'maker', 'project', 'board', 'publicKey', 'layout', 'bootApi'}:
        raise ValueError('Expected public target fields only')
    key = bytes.fromhex(data['publicKey'])
    target = identity(bytes.fromhex(data['maker']), data['project'].encode('ascii'),
                      bytes.fromhex(data['board']), key, data['layout'], data['bootApi'])
    content = header(target, args.release, args.image.read_bytes())
    if args.signature:
        signed = content + args.signature.read_bytes()
        verify(key, content, signed)
        content = signed
    with args.output.open('xb') as out:
        out.write(content)


if __name__ == '__main__':
    main()
