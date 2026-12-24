// SPDX-License-Identifier: Apache-2.0
/// Bounded body codec for port tests and alternate peers.
/// Only use on authenticated data or local test fixtures.
library;

import 'dart:typed_data';

import 'src/cbor.dart';
export 'src/cbor.dart' show encodeBody, decodeBody;

/// Reject malformed commands before invoking application callbacks.
/// Numeric range and capability errors are protocol responses, not parse errors.
List<Object> decodeRequest(Uint8List body, {required int expectedSequence}) {
  final q = decodeBody(body);
  if (q.length < 3 ||
      q[0] != 1 ||
      q[1] != expectedSequence ||
      expectedSequence < 1 ||
      expectedSequence >= 0xffffffff ||
      q[2] is! int ||
      (expectedSequence == 1 && q[2] != 0)) {
    throw const FormatException('sequence or version');
  }
  final op = q[2];
  if (q.length !=
      (op == 1
          ? 4
          : op == 2
              ? 7
              : 3)) {
    throw const FormatException('arity');
  }
  for (var i = 3; i < q.length; ++i) {
    final arg = q[i];
    if (op == 2 && i == 3) {
      if (arg is! Uint8List || arg.length != 16) {
        throw const FormatException('object');
      }
    } else if (arg is! int) {
      throw const FormatException('integer');
    }
  }
  return q;
}
