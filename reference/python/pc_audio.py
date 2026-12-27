# SPDX-License-Identifier: Apache-2.0
"""One short PCM clip, in memory only. Never enumerate local media."""
import io
import struct
import wave

RATE = 16000
MAX_SECONDS = 10


def header(size):
    return struct.pack('<4sI8sIHHIIHH4sI', b'RIFF', size+36, b'WAVEfmt ', 16, 1, 1,
                       RATE, 2*RATE, 2, 16, b'data', size)


def validate(clip):
    n = len(clip) - 44
    if not (isinstance(clip, bytes) and 0 < n <= 2*RATE*MAX_SECONDS and n % 2 == 0
            and clip[:44] == header(n)):
        raise ValueError('Expected a 16 kHz mono PCM clip')


def pcm(raw, rate, channels):
    if not (1 <= channels <= 2 and 8000 <= rate <= 96000 and
            0 < len(raw) <= MAX_SECONDS * rate * channels * 2 and len(raw) % (2*channels) == 0):
        raise ValueError('Use 1-10 seconds of mono or stereo audio')
    import audioop  # The desktop lab uses Python 3.12.
    if channels == 2:
        raw = audioop.tomono(raw, 2, .5, .5)
    raw, _ = audioop.ratecv(raw, 2, 1, rate, RATE, None)
    clip = header(len(raw)) + raw
    validate(clip)
    return clip


def load(path):
    if not path.is_file() or path.stat().st_size > 4_000_000:
        raise ValueError('Use a local WAV of at most 10 seconds')
    with path.open('rb') as f:
        data = f.read(4_000_001)
    if len(data) > 4_000_000:
        raise ValueError('File too large')
    with wave.open(io.BytesIO(data), 'rb') as source:
        ch, width, rate, n, kind, _ = source.getparams()
        if width != 2 or kind != 'NONE' or n > rate * MAX_SECONDS:
            raise ValueError('Expected 16-bit PCM WAV, up to 10 seconds')
        raw = source.readframes(n)
        if len(raw) != n * ch * 2:
            raise ValueError('Short file')
        return pcm(raw, rate, ch)
