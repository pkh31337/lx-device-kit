// SPDX-License-Identifier: Apache-2.0
import 'dart:async';
import 'dart:io';
import 'dart:typed_data';
import 'package:lx_device/lx_device.dart';

void check(bool value) {
  if (!value) throw StateError('handoff');
}

final class _Pipe implements LxPriorLink {
  _Pipe(this.p);
  final Process p;
  late final output = StreamIterator(p.stdout);
  bool staged = false;
  int writes = 0;
  Future<Uint8List> transfer(List<int> bytes, int length) async {
    p.stdin.add([bytes.length, ...bytes]);
    await p.stdin.flush();
    final out = BytesBuilder();
    while (out.length < length &&
        await output.moveNext().timeout(const Duration(seconds: 5))) {
      out.add(output.current);
    }
    check(out.length == length);
    return out.takeBytes();
  }

  @override
  Future<Uint8List> read() => transfer([], 88);
  @override
  Future<void> write(Uint8List bytes) async {
    check(staged && bytes.length <= 20 && bytes[1] == writes++);
    check((await transfer(bytes, 1)).single == 1);
  }
}

Future<void> main(List<String> args) async {
  final process = await Process.start(args.single, ['pipe']);
  unawaited(process.stderr.forEach(stderr.add));
  final link = _Pipe(process);
  try {
    final migration = await LxMigration.inspect(link);
    check(migration.allowed == 5 && migration.device == '0c' + '00' * 31);
    final phone = '03' + '00' * 31;
    for (final (rights, image) in [
      (5, null),
      (7, migration.image),
      (5, '02' * 32)
    ]) {
      try {
        await migration.prepare(
            phone: phone,
            rights: rights,
            expected: image,
            stage: (_) async => throw StateError('staged'));
        throw StateError('unapproved migration');
      } on FormatException {
        check(link.writes == 0);
      }
    }
    final ticket = await migration.prepare(
        phone: phone,
        rights: 5,
        expected: '2e' + '00' * 31,
        stage: (t) async {
          check(t.phone == phone &&
              t.device == migration.device &&
              t.image == migration.image);
          link.staged = true;
        });
    check(ticket.rights == 5 && link.writes == 6);
  } finally {
    await process.stdin.close();
    await link.output.cancel();
    check(await process.exitCode == 0);
  }
  print(
      'Prior owner to new controller, persistent staging, image and target checks OK');
}
