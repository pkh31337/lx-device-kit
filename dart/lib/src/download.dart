// SPDX-License-Identifier: Apache-2.0
import 'dart:io';
import 'dart:isolate';
import 'dart:typed_data';
import 'package:crypto/crypto.dart';
import 'client.dart';
import 'media.dart';

typedef LxProgress = void Function(int acknowledged, int total);

/// [file] is private staging, not a published recording. Insert a verified copy
/// atomically, keyed by [item.key]. Call [discard] only after that commit.
final class LxDownload {
  LxDownload(Directory root, this.item)
      : folder = Directory.fromUri(root.uri.resolve(item.key + '/'));
  final LxFile item;
  final Directory folder;
  File get file => File.fromUri(folder.uri.resolve('body.' + item.suffix));
  File get _note => File.fromUri(folder.uri.resolve('checkpoint'));
  Future<void> discard() async {
    if (await folder.exists()) await folder.delete(recursive: true);
  }

  Future<int> checkpoint() async {
    if (!await file.exists() ||
        !await _note.exists() ||
        await _note.length() > 12) return 0;
    final at = int.tryParse(await _note.readAsString());
    if (at == null || at < 0 || at > item.size || at > await file.length())
      return 0;
    return at;
  }

  Future<void> _confirm(RandomAccessFile f, int at) async {
    await f.flush();
    final next = File.fromUri(folder.uri.resolve('next'));
    await next.writeAsString(at.toString(), flush: true);
    await next.rename(_note.path);
  }

  /// Recheck the immutable tuple before every resumption. Never mix device data.
  /// Each checkpoint follows fsync. A crash between writes can only repeat bytes.
  Future<int> receive(LxClient client,
      {LxProgress? progress, bool Function()? cancelled, int? chunk}) async {
    void check() {
      if (cancelled?.call() == true) throw const LxFailure(LxStatus.cancelled);
    }

    check();
    if (client.device != item.device || client.profile.count <= item.index) {
      throw const LxFailure(LxStatus.stale);
    }
    final current = await client.info(item.index);
    bool complete = false;
    try {
      if (current.key != item.key) throw const LxFailure(LxStatus.stale);
      await folder.create(recursive: true);
      int at = await checkpoint(), confirmed = at;
      progress?.call(at, item.size);
      final f = await file.open(mode: FileMode.append);
      try {
        await f.truncate(at);
        await f.setPosition(at);
        while (at < item.size) {
          check();
          final data = await client.read(current, at, limit: chunk);
          check();
          await f.writeFrom(data);
          at += data.length;
          if (at - confirmed >= 32768 || at == item.size) {
            await _confirm(f, at);
            confirmed = at;
          }
          progress?.call(at, item.size);
        }
        check();
      } finally {
        try {
          if (at > confirmed) await _confirm(f, at);
        } finally {
          await f.close();
        }
      }
      complete = true;
    } finally {
      try {
        await client.closeFile();
      } catch (_) {
        if (complete) rethrow;
      }
    }
    check();
    final path = file.path, hash = item.hash, format = item.format;
    try {
      final samples = await _verifyAway(path, hash, format);
      check();
      return samples;
    } on FormatException {
      await discard();
      rethrow;
    }
  }
}

// Keep the closure away from caller UI callbacks, BLE links and file handles.
// Dart closures in one method can otherwise capture their entire shared context.
Future<int> _verifyAway(String path, String hash, int format) =>
    Isolate.run(() => _verify(path, hash, format));

int _verify(String path, String hash, int format) {
  final Uint8List raw = File(path).readAsBytesSync();
  if (sha256.convert(raw).toString() != hash)
    throw const FormatException('digest');
  return validSamples(raw, format);
}
