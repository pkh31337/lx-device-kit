// SPDX-License-Identifier: Apache-2.0
import 'dart:typed_data';
import 'src/profile.dart';
import 'src/cbor.dart';
export 'src/profile.dart';
export 'src/cbor.dart' show encodeBody, decodeBody;

List<Object> decodeRequest(Uint8List body, {required int expectedSequence}) {
  Never bad() => throw const FormatException('invalid request');
  final q = decodeBody(body);
  if (q.length < 3 ||
      q[0] != LxWire.version ||
      q[1] != expectedSequence ||
      expectedSequence < 1 ||
      expectedSequence > LxWire.maxSequence ||
      q[2] is! int ||
      (expectedSequence == 1 && q[2] != LxWire.opOpen)) bad();
  final op = q[2] as int;
  final args = op < LxWire.argShapes.length ? LxWire.argShapes[op] : '';
  if (q.length != args.length + 3) bad();
  for (var i = 0; i < args.length; ++i) {
    final value = q[3 + i];
    final kind = args[i];
    if (kind == 'u') {
      if (value is! int) bad();
    } else if (value is! Uint8List ||
        (kind == 'i' && value.length != 16) ||
        (kind == 'h' && value.length != 32)) {
      bad();
    }
  }
  return q;
}
