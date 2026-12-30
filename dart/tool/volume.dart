// SPDX-License-Identifier: Apache-2.0
// Local synthetic data only. A pipe replaces the protected control link.
import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:lx_device/lx_device.dart';
import 'package:lx_device/src/storage.dart' show bytesOf;

void check(bool condition) {
  if (!condition) throw StateError('Volume test failed');
}

class Reader {
  Reader(Stream<List<int>> input) : src = StreamIterator(input);
  final StreamIterator<List<int>> src;
  List<int> held = [];
  int at = 0;
  Future<Uint8List> read(int n, {bool exact = false}) async {
    final bytes = BytesBuilder(copy: false);
    while (bytes.length < n) {
      if (at >= held.length) {
        if (!await src.moveNext())
          throw const SocketException('Unexpected EOF');
        held = src.current;
        at = 0;
      }
      final end = (at + n - bytes.length).clamp(at, held.length);
      bytes.add(held.sublist(at, end));
      at = end;
      if (!exact && bytes.length > 0) break;
    }
    return bytes.takeBytes();
  }
}

class Volume implements LxChannel {
  Volume(this.server) : reader = Reader(server.stdout) {
    server.stderr.listen(stderr.add);
  }
  final Process server;
  final Reader reader;
  Duration? lastTimeout;
  int exchanges = 0;
  @override
  final String device = 'ab' * 32;
  @override
  Future<Uint8List> exchange(Uint8List body,
      {required Duration timeout}) async {
    exchanges++;
    lastTimeout = timeout;
    server.stdin.add([body.length >> 8, body.length & 255, ...body]);
    await server.stdin.flush();
    final h = await reader.read(2, exact: true).timeout(timeout);
    return reader.read(h[0] * 256 + h[1], exact: true).timeout(timeout);
  }

  @override
  Future<void> close() async {
    await server.stdin.close();
    await reader.src.cancel();
    check(await server.exitCode.timeout(const Duration(seconds: 5)) == 0);
  }
}

class LoopSocket implements LxStream {
  LoopSocket(this.socket) : reader = Reader(socket);
  final Socket socket;
  final Reader reader;
  Duration? lastTimeout;
  int exchanges = 0;
  @override
  Future<void> send(Uint8List data) async {
    socket.add(data);
    await socket.flush();
  }

  @override
  Future<Uint8List> read(int n) => reader.read(n);
  @override
  Future<void> close() async {
    socket.destroy();
    await reader.src.cancel();
  }
}

class Loop implements LxNetwork {
  bool declined = false;
  int entries = 0, exits = 0;
  @override
  Future<LxStream?> join(LxAccessPoint info) async {
    check(info.host == '127.0.0.1' && info.port >= 1024);
    entries++;
    if (declined) return null;
    return LoopSocket(
        await Socket.connect(InternetAddress.loopbackIPv4, info.port));
  }

  @override
  Future<void> leave() async {
    exits++;
  }
}

Uint8List u32(int n) =>
    (ByteData(4)..setUint32(0, n, Endian.little)).buffer.asUint8List();
Future<void> checkResultPages() async {
  final medium = List.filled(16, 1);
  final zero = List.filled(16, 0);
  final next = List.filled(16, 2);
  final bits = List.filled(1024, 0)..[1] = 4;
  const volume = '01010101010101010101010101010101';
  Future<LxResultHints?> walk(List<List<int>> replies,
      {bool paged = true, bool Function()? current}) async {
    var i = 0;
    return LxResultHints.lookup(volume,
        paged: paged,
        current: current,
        changed: () => throw const LxFailure(LxStatus.stale),
        ask: (request) async {
          final expected = paged
              ? [22, ...medium, ...(i == 0 ? zero : next)]
              : [21, ...medium];
          check(jsonEncode(request) == jsonEncode(expected));
          return Uint8List.fromList(replies[i++]);
        });
  }

  final more = [...medium, ...next];
  final done = [...medium, ...zero, ...bits];
  final full = (await walk([more, done]))!;
  check(full.mayIncludeNumber(10) && full.mayIncludeNumber(8202));
  check(!full.mayIncludeNumber(11) && full.mayIncludeNumber(0));
  check((await walk([
    [...medium, ...bits]
  ], paged: false))!
      .mayIncludeNumber(10));
  check(await walk([more, more]) == null);
  check(await walk([
        [...more, ...bits]
      ]) ==
      null);
  check(await walk([
        [...medium, ...zero]
      ]) ==
      null);
  check(await walk([more, done.sublist(0, 1055)]) == null);
  var checks = 0;
  check(await walk([more], current: () => ++checks <= 2) == null);
  try {
    await walk([
      more,
      [...next, ...zero, ...bits]
    ]);
    throw StateError('Changed medium was accepted');
  } on LxFailure catch (e) {
    check(e.status == LxStatus.stale);
  }
}

Future<void> main(List<String> args) async {
  await checkResultPages();
  check(LxBulk.deadlineSeconds(22 << 20) == 600);
  check(LxBulk.deadlineSeconds(0) == 600);
  check(LxBulk.deadlineSeconds(540 << 16) == 600);
  check(LxBulk.deadlineSeconds((540 << 16) + 1) == 601);
  check(LxBulk.deadlineSeconds(200 << 20) == 3260);
  check(LxBulk.deadlineSeconds(3539 << 16) == 3599);
  check(LxBulk.deadlineSeconds((3539 << 16) + 1) == 3600);
  check(LxBulk.deadlineSeconds(LxWire.maxInteger) == 3600);
  check(args.length == 3 && File('${args[2]}/.test-volume').existsSync());
  final channel = Volume(await Process.start(
      args[0], ['--synthetic', args[1], args[2], 'create']));
  final client = await LxClient.open(channel);
  final network = Loop();
  final bulk = LxBulk.loopback(network);

  // A list entry alone is not a selection. An unselected request must
  // not change the remote session, ask to join or deliver any bytes.
  Future<void> unselected(LxFile file) async {
    final before = channel.exchanges, joined = network.entries;
    for (final wifi in [false, true]) {
      try {
        if (wifi) {
          await bulk.receive(client, file, 0, (_) async => check(false));
        } else {
          await client.read(file, 0);
        }
        throw StateError('Unselected transfer was accepted');
      } on LxFailure catch (e) {
        check(e.status == LxStatus.stale);
      }
      check(channel.exchanges == before && network.entries == joined);
    }
  }

  try {
    final beforeOffer = client.directoryToken;
    final first = await client.info(0);
    try {
      await LxBulk(network).receive(client, first, 0, (_) async {});
      throw StateError('Local test address allowed in normal mode');
    } on FormatException {
      check(network.entries == 0);
    }
    // A declined or invalid network offer also releases the selection.
    check(!identical(beforeOffer, client.directoryToken));
    await unselected(first);
    await client.refresh();
    await client.info(0);
    await client.closeFile();
    await unselected(first);
    await client.info(0);
    await client.refresh();
    await unselected(first);
    await client.info(0);
    final token = client.directoryToken;
    final listed = (await client.list()).single;
    check(identical(token, client.directoryToken));
    await unselected(listed);
    await client.info(listed.index);
    await client.cancel();
    await unselected(listed);
    check(!identical(token, client.directoryToken));
    await client.refresh();
    check((await client.list()).single.key == listed.key);
    final download =
        LxDownload(Directory(args[2]), (await client.list()).single);
    network.declined = true;
    try {
      await download.receive(client, bulk: bulk);
      throw StateError('User refusal ignored');
    } on LxFailure catch (e) {
      check(e.status == LxStatus.cancelled);
    }
    check(network.entries == 1 && network.exits == 1);
    network.declined = false;
    await client.refresh();
    final samples = await download.receive(client, bulk: bulk);
    check(samples == 160000 && await download.checkpoint() == 20935);
    await download.discard();
    final copy = Uint8List.fromList(List.generate(3 << 20, (i) => i % 253));
    final id = Uint8List.fromList(List.generate(16, (i) => i + 1));
    final digest = sha256.convert(copy);
    final archive = LxFolderModule(client);
    await archive.exchange([
      97,
      ...id,
      ...u32(copy.length),
      ...u32(1764000000),
      ...digest.bytes,
      1,
      65
    ]);
    check(channel.lastTimeout == const Duration(minutes: 15));
    await bulk.sendCopy(client, id, digest.toString(), copy.length, 0,
        (at, n) async => Uint8List.sublistView(copy, at, at + n));
    await archive.exchange([99, ...id]);
    check(channel.lastTimeout == const Duration(minutes: 15));
    final sealed = (await LxCopies(client).list()).single;
    await LxCopies(client).commit(sealed.id, copy.length);
    check(channel.lastTimeout == const Duration(minutes: 15));
    final slice =
        await archive.exchange([0x65, ...id, ...u32(37), ...u32(8192)]);
    check(channel.lastTimeout == const Duration(seconds: 45));
    check(sha256.convert(slice) == sha256.convert(copy.sublist(37, 37 + 8192)));
    for (final opcode in [15, 0x66, 0x67, 0x89, 0x8b, 0xff]) {
      try {
        await archive.exchange([opcode, ...id]);
        throw StateError('untyped or short deletion accepted');
      } on LxFailure catch (e) {
        check(e.status == LxStatus.denied);
      }
    }
    final got = BytesBuilder(copy: false);
    await bulk.receiveCopy(client, id, digest.toString(), copy.length, 0,
        (data) async {
      got.add(data);
    });
    check(sha256.convert(got.takeBytes()) == digest);
    check(network.entries == 4 && network.exits == 4);
    await testAnalysis(client, (await client.list()).single);
    await testCopies(client, bulk, Directory(args[2]), digest.toString());
    stdout.writeln(
        'Dart SDK to C: destination checks, decline, original, copy upload, commit, download and release OK');
  } finally {
    await client.close();
  }
}

Future<void> testCopies(
    LxClient client, LxBulk bulk, Directory root, String initialHash) async {
  final api = LxCopies(client);
  final info = await api.info();
  check(info.kept == 1 && info.maxBytes == 200 << 20);
  final first = (await api.list()).single;
  check(
      first.hash == initialHash && first.size == 3 << 20 && first.label == 'A');
  final other = File.fromUri(root.uri.resolve('different.lxz'));
  await other.writeAsBytes(List.generate(27411, (i) => i % 211));
  final hash = (await sha256.bind(other.openRead()).single).toString();
  Future<void> conflict(Future<void> Function() attempt) async {
    try {
      await attempt();
      throw StateError('unconfirmed change');
    } on LxStorageError catch (e) {
      check(e.status == LxStatus.conflict);
    }
  }

  Future<void> send(
          {LxCopy? prior,
          bool Function()? cancel,
          LxProgress? progress,
          LxBulk? via}) =>
      api.sendFile(other,
          id: first.id,
          time: 1740000000,
          label: '새 기록 🎧',
          replacing: prior,
          cancelled: cancel,
          progress: progress,
          bulk: via);
  await conflict(() => send());
  var paused = false;
  try {
    await send(
        prior: first,
        cancel: () => paused,
        progress: (at, total) {
          if (at > 4000) paused = true;
        });
    throw StateError('ignored cancel');
  } on LxFailure catch (e) {
    check(e.status == LxStatus.cancelled);
  }
  final partial = (await api.list(pending: true)).single;
  check(partial.received == 4075 && partial.hash == hash);
  check((await api.list()).single.hash == initialHash);
  await conflict(() async {
    await api.begin(first.id, 'c' * 64, 27411, 1740000000, 'other',
        replacing: first);
  });
  try {
    await api.write(first.id, 4075, Uint8List.fromList([7]));
    throw StateError('write continued after a conflicting BEGIN');
  } on LxFailure catch (e) {
    check(e.status == LxStatus.conflict);
  }
  check((await api.begin(first.id, hash, 27411, 1740000000, '새 기록 🎧',
              replacing: first))
          .at ==
      4075);
  await api.write(first.id, 4075,
      Uint8List.sublistView(await other.readAsBytes(), 4075, 4090));
  await conflict(() => api.discard(partial));
  final updated = (await api.list(pending: true)).single;
  check(updated.received == 4090);
  await send(prior: first, via: bulk);
  await conflict(() => api.delete(first));
  final done = (await api.list()).single;
  check(done.hash == hash &&
      !done.pending &&
      (await api.list(pending: true)).isEmpty);
  check(done.label == '새 기록 🎧');
  final scratch = Directory.fromUri(root.uri.resolve('cache/'));
  var stopped = false;
  try {
    await api.receiveFile(done, scratch,
        progress: (n, total) {
          if (n > 0) stopped = true;
        },
        cancelled: () => stopped);
    throw StateError('cancelled file exposed');
  } on LxFailure catch (e) {
    check(e.status == LxStatus.cancelled);
  }
  final file = await api.receiveFile(done, scratch, bulk: bulk);
  check((await sha256.bind(file.openRead()).single).toString() == hash);
  await file.writeAsBytes([1, 2, 3]);
  try {
    await api.receiveFile(done, scratch);
    throw StateError('corrupt cached prefix');
  } on LxFailure catch (e) {
    check(e.status == LxStatus.integrity && !await file.exists());
  }
  final correct = await api.receiveFile(done, scratch);
  check((await sha256.bind(correct.openRead()).single).toString() == hash);
  await api.delete(done);
  check((await api.list()).isEmpty);
  stdout.writeln(
      'Typed copies: replace guards, partial and complete separation, rejoin, wrong prefix, removal OK');
}

Future<void> testAnalysis(LxClient client, LxFile file) async {
  final api = LxAnalysis(client);
  final info = await api.info();
  check(info.maxBundle == 8 << 20 &&
      info.maxRequest == 4096 &&
      (info.capabilities & 55) == 55);
  final first = await api.head(file);
  check(!first.exists && first.describes(file));
  check((info.capabilities & LxResultHints.capability) != 0);
  check(LxFolderModule.permission([21, ...List.filled(16, 0)]) ==
      (LxWire.capRecordRead | LxWire.capAnalysisRead));
  check(LxFolderModule.permission([21]) == 0);
  check((info.capabilities & LxResultHints.pageCapability) != 0);
  check(LxFolderModule.permission([22, ...List.filled(32, 0)]) ==
      (LxWire.capRecordRead | LxWire.capAnalysisRead));
  check(LxFolderModule.permission([22, ...List.filled(31, 0)]) == 0);
  check(!(await api.resultHints())!.mayInclude(file));
  final page = Uint8List.fromList(List.generate(3800, (i) => i % 251));
  if (info.capabilities & 8 != 0) {
    final proof = await api.captureProof(first);
    check(proof.length == 180 && proof[5] == 1 && proof[6] == 0);
  }
  check((await api.historyPage(first, 0)).isEmpty);
  await api.historyPage(first, 0, append: page);
  await api.historyPage(first, 0, append: page);
  check(base64Encode(await api.historyPage(first, 0)) == base64Encode(page));
  check((await api.historyPage(first, 1)).isEmpty);
  for (final index in [0, 2]) {
    try {
      await api.historyPage(first, index, append: Uint8List(1));
      throw StateError('Changed or noncontiguous page accepted');
    } on LxStorageError catch (e) {
      check(e.code == 9);
    }
  }
  final source = await api.source(file);
  check(source != null && source.frames == 500 && source.whole);
  check((await api.documents(file)).isEmpty);
  final lease = await api.lease(first, LxLeaseAction.claim,
      owner: '3' * 32, fingerprint: '5' * 64);
  check(lease.owner == '3' * 32 && lease.remainingMs > 0);
  check(
      (await api.lease(first, LxLeaseAction.inspect)).fingerprint == '5' * 64);
  check((await api.lease(first, LxLeaseAction.release, owner: '3' * 32))
          .remainingMs ==
      0);
  final firstBytes = Uint8List.fromList(List.generate(81234, (i) => i % 239));
  final tx = 'a' * 32;
  bool stop = false;
  try {
    await api.save(first, firstBytes, tx,
        cancelled: () => stop,
        progress: (n, _) {
          if (n >= 33489) stop = true;
        });
    throw StateError('analysis did not stop');
  } on LxFailure catch (e) {
    check(e.status == LxStatus.cancelled);
  }
  final at = await api.checkpoint(tx);
  check(
      at >= 33489 && at < firstBytes.length && !(await api.head(file)).exists);
  final one = await api.save(first, firstBytes, tx);
  check(one.exists && one.revision == 1 && one.commit == tx);
  check((await api.resultHints())!.mayInclude(file));
  final name = Uint8List(40)..setAll(0, file.title.codeUnits);
  final block = await LxFolderModule(client).exchange([
    7,
    ...name,
    ...bytesOf(one.id, 16),
    ...bytesOf(tx, 16),
    ...u32(370),
    ...u32(32768)
  ]);
  check(sha256.convert(block) ==
      sha256.convert(firstBytes.sublist(370, 370 + 32768)));
  check((await api.save(first, firstBytes, tx)).sameVersion(one));
  check(sha256.convert(await api.read(one)) == sha256.convert(firstBytes));
  final secondBytes = Uint8List.fromList([1, 2, 3, 4, 5]);
  final two = await api.save(one, secondBytes, 'b' * 32);
  check((await api.previous(two)).sameVersion(one));
  check((await api.references(two)).isEmpty);
  try {
    await api.save(one, secondBytes, 'c' * 32);
    throw StateError('stale result committed');
  } on LxFailure catch (e) {
    check(e.status == LxStatus.conflict);
  }
  for (int i = 1; i < 32; i++) {
    final doc = i.toRadixString(16).padLeft(32, '0');
    final base = await api.head(file, document: doc);
    final changed =
        await api.save(base, Uint8List.fromList([i]), '0a' + doc.substring(2));
    check(changed.document == doc);
  }
  final results = await api.documents(file);
  check(results.length == 32 && results.any((h) => h.sameVersion(two)));
  // Related includes the recording's own documents as well as any
  // derived document anchored to a different recording.
  final related = await api.documents(file, related: true);
  check(
      related.length == 32 && results.every((h) => related.any(h.sameVersion)));
  stdout.writeln(
      'Typed results: lease, cancelled upload, checkpoint, retries, history and 32 documents OK');
}
