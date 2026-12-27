// SPDX-License-Identifier: Apache-2.0
import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:math';
import 'dart:typed_data';

import 'package:basic_utils/basic_utils.dart';
import 'package:crypto/crypto.dart';

import 'byte_socket.dart';
import 'profile.dart';
import 'client_certificate.dart';

/// A unique client credential for one device. Store [secret] only in platform secure storage.
final class LxIdentity {
  LxIdentity._(this._pem, this._cert);
  final String _pem, _cert;

  static LxIdentity generate() {
    final pair = CryptoUtils.generateEcKeyPair();
    final key = pair.privateKey as ECPrivateKey;
    final cert = clientCertificate(pair);
    return LxIdentity._(CryptoUtils.encodeEcPrivateKeyToPem(key), cert);
  }

  factory LxIdentity.restore(String secret) {
    final fields = jsonDecode(secret) as List;
    if (fields.length != 2 || secret.length > 4096)
      throw const FormatException('credential');
    return LxIdentity._(fields.first as String, fields.last as String);
  }
  String get secret => jsonEncode([_pem, _cert]);
  String get fingerprint => sha256
      .convert(base64Decode(_cert
          .split('\n')
          .where((s) => !s.startsWith('---'))
          .join()
          .replaceAll(RegExp(r'\s'), '')))
      .toString();

  SecurityContext context({bool? pkcs12}) {
    final ctx = SecurityContext(withTrustedRoots: false)
      ..minimumTlsProtocolVersion = TlsProtocolVersion.tls1_3;
    if (pkcs12 ?? Platform.isIOS) {
      // In-memory compatibility envelope for the platform importer only.
      final random = Random.secure();
      final password =
          base64UrlEncode(List.generate(24, (_) => random.nextInt(256)));
      final bytes = Pkcs12Utils.generatePkcs12(_pem, [_cert],
          password: password,
          keyPbe: 'PBE-SHA1-3DES',
          certPbe: 'PBE-SHA1-3DES');
      try {
        // Register both in the shared TLS runtime. A key alone can leave
        // the client without a certificate when the device requests it.
        ctx.useCertificateChainBytes(bytes, password: password);
        ctx.usePrivateKeyBytes(bytes, password: password);
      } finally {
        bytes.fillRange(0, bytes.length, 0);
      }
    } else {
      ctx.useCertificateChainBytes(utf8.encode(_cert));
      ctx.usePrivateKeyBytes(utf8.encode(_pem));
    }
    return ctx;
  }
}

typedef ComparePins = Future<bool> Function(String device, String phone);

abstract interface class LxChannel {
  String get device;
  Future<Uint8List> exchange(Uint8List body, {required Duration timeout});
  Future<void> close();
}

/// One outstanding request. TLS records may cross any number of link fragments.
final class LxTls implements LxChannel {
  LxTls._(this._pipe, this._tls, this.device) {
    _tls.listen(_event, onError: _failed, onDone: _eof);
    _tls.writeEventsEnabled = false;
    _tls.readEventsEnabled = true;
  }
  final ByteSocket _pipe;
  final RawSecureSocket _tls;
  @override
  final String device;
  bool _closed = false;
  final _rx = Uint8List(LxWire.maxMessage + 2);
  Uint8List? _tx;
  int _sent = 0, _got = 0;
  Completer<Uint8List>? _response;

  /// Supply either an existing pin or an explicit, local first-use comparison.
  /// A changed certificate never falls back to pairing.
  static Future<LxTls> connect({
    required Stream<List<int>> input,
    required Future<void> Function(Uint8List) send,
    required int fragment,
    required LxIdentity identity,
    String? pinned,
    ComparePins? compare,
    Duration timeout = const Duration(seconds: 30),
    SecurityContext? context,
  }) async {
    if ((pinned == null) == (compare == null))
      throw ArgumentError('pin or compare');
    if (context != null &&
        context.minimumTlsProtocolVersion != TlsProtocolVersion.tls1_3) {
      throw ArgumentError('TLS 1.3 required');
    }
    final pipe = ByteSocket(input, send, fragment);
    bool admissible(X509Certificate certificate) {
      final now = DateTime.now();
      return certificate.der.length <= 1536 &&
          certificate.issuer == certificate.subject &&
          !now.isBefore(certificate.startValidity) &&
          now.isBefore(certificate.endValidity) &&
          isKitLeaf(certificate.der) &&
          (pinned == null ||
              sha256.convert(certificate.der).toString() == pinned);
    }

    LxTls? result;
    try {
      final tls = await RawSecureSocket.secure(pipe,
              host: 'lx-device.invalid',
              context: context ?? identity.context(),
              onBadCertificate: admissible)
          .timeout(timeout);
      final peer = tls.peerCertificate;
      if (peer == null || !admissible(peer)) {
        unawaited(tls.close());
        throw const HandshakeException('identity mismatch');
      }
      final fingerprint = sha256.convert(peer.der).toString();
      result = LxTls._(pipe, tls, fingerprint);
      if (compare != null &&
          !await compare(fingerprint, identity.fingerprint)
              .timeout(const Duration(seconds: 60))) {
        throw const HandshakeException('comparison declined');
      }
      if (result._closed)
        throw const SocketException('closed during enrollment');
      return result;
    } catch (_) {
      if (result != null) {
        await result.close();
      } else {
        await pipe.close();
      }
      rethrow;
    }
  }

  void _event(RawSocketEvent event) {
    if (_closed) return;
    try {
      if (event == RawSocketEvent.write) {
        _write();
      } else if (event == RawSocketEvent.read) {
        final bytes = _tls.read();
        if (bytes == null) return;
        final response = _response;
        if (response == null || _got + bytes.length > _rx.length) {
          throw const FormatException('unsolicited or oversized reply');
        }
        _rx.setRange(_got, _got + bytes.length, bytes);
        _got += bytes.length;
        if (_got < 2) return;
        final end = 2 + _rx[0] * 256 + _rx[1];
        if (end > _rx.length || end <= 2 || end < _got)
          throw const FormatException('length');
        if (_got == end) {
          _response = null;
          response.complete(_rx.sublist(2, end));
          _got = 0;
        }
      } else {
        _eof();
      }
    } catch (e, st) {
      _failed(e, st);
    }
  }

  void _write() {
    final bytes = _tx;
    if (bytes == null) return;
    _sent += _tls.write(bytes, _sent);
    if (_sent != bytes.length) {
      _tls.writeEventsEnabled = true;
    } else {
      _tx = null;
    }
  }

  @override
  Future<Uint8List> exchange(Uint8List body,
      {required Duration timeout}) async {
    if (_closed) throw const SocketException('closed');
    if (_response != null || _tx != null)
      throw StateError('one request at a time');
    RangeError.checkValueInInterval(body.length, 1, LxWire.maxMessage);
    final response = Completer<Uint8List>();
    _response = response;
    _tx = Uint8List(body.length + 2)
      ..[0] = body.length >> 8
      ..[1] = body.length & 255
      ..setRange(2, body.length + 2, body);
    _sent = 0;
    try {
      _write();
      return await response.future.timeout(timeout);
    } catch (_) {
      _response = null;
      await close();
      rethrow;
    }
  }

  void _eof() => _failed(const SocketException('link ended'));
  void _failed(Object error, [StackTrace? stack]) {
    if (_closed) return;
    _closed = true;
    _response?.completeError(error, stack);
    _response = null;
    _tx = null;
    unawaited(_tls.close().catchError((_) => _tls));
    unawaited(_pipe.close());
  }

  @override
  Future<void> close() async {
    _eof();
  }
}
