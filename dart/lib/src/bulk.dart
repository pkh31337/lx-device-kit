// SPDX-License-Identifier: Apache-2.0
import 'dart:async';
import 'dart:math';
import 'dart:typed_data';

import 'client.dart';
import 'profile.dart';

/// Implement with a local-only network binding. Never join an arbitrary SSID,
/// route traffic to an external host, retain the credentials or log the ticket.
abstract interface class LxNetwork {
  Future<LxStream?> join(LxAccessPoint info);
  Future<void> leave();
}

/// The phone never connected. No payload or commit has been sent. A caller
/// may request a new offer for this direction after explicit confirmation.
/// Timeouts after connection are intentionally not classified as join failures.
final class LxJoinTimeout extends TimeoutException {
  LxJoinTimeout()
      : super('Wi-Fi join expired',
            const Duration(seconds: LxWire.bulkPhoneJoinSeconds));
}

abstract interface class LxStream {
  Future<void> send(Uint8List bytes);
  Future<Uint8List> read(int most);
  Future<void> close();
}

final class LxAccessPoint {
  LxAccessPoint._(
      this.ssid, this.password, this.bssid, this.host, this.port, this._token);
  final String ssid, password, bssid, host;
  final int port;
  final Uint8List _token;

  static LxAccessPoint _parse(Uint8List p, bool test) {
    if (p.length != 56 || p[0] != 10 || p[1] != 1 || p[2] != 9)
      throw const FormatException('Invalid offer');
    final ssid = String.fromCharCodes(p, 3, 12),
        password = String.fromCharCodes(p, 12, 28);
    final address = p.sublist(28, 34);
    final bssid =
        address.map((b) => b.toRadixString(16).padLeft(2, '0')).join(':');
    final host = p.sublist(34, 38).join('.');
    final port = ByteData.sublistView(p).getUint16(38, Endian.little);
    final token = Uint8List.fromList(p.sublist(40));
    if (!RegExp(r'^lx-[0-9a-f]{6}$').hasMatch(ssid) ||
        !RegExp(r'^[a-z2-7]{16}$').hasMatch(password) ||
        address.first.isOdd ||
        address.every((v) => v == 0) ||
        token.every((v) => v == 0) ||
        (test
            ? host != '127.0.0.1' || port < 1024
            : host != '192.168.4.1' || port != 4717)) {
      throw const FormatException('Unsafe access point');
    }
    return LxAccessPoint._(ssid, password, bssid, host, port, token);
  }
}

Uint8List _unhex(String s, int size) {
  if (s.length != size * 2 ||
      !RegExp(r'^[0-9a-f]+$').hasMatch(s) ||
      s.replaceAll('0', '').isEmpty) throw const LxFailure(LxStatus.stale);
  return Uint8List.fromList([
    for (int i = 0; i < s.length; i += 2)
      int.parse(s.substring(i, i + 2), radix: 16)
  ]);
}

typedef LxWriteBytes = Future<void> Function(Uint8List data);
typedef LxReadBytes = Future<Uint8List> Function(int offset, int most);

/// Single authorized transfer. The encrypted control link remains active.
/// An incomplete upload never implies commit. Reissue BEGIN for its checkpoint.
final class LxBulk {
  /// Absolute duration, including the join. The no-progress limit is shorter.
  static int deadlineSeconds(int remaining) {
    RangeError.checkValueInInterval(remaining, 0, LxWire.maxInteger);
    const rate = LxWire.bulkBytesPerSecond;
    final seconds = LxWire.bulkJoinSeconds +
        remaining ~/ rate +
        (remaining % rate == 0 ? 0 : 1);
    return seconds.clamp(LxWire.bulkMinimumSeconds, LxWire.bulkMaximumSeconds);
  }

  const LxBulk(this.network) : _test = false;
  const LxBulk.loopback(this.network) : _test = true;
  final LxNetwork network;
  final bool _test;

  /// The original must be open via [LxClient.info] on this client. Compare
  /// its key to the listed revision first. A listing alone does not select
  /// a file. For a checked, resumable download use LxDownload.receive.
  Future<void> receive(
      LxClient client, LxFile selected, int offset, LxWriteBytes write,
      {bool Function()? cancelled}) {
    if (selected.device != client.device ||
        selected.medium != client.profile.medium ||
        !client.isSelected(selected)) {
      throw const LxFailure(LxStatus.stale);
    }
    return _move(client, 1, selected.id, selected.hash, selected.size, offset,
        track: selected.track,
        revision: selected.revision,
        write: write,
        cancelled: cancelled);
  }

  Future<void> receiveCopy(LxClient client, Uint8List id, String hash, int size,
          int offset, LxWriteBytes write, {bool Function()? cancelled}) =>
      _move(client, 2, id, hash, size, offset,
          write: write, cancelled: cancelled);

  Future<void> sendCopy(LxClient client, Uint8List id, String hash, int size,
          int offset, LxReadBytes read,
          {bool Function()? cancelled, void Function(int sent)? progress}) =>
      _move(client, 3, id, hash, size, offset,
          read: read, cancelled: cancelled, progress: progress);

  Future<void> _move(
      LxClient client, int op, Uint8List id, String hash, int size, int offset,
      {int track = 0,
      int revision = 0,
      LxReadBytes? read,
      LxWriteBytes? write,
      bool Function()? cancelled,
      void Function(int)? progress}) async {
    if (id.length != 16 ||
        id.every((v) => v == 0) ||
        offset < 0 ||
        offset >= size) {
      throw const LxFailure(LxStatus.range);
    }
    void check() {
      if (cancelled?.call() == true) throw const LxFailure(LxStatus.cancelled);
    }

    final mask = LxWire.capWifiBulk |
        (op == 1
            ? LxWire.capRecordRead
            : op == 2
                ? LxWire.capCopyRead
                : LxWire.capCopyWrite) |
        (track > 0 ? LxWire.capTrackRead : 0);
    final q = Uint8List(97)
      ..[0] = op
      ..setRange(1, 17, _unhex(client.profile.medium, 16))
      ..setRange(17, 33, id)
      ..setRange(33, 65, _unhex(hash, 32));
    ByteData.sublistView(q)
      ..setUint64(65, size, Endian.little)
      ..setUint64(73, offset, Endian.little)
      ..setUint64(81, track, Endian.little)
      ..setUint64(89, revision, Endian.little);
    check();
    final reply = await client.extension(17, q, permission: mask);
    LxStream? socket;
    Uint8List? ticket;
    Future<void>? run;
    Object? remote;
    Object? local;
    bool attempted = false;
    const quiet = Duration(seconds: LxWire.bulkPhoneQuietSeconds);
    try {
      check();
      final offer = LxAccessPoint._parse(reply, _test);
      ticket = offer._token;
      attempted = true;
      final stream = socket = await network.join(offer).timeout(
            const Duration(seconds: LxWire.bulkPhoneJoinSeconds),
            onTimeout: () => throw LxJoinTimeout(),
          );
      if (stream == null) throw const LxFailure(LxStatus.cancelled);
      check();
      run = client
          .extension(17, Uint8List.fromList([op | 128]),
              permission: mask,
              seconds: deadlineSeconds(size - offset) +
                  LxWire.bulkReplyMarginSeconds)
          .then<void>((reply) {
        if (reply.length != 8 ||
            ByteData.sublistView(reply).getUint64(0, Endian.little) != size) {
          throw const FormatException('Unconfirmed transfer');
        }
      }).catchError((Object e) async {
        remote = e;
        try {
          await stream.close().timeout(quiet);
        } catch (_) {}
      });
      Future<Uint8List> take(int limit) async {
        final data = await stream.read(limit).timeout(quiet);
        if (data.isEmpty || data.length > limit)
          throw const LxFailure(LxStatus.io);
        return data;
      }

      await stream
          .send(
              Uint8List.fromList([76, 88, 66, LxWire.version, ...offer._token]))
          .timeout(quiet);
      if ((await take(1)).single != op)
        throw const FormatException('Wrong transfer');
      for (int pos = offset; pos < size;) {
        check();
        final n = min(65536, size - pos);
        if (op == 3) {
          final data = await read!(pos, n);
          if (data.isEmpty || data.length > n)
            throw const LxFailure(LxStatus.io);
          check();
          await stream.send(data).timeout(quiet);
          pos += data.length;
          progress?.call(pos);
        } else {
          final data = await take(n);
          check();
          await write!(data);
          pos += data.length;
        }
      }
      check();
      if ((await take(1)).single != 0xa5)
        throw const FormatException('Incomplete transfer');
      await stream.send(Uint8List.fromList([0x5a])).timeout(quiet);
      await run.timeout(quiet);
    } catch (e) {
      local = e;
    } finally {
      ticket?.fillRange(0, 16, 0);
      if (socket != null) {
        try {
          await socket.close().timeout(quiet);
        } catch (_) {}
      }
      // Invalidate the native join before waiting for a Bluetooth stop
      // reply. Otherwise a late system approval can signal "connected"
      // while the offer is already expired.
      Future<void> leave() async {
        try {
          await network.leave().timeout(quiet);
        } catch (_) {}
      }

      final earlyLeave = local is LxJoinTimeout ? leave() : null;
      if (run == null) {
        try {
          await client.extension(17, Uint8List.fromList([0]),
              permission: LxWire.capWifiBulk);
        } catch (_) {
          await client.close();
        }
      } else {
        try {
          await run.timeout(quiet);
        } catch (_) {
          await client.close();
        }
      }
      if (attempted) await (earlyLeave ?? leave());
    }
    check();
    if (remote != null) throw remote!;
    if (local != null) throw local;
  }
}
