// SPDX-License-Identifier: Apache-2.0
import 'dart:io';
import 'package:lx_device/src/media.dart';

// Arguments are triples of file, audible input samples at 16 kHz, packets.
Future<void> main(List<String> args) async {
  if (args.isEmpty || args.length % 3 != 0) throw ArgumentError('triples');
  for (int i = 0; i < args.length; i += 3) {
    final f = File(args[i]);
    final c = LxMediaCheck(1);
    await for (final chunk in f.openRead()) {
      c.add(chunk);
    }
    if (c.finish() != int.parse(args[i + 1]) ||
        c.frames != int.parse(args[i + 2]) ||
        c.bytes != await f.length()) {
      throw FormatException(f.uri.pathSegments.last);
    }
  }
  stdout.writeln('Verified ${args.length ~/ 3} recordings');
}
