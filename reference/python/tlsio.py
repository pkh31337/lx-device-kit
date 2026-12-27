# SPDX-License-Identifier: Apache-2.0
"""One mutually authenticated TLS 1.3 session over an ordered byte stream.
No listener or Bluetooth code in this module. The caller must compare both
fingerprints locally before storing new grants or opening any media source.
"""
import asyncio
from datetime import datetime, timedelta, timezone
import hmac
import os
from pathlib import Path
import stat

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from OpenSSL import SSL

from lxwire import LIMITS

MAX = LIMITS['message']


def fingerprint(cert):
    return cert.fingerprint(hashes.SHA256()).hex()


def credentials(server):
    now = datetime.now(timezone.utc)
    name = 'lx-device.invalid' if server else 'lx-client.invalid'
    subject = x509.Name([x509.NameAttribute(x509.NameOID.COMMON_NAME, name)])
    key = ec.generate_private_key(ec.SECP256R1())
    cert = (x509.CertificateBuilder().subject_name(subject).issuer_name(subject)
            .public_key(key.public_key()).serial_number(x509.random_serial_number())
            .not_valid_before(now - timedelta(days=1)).not_valid_after(now + timedelta(days=3650))
            .add_extension(x509.BasicConstraints(ca=False, path_length=None), critical=True)
            .add_extension(x509.KeyUsage(True, False, False, False, False, False, False,
                                         None, None), critical=True)
            .sign(key, hashes.SHA256()))
    return cert, key


def secure(path, directory=False):
    st = path.lstat()
    expected = stat.S_ISDIR if directory else stat.S_ISREG
    if (not expected(st.st_mode) or st.st_uid != os.getuid() or st.st_mode & 0o077
            or (not directory and (st.st_nlink != 1 or st.st_size > 8192))):
        raise PermissionError('use an owner-only, local directory and private files')


def exclusive(path, data):
    with os.fdopen(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), 'wb') as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    parent = os.open(path.parent, os.O_RDONLY)
    try:
        os.fsync(parent)
    finally:
        os.close(parent)


class Identity:
    """Development keys. No shared identity or automatically accepted peer."""
    def __init__(self, path, *, server):
        if os.name != 'posix':
            raise OSError('the development store requires POSIX file permissions')
        self.folder = folder = Path(path).expanduser()
        folder.mkdir(mode=0o700, exist_ok=True)
        secure(folder, True)
        file = folder / ('device.pem' if server else 'phone.pem')
        self.grant = folder / ('phone.pin' if server else 'device.pin')
        self.server = server
        if not file.exists():
            if self.grant.exists():
                raise ValueError('identity missing, grant still present')
            cert, key = credentials(server)
            exclusive(file, cert.public_bytes(serialization.Encoding.PEM) +
                      key.private_bytes(serialization.Encoding.PEM,
                                        serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
        secure(file)
        blob = file.read_bytes()
        self.cert = x509.load_pem_x509_certificate(blob)
        self.key = serialization.load_pem_private_key(blob, password=None)
        if (not isinstance(self.key, ec.EllipticCurvePrivateKey) or
                not isinstance(self.key.curve, ec.SECP256R1) or
                self.cert.public_key() != self.key.public_key()):
            raise ValueError('invalid identity')
        self.digest = fingerprint(self.cert)

    def pinned(self):
        if not self.grant.exists():
            return None
        secure(self.grant)
        data = self.grant.read_bytes()
        if len(data) != 32:
            raise ValueError('invalid grant')
        return data.hex()

    def enroll(self, pin):
        if len(pin) != 64 or bytes.fromhex(pin).hex() != pin:
            raise ValueError('invalid leaf')
        exclusive(self.grant, bytes.fromhex(pin))

    def forget(self, current):
        if self.pinned() != current or not current:
            return False
        self.grant.unlink()
        fd = os.open(self.folder, os.O_RDONLY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)
        return True


def leaf_ok(cert):
    key = cert.public_key()
    now = datetime.now(timezone.utc)
    if (len(cert.public_bytes(serialization.Encoding.DER)) > 1536 or
            not isinstance(key, ec.EllipticCurvePublicKey) or
            not isinstance(key.curve, ec.SECP256R1) or
            cert.version != x509.Version.v3 or
            cert.signature_algorithm_oid != x509.SignatureAlgorithmOID.ECDSA_WITH_SHA256 or
            cert.subject != cert.issuer or
            not cert.not_valid_before_utc <= now < cert.not_valid_after_utc):
        return False
    cert.verify_directly_issued_by(cert)
    return True


class Channel:
    """The transport supplies async receive() and send(fragment), in order."""
    def __init__(self, identity, stream, *, enrollment=False, limit=20):
        self.io = stream
        self.identity = identity
        self.expected = identity.pinned()
        if bool(enrollment) != (self.expected is None) or not 1 <= limit <= 512:
            raise PermissionError('explicit first use or pinned reconnection required')
        self.limit = limit
        self.peer = None
        self.verified = None
        ctx = SSL.Context(SSL.TLS_SERVER_METHOD if identity.server else SSL.TLS_CLIENT_METHOD)
        ctx.set_min_proto_version(SSL.TLS1_3_VERSION)
        ctx.set_max_proto_version(SSL.TLS1_3_VERSION)
        ctx.set_session_cache_mode(SSL.SESS_CACHE_OFF)
        ctx.set_options(SSL.OP_NO_TICKET)
        ctx.use_certificate(identity.cert)
        ctx.use_privatekey(identity.key)
        ctx.check_privatekey()
        ctx.set_verify_depth(0)
        ctx.set_verify(SSL.VERIFY_PEER | SSL.VERIFY_FAIL_IF_NO_PEER_CERT, self._verify)
        self.conn = SSL.Connection(ctx, None)
        if identity.server:
            self.conn.set_accept_state()
        else:
            self.conn.set_connect_state()
            self.conn.set_tlsext_host_name(b'lx-device.invalid')

    def _verify(self, conn, cert, error, depth, valid):
        # X509_V_ERR_DEPTH_ZERO_SELF_SIGNED_CERT (18) is expected for this profile.
        if depth != 0 or (not valid and error != 18):
            return False
        try:
            value = cert.to_cryptography()
            pin = fingerprint(value)
            if not leaf_ok(value) or (self.expected is not None and
                                      not hmac.compare_digest(self.expected, pin)):
                return False
            self.verified = pin
            return True
        except Exception:
            return False

    async def _flush(self):
        while True:
            try:
                part = self.conn.bio_read(self.limit)
            except SSL.WantReadError:
                return
            if not part:
                return
            await asyncio.wait_for(self.io.send(part), 10)

    async def _drive(self, operation):
        while True:
            try:
                result = operation()
            except SSL.WantReadError:
                await self._flush()
                part = await self.io.receive()
                if not part or len(part) > LIMITS['fragment'] or self.conn.bio_write(part) != len(part):
                    raise ConnectionError('fragment')
            except SSL.WantWriteError:
                await self._flush()
            else:
                await self._flush()
                return result

    async def handshake(self):
        await asyncio.wait_for(self._drive(self.conn.do_handshake), 30)
        leaf = self.conn.get_peer_certificate(as_cryptography=True)
        if (self.conn.get_protocol_version_name() != 'TLSv1.3' or not self.verified
                or leaf is None or fingerprint(leaf) != self.verified):
            raise PermissionError('TLS peer not verified')
        self.peer = self.verified

    async def _read(self, count):
        data = bytearray()
        while len(data) != count:
            part = await self._drive(lambda: self.conn.recv(count - len(data)))
            if not part:
                raise ConnectionError('short read')
            data.extend(part)
        return bytes(data)

    async def receive(self):
        if not self.peer:
            raise PermissionError('not connected')
        async def one():
            size = int.from_bytes(await self._read(2), 'big')
            if not 1 <= size <= MAX:
                raise ValueError('bad message size')
            return await self._read(size)
        return await asyncio.wait_for(one(), 90)

    async def send(self, body):
        if not self.peer or not 1 <= len(body) <= MAX:
            raise ValueError('not connected or bad size')
        data = len(body).to_bytes(2, 'big') + body
        while data:
            n = await self._drive(lambda: self.conn.send(data))
            if not 0 < n <= len(data):
                raise ConnectionError('write')
            data = data[n:]

    async def close(self):
        self.peer = None
        try:
            self.conn.shutdown()
            await asyncio.wait_for(self._flush(), 1)
        except Exception:
            # Best-effort close_notify: an already disconnected D-Bus or Bleak
            # endpoint cannot carry it. Never mask the actual operation result.
            pass
