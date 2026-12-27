# SPDX-License-Identifier: Apache-2.0
"""One Windows user, one local device, one approved peer. No plaintext key on disk."""
from pathlib import Path
import os
import stat
import hmac

from cryptography import x509
from cryptography.hazmat.primitives import serialization
from tlsio import credentials, fingerprint, leaf_ok


class WindowsIdentity:
    server = True

    def __init__(self, folder):
        from win32crypt import CryptProtectData, CryptUnprotectData
        self.protect = lambda data: CryptProtectData(data, 'LX Device Kit', None, None, None, 1)
        self.unwrap = lambda data: CryptUnprotectData(data, None, None, None, 1)[1]
        root = Path(folder)
        root.mkdir(parents=True, exist_ok=True)
        self.check(root, True)
        key = root / 'identity.dat'
        self.pin = root / 'phone.dat'
        if not os.path.lexists(key):
            if os.path.lexists(self.pin):
                raise PermissionError('Missing identity')
            cert, secret = credentials(True)
            self.save(key, cert.public_bytes(serialization.Encoding.PEM) +
                      secret.private_bytes(serialization.Encoding.PEM,
                                           serialization.PrivateFormat.PKCS8,
                                           serialization.NoEncryption()))
        data = self.read(key)
        self.cert = x509.load_pem_x509_certificate(data)
        self.key = serialization.load_pem_private_key(data, password=None)
        if not leaf_ok(self.cert) or self.cert.public_key() != self.key.public_key():
            raise PermissionError('Identity mismatch')
        self.digest = fingerprint(self.cert)

    @staticmethod
    def check(path, directory=False):
        st = path.lstat()
        if (st.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT or
                not (stat.S_ISDIR if directory else stat.S_ISREG)(st.st_mode)
                or (not directory and (st.st_nlink != 1 or st.st_size > 16384))):
            raise PermissionError('Expected local application storage')

    def read(self, path):
        self.check(path)
        return self.unwrap(path.read_bytes())

    def save(self, path, data):
        encrypted = self.protect(data)
        with path.open('xb') as f:
            f.write(encrypted)
            f.flush()
            os.fsync(f.fileno())

    def pinned(self):
        if not os.path.lexists(self.pin):
            return None
        data = self.read(self.pin)
        if len(data) != 64 or not hmac.compare_digest(data[:32], bytes.fromhex(self.digest)):
            raise PermissionError('Invalid registration')
        return data[32:].hex()

    def enroll(self, peer):
        if len(peer) != 64 or bytes.fromhex(peer).hex() != peer:
            raise ValueError('Invalid fingerprint')
        self.save(self.pin, bytes.fromhex(self.digest + peer))

    def forget(self, current):
        if current and current == self.pinned():
            self.pin.unlink()
            return True
        return False
