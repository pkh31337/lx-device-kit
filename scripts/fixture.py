# SPDX-License-Identifier: Apache-2.0
"""Turn a small mono Opus file into a C include in the build directory."""
from pathlib import Path
import hashlib
import struct

HERE = Path(__file__).resolve().parents[1]
TONE = HERE / 'vectors' / 'ten-seconds.opus'
SHA = '2b30e9cc0f4baded36fb56dcd4fb8e095d9379f602f972d27a7d05a7a8cb6b67'


def ogg_crc(data):
    crc = 0
    for octet in data:
        crc ^= octet << 24
        for _ in range(8):
            crc = ((crc << 1) ^ (0x04c11db7 if crc & 0x80000000 else 0)) & 0xffffffff
    return crc


def inspect(data):
    """The example subset: one serial, mono, 20 ms packets, no split packets."""
    def must(ok, note):
        if not ok:
            raise ValueError(note)
    pos = 0
    pages = 0
    packets = []
    serial = None
    previous = 0
    skip = 0
    while pos < len(data):
        h = data[pos:pos+27]
        must(len(h) == 27 and h[:5] == b'OggS\0', 'Ogg header')
        flags = h[5]
        granule, sn, seq, crc = struct.unpack_from('<QIII', h, 6)
        if serial is None:
            serial = sn
        must(sn == serial and seq == pages, 'serial/sequence')
        table = data[pos+27:pos+27+h[26]]
        top = pos + 27 + len(table)
        end = top + sum(table)
        must(flags == ((2 if not pages else 0) | (4 if end == len(data) else 0)), 'BOS/EOS/continued')
        must(end <= len(data) and len(table) == h[26] and table and 255 not in table, 'packet layout')
        must(ogg_crc(data[pos:pos+22]+bytes(4)+data[pos+26:end]) == crc, 'Ogg CRC')
        if pages == 0:
            packet = data[top:end]
            must(len(table) == 1 and len(packet) == 19 and packet[:10] == b'OpusHead\x01\x01'
                 and packet[16:19] == bytes(3), 'OpusHead v1 mono, mapping family 0')
            skip = int.from_bytes(packet[10:12], 'little')
        elif pages == 1:
            must(len(table) == 1 and end - top >= 16 and data[top:top+8] == b'OpusTags', 'OpusTags')
            cursor = top + 12 + struct.unpack_from('<I', data, top+8)[0]
            must(cursor + 4 <= end, 'OpusTags vendor')
            count = struct.unpack_from('<I', data, cursor)[0]
            cursor += 4
            for _ in range(count):
                must(cursor + 4 <= end, 'OpusTags comment count')
                cursor += 4 + struct.unpack_from('<I', data, cursor)[0]
            must(cursor <= end, 'OpusTags comment size')
        else:
            for n in table:
                must(1 <= n <= 240, 'packet length')
                toc = data[top]
                frames = (1, 2, 2, data[top+1] & 63 if n >= 2 else 0)[toc & 3]
                unit = ((480, 960, 1920, 2880)*3 + (480, 960)*2 + (120, 240, 480, 960)*4)[toc >> 3]
                must(not toc & 4 and frames * unit == 960, 'expected one mono 20 ms packet')
                packets.append((top, n))
                top += n
        samples = len(packets) * 960
        must((granule == samples if end < len(data) else samples-960 < granule <= samples)
             and granule >= previous, 'granule')
        previous = granule
        pos = end
        pages += 1
    must(len(packets) >= 1 and previous > skip and (previous - skip) % 3 == 0, 'duration')
    return dict(bytes=len(data), sha256=hashlib.sha256(data).hexdigest(), pages=pages,
                valid_samples=(previous-skip)//3, pre_skip=skip, packets=packets)


def literal(data):
    return ','.join('0x%02x' % x for x in data)


def load_asset(media):
    """Bound the example asset before reading. A production source can expose larger files."""
    media = Path(media)
    if not media.is_file() or not 0 < media.stat().st_size <= 256*1024:
        raise ValueError('the S3 example needs a regular Opus file of at most 256 KiB')
    with media.open('rb') as source:
        body = source.read(256*1024+1)
    if len(body) > 256*1024:
        raise ValueError('example flash asset must be <= 256 KiB')
    return body, inspect(body)


def decode(body, info, library):
    """Optional local decode with an explicitly supplied, trusted libopus."""
    import ctypes as c
    lib = c.CDLL(str(library.resolve()))
    lib.opus_decoder_create.argtypes = [c.c_int,c.c_int,c.POINTER(c.c_int)]
    lib.opus_decoder_create.restype = c.c_void_p
    lib.opus_decoder_destroy.argtypes = [c.c_void_p]
    lib.opus_decoder_destroy.restype = None
    lib.opus_decode.argtypes = [c.c_void_p,c.c_char_p,c.c_int,c.POINTER(c.c_int16),c.c_int,c.c_int]
    lib.opus_decode.restype = c.c_int
    error = c.c_int()
    decoder = lib.opus_decoder_create(16000,1,c.byref(error))
    if not decoder or error.value:
        raise ValueError('opus_decoder_create failed')
    try:
        frame = (c.c_int16*320)()
        for i,(at,size) in enumerate(info['packets']):
            if lib.opus_decode(decoder,body[at:at+size],size,frame,320,0)!=320:
                raise ValueError('Opus packet %d does not decode to 320 samples'%i)
    finally:
        lib.opus_decoder_destroy(decoder)


def c_include(out, media=TONE, live=True):
    body,info=load_asset(media)
    # Keep the live source independent of any custom file a developer uses.
    tone = TONE.read_bytes()
    tone_info = inspect(tone)
    if tone_info['sha256'] != SHA:
        raise ValueError('unexpected reference tone')
    lines = ['#define LX_SAMPLE_PACKETS %d' % len(info['packets']),
             'static const unsigned char sample_file[] = {']
    lines.extend(literal(body[i:i+20])+',' for i in range(0, len(body), 20))
    lines += ['};', 'static const unsigned char sample_sha[32] = {'+literal(bytes.fromhex(info['sha256']))+'};']
    if live:
        lines.append('static const unsigned char tone_packets[500][40] = {')
        for start,n in tone_info['packets'][:500]:
            if n != 40:
                raise ValueError('reference frame size')
            lines.append('{'+literal(tone[start:start+n])+'},')
        lines.append('};')
    Path(out).write_text('\n'.join(lines)+'\n', encoding='ascii')


if __name__ == '__main__':
    import sys
    c_include(sys.argv[1],sys.argv[2] if len(sys.argv)>2 else TONE,live='--files-only' not in sys.argv)
