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

final _table = Uint32List.fromList(List<int>.generate(256, (i) {
  var n = i << 24;
  for (int k = 0; k < 8; ++k) {
    n = ((n << 1) ^ (n & 0x80000000 != 0 ? 0x04c11db7 : 0)) & 0xffffffff;
  }
  return n;
}));

int _crc(Uint8List data, int end) {
  int crc = 0;
  for (int i = 0; i < end; i++) {
    final b = i >= 22 && i <= 25 ? 0 : data[i];
    crc = ((crc << 8) & 0xffffffff) ^ _table[(crc >> 24) ^ b];
  }
  return crc;
}

void _check(bool ok) {
  if (!ok) throw const FormatException('unsupported or damaged media');
}

/// Incremental single-stream validation. A packet passed to [onPacket] is
/// borrowed until the callback returns. The player still verifies codec output.
final class LxMediaCheck {
  LxMediaCheck(this.format, {this.onPacket}) {
    _check(format == 1 || format == 2);
    _need = format == 1 ? 27 : 44;
  }

  final int format;
  final void Function(Uint8List)? onPacket;
  final _buffer = Uint8List(27 + 255 + 255 * 255);
  late final ByteData _view = ByteData.sublistView(_buffer);
  int _have = 0,
      _need = 0,
      _pages = 0,
      _packets = 0,
      _serial = 0,
      _skip = 0,
      _previous = 0;
  int _received = 0, _wavSize = 0;
  bool _eos = false;
  int get frames => _packets;
  int get preSkip => _skip;
  int get bytes => _received;
  int get terminalGranule => _previous;
  int _u16(int p) => _view.getUint16(p, Endian.little);
  int _u32(int p) => _view.getUint32(p, Endian.little);
  void _literal(int p, String t) {
    _check(p + t.length <= _have);
    for (int i = 0; i < t.length; i++) {
      _check(_buffer[p + i] == t.codeUnitAt(i));
    }
  }

  void add(List<int> part) {
    _check(part.length <= 0x7fffffffffffffff - _received);
    _received += part.length;
    var start = 0;
    while (start < part.length) {
      _check(!_eos);
      if (_wavSize != 0) {
        _check(_received <= _wavSize);
        return;
      }
      final room = _need - _have;
      final n = room < part.length - start ? room : part.length - start;
      _buffer.setRange(_have, _have + n, part, start);
      _have += n;
      start += n;
      if (_have != _need) continue;
      if (format == 2) {
        _wav();
        continue;
      }
      if (_have == 27) {
        _literal(0, 'OggS');
        _check(_buffer[4] == 0);
        _need = 27 + _buffer[26];
        if (_need > _have) continue;
      }
      if (_have == 27 + _buffer[26]) {
        for (var j = 27; j < _have; j++) {
          _need += _buffer[j];
        }
        if (_need > _have) continue;
      }
      _page();
      _need = 27;
      _have = 0;
    }
  }

  void _wav() {
    _literal(0, 'RIFF');
    _literal(8, 'WAVEfmt ');
    _literal(36, 'data');
    _wavSize = 44 + _u32(40);
    _check(_u32(4) == _wavSize - 8 &&
        _u32(16) == 16 &&
        _u16(20) == 1 &&
        _u16(22) == 1 &&
        _u32(24) == 16000 &&
        _u32(28) == 32000 &&
        _u16(32) == 2 &&
        _u16(34) == 16 &&
        _wavSize > 44 &&
        _wavSize.isEven);
  }

  void _page() {
    final flags = _buffer[5];
    final granule = _view.getUint64(6, Endian.little);
    final n = _buffer[26];
    int top = 27 + n;
    if (_pages == 0) _serial = _u32(14);
    _eos = flags == 4;
    _check((_pages == 0 ? flags == 2 : flags == 0 || _eos) &&
        _u32(14) == _serial &&
        _u32(18) == _pages &&
        _crc(_buffer, _have) == _u32(22));
    if (_pages == 0) {
      _check(n == 1 &&
          _have - top == 19 &&
          _buffer[top + 18] == 0 &&
          _u16(top + 16) == 0);
      _literal(top, 'OpusHead\x01\x01');
      _skip = _u16(top + 10);
    } else if (_pages == 1) {
      _check(!_eos && n >= 1 && _have - top >= 16 && _buffer[26 + n] < 255);
      for (var i = 1; i < n; i++) {
        _check(_buffer[26 + i] == 255);
      }
      _literal(top, 'OpusTags');
      int cursor = top + 12 + _u32(top + 8);
      _check(cursor + 4 <= _have);
      final comments = _u32(cursor);
      cursor += 4;
      for (int j = 0; j < comments; j++) {
        _check(cursor + 4 <= _have);
        cursor += 4 + _u32(cursor);
        _check(cursor <= _have);
      }
    } else if (n == 0) {
      // A recorder can flush a complete page before the switch is released.
      // This is the only valid empty page. It cannot add samples or trim audio.
      _check(_eos && _packets > 0 && granule == _previous);
    } else {
      for (int j = 0; j < n; j++) {
        final len = _buffer[27 + j];
        _check(len > 0 && len <= 240);
        final packet = Uint8List.sublistView(_buffer, top, top + len);
        _check(isMono20ms(packet));
        onPacket?.call(packet);
        _packets++;
        top += len;
      }
    }
    final samples = _packets * 960;
    _check(granule >= _previous &&
        (_eos
            ? granule > samples - 960 && granule <= samples
            : granule == samples));
    _previous = granule;
    _pages++;
  }

  /// Returns the exact number of 16 kHz samples after pre-skip and terminal trim.
  int finish() {
    if (format == 2) {
      _check(_wavSize > 44 && _received == _wavSize);
      return (_wavSize - 44) ~/ 2;
    }
    _check(_eos &&
        _have == 0 &&
        _packets > 0 &&
        _previous > _skip &&
        (_previous - _skip) % 3 == 0);
    return (_previous - _skip) ~/ 3;
  }
}

int validSamples(Uint8List data, int format) =>
    (LxMediaCheck(format)..add(data)).finish();
