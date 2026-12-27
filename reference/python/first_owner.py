# SPDX-License-Identifier: Apache-2.0
"""Manufacturing API. No serial port, radio, printing, files or command-line secrets."""
import base64
from dataclasses import dataclass
import secrets
from typing import Callable


@dataclass(frozen=True, repr=False)
class Label:
    """Send code to the locally attached label printer, once. Never log it."""
    code: str


def personalize(device: bytes, grants: int, *,
                create: Callable[[bytes, bytes], bool],
                read: Callable[[bytes], bytes | None],
                provider: Callable[[str, str, int], tuple[bytes, bytes]]) -> Label:
    """The station must authenticate the same device throughout the operation.

    Use the supported ESP-IDF security.srp6a.generate_salt_and_verifier as
    provider. The site's create function must refuse any existing record
    atomically. A read failure must raise. Only an empty slot returns None.
    """
    if (type(device) is not bytes or len(device) != 32 or not any(device)
            or type(grants) is not int or not 0 < grants <= 0xffff):
        raise ValueError('Check device and enrollment scope')
    if read(device) is not None:
        raise ValueError('This unit has already been provisioned')
    for _ in range(8):
        user, password = secrets.token_urlsafe(12), secrets.token_urlsafe(24)
        salt, verifier = provider(user, password, 16)
        if (isinstance(salt, bytes) and len(salt) == 16 and any(salt)
                and isinstance(verifier, bytes) and len(verifier) == 384 and any(verifier)):
            break
    else:
        raise ValueError('Provider did not supply complete parameters')
    record = b'LXQ2' + device + grants.to_bytes(4, 'big') + salt + verifier
    if create(device, record) is not True or read(device) != record:
        raise OSError('No label issued. Inspect protected storage and device identity.')
    public = base64.urlsafe_b64encode(device).rstrip(b'=').decode('ascii')
    return Label(f'LX2:Q:{public}.{user}.{password}.{grants:08x}')
