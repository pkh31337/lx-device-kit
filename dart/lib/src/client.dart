// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:math';
import 'dart:typed_data';
import 'package:crypto/crypto.dart';

import 'channel.dart';
import 'cbor.dart';
import 'media.dart';

enum LxStatus {
  ok,
  unsupported,
  denied,
  busy,
  stale,
  range,
  data,
  io,
  cancelled
}

final class LxFailure implements Exception {
  const LxFailure(this.status);
  final LxStatus status;
  @override
  String toString() => 'LX ' + status.name;
}

final class LxProfile {
  const LxProfile._(this.name, this.caps, this.maxRead, this.count);
  final String name;
  final int caps, maxRead, count;
  bool get files => (caps & 1) != 0;
  bool get live => (caps & 2) != 0;
}

String _hex(Uint8List bytes) =>
    bytes.map((x) => x.toRadixString(16).padLeft(2, '0')).join();

final class LxFile {
  const LxFile._(this.device, this.index, this.id, this.revision, this.size,
      this.hash, this.title, this.format);
  final String device, title, hash;
  final Uint8List id;
  final int index, revision, size, format;
  String get objectKey =>
      sha256.convert(utf8.encode(device + '/' + _hex(id))).toString();
  String get revisionKey => sha256
      .convert(utf8.encode(objectKey + '/' + revision.toString()))
      .toString();
  String get key => sha256
      .convert(utf8.encode([revisionKey, size, format, hash].join('/')))
      .toString();
  String get suffix => format == 1 ? 'opus' : 'wav';
}

final class LxBatch {
  const LxBatch._(this.first, this.last, this.packets, this.missing);
  final int first, missing;
  final bool last;
  final List<Uint8List> packets;
}

Never _bad() => throw const FormatException('invalid device response');
int _number(Object o, int min, int max) =>
    o is int && o >= min && o <= max ? o : _bad();
String _text(Object o) => o is String &&
        o.isNotEmpty &&
        o.trim().isNotEmpty &&
        !RegExp(r'[\x00-\x1f\x7f-\x9f\u061c\u200b-\u200f\u2028-\u202e\u2066-\u2069\ufeff]')
            .hasMatch(o)
    ? o
    : _bad();
Uint8List _bytes(Object o, int len) =>
    o is Uint8List && o.length == len ? o : _bad();

/// Never dispatches commands from the name, address, or advertised product data.
final class LxClient {
  LxClient._(this._link);
  final LxChannel _link;
  late final LxProfile profile;
  String get device => _link.device;
  bool _busy = false, _closed = false, _streaming = false;
  int _next = 1, _frame = 0;
  LxFile? _selected;

  static Future<LxClient> open(LxChannel channel) async {
    final client = LxClient._(channel);
    client.profile = await client._call(0, [], 4, (r) {
      final caps = _number(r[1], 1, 3);
      return LxProfile._(_text(r[0]), caps, _number(r[2], 1, 2048),
          _number(r[3], 0, (caps & 1) == 0 ? 0 : 32));
    }, seconds: 65);
    return client;
  }

  Future<T> _call<T>(
      int op, List<Object> args, int count, T Function(List<Object>) parse,
      {int seconds = 30}) async {
    if (_closed || _busy) throw StateError('closed or busy');
    _busy = true;
    final seq = _next++;
    try {
      final reply = await _link.exchange(encodeBody([1, seq, op, ...args]),
          timeout: Duration(seconds: seconds));
      if (_closed) throw const LxFailure(LxStatus.cancelled);
      final r = decodeBody(reply);
      if (r.length < 4 || r[0] != 1 || r[1] != seq || r[2] != op) _bad();
      final status = LxStatus.values[_number(r[3], 0, 8)];
      if (status != LxStatus.ok) {
        if (r.length != 4) _bad();
        throw LxFailure(status);
      }
      if (r.length != count + 4) _bad();
      return parse(r.sublist(4));
    } on LxFailure {
      rethrow;
    } catch (_) {
      await close();
      rethrow;
    } finally {
      _busy = false;
    }
  }

  void _files() {
    if (!profile.files) throw const LxFailure(LxStatus.unsupported);
    if (_streaming) throw const LxFailure(LxStatus.busy);
  }

  Future<LxFile> info(int index) async {
    _files();
    RangeError.checkValidIndex(index, null, 'index', profile.count);
    return _call(1, [index], 6, (r) {
      final entry = LxFile._(
          device,
          index,
          _bytes(r[0], 16),
          _number(r[1], 1, 0xffffffff),
          _number(r[2], 1, 16 * 1024 * 1024),
          _hex(_bytes(r[3], 32)),
          _text(r[4]),
          _number(r[5], 1, 2));
      _selected = entry;
      return entry;
    });
  }

  Future<List<LxFile>> list() async {
    _files();
    final files = <LxFile>[];
    final seen = <String>{};
    try {
      for (var i = 0; i < profile.count; i++) {
        final file = await info(i);
        if (!seen.add(file.objectKey)) _bad();
        files.add(file);
      }
    } finally {
      if (_selected != null && !_closed) await closeFile();
    }
    return List.unmodifiable(files);
  }

  Future<Uint8List> read(LxFile file, int offset, {int? limit}) async {
    _files();
    if (file.key != _selected?.key) throw const LxFailure(LxStatus.stale);
    final n = RangeError.checkValueInInterval(
        limit ?? profile.maxRead, 1, profile.maxRead);
    RangeError.checkValueInInterval(offset, 0, file.size - 1);
    return _call(2, [file.id, file.revision, offset, n], 2, (r) {
      if (r.first != offset) _bad();
      return _bytes(r.last, min(n, file.size - offset));
    });
  }

  Future<void> closeFile() async {
    _files();
    await _call<void>(3, [], 0, (_) {
      _selected = null;
    });
  }

  Future<void> startLive() async {
    if (!profile.live) throw const LxFailure(LxStatus.unsupported);
    await _call<void>(4, [], 2, (r) {
      if (r[0] != 16000 || r[1] != 320) _bad();
      _selected = null;
      _streaming = true;
      _frame = 0;
    }, seconds: 65);
  }

  Future<LxBatch> pull() async {
    if (!_streaming) throw const LxFailure(LxStatus.denied);
    return _call(5, [], 3, (r) {
      final at = _number(r[0], _frame, min(0xffffffff, _frame + 500));
      final last = _number(r[1], 0, 1) == 1;
      final raw = r[2];
      if (raw is! List<Object> ||
          raw is Uint8List ||
          raw.length > 8 ||
          at + raw.length > 0xffffffff) _bad();
      final packets = raw.map((p) {
        if (p is! Uint8List || !isMono20ms(p)) _bad();
        return p;
      }).toList(growable: false);
      final batch = LxBatch._(at, last, packets, at - _frame);
      _frame = at + packets.length;
      if (last) _streaming = false;
      return batch;
    });
  }

  Future<void> stopLive() async {
    if (!profile.live) throw const LxFailure(LxStatus.unsupported);
    await _call<void>(6, [], 0, (_) {
      _streaming = false;
    });
  }

  Future<void> revoke() async {
    await _call<void>(7, [], 0, (_) {});
    await close();
  }

  Future<void> close() async {
    if (_closed) return;
    _closed = true;
    await _link.close();
  }
}
