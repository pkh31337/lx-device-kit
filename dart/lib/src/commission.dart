// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:typed_data';

import 'channel.dart';
import 'client.dart' show LxHandoff;
import 'profile.dart';

/// Supply the platform's Protocomm Security 2 implementation (patch 1).
/// One instance per enrollment. Both handshake steps must verify the peer.
abstract interface class LxSecurity2 {
  Future<Uint8List> start(String user, String password);
  Future<Uint8List> next(Uint8List reply);
  Future<Uint8List> bind(Uint8List reply, Uint8List message);
  Future<void> dispose();
}

Never _invalid() => throw const FormatException('invalid setup data');

Uint8List _digest(String text) {
  if (text.length != 64 ||
      !RegExp('^[a-f0-9]+\$').hasMatch(text) ||
      text == '0' * 64) _invalid();
  return Uint8List.fromList(List.generate(
      32, (i) => int.parse(text.substring(i * 2, i * 2 + 2), radix: 16)));
}

/// A factory QR is short-lived app state. Never store the text, include it in
/// diagnostics, or transmit it to another application.
final class LxSetupCode {
  LxSetupCode._(this.device, this._user, this._password, this.rights);
  final String device, _user, _password;
  final int rights;
  bool _used = false;
  @override
  String toString() => 'LxSetupCode(redacted)';

  factory LxSetupCode.parse(String code) {
    final match = RegExp(
            r'^LX2:Q:([A-Za-z0-9_-]{43})\.([A-Za-z0-9_-]{16})\.([A-Za-z0-9_-]{32})\.([a-f0-9]{8})$')
        .firstMatch(code);
    if (match == null || match.end != code.length) _invalid();
    final pin = base64Url.decode(match[1]! + '=');
    if (pin.length != 32 ||
        pin.every((n) => n == 0) ||
        base64Url.encode(pin) != match[1]! + '=') _invalid();
    final mask = int.parse(match[4]!, radix: 16);
    if (mask == 0 || (mask & ~LxWire.known) != 0) _invalid();
    return LxSetupCode._(
        pin.map((n) => n.toRadixString(16).padLeft(2, '0')).join(),
        match[2]!,
        match[3]!,
        mask);
  }

  /// Before LxClient.open. Caller must also check the durable device pin
  /// before sending the first byte, and may not resume on another channel.
  Future<void> prove(
      LxChannel tls, LxIdentity phone, LxSecurity2 security) async {
    const magic = [76, 88, 81, 50];
    Future<Uint8List> exchange(int n, Uint8List payload) async {
      if (payload.isEmpty || payload.length > 1024) _invalid();
      final message = Uint8List.fromList([...magic, n, ...payload]);
      final reply =
          await tls.exchange(message, timeout: const Duration(seconds: 12));
      if (reply.length <= 5 || reply.length > 1029 || reply[4] != n) _invalid();
      for (var i = 0; i < 4; i++) {
        if (reply[i] != magic[i]) _invalid();
      }
      return reply.sublist(5);
    }

    try {
      if (_used || tls.device != device) _invalid();
      _used = true;
      final response =
          await exchange(0, await security.start(_user, _password));
      final proof = await exchange(1, await security.next(response));
      final bytes = Uint8List.fromList([
        ...magic,
        ..._digest(device),
        ..._digest(phone.fingerprint),
        ...(ByteData(4)..setUint32(0, rights)).buffer.asUint8List()
      ]);
      final binding = await security.bind(proof, bytes);
      if (binding.length != bytes.length + 16) _invalid();
      final reply = await exchange(2, binding);
      if (reply.length != 1 || reply.first != 1) _invalid();
    } catch (_) {
      await tls.close();
      throw const FormatException('setup declined');
    } finally {
      await security.dispose();
    }
  }
}

/// One connection to the previously registered device. The board accepts
/// only an existing encrypted bond. Never trigger a new OS pairing in this path.
abstract interface class LxPriorLink {
  Future<Uint8List> read();
  Future<void> write(Uint8List bytes);
}

/// Transfer of a controller fingerprint. Selection has no effect on the
/// existing grant. Defer the normal authenticated OPEN to the new address.
final class LxMigration {
  LxMigration._(this._link, this._offer, this.device, this.allowed, this.image);
  final LxPriorLink _link;
  final Uint8List _offer;
  final String device;
  final int allowed;
  final String? image;
  bool _closed = false;
  static String _hex(Uint8List b) =>
      b.map((v) => v.toRadixString(16).padLeft(2, '0')).join();
  static Future<LxMigration> inspect(LxPriorLink link) async {
    final b = Uint8List.fromList(await link.read());
    if (b.length != 88 ||
        ascii.decode(b.sublist(0, 4)) != 'LXM2' ||
        b.sublist(72).every((n) => n == 0)) _invalid();
    final allowed = ByteData.sublistView(b).getUint32(4);
    final device = _hex(b.sublist(8, 40)), image = _hex(b.sublist(40, 72));
    _digest(device);
    if (allowed == 0 || (allowed & ~LxWire.known) != 0) _invalid();
    return LxMigration._(
        link, b, device, allowed, image == '0' * 64 ? null : image);
  }

  /// [expected] must come from the authorized installer, never the offer itself.
  /// Persist the new key, old device reference and pending mapping before write.
  Future<LxHandoff> prepare(
      {required String phone,
      required int rights,
      required Future<void> Function(LxHandoff ticket) stage,
      String? expected}) async {
    if (_closed || rights <= 0 || (rights & ~allowed) != 0 || image != expected)
      _invalid();
    _closed = true;
    final result = LxHandoff.bound(phone, device, rights, image: expected);
    final nonce = _offer.sublist(72);
    final body = Uint8List.fromList([
      ...nonce,
      ..._digest(device),
      ..._digest(phone),
      ...(ByteData(4)..setUint32(0, rights)).buffer.asUint8List()
    ]);
    await stage(result);
    for (var k = 0; k < 5; k++) {
      final end = k == 4 ? body.length : (k + 1) * 17;
      await _link
          .write(Uint8List.fromList([77, k, ...body.sublist(k * 17, end)]));
    }
    final receipt = await _link.read();
    if (receipt.length != 88 ||
        ascii.decode(receipt.sublist(0, 4)) != 'LXR2' ||
        ByteData.sublistView(receipt).getUint32(4) != rights ||
        _hex(receipt.sublist(8, 40)) != device ||
        _hex(receipt.sublist(40, 72)) != phone ||
        _hex(receipt.sublist(72)) != _hex(nonce)) _invalid();
    await _link.write(Uint8List.fromList([77, 5, ...nonce]));
    return result;
  }
}
