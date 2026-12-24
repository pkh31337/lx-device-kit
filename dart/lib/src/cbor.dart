// SPDX-License-Identifier: Apache-2.0
// Strict deterministic CBOR subset. No indefinite lengths, maps, tags, negative
// numbers, recursion past a packet list, or allocation from unchecked sizes.
import 'dart:convert';
import 'dart:typed_data';

Uint8List encodeBody(List<Object> message) {
  final out = BytesBuilder(copy: false);
  void head(int major, int n) {
    RangeError.checkValueInInterval(n, 0, 0xffffffff);
    final prefix = major << 5;
    if (n < 24) {
      out.addByte(prefix | n);
    } else {
      final digits = n <= 255
          ? 1
          : n <= 65535
              ? 2
              : 4;
      out.addByte(prefix |
          (digits == 1
              ? 24
              : digits == 2
                  ? 25
                  : 26));
      for (var k = digits - 1; k >= 0; k--) {
        out.addByte((n >> (8 * k)) & 255);
      }
    }
  }

  void value(Object item, int depth) {
    if (item is int) {
      head(0, item);
    } else if (item is Uint8List && item.length <= 2048) {
      head(2, item.length);
      out.add(item);
    } else if (item is String && utf8.encode(item).length <= 64) {
      final text = utf8.encode(item);
      head(3, text.length);
      out.add(text);
    } else if (item is List<Object> && depth <= 1 && item.length <= 10) {
      head(4, item.length);
      for (final child in item) {
        value(child, depth + 1);
      }
    } else {
      throw const FormatException('unsupported field');
    }
  }

  value(message, 0);
  if (out.length > 2304) throw const FormatException('oversized body');
  return out.takeBytes();
}

List<Object> decodeBody(Uint8List data) {
  if (data.isEmpty || data.length > 2304)
    throw const FormatException('message size');
  var at = 0;
  int octet() {
    if (at >= data.length) throw const FormatException('truncated CBOR');
    return data[at++];
  }

  Object read(int depth) {
    final initial = octet();
    final major = initial >> 5;
    final minor = initial & 31;
    if (minor > 26) throw const FormatException('unsupported length');
    var n = minor;
    if (minor >= 24) {
      final digits = 1 << (minor - 24);
      n = 0;
      for (var i = 0; i < digits; i++) {
        n = n * 256 + octet();
      }
      if (n <
          (digits == 1
              ? 24
              : digits == 2
                  ? 256
                  : 65536)) {
        throw const FormatException('nonminimal CBOR');
      }
    }
    if (major == 0) return n;
    if (major == 4 && depth <= 1 && n <= 10) {
      return List<Object>.generate(n, (_) => read(depth + 1), growable: false);
    }
    if ((major == 2 || major == 3) &&
        at + n <= data.length &&
        n <= (major == 2 ? 2048 : 64)) {
      final raw = data.sublist(at, at + n);
      at += n;
      if (major == 2) return raw.asUnmodifiableView();
      final text = utf8.decode(raw);
      if (utf8.encode(text).length != n)
        throw const FormatException('byte order mark');
      return text;
    }
    throw const FormatException('unsupported CBOR');
  }

  final body = read(0);
  if (at != data.length || body is! List<Object> || body is Uint8List) {
    throw const FormatException('expected one array');
  }
  return body;
}
