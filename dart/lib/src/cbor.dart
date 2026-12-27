// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:typed_data';
import 'profile.dart';

Never _bad() => throw const FormatException('invalid deterministic CBOR');

int _index(int n) => n < 24
    ? -1
    : n <= 255
        ? 0
        : n <= 65535
            ? 1
            : n <= 0xffffffff
                ? 2
                : 3;

Uint8List encodeBody(List<Object> message) {
  final out = BytesBuilder(copy: false);
  void head(int major, int n) {
    if (n < 0 || out.length >= LxWire.maxMessage) _bad();
    final index = _index(n);
    out.addByte((major << 5) | (index == -1 ? n : 24 + index));
    if (index >= 0) {
      for (var i = (1 << index) - 1; i >= 0; i--) {
        out.addByte(n >> (i * 8) & 255);
      }
    }
  }

  void write(Object value, int depth) {
    if (value is int) {
      head(0, value);
    } else if (value is Uint8List && value.length <= LxWire.maxRead) {
      head(2, value.length);
      out.add(value);
    } else if (value is String && value.length <= LxWire.maxLabel) {
      final bytes = utf8.encode(value);
      if (bytes.length > LxWire.maxLabel || utf8.decode(bytes) != value) _bad();
      head(3, bytes.length);
      out.add(bytes);
    } else if (value is List<Object> &&
        value is! Uint8List &&
        depth <= 2 &&
        value.length <= 16) {
      head(4, value.length);
      for (final item in value) {
        write(item, depth + 1);
      }
    } else {
      _bad();
    }
  }

  write(message, 0);
  if (out.length > LxWire.maxMessage) _bad();
  return out.takeBytes();
}

List<Object> decodeBody(Uint8List bytes) {
  if (bytes.isEmpty || bytes.length > LxWire.maxMessage) _bad();
  var at = 0;
  int octet() => at < bytes.length ? bytes[at++] : _bad();
  Object read(int depth) {
    final tag = octet();
    final major = tag >> 5;
    final minor = tag & 31;
    var n = minor;
    if (minor >= 24) {
      if (minor > 27) _bad();
      n = 0;
      for (var i = 0; i < 1 << (minor - 24); i++) {
        n = (n << 8) | octet();
      }
      if (n < 0 || _index(n) != minor - 24) _bad();
    }
    if (major == 0) return n;
    if (major == 4 && depth <= 2 && n <= 16) {
      return List<Object>.generate(n, (_) => read(depth + 1), growable: false);
    }
    if ((major == 2 || major == 3) &&
        n <= bytes.length - at &&
        n <= (major == 2 ? LxWire.maxRead : LxWire.maxLabel)) {
      final field = bytes.sublist(at, at + n);
      at += n;
      if (major == 2) return field.asUnmodifiableView();
      final text = utf8.decode(field);
      if (utf8.encode(text).length != n) _bad();
      return text;
    }
    _bad();
  }

  final result = read(0);
  if (at != bytes.length || result is! List<Object> || result is Uint8List)
    _bad();
  return result;
}
