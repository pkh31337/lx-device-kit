// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';
import 'package:crypto/crypto.dart';
import 'package:pointycastle/api.dart' show PublicKeyParameter;
import 'package:pointycastle/ecc/api.dart'
    show ECDomainParameters, ECPublicKey, ECSignature;
import 'package:pointycastle/signers/ecdsa_signer.dart' show ECDSASigner;
import 'client.dart';
import 'profile.dart';
import 'storage.dart';

/// One explicitly trusted manufacturer/assembly pair, provisioned outside
/// the BLE session. A peer's name or offer never populates this allowlist.
final class LxPublisher {
  LxPublisher(
      {required this.maker,
      required this.project,
      required this.board,
      required this.layout,
      required this.publicKey}) {
    bytesOf(maker, 16);
    bytesOf(board, 32);
    requireRange(layout > 0 &&
        layout <= 0xffffffff &&
        RegExp(r'^[a-zA-Z0-9_.-]{1,31}$').hasMatch(project));
    final raw = bytesOf(publicKey, 65);
    requireRange(raw.first == 4);
    final curve = ECDomainParameters('prime256v1');
    final point = curve.curve.decodePoint(raw);
    requireRange(point != null && !point.isInfinity);
    _key = ECPublicKey(point, curve);
    _keyHash = sha256.convert(raw).toString();
  }
  final String maker, project, board, publicKey;
  final int layout;
  late final ECPublicKey _key;
  late final String _keyHash;

  bool matches(Uint8List p) =>
      hexOf(p.getRange(8, 24)) == maker &&
      hexOf(p.getRange(24, 56)) ==
          hexOf(ascii.encode(project.padRight(32, '\x00'))) &&
      hexOf(p.getRange(56, 88)) == board &&
      hexOf(p.getRange(88, 120)) == _keyHash &&
      read32(p, 120) == layout;
}

enum LxBoot { healthy, trial, reverted }

final class LxInstalled {
  LxInstalled._(this.device, this.publisher, Uint8List reply)
      : bootApi = read32(reply, 124),
        version = read32(reply, 128),
        size = read32(reply, 132),
        digest = hexOf(reply.getRange(136, 168)),
        capacity = read32(reply, 168),
        boot = LxBoot.values[reply[172]];
  final String device, digest;
  final LxPublisher publisher;
  final int bootApi, version, size, capacity;
  final LxBoot boot;

  bool confirms(LxUpgrade candidate) =>
      device == candidate.previous.device &&
      publisher.matches(candidate._manifest) &&
      boot == LxBoot.healthy &&
      version == candidate.version &&
      size == candidate.size &&
      digest == candidate.digest;
}

/// A signed candidate tied to one protected connection, image and previous
/// release. A selection receipt is not a boot confirmation.
final class LxUpgrade {
  LxUpgrade._(this.previous, this._manifest, this._image, this._client)
      : version = read32(_manifest, 128),
        size = read32(_manifest, 132),
        digest = hexOf(_manifest.getRange(136, 168)),
        id = sha256.convert(_manifest.sublist(0, 168)).toString();
  final LxInstalled previous;
  final String digest, id;
  final int version, size;
  final Uint8List _manifest;
  final File _image;
  final LxClient _client;
  bool _used = false;
}

final class LxReleases {
  LxReleases(this.client, this.trusted);
  final LxClient client;

  /// Replace this immutable allowlist to revoke or change a trusted key.
  final List<LxPublisher> Function() trusted;

  static const _permission = LxWire.capFirmwareUpdate;
  Future<Uint8List> _call(List<int> bytes, {int seconds = 30}) =>
      client.extension(LxWire.opUpdate, Uint8List.fromList(bytes),
          permission: _permission, seconds: seconds);

  Future<LxInstalled> inspect() async {
    if (trusted().isEmpty) throw const LxFailure(LxStatus.unsupported);
    final p = await _call([0]);
    requireData(p.length == 173 &&
        hexOf(p.take(8)) == '4c58535441543200' &&
        p[172] < 3 &&
        read32(p, 124) > 0 &&
        read32(p, 128) > 0 &&
        read32(p, 132) > 0 &&
        read32(p, 168) > 0 &&
        p.getRange(136, 168).any((b) => b != 0));
    final matches = trusted().where((k) => k.matches(p)).toList();
    if (matches.length != 1) throw const LxFailure(LxStatus.denied);
    return LxInstalled._(client.device, matches.single, p);
  }

  /// With [reportInstalled], also accept an authenticated already installed
  /// package for comparison. It still cannot be staged again.
  Future<LxUpgrade> check(Uint8List signed, File image,
      {bool reportInstalled = false}) async {
    requireData(
        signed.length == 232 && hexOf(signed.take(8)) == '4c58465732000000');
    final p = Uint8List.fromList(signed);
    final now = await inspect();
    if (!now.publisher.matches(p) ||
        read32(p, 124) == 0 ||
        read32(p, 124) > now.bootApi) throw const LxFailure(LxStatus.denied);
    if (!reportInstalled && now.boot == LxBoot.trial)
      throw const LxFailure(LxStatus.busy);
    final u = LxUpgrade._(now, p, image, client);
    if (u.version < now.version || !reportInstalled && u.version == now.version)
      throw const LxFailure(LxStatus.stale);
    if (u.size == 0 || u.size > now.capacity)
      throw const LxFailure(LxStatus.space);
    BigInt part(int pos) =>
        BigInt.parse(hexOf(p.getRange(pos, pos + 32)), radix: 16);
    bool valid = false;
    try {
      final verify = ECDSASigner()
        ..init(false, PublicKeyParameter<ECPublicKey>(now.publisher._key));
      valid = verify.verifySignature(
          bytesOf(u.id, 32), ECSignature(part(168), part(200)));
    } on Exception {
      valid = false;
    }
    if (!valid ||
        (now.version == u.version &&
            (now.digest != u.digest || now.size != u.size)) ||
        await image.length() != u.size ||
        (await sha256.bind(image.openRead(0, u.size)).single).toString() !=
            u.digest) {
      throw const LxFailure(LxStatus.integrity);
    }
    return u;
  }

  void _current(LxUpgrade item, bool Function()? cancelled) {
    if (cancelled?.call() == true) throw const LxFailure(LxStatus.cancelled);
    if (!identical(item._client, client) ||
        client.device != item.previous.device ||
        trusted().where((k) => k.matches(item._manifest)).length != 1) {
      throw const LxFailure(LxStatus.denied);
    }
  }

  /// Progress reports bytes staged. The result only means trial selection.
  /// Verify via inspect().confirms(item) on a new authenticated connection.
  Future<void> stage(LxUpgrade item,
      {required Future<bool> Function(LxUpgrade) confirm,
      bool Function()? cancelled,
      void Function()? selecting,
      void Function(int sent, int size)? progress}) async {
    _current(item, cancelled);
    if (item.previous.boot == LxBoot.trial)
      throw const LxFailure(LxStatus.busy);
    if (item._used || item.version <= item.previous.version)
      throw const LxFailure(LxStatus.stale);
    item._used = true;
    if (!await confirm(item)) throw const LxFailure(LxStatus.cancelled);
    final now = await inspect();
    if (now.version != item.previous.version ||
        now.digest != item.previous.digest ||
        !now.publisher.matches(item._manifest) ||
        now.boot == LxBoot.trial ||
        now.capacity < item.size ||
        now.bootApi < read32(item._manifest, 124)) {
      throw const LxFailure(LxStatus.stale);
    }
    final id = bytesOf(item.id, 32);
    Future<void> ack(List<int> command, int expected,
        {int seconds = 30}) async {
      _current(item, cancelled);
      final r = await _call(command, seconds: seconds);
      requireData(r.length == 36 &&
          hexOf(r.take(32)) == item.id &&
          read32(r, 32) == expected);
    }

    final f = await item._image.open();
    try {
      if (await f.length() != item.size)
        throw const LxFailure(LxStatus.integrity);
      await ack([1, ...item._manifest], 0, seconds: 120);
      int at = 0;
      const block = LxWire.maxRead - 37;
      while (at < item.size) {
        final n = item.size - at < block ? item.size - at : block;
        final bytes = await f.read(n);
        if (bytes.length != n) throw const LxFailure(LxStatus.integrity);
        await ack([2, ...id, ...le32(at), ...bytes], at + n);
        at += n;
        progress?.call(at, item.size);
      }
      if (await f.length() != item.size)
        throw const LxFailure(LxStatus.integrity);
      await ack([3, ...id], item.size, seconds: 180);
      _current(item, cancelled);
      selecting?.call();
      await ack([4, ...id], item.size);
    } catch (_) {
      try {
        await client.cancel();
      } catch (_) {}
      rethrow;
    } finally {
      await f.close();
    }
  }
}
