# SPDX-License-Identifier: Apache-2.0
"""Test without serial, audio, a GPIO library, or a phone."""
import binascii
from types import SimpleNamespace
import struct
import unittest
from unittest.mock import Mock, patch

import bench


def uno_frame():
    payload = bytes([80, 96, 112, 96])*6000
    return payload + struct.pack('>H', binascii.crc_hqx(payload, 65535))


def pi_frame():
    return struct.pack('<IiIi', 0x80001234, 0, 0x7fffffff, -1)*24000


class Bench(unittest.TestCase):
    def test_frame(self):
        serial = Mock()
        serial.readline.side_effect = [b'LX UNO 1\r\n', b'PRESS\r\n', b'LX8 24000\r\n']
        serial.read.return_value = uno_frame()
        wave = bench.uno_input(serial)
        self.assertEqual(len(wave), 96044)
        self.assertEqual(struct.unpack('<8h', wave[44:60]), (-12288,-6144,0,6144,12288,6144,0,-6144))
        self.assertEqual([a.args[0] for a in serial.write.call_args_list], [b'LX?\n', b'LX ARM!\n'])

    def test_bad_frames(self):
        f = uno_frame()
        for data in [f[:-1], f+b'a', f[:8]+b'q'+f[9:], bytes(24002)]:
            with self.assertRaises(ValueError):
                bench.uno_wave(data)
        serial = Mock()
        serial.readline.return_value = b'unknown'
        with self.assertRaises(ValueError):
            bench.uno_input(serial)
        serial.write.assert_called_once_with(b'LX?\n')

    def test_left_and_pin(self):
        capture = Mock(return_value=SimpleNamespace(stderr=b'', stdout=pi_frame()))
        button = Mock(is_pressed=False)
        button.wait_for_press.return_value = True
        wave = bench.pi_input(button, '2', run=capture)
        button.wait_for_press.assert_called_once_with(timeout=20)
        self.assertIn('hw:2,0', capture.call_args.args[0])
        self.assertEqual(wave[44:], struct.pack('<hh', -32768, 32767)*24000)
        with self.assertRaises(ValueError):
            bench.pi_wave(pi_frame()[:-1])

    def test_no_button(self):
        capture = Mock()
        with self.assertRaises(ValueError):
            bench.pi_input(Mock(is_pressed=True), '1', run=capture)
        with self.assertRaises(ValueError):
            bench.pi_input(Mock(is_pressed=False), 'pi', run=capture)
        switch = Mock(is_pressed=False)
        switch.wait_for_press.return_value = False
        with self.assertRaises(TimeoutError):
            bench.pi_input(switch, '1', run=capture)
        capture.assert_not_called()

    def test_local_consent(self):
        with patch.object(bench.sys.stdin, 'isatty', return_value=True), patch.object(
            bench, 'uno', return_value=bench.uno_wave(uno_frame())) as record, patch.object(
            bench, 'share') as share, patch('builtins.input', side_effect=['', 'RECORD', '', 'RECORD', 'SHARE']):
            for times in [0, 1, 2]:
                bench.main(['uno', '--mic', '--port', 'COM7'])
                self.assertEqual(record.call_count, times)
                self.assertEqual(share.call_count, int(times == 2))
            self.assertEqual(share.call_args.args[1], record.return_value)

    def test_silent_and_tone(self):
        with patch.object(bench.sys.stdin, 'isatty', return_value=True), patch.object(
            bench, 'uno', return_value=bench.wave(bytes(96000))) as mic, patch.object(
            bench, 'share') as share, patch('builtins.input', side_effect=['RECORD','SHARE']):
            with self.assertRaises(ValueError):
                bench.main(['uno', '--mic', '--port', 'COM7'])
            share.assert_not_called()
            bench.main(['uno', '--sample'])
            mic.assert_called_once()
            self.assertIsNone(share.call_args.args[1])
