// SPDX-License-Identifier: Apache-2.0
// One hour of generated mono audio through the actual TLS server and client.
// Host stdio only. Does not measure BLE, a phone, or radio performance.
import 'dart:io';

import 'package:lx_device/lx_device.dart';
import 'interop.dart' as harness;

Future<void> main(List<String> args) async {
  harness.exe = File(args.first).absolute.path;
  harness.store = await Directory.systemTemp.createTemp('lx-soak-');
  harness.phone = LxIdentity.generate();
  final real = args.contains('--realtime');
  try {
    await harness.connect((client) async {
      final clock = Stopwatch()..start();
      await client.startLive();
      int next = 0, total = 0, pulls = 0;
      while (true) {
        final batch = await client.pull();
        harness.expect(
            next == batch.first && batch.missing == 0, 'unexpected gap');
        next += batch.packets.length;
        for (final packet in batch.packets) {
          total += packet.length;
        }
        pulls++;
        if (next % 15000 == 0) {
          print('frames=$next packets_bytes=$total pulls=$pulls ms=' +
              clock.elapsedMilliseconds.toString());
        }
        if (batch.last) break;
      }
      harness.expect(
          next == 180000 && total == 7200000 && pulls == 22680, 'one hour');
      if (real) harness.expect(clock.elapsedMilliseconds >= 3599990, 'clock');
      await client.stopLive();
      await client.revoke();
    }, enroll: true, fragment: 20, caps: 2, mode: real ? 'hour' : 'fast-hour');
  } finally {
    await harness.store.delete(recursive: true);
  }
}
