// SPDX-License-Identifier: Apache-2.0
import 'dart:io';
import 'dart:typed_data';
import 'package:lx_device/src/media.dart';

void fail() => throw StateError('invalid result');
void mustReject(Uint8List b) {
  try {
    validSamples(b, 1);
    fail();
  } on FormatException {
    return;
  }
}

Future<void> main(List<String> args) async {
  final vector = File('../vectors/ten-seconds.opus').readAsBytesSync();
  if (validSamples(vector, 1) != 160000) fail();
  for (final size in [1, 2, 3, 27, 255, 4096, 32768]) {
    final verifier = LxMediaCheck(1);
    for (int at = 0; at < vector.length; at += size) {
      verifier.add(Uint8List.sublistView(
          vector, at, (at + size).clamp(0, vector.length)));
    }
    if (verifier.finish() != 160000) fail();
  }
  for (final name in args) {
    final file = File(name);
    final frames = int.parse(file.uri.pathSegments.last.split('.').first);
    int count = 0;
    final verifier = LxMediaCheck(1, onPacket: (p) {
      count++;
    });
    await for (final chunk in file.openRead()) {
      verifier.add(chunk);
    }
    if (verifier.finish() != frames * 320 - 104 || count != frames) fail();
    if (frames <= 501) {
      final raw = file.readAsBytesSync();
      mustReject(raw.sublist(0, raw.length - 1));
      mustReject(Uint8List.fromList([...raw, 0]));
      mustReject(raw..last ^= 1);
    }
    print(
        '$frames frames, ${verifier.bytes} bytes, ${verifier.finish()} samples');
  }
}
