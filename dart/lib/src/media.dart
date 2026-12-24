// SPDX-License-Identifier: Apache-2.0
import 'dart:typed_data';

/// Structural checks only. A player must still validate the actual decoder output.
bool isMono20ms(Uint8List p) {
  if (p.isEmpty || p.length > 240 || p[0] & 4 != 0) return false;
  final cfg = p[0] >> 3;
  final samples = cfg < 12
      ? const [480, 960, 1920, 2880][cfg % 4]
      : cfg < 16
          ? const [480, 960][cfg % 2]
          : const [120, 240, 480, 960][cfg % 4];
  final code = p[0] & 3;
  final frames = code == 0
      ? 1
      : code == 3
          ? (p.length < 2 ? 0 : p[1] & 63)
          : 2;
  return frames * samples == 960;
}

int _crc(Uint8List data, int from, int end) {
  int crc = 0;
  for (int i = from; i < end; i++) {
    final b = i - from >= 22 && i - from <= 25 ? 0 : data[i];
    crc ^= b << 24;
    for (int k = 0; k < 8; k++) {
      crc =
          ((crc << 1) ^ (crc & 0x80000000 != 0 ? 0x04c11db7 : 0)) & 0xffffffff;
    }
  }
  return crc;
}

bool _literal(Uint8List data, int pos, String value) {
  if (pos + value.length > data.length) return false;
  for (int i = 0; i < value.length; i++) {
    if (data[pos + i] != value.codeUnitAt(i)) return false;
  }
  return true;
}

void _check(bool ok) {
  if (!ok) throw const FormatException('unsupported or damaged media');
}

/// One mono Opus logical stream (no continued packets), or a canonical 44-byte
/// PCM header. Count valid samples at 16 kHz, including pre-skip and EOS trim.
int validSamples(Uint8List data, int format) {
  _check(data.length >= 44 && data.length <= 16 * 1024 * 1024);
  final bytes = ByteData.sublistView(data);
  int u16(int n) => bytes.getUint16(n, Endian.little);
  int u32(int n) => bytes.getUint32(n, Endian.little);
  if (format == 2) {
    _check(_literal(data, 0, 'RIFF') &&
        u32(4) == data.length - 8 &&
        _literal(data, 8, 'WAVEfmt ') &&
        u32(16) == 16 &&
        u16(20) == 1 &&
        u16(22) == 1 &&
        u32(24) == 16000 &&
        u32(28) == 32000 &&
        u16(32) == 2 &&
        u16(34) == 16 &&
        _literal(data, 36, 'data') &&
        u32(40) == data.length - 44 &&
        data.length > 44 &&
        data.length.isEven);
    return (data.length - 44) ~/ 2;
  }
  _check(format == 1);
  int at = 0, page = 0, serial = 0, packets = 0, skip = 0, previous = 0;
  while (at < data.length) {
    _check(at + 27 <= data.length &&
        _literal(data, at, 'OggS') &&
        data[at + 4] == 0);
    final n = data[at + 26];
    final granule = bytes.getUint64(at + 6, Endian.little);
    if (page == 0) serial = u32(at + 14);
    _check(n != 0 &&
        u32(at + 14) == serial &&
        u32(at + 18) == page &&
        at + 27 + n <= data.length);
    int top = at + 27 + n, end = top;
    for (int j = 0; j < n; j++) {
      final length = data[at + 27 + j];
      _check(length > 0 && length < 255);
      end += length;
    }
    final last = end == data.length;
    _check(end <= data.length &&
        data[at + 5] == ((page == 0 ? 2 : 0) | (last ? 4 : 0)) &&
        _crc(data, at, end) == u32(at + 22));
    if (page == 0) {
      _check(n == 1 &&
          end - top == 19 &&
          _literal(data, top, 'OpusHead\x01\x01') &&
          data[top + 18] == 0 &&
          u16(top + 16) == 0);
      skip = u16(top + 10);
    } else if (page == 1) {
      _check(n == 1 && end - top >= 16 && _literal(data, top, 'OpusTags'));
      int cursor = top + 12 + u32(top + 8);
      _check(cursor + 4 <= end);
      final count = u32(cursor);
      cursor += 4;
      for (int j = 0; j < count; j++) {
        _check(cursor + 4 <= end);
        cursor += 4 + u32(cursor);
      }
      _check(cursor <= end);
    } else {
      for (int j = 0; j < n; j++) {
        final size = data[at + 27 + j];
        _check(isMono20ms(Uint8List.sublistView(data, top, top + size)));
        packets++;
        top += size;
      }
    }
    final samples = packets * 960;
    _check(granule >= previous &&
        (last
            ? granule > samples - 960 && granule <= samples
            : granule == samples));
    previous = granule;
    at = end;
    page++;
  }
  _check(packets > 0 && previous > skip && (previous - skip) % 3 == 0);
  return (previous - skip) ~/ 3;
}
