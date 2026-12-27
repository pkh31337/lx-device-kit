// SPDX-License-Identifier: Apache-2.0
import 'dart:io';
import 'dart:typed_data';
import 'package:lx_device/wire.dart';

void main() {
  while (true) {
    final line = stdin.readLineSync();
    if (line == null) return;
    final parts = line.split(' ');
    final bytes = Uint8List(parts.last.length ~/ 2);
    for (var i = 0; i < bytes.length; ++i) {
      bytes[i] = int.parse(parts.last.substring(2 * i, 2 * i + 2), radix: 16);
    }
    try {
      final req =
          decodeRequest(bytes, expectedSequence: int.parse(parts.first));
      print(encodeBody(req)
          .map((v) => v.toRadixString(16).padLeft(2, '0'))
          .join());
    } on FormatException {
      print('-');
    }
  }
}
