// SPDX-License-Identifier: Apache-2.0
// Dart reader → independent Python provider. No hardware or TCP endpoint.
import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'package:lx_device/lx_device.dart';
import 'package:lx_device/sample.dart';

Future<void> main(List<String> args) async {
  final python = File(args.single).absolute.path;
  final script = File.fromUri(
      Platform.script.resolve('../../reference/python/host_test.py'));
  final root = await Directory.systemTemp.createTemp('lx-cross-');
  final id = LxIdentity.generate();
  String? pin;
  try {
    for (final i in [0, 1, 2]) {
      final child = await Process.start(
          python, ['-B', script.path, '--stdio-test', root.path]);
      final first = Completer<String>();
      final messages = <String>[];
      child.stderr
          .transform(utf8.decoder)
          .transform(const LineSplitter())
          .listen((text) {
        if (!first.isCompleted) {
          first.complete(text);
        } else {
          messages.add(text);
        }
      });
      LxChannel? channel;
      try {
        channel = await LxTls.connect(
            input: child.stdout,
            send: (part) async {
              child.stdin.add(part);
              await child.stdin.flush();
            },
            identity: id,
            pinned: pin,
            fragment: [20, 244, 512][i],
            compare: pin == null
                ? (board, phone) async =>
                    board == await first.future && id.fingerprint == phone
                : null,
            timeout: const Duration(seconds: 8));
        final client = await LxClient.open(channel);
        pin ??= client.device;
        if (client.profile.name != 'Kit A' ||
            client.device != pin ||
            client.profile.live) throw StateError('profile');
        final entry = (await client.list()).single;
        final copy = LxDownload(root, entry);
        if (entry.hash != LxSample.digest ||
            await copy.receive(client) != 160000) throw StateError('media');
        await copy.discard();
        if (i == 2) await client.revoke();
      } finally {
        await channel?.close();
        try {
          await child.stdin.close();
        } on IOException {/* closed */}
        final rc = await child.exitCode.timeout(const Duration(seconds: 4),
            onTimeout: () {
          child.kill();
          return -1;
        });
        if (rc != 0)
          throw StateError('Python exited $rc. ' + messages.join('\n'));
      }
    }
    if (await File.fromUri(root.uri.resolve('phone.pin')).exists())
      throw StateError('grant remained');
    print(
        'ok  Dart reader ↔ Python provider · 3 TLS sessions · verified 3 × 160000 samples, revoke');
  } finally {
    await root.delete(recursive: true);
  }
}
