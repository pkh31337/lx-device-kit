// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';
import 'package:lx_device/wire.dart';

Uint8List raw(String text) => Uint8List.fromList([
      for (var i = 0; i < text.length; i += 2)
        int.parse(text.substring(i, i + 2), radix: 16)
    ]);
String hex(List<int> bytes) =>
    bytes.map((b) => b.toRadixString(16).padLeft(2, '0')).join();

void main() {
  final cases = jsonDecode(
      File.fromUri(Platform.script.resolve('../../protocol/cases.json'))
          .readAsStringSync());
  int total = 0, closed = 0;
  for (final group in cases['groups']) {
    int seq = 0;
    for (final step in group['steps']) {
      ++total;
      ++seq;
      final note = '${group['name']} $seq';
      final req = step['request'] as String,
          response = step['response'] as String?;
      List<Object> q;
      try {
        q = decodeRequest(raw(req), expectedSequence: seq);
      } on FormatException {
        if (response != null) rethrow;
        ++closed;
        continue;
      }
      if (hex(encodeBody(q)) != req || response == null) throw StateError(note);
      final r = decodeBody(raw(response));
      if (r.length < 4 ||
          r[0] != 1 ||
          r[1] != seq ||
          r[2] != q[2] ||
          r[3] is! int ||
          (r[3] as int) > 8 ||
          (r[3] != 0 && r.length != 4) ||
          hex(encodeBody(r)) != response) throw StateError(note);
    }
  }
  print('ok  Dart wire: $total exchanges, $closed malformed requests rejected');
}
