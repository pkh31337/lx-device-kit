// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:io';
import 'dart:math';
import 'dart:typed_data';
import 'package:crypto/crypto.dart';
import 'bulk.dart';
import 'client.dart';
import 'download.dart' show LxProgress;
import 'profile.dart';
import 'storage.dart';

/// Only entries returned by the selected peer may be removed. An unfinished
/// copy is a different object, guarded by its digest AND checkpoint.
final class LxCopy {
  const LxCopy._(this.device, this.medium, this.id, this.hash, this.size,
      this.time, this.label, this.received);
  final String device, medium, id, hash, label;
  final int size, time;
  final int? received;
  bool get pending => received != null;
  String get key => hexOf(
      sha256.convert(utf8.encode('$device/$medium/$id/$hash/$size')).bytes);
}

typedef LxCopyInfo = ({int maxBytes, int kept, int roomKb});
typedef LxCopyPage = ({int total, int? next, List<LxCopy> entries});
typedef LxCopyPosition = ({int at, bool kept});

/// The copy namespace is separate from recorded originals. Bind this handle
/// to the peer and card visible at creation. Do not reuse across card swaps.
final class LxCopies {
  LxCopies(this.client)
      : device = client.device,
        medium = client.profile.medium;
  final LxClient client;
  final String device, medium;
  static const writeLimit = LxWire.maxRead - 21;

  Future<Uint8List> _call(int permission, List<int> data) {
    sameVolume(client, device, medium);
    return storageCall(client, LxWire.opCopy, permission, data);
  }

  void _check(LxCopy item, bool pending) {
    sameVolume(client, item.device, item.medium);
    if (item.pending != pending) throw const LxFailure(LxStatus.stale);
  }

  Future<LxCopyInfo> info() async {
    final p = await _call(LxWire.capCopyRead, [96]);
    requireData(p.length == 11 && p[0] == 1 && read32(p, 1) > 0);
    return (maxBytes: read32(p, 1), kept: read16(p, 5), roomKb: read32(p, 7));
  }

  Future<LxCopyPage> page({bool pending = false, int from = 0}) async {
    requireRange(from >= 0 && from < 65535);
    final p = await _call(
        LxWire.capCopyRead, [100, from & 255, from >> 8, pending ? 2 : 1]);
    final total = read16(p, 0), next = read16(p, 2);
    final entries = <LxCopy>[];
    int at = 4;
    while (at < p.length) {
      requireData(at + 25 <= p.length);
      final end = at + 25 + p[at + 24], after = end + (pending ? 36 : 32);
      requireData(p[at + 24] <= 160 && after <= p.length);
      final id = hexOf(p.getRange(at, at + 16)),
          hash = hexOf(p.getRange(end, end + 32));
      final size = read32(p, at + 16),
          time = read32(p, at + 20),
          received = pending ? read32(p, end + 32) : null;
      requireData(size > 0 &&
          id != '0' * 32 &&
          hash != '0' * 64 &&
          (received == null || received <= size));
      final label = utf8.decode(Uint8List.sublistView(p, at + 25, end));
      entries
          .add(LxCopy._(device, medium, id, hash, size, time, label, received));
      at = after;
    }
    requireData(total < 65535 &&
        (next == 65535
            ? from + entries.length == total
            : entries.isNotEmpty &&
                next == from + entries.length &&
                next < total));
    return (
      total: total,
      next: next == 65535 ? null : next,
      entries: List<LxCopy>.unmodifiable(entries)
    );
  }

  Future<List<LxCopy>> list({bool pending = false}) async {
    final entries = <LxCopy>[];
    final seen = <String>{};
    int? total;
    while (true) {
      final p = await page(pending: pending, from: entries.length);
      total ??= p.total;
      if (total != p.total || !p.entries.every((e) => seen.add(e.id)))
        throw const LxFailure(LxStatus.stale);
      entries.addAll(p.entries);
      if (p.next == null) return List.unmodifiable(entries);
    }
  }

  Future<LxCopyPosition> begin(
      String id, String hash, int size, int time, String label,
      {LxCopy? replacing}) async {
    final text = utf8.encode(label);
    requireRange(size > 0 && text.length <= 160 && !label.contains('\u0000'));
    if (replacing != null) {
      _check(replacing, false);
      if (id != replacing.id) throw const LxFailure(LxStatus.stale);
    }
    final p = await _call(LxWire.capCopyWrite, [
      97,
      ...bytesOf(id, 16),
      ...le32(size),
      ...le32(time),
      ...bytesOf(hash, 32),
      text.length,
      ...text,
      if (replacing != null) ...bytesOf(replacing.hash, 32)
    ]);
    final at = read32(p);
    requireData(p.length == 9 &&
        read32(p, 4) == size &&
        at <= size &&
        p[8] <= 1 &&
        (p[8] == 0 || at == size));
    return (at: at, kept: p[8] == 1);
  }

  Future<void> write(String id, int offset, Uint8List data) async {
    requireRange(data.isNotEmpty &&
        data.length <= writeLimit &&
        offset + data.length <= 0xffffffff);
    final p = await _call(LxWire.capCopyWrite,
        [98, ...bytesOf(id, 16), ...le32(offset), ...data]);
    requireData(p.length == 4);
    if (read32(p) != offset + data.length)
      throw const LxFailure(LxStatus.conflict);
  }

  Future<void> commit(String id, int size) async {
    requireRange(size > 0 && size <= 0xffffffff);
    final p = await _call(LxWire.capCopyWrite, [99, ...bytesOf(id, 16)]);
    requireData(p.length == 4 && read32(p) == size);
  }

  Future<void> delete(LxCopy sealed) async {
    _check(sealed, false);
    requireData((await _call(LxWire.capCopyDelete,
            [102, ...bytesOf(sealed.id, 16), ...bytesOf(sealed.hash, 32)]))
        .isEmpty);
  }

  Future<void> discard(LxCopy partial) async {
    _check(partial, true);
    requireData((await _call(LxWire.capCopyDelete, [
      103,
      ...bytesOf(partial.id, 16),
      ...bytesOf(partial.hash, 32),
      ...le32(partial.received!)
    ]))
        .isEmpty);
  }

  Future<Uint8List> read(LxCopy item, int at,
      {int most = storagePayload}) async {
    _check(item, false);
    requireRange(
        at >= 0 && at < item.size && most > 0 && most <= storagePayload);
    final n = min(most, item.size - at);
    final p = await _call(LxWire.capCopyRead,
        [101, ...bytesOf(item.id, 16), ...le32(at), ...le32(n)]);
    requireData(p.length == n);
    return p;
  }

  static void _stop(bool Function()? cancelled) {
    if (cancelled?.call() == true) throw const LxFailure(LxStatus.cancelled);
  }

  /// The file is read in bounded chunks. Only a successful commit or a
  /// checked duplicate counts as stored. Retry with identical archive bytes.
  Future<void> sendFile(File file,
      {required String id,
      required int time,
      required String label,
      LxCopy? replacing,
      LxBulk? bulk,
      LxProgress? progress,
      bool Function()? cancelled}) async {
    _stop(cancelled);
    final size = await file.length();
    requireRange(size > 0 && size <= 0xffffffff);
    final hash = (await sha256
            .bind(file.openRead().map((b) {
              _stop(cancelled);
              return b;
            }))
            .single)
        .toString();
    _stop(cancelled);
    final input = await file.open();
    try {
      await send(id, hash, size, time, label, (pos, n) async {
        await input.setPosition(pos);
        return input.read(n);
      },
          replacing: replacing,
          bulk: bulk,
          progress: progress,
          cancelled: cancelled);
    } finally {
      await input.close();
    }
  }

  /// Send a stable archive from a seekable source. Its reader must provide
  /// exactly the requested number of bytes. [beforeCommit] can reject a local
  /// revision change before the device seals a new copy.
  Future<void> send(String id, String hash, int size, int time, String label,
      LxReadBytes read,
      {LxCopy? replacing,
      LxBulk? bulk,
      LxProgress? progress,
      Future<void> Function()? beforeCommit,
      bool Function()? cancelled}) async {
    _stop(cancelled);
    final state =
        await begin(id, hash, size, time, label, replacing: replacing);
    int at = state.at;
    _stop(cancelled);
    if (state.kept) {
      await beforeCommit?.call();
      progress?.call(size, size);
      return;
    }
    progress?.call(at, size);
    Future<Uint8List> chunk(int pos, int n) async {
      _stop(cancelled);
      requireData(pos == at && n > 0 && pos + n <= size);
      final bytes = await read(pos, n);
      requireData(bytes.length == n);
      _stop(cancelled);
      at += n;
      return bytes;
    }

    if (bulk != null && at < size) {
      await bulk.sendCopy(client, bytesOf(id, 16), hash, size, at, chunk,
          cancelled: cancelled, progress: (n) => progress?.call(n, size));
    } else {
      while (at < size) {
        final pos = at;
        final data = await chunk(pos, min(writeLimit, size - pos));
        await write(id, pos, data);
        progress?.call(at, size);
      }
    }
    requireData(at == size);
    _stop(cancelled);
    await beforeCommit?.call();
    _stop(cancelled);
    await commit(id, size);
  }

  /// This path is private scratch space. Import only the file returned on
  /// success. A failed integrity check removes the untrusted partial file.
  Future<File> receiveFile(LxCopy item, Directory scratch,
      {LxBulk? bulk, LxProgress? progress, bool Function()? cancelled}) async {
    _check(item, false);
    sameVolume(client, device, medium);
    _stop(cancelled);
    await scratch.create(recursive: true);
    final file = File.fromUri(scratch.uri.resolve(item.key + '.part'));
    int at = await file.exists() ? await file.length() : 0;
    if (at > item.size) {
      await file.delete();
      at = 0;
    }
    final f = await file.open(mode: FileMode.append);
    try {
      await f.setPosition(at);
      progress?.call(at, item.size);
      Future<void> append(Uint8List p) async {
        _stop(cancelled);
        requireData(p.isNotEmpty && at + p.length <= item.size);
        await f.writeFrom(p);
        at += p.length;
        progress?.call(at, item.size);
      }

      if (bulk != null && at < item.size) {
        await bulk.receiveCopy(
            client, bytesOf(item.id, 16), item.hash, item.size, at, append,
            cancelled: cancelled);
      } else {
        while (at < item.size) {
          _stop(cancelled);
          await append(await read(item, at));
        }
      }
      await f.flush();
    } finally {
      await f.close();
    }
    _stop(cancelled);
    if (at != item.size ||
        (await sha256
                    .bind(file.openRead().map((b) {
                      _stop(cancelled);
                      return b;
                    }))
                    .single)
                .toString() !=
            item.hash) {
      await file.delete();
      throw const LxFailure(LxStatus.integrity);
    }
    _stop(cancelled);
    return file;
  }
}
