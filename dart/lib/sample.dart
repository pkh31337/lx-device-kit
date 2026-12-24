// SPDX-License-Identifier: Apache-2.0
// Offline simulator only. Constructible from the known, synthetic vector.
// Never accepts radio data or a path to personal recordings.
import 'dart:typed_data';
import 'package:crypto/crypto.dart';
import 'src/channel.dart';
import 'wire.dart';
import 'src/media.dart';

final class LxSample implements LxChannel {
  static const digest =
      '2b30e9cc0f4baded36fb56dcd4fb8e095d9379f602f972d27a7d05a7a8cb6b67';
  LxSample(Uint8List bytes) : _bytes = Uint8List.fromList(bytes) {
    if (sha256.convert(_bytes).toString() != digest ||
        validSamples(_bytes, 1) != 160000) {
      throw const FormatException('expected the 10-second example');
    }
  }
  final Uint8List _bytes;
  bool _opened = false, _selected = false, _closed = false;
  int _next = 1;
  final _hash = Uint8List.fromList(List.generate(
      32, (i) => int.parse(digest.substring(i * 2, i * 2 + 2), radix: 16)));

  @override
  String get device => 'offline:sample:01';
  @override
  Future<void> close() async {
    _closed = true;
  }

  @override
  Future<Uint8List> exchange(Uint8List body,
      {required Duration timeout}) async {
    if (_closed) throw const FormatException('closed');
    final q = decodeRequest(body, expectedSequence: _next);
    ++_next;
    Uint8List answer(int code, [List<Object> args = const []]) =>
        encodeBody([1, q[1], q[2], code, ...args]);
    if (q[2] == 0 && !_opened) {
      _opened = true;
      return answer(0, ['LX Sample', 1, 2048, 1]);
    }
    if (q[2] == 0) return answer(6);
    if (q[2] == 1 && q.length == 4) {
      if (q[3] != 0) return answer(5);
      _selected = true;
      return answer(
          0, [_hash.sublist(0, 16), 1, _bytes.length, _hash, 'Sample 01', 1]);
    }
    if (q[2] == 2 && q.length == 7) {
      final id = q[3] as Uint8List;
      if (!_selected || q[4] != 1 || id.length != 16) return answer(4);
      for (var i = 0; i < 16; i++) {
        if (id[i] != _hash[i]) return answer(4);
      }
      final at = q[5] as int, n = q[6] as int;
      if (at >= _bytes.length || n < 1 || n > 2048) return answer(5);
      return answer(
          0, [at, _bytes.sublist(at, (at + n).clamp(0, _bytes.length))]);
    }
    if (q[2] == 3) {
      _selected = false;
      return answer(0);
    }
    return answer(1);
  }
}
