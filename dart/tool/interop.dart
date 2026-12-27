// SPDX-License-Identifier: Apache-2.0
// Run with "dart run tool/interop.dart PATH_TO_STDIO_PEER" in dart/.
import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';
import 'package:lx_device/lx_device.dart';
import 'package:lx_device/wire.dart';

void expect(bool value, String note) {
  if (!value) throw StateError(note);
}

Future<void> rejects(Future<void> Function() f, [LxStatus? result]) async {
  try {
    await f();
  } on LxFailure catch (e) {
    if (result != null && result != e.status) rethrow;
    return;
  } on IOException {
    if (result != null) rethrow;
    return;
  } on FormatException {
    if (result != null) rethrow;
    return;
  }
  throw StateError('expected refusal');
}

late String exe;
late Directory store;
late LxIdentity phone;
String? pin;
int links = 0, maxWrite = 0;

Future<void> connect(Future<void> Function(LxClient) test,
    {int caps = 1,
    int fragment = 20,
    String mode = 'closed',
    LxIdentity? as,
    bool enroll = false,
    bool accept = true,
    String? wrongPin,
    String name = 'My Device',
    bool pkcs12 = false}) async {
  final id = as ?? phone;
  final peer = await Process.start(
      exe, ['--test', store.path, '$caps', mode, '$fragment']);
  final first = Completer<String>();
  final lines = <String>[];
  peer.stderr
      .transform(utf8.decoder)
      .transform(const LineSplitter())
      .listen((line) {
    if (!first.isCompleted) {
      first.complete(line);
    } else {
      lines.add(line);
    }
  });
  LxTls? channel;
  try {
    links++;
    channel = await LxTls.connect(
      input: peer.stdout,
      send: (data) async {
        expect(data.isNotEmpty && data.length <= fragment, 'fragment');
        if (maxWrite < data.length) maxWrite = data.length;
        peer.stdin.add(data);
        await peer.stdin.flush();
      },
      fragment: fragment,
      identity: id,
      pinned: enroll ? null : (wrongPin ?? pin!),
      compare: enroll
          ? (board, client) async => (board == await first.future &&
              client == id.fingerprint &&
              accept)
          : null,
      timeout: const Duration(seconds: 5),
      context: id.context(pkcs12: pkcs12),
    );
    final client = await LxClient.open(channel);
    if (enroll) pin = client.device;
    expect(
        client.profile.name == name && client.profile.caps == caps, 'profile');
    await test(client);
  } finally {
    await channel?.close();
    try {
      await peer.stdin.close();
    } on IOException {/* peer refused */}
    final code =
        await peer.exitCode.timeout(const Duration(seconds: 3), onTimeout: () {
      peer.kill();
      return -1;
    });
    expect(code == 0, 'peer failed: ' + lines.join(', '));
    if (mode == 'refuse' || !accept || wrongPin != null) {
      expect(lines.any((l) => l.endsWith('calls 0')), 'media before approval');
    }
  }
}

Future<void> projectProbe(Directory project, Directory files) async {
  final settings = jsonDecode(
          await File.fromUri(project.uri.resolve('device.json')).readAsString())
      as Map;
  final label = settings['name'] as String;
  final sample =
      await File.fromUri(project.uri.resolve('sample.opus')).readAsBytes();
  final samples = validSamples(sample, 1);
  late LxFile item;
  await connect((c) async {
    item = (await c.list()).first;
    expect(item.size == sample.length && item.format == 1, 'project metadata');
    await rejects(c.startLive, LxStatus.unsupported);
  }, name: label, enroll: true, mode: 'open');
  final download = LxDownload(files, item);
  var stop = false;
  await connect((c) async {
    await rejects(() async {
      await download.receive(c,
          cancelled: () => stop,
          progress: (n, total) {
            stop = n * 2 >= total;
          },
          chunk: sample.length < 1024 ? (sample.length + 1) ~/ 2 : 512);
    }, LxStatus.cancelled);
  }, name: label);
  final at = await download.checkpoint();
  expect(at > 0 && at < sample.length, 'partial project file');
  await connect((c) async {
    final count = await download.receive(c);
    expect(count == samples, 'project sample count');
    final got = await download.file.readAsBytes();
    expect(got.length == sample.length, 'project length');
    for (var i = 0; i < got.length; i++) {
      expect(got[i] == sample[i], 'project bytes');
    }
    await c.revoke();
  }, name: label, fragment: 244);
  expect(
      !await File.fromUri(store.uri.resolve('test.grant')).exists(), 'revoke');
  print('ok  custom C provider ↔ Dart · $links TLS sessions · resume $at · '
      '$samples samples · revoke');
}

Future<void> main(List<String> args) async {
  final custom = args.length == 3 && args[1] == '--project';
  final python = args.length == 2 && args[1] == '--python';
  exe = File(custom || python ? args.first : args.single).absolute.path;
  final tmp = await Directory.systemTemp.createTemp('lx-interop-');
  store = await Directory.fromUri(tmp.uri.resolve('board/')).create();
  final files = Directory.fromUri(tmp.uri.resolve('stages/'));
  phone = LxIdentity.generate();
  final other = LxIdentity.generate();
  Future<void> unexpected(LxClient client) async =>
      throw StateError('unexpected access');
  try {
    if (custom) {
      await projectProbe(Directory(args[2]), files);
      return;
    }
    await rejects(() => connect(unexpected, enroll: true, mode: 'closed'));
    await rejects(() => connect(unexpected, enroll: true, mode: 'hidden'));
    await rejects(() => connect(unexpected, enroll: true, mode: 'refuse'));
    await rejects(
        () => connect(unexpected, enroll: true, mode: 'open', accept: false));
    expect(!File.fromUri(store.uri.resolve('test.grant')).existsSync(),
        'declined enrollment');
    late LxFile item;
    await connect((c) async {
      item = (await c.list()).single;
      expect(item.size == 20935 && item.title == 'Sample 01', 'file metadata');
      await rejects(c.startLive, LxStatus.unsupported);
    }, enroll: true, mode: 'open');
    expect(maxWrite == 20, 'minimum MTU');
    final rawGrant =
        await File.fromUri(store.uri.resolve('test.grant')).readAsBytes();
    expect(
        rawGrant.map((x) => x.toRadixString(16).padLeft(2, '0')).join() ==
            phone.fingerprint,
        'phone pin');
    phone = LxIdentity.restore(phone.secret);
    await rejects(() => connect(unexpected, as: other));
    await rejects(() => connect(unexpected, wrongPin: '0' * 64));
    await rejects(() => connect((c) async {
          await c.info(0);
          await c.read(item, 0);
        }, mode: 'expire'));
    print(
        'ok  mutual TLS, enrollment, both refusals, mismatches and expiration');
    if (python) {
      await connect((c) async {
        final status = await c.activity();
        expect(status.recording && status.frames == 1, 'physical capture');
        expect((await c.catalog()).recorder && (await c.state()).recording,
            'recorder report');
        expect((await c.describe()).controllers == 1, 'one owner');
        await c.startLive();
        final id = c.liveCapture!.toList();
        var n = 1;
        while (true) {
          final batch = await c.pull();
          expect(batch.first == n && batch.missing == 0, 'live sequence');
          n += batch.packets.length;
          if (batch.last) break;
        }
        await c.stopLive();
        await c.refresh();
        final file = (await c.list()).single;
        expect(
            n == 102 &&
                file.frames == n &&
                file.capture.join(',') == id.join(','),
            'original matches live');
        final transfer = LxDownload(files, file);
        expect(await transfer.receive(c) == n * 320, 'original length');
        await transfer.discard();
      }, mode: 'voice', caps: 7, fragment: 185);
      print('ok  live microphone adapter, late join, linked original');
      for (final mode in ['uno-wav', 'pi-wav']) {
        await connect((c) async {
          final wav = (await c.list()).single;
          expect(wav.format == 2 && wav.size == 96044, 'bench metadata');
          final transfer = LxDownload(files, wav);
          expect(await transfer.receive(c) == 48000, 'bench samples');
          final data = await transfer.file.readAsBytes();
          expect(data.length == 96044, 'bench WAV');
          await transfer.discard();
        }, mode: mode, fragment: 185);
        print('ok  $mode, 3 s, 48000 samples');
      }
      await connect((c) async {
        final state = await c.state();
        final model = await c.describe();
        final activity = await c.activity();
        final catalog = await c.catalog();
        expect(
            state.grants == 5 && model.controllers == 1 && model.updates == 0,
            'read-only descriptor');
        expect(
            !activity.recording && activity.available == 5 && !activity.trial,
            'read-only activity');
        expect(
            catalog.recorder &&
                catalog.newest == 1 &&
                catalog.count == 1 &&
                catalog.medium == c.profile.medium &&
                catalog.recordings == item.size,
            'recording volume');
        final original = (await c.list()).single;
        expect(
            original.title == 'badge_000000001.opus' &&
                original.key == item.key,
            'one synthetic original');
        await rejects(c.startLive, LxStatus.unsupported);
      }, caps: 5, fragment: 182);
      print(
          'ok  read-only recorder, catalog, exact original and no live access');
    }
    final download = LxDownload(files, item);
    for (final fraction in [10, 50, 90]) {
      int stop = 0;
      await connect((c) async {
        await rejects(() async {
          await download.receive(c,
              chunk: (item.size / 100).ceil(),
              progress: (n, total) {
                if (n * 100 >= fraction * total) stop = n;
              },
              cancelled: () => stop > 0);
        }, LxStatus.cancelled);
      }, fragment: 20);
      expect(
          stop > 0 && stop < item.size && await download.checkpoint() == stop,
          'durable prefix');
      await download.file
          .writeAsBytes([1, 2, 3], mode: FileMode.append, flush: true);
      int? first;
      await connect((c) async {
        final samples = await download.receive(c, progress: (n, t) {
          first ??= n;
        });
        expect(
            samples == 160000 && first == stop, 'exact resume, valid duration');
      },
          fragment: fraction == 10
              ? 182
              : fraction == 50
                  ? 244
                  : 512,
          pkcs12: fraction == 10);
      print('ok  interrupted at ' +
          stop.toString() +
          ' B, resumed, SHA-256, CRC and 160000 samples');
      if (fraction != 90) await download.discard();
    }
    final f = await download.file.open(mode: FileMode.append);
    await f.setPosition(0);
    await f.writeByte(0);
    await f.close();
    await rejects(() => connect((c) async {
          await download.receive(c);
        }));
    expect(!download.folder.existsSync(), 'corrupt staging discarded');
    await connect((c) async {
      expect(!c.profile.files && c.profile.count == 0,
          'no file on live-only profile');
      await rejects(c.list, LxStatus.unsupported);
      await rejects(c.startLive, LxStatus.denied);
    }, caps: 2, mode: 'deny-live');
    await connect((c) async {
      await c.startLive();
      int next = 0;
      while (true) {
        final b = await c.pull();
        expect(b.first == next && b.missing == 0, 'sequence');
        next += b.packets.length;
        if (b.last) break;
      }
      expect(next == 500, 'one ten-second live sample');
      await c.stopLive();
    }, caps: 2, fragment: 20);
    print('ok  corrupt copy discarded, live approval, 500 x 20 ms');
    await connect((c) async {
      await c.startLive();
      await c.stopLive();
      expect((await c.list()).single.key == item.key, 'reopen');
      await c.revoke();
    }, caps: 3, fragment: 244);
    await rejects(() => connect(unexpected));
    await connect((c) async {
      await c.revoke();
    }, mode: 'open', as: other, enroll: true, fragment: 1);
    print('ok  revoke, re-enroll, ' +
        links.toString() +
        ' links, fragments from 1 to 512 bytes');
    expect(encodeBody([2, 1, 0]).join(',') == '131,2,1,0', 'open bytes');
    for (final bytes in [
      [128, 0],
      [159, 255],
      [129, 24, 1],
      [129, 129, 129, 129, 1],
      [129, 67, 0],
      [129, 97, 255]
    ]) {
      await rejects(() async {
        decodeBody(Uint8List.fromList(bytes));
      });
    }
    print('ok  malformed frames rejected');
  } finally {
    await tmp.delete(recursive: true);
  }
}
