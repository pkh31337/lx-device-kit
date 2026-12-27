# SPDX-License-Identifier: Apache-2.0
"""Fake parameters test only the local write contract. Never fit them to a device."""
import base64
import unittest

from first_owner import personalize

DEVICE = bytes(range(32))
GRANTS = 0x104


class Owner(unittest.TestCase):
    def setUp(self):
        self.slots = {}
        self.count = 0

    def create(self, device, data):
        self.count += 1
        if device in self.slots:
            return False
        self.slots[device] = data
        return True

    def provision(self, device=DEVICE, grants=GRANTS, **kw):
        options = dict(create=self.create, read=self.slots.get,
                       provider=lambda u, p, n: (b'A' * n, b'B' * 384))
        options.update(kw)
        return personalize(device, grants, **options)

    def test_readback_before_print(self):
        label = self.provision()
        self.assertNotIn(label.code, repr(label))
        pin, user, password, mask = label.code.split('.')
        self.assertEqual(pin[:6], 'LX2:Q:')
        self.assertEqual(base64.urlsafe_b64decode(pin[6:] + '='), DEVICE)
        self.assertEqual((len(user), len(password), int(mask, 16)), (16, 32, GRANTS))
        self.assertEqual(self.slots[DEVICE], b'LXQ2' + DEVICE + GRANTS.to_bytes(4, 'big')
                         + b'A' * 16 + b'B' * 384)
        with self.assertRaises(ValueError):
            self.provision()
        self.assertEqual(self.count, 1)

    def test_refuse_without_parameters(self):
        for device, rights in ((bytes(32), 1), (b'bad', 4), (DEVICE, 0),
                               (DEVICE, True), (DEVICE, 65536)):
            with self.assertRaises(ValueError):
                self.provision(device, rights)
        for args in ((bytes(16), bytes(384)), (b'a'*16, b'b'*383), (b'a', b'b')):
            with self.assertRaises(ValueError):
                self.provision(provider=lambda u, p, n: args)
        self.assertEqual(self.count, 0)

    def test_failed_or_replaced_write_has_no_label(self):
        with self.assertRaises(OSError):
            self.provision(create=lambda *args: False)
        with self.assertRaises(OSError):
            self.provision(read=lambda k: None if k not in self.slots else b'truncated')
        self.assertEqual(self.count, 1)
        with self.assertRaises(ValueError):
            self.provision()


if __name__ == '__main__':
    unittest.main()
