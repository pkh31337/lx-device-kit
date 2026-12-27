# SPDX-License-Identifier: Apache-2.0
"""Only synthetic public codes. These tests do not open a serial device."""
import base64
import io
from pathlib import Path
import tempfile
import unittest

import handoff as h


def encode(kind, body):
    return b'LX2:' + kind + b':' + base64.urlsafe_b64encode(body).rstrip(b'=')


A, B, C, ZERO = [bytes([i]) * 32 for i in (1, 2, 3, 0)]
P = encode(b'P', A)


def answer(phone=A, board=B, scope=4, image=b''):
    return encode(b'D', phone + board + scope.to_bytes(4, 'big') + image)


class Port:
    def __init__(self, response=b'', fail=False):
        self.input = io.BytesIO(response)
        self.written = []
        self.fail = fail

    def write(self, data):
        self.written.append(data)
        return 0 if self.fail else len(data)

    def read(self, _):
        line = self.input.read(7)
        if not line:
            raise TimeoutError()
        return line


class Transfer(unittest.TestCase):
    def test_separate_lines_only(self):
        for frame, tx, rx in (('plain', b'', b'KIT '), ('console', b'kit prepare ', b'Kit reply ')):
            line = rx + answer()
            port = Port(b'ignore\njunk' + line + b'\n' + b'*' * 500 + line + b'\n' + line + b'\r\n')
            entry = h.exchange(port, P, frame=frame, device=B, ceiling=4)
            self.assertEqual((entry.text, entry.phone, entry.device, entry.rights), (answer(), A, B, 4))
            self.assertEqual(port.written, [tx + P + b'\n'])
            self.assertNotIn('LX2:', str(entry))

    def test_never_send(self):
        port = Port()
        for bad in (b'LX2:Q:label', P + b'=', P + b'\n', P + b'\nCONTROL', P[1:], P[:-1] + b'F',
                    encode(b'P', ZERO), answer(), bytes(1024)):
            with self.assertRaises(ValueError):
                h.exchange(port, bad)
        self.assertFalse(port.written)

    def test_untrusted_reply(self):
        for bad in (answer(board=A), answer(board=ZERO), answer(phone=C), answer(scope=0),
                    answer(scope=65536), answer(image=C), P, answer()+b'=',
                    answer()[:-1] + b'R', answer() + b'\x00', b''):
            with self.assertRaises(ValueError):
                h.verify(P, bad)
        for binding in (dict(device=C), dict(ceiling=1), dict(ceiling=0), dict(image=C)):
            with self.assertRaises(ValueError):
                h.verify(P, answer(), **binding)

    def test_trial_requires_exact_binding(self):
        self.assertEqual(h.verify(P, answer(image=C), image=C).rights, 4)
        for board, image in ((B, A), (C, C), (B, ZERO), (B, b'')):
            with self.assertRaises(ValueError):
                h.verify(P, answer(board=board, image=image), device=B, image=C)
        with self.assertRaises(ValueError):
            h.verify(P, answer(image=ZERO), image=ZERO)

    def test_missing_and_short(self):
        with self.assertRaises(TimeoutError):
            h.exchange(Port(b'KIT ' + answer()), P)
        with self.assertRaises(OSError):
            h.exchange(Port(fail=True), P)
        with self.assertRaises(ValueError):
            h.exchange(Port(b'KIT DECLINED\nKIT ' + answer() + b'\n'), P)

    def test_local_codes(self):
        self.assertEqual(h.pin(B.hex()), B)
        for bad in ('', 'not a digest', ZERO.hex(), 'ff' * 33):
            with self.assertRaises(ValueError):
                h.pin(bad)
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / 'request'
            for token in (P, answer(), answer(image=C)):
                path.write_bytes(token + b'\r\n')
                self.assertEqual(h.read_public(path), token)
            path.write_bytes(b'x' * 143)
            with self.assertRaises(ValueError):
                h.read_public(path)


if __name__ == '__main__':
    unittest.main()
