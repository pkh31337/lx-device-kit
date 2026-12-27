// SPDX-License-Identifier: Apache-2.0
// Synthetic, ephemeral update authority. Pipe only, no physical target.
import 'dart:io';
import 'dart:typed_data';
import 'package:lx_device/lx_device.dart';
import 'package:lx_device/src/storage.dart' show hexOf;
import 'volume.dart' show check, Reader, Volume;

Future<void> rejected(LxStatus expected, Future<Object?> Function() fn) async {
  try {
    await fn();
    throw StateError('Expected $expected');
  } on LxFailure catch (e) {
    if (e.status != expected) rethrow;
  }
}

final class ReleasePeer {
  ReleasePeer._(this.link, this.pub, this.signed, this.image);
  final Volume link;
  final LxPublisher pub;
  final Uint8List signed;
  final File image;

  static Future<ReleasePeer> start(
      String executable, String name, Directory tmp) async {
    final p = await Process.start(executable, [name]);
    final link = Volume(p);
    try {
      final (raw, manifest, bytes) =
          await fixture(link.reader).timeout(const Duration(seconds: 20));
      final image = File('${tmp.path}/sample');
      await image.writeAsBytes(bytes);
      final pub = LxPublisher(
          maker: hexOf(manifest.getRange(8, 24)),
          project: 'demo_board',
          board: hexOf(manifest.getRange(56, 88)),
          layout: 6,
          publicKey: hexOf(raw));
      return ReleasePeer._(link, pub, manifest, image);
    } catch (_) {
      p.kill();
      await link.reader.src.cancel();
      await p.exitCode;
      rethrow;
    }
  }

  Future<LxClient> reboot() async {
    link.server.stdin.add([0, 0]);
    await link.server.stdin.flush();
    return LxClient.open(link);
  }
}

Future<void> run(String exe, String mode, Directory dir) async {
  final p = await ReleasePeer.start(exe, mode, dir);
  var c = await LxClient.open(p.link);
  bool revoked = false;
  List<LxPublisher> trusted() => revoked ? [] : [p.pub];
  final api = LxReleases(c, trusted);
  Future<LxUpgrade> get() => api.check(p.signed, p.image);
  try {
    await rejected(LxStatus.unsupported, LxReleases(c, () => []).inspect);
    if (mode == 'legacy') {
      await rejected(LxStatus.denied, get);
      return;
    }
    final a = await api.inspect();
    check(a.version == 11 && a.size == 20305 && a.boot == LxBoot.healthy);
    if (mode == 'ok') {
      final foreign = LxPublisher(
          maker: p.pub.maker,
          board: p.pub.board,
          project: 'other',
          layout: 6,
          publicKey: p.pub.publicKey);
      await rejected(LxStatus.denied, LxReleases(c, () => [foreign]).inspect);
      for (final i in [8, 24, 56, 88, 120, 124, 136, 168, 231]) {
        final changed = Uint8List.fromList(p.signed)..[i] ^= 64;
        await rejected(i < 136 ? LxStatus.denied : LxStatus.integrity,
            () => api.check(changed, p.image));
      }
      final source = await p.image.readAsBytes();
      await p.image.writeAsBytes(Uint8List.fromList(source)..[4] ^= 1);
      await rejected(LxStatus.integrity, get);
      await p.image.writeAsBytes(source);
      final declined = await get();
      await rejected(LxStatus.cancelled,
          () => api.stage(declined, confirm: (_) async => false));
      await rejected(LxStatus.stale,
          () => api.stage(declined, confirm: (_) async => true));
      final changed = await get();
      await p.image.writeAsBytes(Uint8List.fromList(source)..[900] ^= 1);
      await rejected(LxStatus.integrity,
          () => api.stage(changed, confirm: (_) async => true));
      await p.image.writeAsBytes(source);
      final abort = await get();
      int at = 0;
      await rejected(
          LxStatus.cancelled,
          () => api.stage(abort,
              confirm: (_) async => true,
              progress: (n, _) => at = n,
              cancelled: () => at > 0));
      check(at == 4059);
      final inactive = await get();
      await rejected(
          LxStatus.denied,
          () => api.stage(inactive,
              confirm: (_) async => true, progress: (n, _) => revoked = true));
      revoked = false;
    }
    final u = await get();
    check(u.version == 12 && u.size == 20317 && !a.confirms(u));
    int sent = 0;
    Future<void> stage() => api.stage(u,
        confirm: (candidate) async => candidate == u,
        progress: (n, total) {
          check(n > sent && n <= total && total == u.size);
          sent = n;
        });
    if (mode == 'power' || mode == 'no') {
      await rejected(mode == 'power' ? LxStatus.power : LxStatus.denied, stage);
      check(sent == (mode == 'power' ? 0 : u.size));
      return;
    }
    await stage();
    check(sent == u.size);
    c = await p.reboot();
    final now = await LxReleases(c, trusted).inspect();
    check(now.confirms(u) == (mode == 'ok'));
    if (mode == 'ok')
      await rejected(LxStatus.stale,
          () => LxReleases(c, trusted).check(p.signed, p.image));
    if (mode == 'trial') check(now.boot == LxBoot.trial);
    if (mode == 'revert')
      check(now.boot == LxBoot.reverted && now.version == 11);
  } finally {
    await c.close();
  }
}

Future<(Uint8List, Uint8List, Uint8List)> fixture(Reader reader) async => (
      await reader.read(65, exact: true),
      await reader.read(232, exact: true),
      await reader.read(20317, exact: true)
    );

// Neither a pipe write nor an OS read marks a record boundary.
Future<void> partialReads() async {
  const end = 65 + 232 + 20317;
  final image = Uint8List.fromList(List.generate(end + 2, (i) => i & 255));
  for (final cuts in [
    [image.length],
    [1, 64, 65, 66, 292, 301, 8192, 16384, end - 1, end + 1, image.length],
    [65, 297, 8192, 16384, image.length],
  ]) {
    var start = 0;
    final chunks = cuts.map((next) {
      final data = image.sublist(start, next);
      start = next;
      return data;
    });
    final reader = Reader(Stream.fromIterable(chunks));
    try {
      final (key, manifest, binary) = await fixture(reader);
      check(
          key.length == 65 && manifest.length == 232 && binary.length == 20317);
      final tail = await reader.read(2, exact: true);
      check(hexOf([...key, ...manifest, ...binary, ...tail]) == hexOf(image));
    } finally {
      await reader.src.cancel();
    }
  }
  for (final size in [64, 296, end - 1]) {
    final reader = Reader(Stream.value(image.sublist(0, size)));
    try {
      await fixture(reader);
      throw StateError('Missing data should fail');
    } on SocketException {
      // No following command may start on a partial fixture.
    } finally {
      await reader.src.cancel();
    }
  }
  print('Fragmented and truncated release fixtures verified');
}

Future<void> main(List<String> args) async {
  await partialReads();
  final dir = await Directory.systemTemp.createTemp('lx-release-');
  try {
    for (final mode in ['legacy', 'power', 'no', 'trial', 'revert', 'ok']) {
      await run(args.single, mode, dir);
    }
    print(
        'C and Dart agreed on signatures, immutable target, approval, disconnect, rollback and boot check');
  } finally {
    await dir.delete(recursive: true);
  }
}
