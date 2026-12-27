// SPDX-License-Identifier: Apache-2.0
// Offline walk-through with one digest-pinned signal. No BLE, credentials or
// permanent files. A real application substitutes a verified LxTls connection.
import 'dart:io';

import 'package:lx_device/lx_device.dart';
import 'package:lx_device/sample.dart';

Future<void> main() async {
  final sample =
      File.fromUri(Platform.script.resolve('../../vectors/ten-seconds.opus'));
  final link = LxSample(await sample.readAsBytes());
  final client = await LxClient.open(link);
  try {
    if (!client.profile.files || client.profile.count != 1) {
      throw StateError('Expected one readable recording');
    }
    final item = (await client.page(0)).single;
    final cache = await Directory.systemTemp.createTemp('lx-first-');
    try {
      final download = LxDownload(cache, item);
      final samples = await download.receive(client, progress: (done, total) {
        stdout.writeln('Received $done / $total bytes');
      });
      if (samples != 160000 || await download.file.length() != 20935) {
        throw StateError('Unexpected audio length');
      }
      stdout.writeln('Verified $samples samples at 16 kHz');
      // Here a real app would move the verified file into its private store.
    } finally {
      await cache.delete(recursive: true);
    }
  } finally {
    await client.close();
  }
}
