// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:math';
import 'dart:typed_data';
import 'package:crypto/crypto.dart';
import 'client.dart';
import 'download.dart' show LxProgress;
import 'profile.dart';
import 'storage.dart';

/// Metadata of one immutable result. Revision zero means no edition yet.
final class LxHead {
  const LxHead._(
      this.device,
      this.medium,
      this.file,
      this.id,
      this.audioBytes,
      this.audioHash,
      this.document,
      this.commit,
      this.revision,
      this.size,
      this.hash);
  static const primary = '00000000000000000000000000000000';
  final String device, medium, file, id, audioHash, document, commit, hash;
  final int audioBytes, revision, size;
  bool get exists => revision != 0;
  bool sameSource(LxHead b) =>
      device == b.device &&
      medium == b.medium &&
      id == b.id &&
      file == b.file &&
      audioBytes == b.audioBytes &&
      audioHash == b.audioHash;
  bool sameVersion(LxHead b) =>
      sameSource(b) &&
      document == b.document &&
      commit == b.commit &&
      revision == b.revision &&
      size == b.size &&
      hash == b.hash;
  bool describes(LxFile b) =>
      device == b.device &&
      medium == b.medium &&
      id == hexOf(b.id) &&
      b.track == 0 &&
      file == b.title &&
      audioBytes == b.size &&
      audioHash == b.hash;
}

typedef LxSource = ({
  String capture,
  int first,
  int until,
  int frames,
  bool whole
});
typedef LxAnalysisInfo = ({int maxBundle, int maxRequest, int capabilities});
typedef LxLease = ({String owner, String fingerprint, int remainingMs});

enum LxLeaseAction { inspect, claim, release }

/// Discovery hints for one listing. Two numbers 8192 apart share a bit.
/// An enabled bit tells the reader to fetch the real head and documents.
/// Never authorize a write, deletion, or an identity match from these bits.
final class LxResultHints {
  LxResultHints._(this.medium, this._bits);
  final String medium;
  final Uint8List _bits;
  static const capability = 64;
  static const pageCapability = 128;

  /// A nonzero continuation never contains negative evidence. Discard the
  /// entire lookup on cancellation or malformed replies. A changed medium
  /// must stop the caller's inventory, not trigger fallback on a new card.
  static Future<LxResultHints?> lookup(String volume,
      {required bool paged,
      required Future<Uint8List> Function(List<int> request) ask,
      required Never Function() changed,
      bool Function()? current}) async {
    final medium = bytesOf(volume, 16);
    final seen = <String>{};
    var token = Uint8List(16);
    for (var page = 0; page < 2048; page++) {
      if (current?.call() == false) return null;
      final data =
          await ask(paged ? [22, ...medium, ...token] : [21, ...medium]);
      if (current?.call() == false) return null;
      if (data.length < 16) return null;
      if (hexOf(data.take(16)) != volume) changed();
      if (!paged) return decode(volume, data);
      if (data.length != 32 && data.length != 1056) return null;
      token = data.sublist(16, 32);
      if (token.every((b) => b == 0)) {
        return data.length == 1056
            ? LxResultHints._(volume, data.sublist(32))
            : null;
      }
      if (data.length != 32 || !seen.add(hexOf(token))) return null;
    }
    return null;
  }

  static LxResultHints? decode(String volume, Uint8List data) {
    if (data.length != 1040 || hexOf(data.take(16)) != volume) return null;
    return LxResultHints._(volume, data.sublist(16));
  }

  bool mayIncludeNumber(int number) =>
      number <= 0 || (_bits[(number >> 3) & 1023] & (1 << (number & 7))) != 0;

  bool mayInclude(LxFile file) {
    if (file.medium != medium || file.track != 0) return true;
    final match = RegExp(r'badge_([0-9]{6,9})\.opus$').firstMatch(file.title);
    return match == null || mayIncludeNumber(int.parse(match[1]!));
  }
}

/// Results are separate from original recordings and opaque phone archives.
/// The application supplies the result bundle and validates its inner schema.
final class LxAnalysis {
  LxAnalysis(this.client)
      : device = client.device,
        medium = client.profile.medium;
  final LxClient client;
  final String device, medium;
  static const maxBundle = 8 * 1024 * 1024;
  int? _capabilities;

  Future<Uint8List> _call(List<int> command,
      {bool write = false,
      int max = storagePayload,
      bool pages = false,
      int seconds = 45}) {
    sameVolume(client, device, medium);
    return storageCall(client, LxWire.opAnalysis,
        write ? LxWire.capAnalysisWrite : LxWire.capAnalysisRead, command,
        maxLength: max, pages: pages, seconds: seconds);
  }

  static Uint8List _name(String file) {
    if (file.isEmpty ||
        file.length >= 40 ||
        file.contains('..') ||
        !RegExp(r'^[A-Za-z0-9_~.-]+$').hasMatch(file)) badData();
    return Uint8List(40)..setAll(0, ascii.encode(file));
  }

  static String _parseName(Uint8List p, int at) {
    final raw = Uint8List.sublistView(p, at, at + 40);
    final end = raw.indexOf(0);
    requireData(end > 0 && raw.skip(end).every((v) => v == 0));
    final name = ascii.decode(raw.sublist(0, end));
    _name(name);
    return name;
  }

  void _guard(LxHead h) {
    sameVolume(client, h.device, h.medium);
    if (h.device != device || h.medium != medium)
      throw const LxFailure(LxStatus.stale);
  }

  void _original(LxFile item) {
    sameVolume(client, item.device, item.medium);
    if (item.track != 0) throw const LxFailure(LxStatus.unsupported);
  }

  LxHead _parse(String name, String doc, Uint8List p) {
    requireData(p.length == 124);
    String h(int a, int b) => hexOf(p.getRange(a, b));
    final value = LxHead._(device, h(0, 16), name, h(16, 32), read32(p, 32),
        h(36, 68), doc, h(68, 84), read32(p, 84), read32(p, 88), h(92, 124));
    _guard(value);
    requireData(value.audioBytes > 0 &&
        value.audioHash != '0' * 64 &&
        value.id != '0' * 32 &&
        value.size <= maxBundle);
    requireData(value.exists
        ? value.size > 0 && value.hash != '0' * 64 && value.commit != '0' * 32
        : value.size == 0 &&
            value.hash == '0' * 64 &&
            value.commit == '0' * 32);
    return value;
  }

  Future<LxAnalysisInfo> info() async {
    final p = await _call([1]);
    requireData(p.length == 28 && read32(p, 16) > 0 && read32(p, 20) >= 256);
    sameVolume(client, device, hexOf(p.getRange(0, 16)));
    _capabilities = read32(p, 24);
    return (
      maxBundle: read32(p, 16),
      maxRequest: read32(p, 20),
      capabilities: read32(p, 24)
    );
  }

  /// If the module cannot finish the scan, use ordinary discovery.
  /// Stop between requests when the recorder becomes busy.
  Future<LxResultHints?> resultHints({bool Function()? current}) async {
    sameVolume(client, device, medium);
    final caps = _capabilities ?? (await info()).capabilities;
    if ((caps & LxResultHints.capability) == 0) return null;
    final folder = LxFolderModule(client);
    try {
      return await LxResultHints.lookup(medium,
          paged: (caps & LxResultHints.pageCapability) != 0,
          ask: folder.exchange,
          current: () {
            sameVolume(client, device, medium);
            return current?.call() ?? true;
          },
          changed: () => throw const LxFailure(LxStatus.stale));
    } on LxStorageError catch (e) {
      if (const {3, 6, 7, 9, 10, 11}.contains(e.code)) return null;
      rethrow;
    }
  }

  Future<LxHead> _head(String name, String doc) async => _parse(name, doc,
      await _call([2, ..._name(name), ...bytesOf(doc, 16, zero: true)]));
  Future<LxHead> head(LxFile item, {String document = LxHead.primary}) async {
    _original(item);
    final h = await _head(item.title, document);
    if (!h.describes(item)) throw const LxFailure(LxStatus.stale);
    return h;
  }

  Future<LxSource?> source(LxFile item) async {
    _original(item);
    try {
      final p = await _call([10, ..._name(item.title)]);
      requireData(p.length == 32);
      final capture = hexOf(p.getRange(0, 16)),
          first = read32(p, 16),
          until = read32(p, 20),
          frames = read32(p, 24);
      requireData(until >= first && read32(p, 28) <= 1 && capture != '0' * 32);
      if (capture != hexOf(item.capture) || item.frames != frames)
        throw const LxFailure(LxStatus.stale);
      return (
        capture: capture,
        first: first,
        until: until,
        frames: frames,
        whole: read32(p, 28) == 1
      );
    } on LxStorageError catch (e) {
      if (e.code == 3) return null;
      rethrow;
    }
  }

  Future<List<LxHead>> documents(LxFile item, {bool related = false}) async {
    _original(item);
    final width = related ? 180 : 140, limit = related ? 64 : 32;
    final bytes = await _call([related ? 11 : 9, ..._name(item.title)],
        max: width * limit, pages: true);
    requireData(bytes.length % width == 0);
    final keys = <String>{};
    final results = <LxHead>[];
    for (int i = 0; i < bytes.length; i += width) {
      final name = related ? _parseName(bytes, i) : item.title,
          start = i + width - 140;
      final h = _parse(name, hexOf(bytes.getRange(start, start + 16)),
          Uint8List.sublistView(bytes, start + 16, i + width));
      if (!related && !h.describes(item)) throw const LxFailure(LxStatus.stale);
      requireData(h.exists && keys.add(h.id + h.document));
      results.add(h);
    }
    return List.unmodifiable(results);
  }

  Future<List<LxHead>> references(LxHead h) async {
    _guard(h);
    if (!h.exists) throw const LxStorageError(3);
    final p = await _call([
      12,
      ..._name(h.file),
      ...bytesOf(h.document, 16, zero: true),
      ...bytesOf(h.commit, 16)
    ]);
    final count = read32(p);
    requireData(count <= 8 && p.length == 4 + 92 * count);
    final out = <LxHead>[];
    for (int i = 4; i < p.length; i += 92) {
      final row = LxHead._(
          device,
          medium,
          _parseName(p, i),
          hexOf(p.getRange(i + 40, i + 56)),
          read32(p, i + 56),
          hexOf(p.getRange(i + 60, i + 92)),
          LxHead.primary,
          LxHead.primary,
          0,
          0,
          '0' * 64);
      requireData(row.audioBytes > 0 &&
          row.audioHash != '0' * 64 &&
          row.id != '0' * 32);
      out.add(row);
    }
    return List.unmodifiable(out);
  }

  Future<LxLease> lease(LxHead h, LxLeaseAction action,
      {String? owner, String? fingerprint}) async {
    _guard(h);
    final inspect = action == LxLeaseAction.inspect;
    final p = await _call([
      13,
      action.index,
      ..._name(h.file),
      ...bytesOf(h.medium, 16),
      ...bytesOf(h.id, 16),
      ...bytesOf(owner ?? '0' * 32, 16, zero: inspect),
      ...bytesOf(fingerprint ?? '0' * 64, 32,
          zero: action != LxLeaseAction.claim)
    ], write: !inspect);
    requireData(p.length == 52 && read32(p, 48) <= 600000);
    return (
      owner: hexOf(p.getRange(0, 16)),
      fingerprint: hexOf(p.getRange(16, 48)),
      remainingMs: read32(p, 48)
    );
  }

  /// Optional LXCP envelope. Empty if not present. Check INFO bit 8.
  /// Binding is checked here. Verify the signature with an independent key.
  Future<Uint8List> captureProof(LxHead h) async {
    _guard(h);
    final source = [
      ...bytesOf(h.medium, 16),
      ...bytesOf(h.id, 16),
      ...le32(h.audioBytes),
      ...bytesOf(h.audioHash, 32)
    ];
    final reply = await _call([18, ..._name(h.file), ...source], max: 180);
    if (reply.isEmpty) return reply;
    requireData(reply.length == 180 &&
        hexOf(reply.take(5)) == '4c58435001' &&
        hexOf(reply.getRange(8, 76)) == hexOf(source));
    final clock = reply[5], algorithm = reply[6], seconds = read32(reply, 76);
    bool zero(int a, int b) => reply.getRange(a, b).every((v) => v == 0);
    requireData(reply[7] == 0 &&
        clock <= 2 &&
        algorithm <= 1 &&
        read32(reply, 80) == 0 &&
        (clock == 1
            ? seconds >= 946684800 && seconds < 4102444800
            : seconds == 0) &&
        (algorithm == 0
            ? clock != 0 && zero(84, 180)
            : !zero(84, 116) && !zero(116, 148) && !zero(148, 180)));
    return reply;
  }

  /// Read one immutable activity page (empty at the end) or append at
  /// the first free index. Check info capabilities 2 and 4 respectively.
  Future<Uint8List> historyPage(LxHead h, int index,
      {Uint8List? append}) async {
    _guard(h);
    requireData(index >= 0 &&
        index <= 8192 &&
        (append == null ||
            index < 8192 && append.isNotEmpty && append.length <= 3800));
    final reply = await _call([
      append == null ? 16 : 17,
      ..._name(h.file),
      ...bytesOf(h.medium, 16),
      ...bytesOf(h.id, 16),
      ...le32(h.audioBytes),
      ...bytesOf(h.audioHash, 32),
      ...bytesOf(h.document, 16, zero: true),
      ...le32(index),
      ...?append,
    ], write: append != null, max: 3800);
    requireData(append == null || reply.isEmpty);
    return reply;
  }

  Future<LxHead> previous(LxHead h) async {
    _guard(h);
    if (!h.exists) throw const LxStorageError(3);
    final old = _parse(
        h.file,
        h.document,
        await _call([
          14,
          ..._name(h.file),
          ...bytesOf(h.document, 16, zero: true),
          ...bytesOf(h.commit, 16),
          ...le32(h.revision)
        ]));
    if (!old.sameSource(h) || !old.exists || old.revision >= h.revision)
      throw const LxFailure(LxStatus.stale);
    return old;
  }

  static void _check(bool Function()? cancelled) {
    if (cancelled?.call() == true) throw const LxFailure(LxStatus.cancelled);
  }

  Future<Uint8List> read(LxHead h,
      {LxProgress? progress, bool Function()? cancelled}) async {
    _guard(h);
    if (!h.exists) throw const LxStorageError(3);
    final out = BytesBuilder(copy: false);
    while (out.length < h.size) {
      _check(cancelled);
      final n = min(storagePayload, h.size - out.length);
      final piece = await _call([
        7,
        ..._name(h.file),
        ...bytesOf(h.id, 16),
        ...bytesOf(h.commit, 16),
        ...le32(out.length),
        ...le32(n)
      ]);
      requireData(piece.length == n);
      out.add(piece);
      progress?.call(out.length, h.size);
    }
    _check(cancelled);
    final data = out.takeBytes();
    if (sha256.convert(data).toString() != h.hash)
      throw const LxFailure(LxStatus.integrity);
    return data;
  }

  Future<int> checkpoint(String transaction) async {
    final p = await _call([5, ...bytesOf(transaction, 16)], write: true);
    requireData(
        p.length == 8 && read32(p) == read32(p, 4) && read32(p) <= maxBundle);
    return read32(p);
  }

  Future<void> pause() async {
    requireData((await _call([8], write: true)).isEmpty);
  }

  /// Keep the same transaction and bytes for a retry. The presented version
  /// must still be current at BEGIN and again at COMMIT.
  Future<LxHead> save(LxHead base, Uint8List bytes, String transaction,
      {List<LxHead> sources = const [],
      LxProgress? progress,
      Future<void> Function()? beforeCommit,
      bool Function()? cancelled}) async {
    _guard(base);
    _check(cancelled);
    requireRange(
        bytes.isNotEmpty && bytes.length <= maxBundle && sources.length <= 8);
    for (final s in sources) {
      _guard(s);
    }
    final tx = bytesOf(transaction, 16), hash = sha256.convert(bytes);
    final current = await _head(base.file, base.document);
    if (!base.sameSource(current)) throw const LxFailure(LxStatus.stale);
    if (current.commit == transaction) {
      if (current.hash == hash.toString() && current.size == bytes.length) {
        await beforeCommit?.call();
        progress?.call(bytes.length, bytes.length);
        return current;
      }
      throw const LxFailure(LxStatus.conflict);
    }
    if (!current.sameVersion(base)) throw const LxFailure(LxStatus.conflict);
    _check(cancelled);
    final p = await _call([
      3,
      ..._name(base.file),
      ...bytesOf(medium, 16),
      ...bytesOf(base.id, 16),
      ...bytesOf(base.commit, 16, zero: true),
      ...tx,
      ...le32(bytes.length),
      ...hash.bytes,
      ...bytesOf(base.document, 16, zero: true),
      sources.length,
      for (final s in sources) ...[
        ..._name(s.file),
        ...bytesOf(s.id, 16),
        ...le32(s.audioBytes),
        ...bytesOf(s.audioHash, 32)
      ]
    ], write: true);
    int at = read32(p);
    requireData(p.length == 8 && at <= bytes.length && read32(p, 4) <= at);
    try {
      progress?.call(at, bytes.length);
      while (at < bytes.length) {
        _check(cancelled);
        final end = min(at + LxWire.maxRead - 21, bytes.length);
        final ack = await _call(
            [4, ...tx, ...le32(at), ...bytes.getRange(at, end)],
            write: true);
        requireData(
            ack.length == 8 && read32(ack) == end && read32(ack, 4) <= end);
        at = end;
        progress?.call(at, bytes.length);
      }
      _check(cancelled);
      await beforeCommit?.call();
      _check(cancelled);
      final saved = _parse(base.file, base.document,
          await _call([6, ...tx], write: true, seconds: 180));
      if (!saved.sameSource(base) ||
          saved.commit != transaction ||
          saved.hash != hash.toString() ||
          saved.size != bytes.length ||
          saved.revision != base.revision + 1)
        throw const LxFailure(LxStatus.integrity);
      return saved;
    } catch (_) {
      try {
        await pause();
      } catch (_) {}
      rethrow;
    }
  }
}
