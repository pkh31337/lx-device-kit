// SPDX-License-Identifier: Apache-2.0
import 'dart:convert';
import 'dart:math';
import 'dart:typed_data';
import 'package:crypto/crypto.dart';
import 'channel.dart';
import 'cbor.dart';
import 'media.dart';
import 'profile.dart';

final class LxFailure implements Exception {
  const LxFailure(this.status);
  final LxStatus status;
  @override
  String toString() => 'LX ' + status.name;
}

final class LxProfile {
  LxProfile._(this.name, this.caps, this.required, this._grants, this.maxRead,
      this.settings);
  final String name;
  final int caps, required, maxRead, settings;
  int _grants;
  int get grants => _grants;
  int _generation = 0, _count = 0, _maxObject = 0;
  String _medium = '';
  int get generation => _generation;
  int get count => _count;
  int get maxObject => _maxObject;
  String get medium => _medium;
  bool can(int bits) => (bits & _grants) == bits;
  bool get files => can(LxWire.capRecordRead);
  bool get live => can(LxWire.capAudioLive);

  void _snapshot(List<Object> row) {
    final count = _number(row[0], 0, files ? LxWire.maxInteger : 0);
    final medium = _bytes(row[1], 16);
    if (count > 0 && medium.every((n) => n == 0)) _bad();
    final gen = _number(row[2], 1);
    final maxObject = _number(row[3], 1);
    _count = count;
    _medium = _hex(medium);
    _generation = gen;
    _maxObject = maxObject;
  }
}

String _hex(Uint8List bytes) =>
    bytes.map((x) => x.toRadixString(16).padLeft(2, '0')).join();
String _key(List<Object> parts) =>
    sha256.convert(utf8.encode(jsonEncode(parts))).toString();
Uint8List _unhex(String hex) => Uint8List.fromList(List.generate(
    hex.length ~/ 2,
    (i) => int.parse(hex.substring(i * 2, i * 2 + 2), radix: 16)));

Uint8List _pin(String text) {
  if (text.length != 64 ||
      text == '0' * 64 ||
      !RegExp(r'^[0-9a-f]+$').hasMatch(text)) {
    throw const FormatException('invalid fingerprint');
  }
  return _unhex(text);
}

/// Local handoff data. No private key, recording name or Bluetooth address.
/// Scan a controller code only on the trusted phone or local USB console.
final class LxHandoff {
  const LxHandoff._(this.phone, this.device, this.rights, this.image);
  final String phone;
  final String? device, image;
  final int rights;
  bool get request => device == null;
  factory LxHandoff.controller(String phone) {
    _pin(phone);
    return LxHandoff._(phone, null, 0, null);
  }
  factory LxHandoff.bound(String phone, String device, int rights,
      {String? image}) {
    _pin(phone);
    _pin(device);
    if (image != null) _pin(image);
    if (phone == device || rights <= 0 || (rights & ~LxWire.known) != 0) _bad();
    return LxHandoff._(phone, device, rights, image);
  }
  String get code {
    final body = BytesBuilder(copy: false)..add(_pin(phone));
    if (!request) {
      body.add(_pin(device!));
      body.add((ByteData(4)..setUint32(0, rights)).buffer.asUint8List());
      if (image != null) body.add(_pin(image!));
    }
    return 'LX2:' +
        (request ? 'P:' : 'D:') +
        base64Url.encode(body.toBytes()).replaceAll('=', '');
  }

  factory LxHandoff.parse(String code) {
    if (code.length > 150 ||
        !RegExp(r'^LX2:[PD]:[A-Za-z0-9_-]+$').hasMatch(code)) _bad();
    final raw = base64Url.decode(base64Url.normalize(code.substring(6)));
    final request = code.startsWith('LX2:P:');
    if (request ? raw.length != 32 : (raw.length != 68 && raw.length != 100))
      _bad();
    final phone = _hex(raw.sublist(0, 32));
    final value = request
        ? LxHandoff.controller(phone)
        : LxHandoff.bound(phone, _hex(raw.sublist(32, 64)),
            ByteData.sublistView(raw).getUint32(64),
            image: raw.length == 100 ? _hex(raw.sublist(68)) : null);
    if (value.code != code) _bad();
    return value;
  }
  @override
  String toString() => 'LxHandoff(redacted)';
}

/// Opaque local key, identical across reconnects on the same medium.
String? lxRecordingKey(String device, String medium, Uint8List capture) {
  if (!RegExp(r'^[a-f0-9]{64}$').hasMatch(device) ||
      !RegExp(r'^[a-f0-9]{32}$').hasMatch(medium) ||
      device == '0' * 64 || medium == '0' * 32 ||
      capture.length != 16 || capture.every((n) => n == 0)) {
    return null;
  }
  return sha256.convert(utf8.encode(jsonEncode(
      [2, device, medium, base64Encode(capture)]))).toString();
}

final class LxFile {
  const LxFile._(
      this.device,
      this.medium,
      this.index,
      this.id,
      this.track,
      this.revision,
      this.size,
      this.hash,
      this.title,
      this.format,
      this.capture,
      this.part,
      this.utcMs,
      this.frames,
      this.flags);
  final String device, medium, title, hash;
  final Uint8List id, capture;
  final int index, track, revision, size, format, part, utcMs, frames, flags;
  /// A local matching hint for the primary live track. Compare this with
  /// the live key and check the final edition, duration and file hash too.
  /// A key alone never proves that audio can safely be discarded.
  String? get recordingKey => track != 0 || part != 0 || flags & 6 != 0 || frames <= 0
      ? null
      : lxRecordingKey(device, medium, capture);

  String get objectKey => _key([device, medium, _hex(id), track]);
  String get revisionKey => _key([objectKey, revision]);
  String get key =>
      _key([revisionKey, size, format, hash, _hex(capture), part]);
  String get suffix => format == 1
      ? 'opus'
      : format == 2
          ? 'wav'
          : 'bin';
  List<Object> get _selector => [id, track, revision];
}

final class LxBatch {
  const LxBatch._(this.first, this.last, this.packets, this.missing);
  final int first, missing;
  final bool last;
  final List<Uint8List> packets;
}

const _ceilings = [0, 100, 8, 100, 1, 2, 3600, 100, 100, 1, 3];

final class LxRange {
  const LxRange._(this.low, this.high, this.step, [this.choices = const []]);
  final int low, high, step;

  /// Empty for a uniform range. Otherwise only these values can be set.
  final List<int> choices;
  bool readable(int value) =>
      value >= low && value <= high && (value - low) % step == 0;
  bool accepts(int value) =>
      readable(value) && (choices.isEmpty || choices.contains(value));
}

/// Display hints from a pinned device, never a trust anchor for updates.
final class LxDescriptor {
  const LxDescriptor._(this.model, this.board, this.firmware, this.suffix,
      this.enrollment, this.controllers, this.wake, this.updates, this.ranges);
  final String model, board, firmware, suffix;
  final int enrollment, controllers, wake, updates;
  final Map<int, LxRange> ranges;
}

/// Available is only a hint. Grants and local conditions apply to each request.
/// A live status report. Number hints never identify files for mutation.
final class LxCatalog {
  const LxCatalog._(this.recorder, this.state, this.count, this.capacity,
      this.free, this.recordings, this.current, this.newest, this.medium);
  final bool recorder;
  final int state, count, capacity, free, recordings, current, newest;
  final String medium;
}

final class LxActivity {
  const LxActivity._(this.flags, this.change, this.capture, this.frames,
      this.lease, this.available, this.trial);
  final int flags, change, frames, lease, available;
  final bool trial;
  final String? capture;
  bool get recording => (flags & 1) != 0;
  bool ready(int bits) => (available & bits) == bits;
}

final class LxState {
  const LxState._(this.flags, this.free, this.capacity, this.millivolts,
      this.percent, this.utcMs, this.grants);
  final int flags, free, capacity, millivolts, percent, utcMs, grants;
  bool get recording => (flags & 1) != 0;
  bool get lowPower => (flags & 2) != 0;
  bool get noCard => (flags & 4) != 0;
  bool get charging => (flags & 8) != 0;
  bool get usb => (flags & 16) != 0;
  bool get busy => (flags & 32) != 0;
  bool get wifi => (flags & 64) != 0;
}

Never _bad() => throw const FormatException('invalid device response');
int _number(Object o, [int min = 0, int max = LxWire.maxInteger]) =>
    o is int && o >= min && o <= max ? o : _bad();
String _text(Object o) => o is String &&
        o.trim().isNotEmpty &&
        !RegExp(r'[\x00-\x1f\x7f-\x9f\u061c\u200b-\u200f\u2028-\u202e\u2066-\u2069\ufeff]')
            .hasMatch(o)
    ? o
    : _bad();
Uint8List _bytes(Object o, int len) =>
    o is Uint8List && o.length == len ? o : _bad();
List<Object> _list(Object o) =>
    o is List<Object> && o is! Uint8List ? o : _bad();

/// A single in-order command stream. Feature checks never depend on the device name.
final class LxClient {
  LxClient._(this._link);
  final LxChannel _link;
  late final LxProfile profile;
  LxDescriptor? _descriptor;
  String get device => _link.device;
  bool _busy = false, _closed = false, _streaming = false;
  bool get closed => _closed;
  Object _directoryToken = Object();

  /// Local lifetime of a file listing on this connection. Compare by
  /// identity only. A reset, refresh, live capture or removal ends the
  /// lifetime even if the next snapshot reuses the device's generation.
  /// Never persist this token or use it instead of a file's edition key.
  Object get directoryToken => _directoryToken;
  int _next = 1, _frame = 0;
  LxFile? _selected;

  /// Whether this connection still has the same file revision open.
  /// Listing files, refreshing, closing or cancelling ends the selection.
  /// The device also checks its own selection and medium on every read.
  bool isSelected(LxFile file) => file.key == _selected?.key;

  Uint8List? _capture;
  Uint8List? get liveCapture => _capture;
  int get nextFrame => _frame;
  static Future<LxClient> open(LxChannel channel) async {
    final client = LxClient._(channel);
    try {
      client.profile = await client._call(0, [], 10, (r) {
        final caps = _number(r[1], 1, 0xffffffff),
            required = _number(r[2], 0, 0xffffffff),
            grants = _number(r[3], 0, 0xffffffff);
        if ((required & ~caps) != 0 || (grants & ~caps) != 0) _bad();
        if ((required & ~LxWire.known) != 0)
          throw const LxFailure(LxStatus.unsupported);
        final p = LxProfile._(
            _text(r[0]),
            caps,
            required,
            grants & LxWire.known,
            _number(r[4], 1, LxWire.maxRead),
            _number(r[9], 0, 0xffffffff));
        p._snapshot(r.sublist(5, 9));
        return p;
      }, seconds: 65);
      return client;
    } catch (_) {
      await client.close();
      rethrow;
    }
  }

  Future<T> _call<T>(
      int op, List<Object> args, int count, T Function(List<Object>) parse,
      {int seconds = 30}) async {
    if (_closed || _busy) throw StateError('closed or busy');
    _busy = true;
    final seq = _next++;
    try {
      if (seq > LxWire.maxSequence) _bad();
      final reply = await _link.exchange(
          encodeBody([LxWire.version, seq, op, ...args]),
          timeout: Duration(seconds: seconds));
      if (_closed) throw const LxFailure(LxStatus.cancelled);
      final r = decodeBody(reply);
      if (r.length < 4 || r[0] != LxWire.version || r[1] != seq || r[2] != op)
        _bad();
      final status =
          LxStatus.values[_number(r[3], 0, LxStatus.values.length - 1)];
      if (status != LxStatus.ok) {
        if (r.length != 4) _bad();
        // These operations close the previous selection before consulting
        // the provider. A busy provider may fail without resetting the rest
        // of the session. Never keep using a file it may have closed.
        if (op == LxWire.opInfo ||
            op == LxWire.opPage ||
            op == LxWire.opSnapshot ||
            op == LxWire.opLiveStart) _selected = null;
        if (const {
          LxStatus.stale,
          LxStatus.data,
          LxStatus.io,
          LxStatus.integrity,
          LxStatus.recording,
          LxStatus.noMedia,
          LxStatus.cancelled,
          LxStatus.power,
          LxStatus.denied
        }.contains(status)) _reset();
        throw LxFailure(status);
      }
      if (r.length != count + 4) _bad();
      return parse(r.sublist(4));
    } on LxFailure {
      rethrow;
    } catch (_) {
      await close();
      rethrow;
    } finally {
      _busy = false;
    }
  }

  void _require(int bits) {
    if (!profile.can(bits))
      throw LxFailure(
          (bits & ~profile.caps) != 0 ? LxStatus.unsupported : LxStatus.denied);
  }

  void _files() {
    _require(LxWire.capRecordRead);
    if (_streaming) throw const LxFailure(LxStatus.busy);
  }

  void _reset() {
    _directoryToken = Object();
    _selected = null;
    _streaming = false;
    _capture = null;
  }

  LxFile _row(Object value, int index) {
    final r = _list(value);
    if (r.length != 12) _bad();
    final id = _bytes(r[0], 16),
        hash = _bytes(r[4], 32),
        track = _number(r[1]),
        format = _number(r[6], 1, 3);
    if (id.every((n) => n == 0) ||
        hash.every((n) => n == 0) ||
        (track == 0 && format == 3) ||
        (track > 0 && !profile.can(LxWire.capTrackRead))) _bad();
    return LxFile._(
        device,
        profile.medium,
        index,
        id,
        track,
        _number(r[2], 1),
        _number(r[3], 1, profile.maxObject),
        _hex(hash),
        _text(r[5]),
        format,
        _bytes(r[7], 16),
        _number(r[8]),
        _number(r[9]),
        _number(r[10]),
        _number(r[11]));
  }

  Future<void> refresh() async {
    _files();
    await _call<void>(9, [], 4, (r) {
      _directoryToken = Object();
      _selected = null;
      profile._snapshot(r);
    });
  }

  Future<LxFile> info(int index) async {
    _files();
    RangeError.checkValidIndex(index, null, 'index', profile.count);
    return _call(1, [profile.generation, index], 1,
        (r) => _selected = _row(r.single, index));
  }

  Future<List<LxFile>> page(int cursor, {int limit = LxWire.maxPage}) async {
    _files();
    RangeError.checkValueInInterval(cursor, 0, profile.count);
    RangeError.checkValueInInterval(limit, 1, LxWire.maxPage);
    final g = profile.generation, n = min(limit, profile.count - cursor);
    return _call(8, [g, cursor, limit], 4, (r) {
      _selected = null;
      final rows = _list(r[3]);
      if (r[0] != g || r[1] != cursor || r[2] != cursor + n || rows.length != n)
        _bad();
      final ids = <String>{};
      return List<LxFile>.generate(n, (i) {
        final file = _row(rows[i], cursor + i);
        if (!ids.add(file.objectKey)) _bad();
        return file;
      }, growable: false);
    });
  }

  Stream<List<LxFile>> pages(
      {int from = 0, int limit = LxWire.maxPage}) async* {
    _files();
    RangeError.checkValueInInterval(from, 0, profile.count);
    RangeError.checkValueInInterval(limit, 1, LxWire.maxPage);
    final token = directoryToken, count = profile.count;
    while (from < count) {
      if (!identical(token, directoryToken)) {
        throw const LxFailure(LxStatus.stale);
      }
      final chunk = await page(from, limit: limit);
      yield chunk;
      from += chunk.length;
    }
  }

  /// Convenience for small sources. Use [pages] for larger libraries.
  Future<List<LxFile>> list() async {
    _files();
    final files = <LxFile>[], seen = <String>{};
    await for (final page in pages()) {
      for (final file in page) {
        if (!seen.add(file.objectKey)) {
          await close();
          _bad();
        }
        files.add(file);
      }
    }
    return List.unmodifiable(files);
  }

  Future<Uint8List> read(LxFile file, int offset, {int? limit}) async {
    _files();
    if (!isSelected(file)) throw const LxFailure(LxStatus.stale);
    final n = RangeError.checkValueInInterval(
        limit ?? profile.maxRead, 1, profile.maxRead);
    RangeError.checkValueInInterval(offset, 0, file.size - 1);
    return _call(2, [...file._selector, offset, n], 2, (r) {
      if (r.first != offset) _bad();
      return _bytes(r.last, min(n, file.size - offset));
    });
  }

  Future<void> closeFile() async {
    _files();
    await _call<void>(3, [], 0, (_) {
      _selected = null;
    });
  }

  Future<void> startLive() async {
    _require(LxWire.capAudioLive);
    await _call<void>(4, [], 4, (r) {
      if (r[0] != 16000 || r[1] != 320) _bad();
      final id = _bytes(r[2], 16);
      if (id.every((n) => n == 0)) _bad();
      _capture = id;
      _directoryToken = Object();
      _selected = null;
      _streaming = true;
      _frame = _number(r[3]);
    }, seconds: 65);
  }

  Future<LxBatch> pull() async {
    if (!_streaming) throw const LxFailure(LxStatus.denied);
    return _call(5, [], 3, (r) {
      final at = _number(r[0], _frame), last = _number(r[1], 0, 1) == 1;
      final raw = _list(r[2]);
      if (raw.length > LxWire.maxPackets || at > LxWire.maxInteger - raw.length)
        _bad();
      final packets = raw.map((p) {
        if (p is! Uint8List || p.length > LxWire.maxPacket || !isMono20ms(p))
          _bad();
        return p;
      }).toList(growable: false);
      final batch = LxBatch._(at, last, packets, at - _frame);
      _frame = at + packets.length;
      if (last) _streaming = false;
      return batch;
    });
  }

  Future<void> stopLive() async {
    _require(LxWire.capAudioLive);
    await _call<void>(6, [], 0, (_) {
      _streaming = false;
    });
  }

  Future<void> cancel() async {
    await _call<void>(19, [], 0, (_) {
      _reset();
    });
  }

  Future<LxState> state() async {
    _require(LxWire.capStateRead);
    return _call(10, [], 7, (r) {
      final capacity = _number(r[2]);
      final grants = _number(r[6], 0, 0xffffffff);
      if ((grants & ~profile.caps) != 0) _bad();
      if ((profile.grants & ~grants) != 0) _reset();
      profile._grants = grants & LxWire.known;
      return LxState._(
          _number(r[0], 0, 0xffffffff),
          _number(r[1], 0, capacity),
          capacity,
          _number(r[3], 0, 0xffffffff),
          _number(r[4], 0, 101),
          _number(r[5]),
          profile.grants);
    });
  }

  Future<LxDescriptor> describe() async {
    _require(LxWire.capStateRead);
    return _call<LxDescriptor>(LxWire.opDescribe, [], 9, (r) {
      final suffix = r[3];
      if (suffix is! Uint8List || suffix.length > 6) _bad();
      final wake = _number(r[6], 0, 15), updates = _number(r[7], 0, 2);
      if ((updates == LxWire.pathPublisher) !=
              ((profile.caps & LxWire.capFirmwareUpdate) != 0) ||
          ((wake & LxWire.wakeLease) != 0 &&
              (profile.settings & (1 << (LxWire.settingAwakeSeconds - 1))) ==
                  0)) _bad();
      final ranges = <int, LxRange>{};
      var last = 0, mask = 0;
      for (final entry in _list(r[8])) {
        final row = _list(entry);
        if (row.length != 4 && row.length != 5) _bad();
        final k = _number(row[0], last + 1, LxWire.settingIdleMotion);
        final low =
            _number(row[1], k == LxWire.settingGain ? 1 : 0, _ceilings[k]);
        final high = _number(row[2], low, _ceilings[k]);
        final range = LxRange._(low, high, _number(row[3], 1, 65535));
        if (!range.readable(high)) _bad();
        if (row.length == 5) {
          final bytes = row[4];
          if (bytes is! Uint8List ||
              bytes.isEmpty ||
              bytes.length.isOdd ||
              bytes.length > 64) _bad();
          final view = ByteData.sublistView(bytes);
          final choices = <int>[];
          for (int i = 0; i < bytes.length; i += 2) {
            final v = view.getUint16(i, Endian.little);
            if (!range.readable(v) || (choices.isNotEmpty && v <= choices.last))
              _bad();
            choices.add(v);
          }
          ranges[k] =
              LxRange._(low, high, range.step, List.unmodifiable(choices));
        } else {
          ranges[k] = range;
        }
        mask |= 1 << (k - 1);
        last = k;
      }
      if (mask != profile.settings) _bad();
      return _descriptor = LxDescriptor._(
          _text(r[0]),
          _text(r[1]),
          _text(r[2]),
          _hex(suffix),
          _number(r[4], 1, 31),
          _number(r[5], 1, 255),
          wake,
          updates,
          Map.unmodifiable(ranges));
    });
  }

  /// Explicit user action only. Wait for the local control on the device too.
  Future<({LxHandoff handoff, Duration lifetime})> invite(
      LxHandoff controller, int subset) async {
    _require(LxWire.capPeerInvite);
    if (!controller.request ||
        subset <= 0 ||
        (subset &
                (~profile.grants |
                    LxWire.capPeerInvite |
                    LxWire.capFirmwareUpdate)) !=
            0) {
      throw const LxFailure(LxStatus.denied);
    }
    final ticket = LxHandoff.bound(controller.phone, device, subset);
    return _call(LxWire.opInvite, [_pin(controller.phone), subset], 3, (r) {
      if (_hex(_bytes(r[0], 32)) != controller.phone || r[1] != subset) _bad();
      return (
        handoff: ticket,
        lifetime: Duration(milliseconds: _number(r[2], 1, 120000))
      );
    });
  }

  /// Use the locally trusted image digest only after durable enrollment.
  Future<void> confirmTrial(String image) async {
    _require(LxWire.capStateRead);
    return _call(LxWire.opTrialAck, [_pin(image)], 1, (r) {
      if (_hex(_bytes(r[0], 32)) != image) _bad();
    });
  }

  Future<LxCatalog> catalog() async {
    _require(LxWire.capStateRead | LxWire.capRecordRead);
    return _call(LxWire.opCatalog, [], 9, (r) {
      final folder = _number(r[0], 0, 1) == 1, state = _number(r[1], 0, 5);
      final count = _number(r[2]), capacity = _number(r[3]);
      final current = _number(r[6], 0, 0xffffffff),
          newest = _number(r[7], 0, 0xffffffff);
      final medium = _bytes(r[8], 16);
      if ((current != 0 && state != 3) ||
          (!folder && (current != 0 || newest != 0)) ||
          (state == 1 &&
              (count != 0 ||
                  capacity != 0 ||
                  newest != 0 ||
                  medium.any((n) => n != 0)))) _bad();
      return LxCatalog._(
          folder,
          state,
          count,
          capacity,
          _number(r[4], 0, capacity),
          _number(r[5], 0, capacity),
          current,
          newest,
          _hex(medium));
    });
  }

  /// Sets the same instant as setClock and preserves the offset a recorder
  /// should use when it creates local-time filenames. Prior files never move.
  Future<void> setLocalClock(int utcMs, int minutes) async {
    _require(LxWire.capClockSet);
    if (utcMs < 1 ||
        utcMs > 253402300799999 ||
        minutes < -840 ||
        minutes > 840) {
      throw RangeError('clock');
    }
    final offset = minutes + 840;
    await _call(LxWire.opLocalClock, [utcMs, offset], 2, (r) {
      if (r[0] != utcMs || r[1] != offset) _bad();
    });
  }

  Future<LxActivity> activity() async {
    _require(LxWire.capStateRead);
    return _call(LxWire.opActivity, [], 7, (r) {
      final flags = _number(r[0], 0, 0xffffffff);
      final id = _bytes(r[2], 16);
      final capture = id.any((n) => n != 0) ? _hex(id) : null;
      final frames = _number(r[3]);
      final available = _number(r[5], 0, 0xffffffff);
      if ((available & ~profile.grants) != 0 ||
          (frames != 0 && capture == null) ||
          (capture != null &&
              ((flags & 1) == 0 || (!profile.live && !profile.files)))) _bad();
      return LxActivity._(flags, _number(r[1]), capture, frames,
          _number(r[4], 0, 3600), available, _number(r[6], 0, 1) == 1);
    });
  }

  Future<int> setting(int key, {int? value}) async {
    _require(value == null ? LxWire.capSettingsRead : LxWire.capSettingsWrite);
    RangeError.checkValueInInterval(key, 1, LxWire.settingIdleMotion);
    if ((profile.settings & (1 << (key - 1))) == 0)
      throw const LxFailure(LxStatus.unsupported);
    final range = _descriptor?.ranges[key] ??
        LxRange._(key == LxWire.settingGain ? 1 : 0, _ceilings[key], 1);
    if (value != null && !range.accepts(value)) {
      throw RangeError.value(value, 'value', 'outside device range or step');
    }
    return _call(value == null ? 11 : 12, [key, if (value != null) value], 2,
        (r) {
      final current = _number(r[1]);
      if (r[0] != key ||
          !range.readable(current) ||
          value != null && current != value) _bad();
      return current;
    });
  }

  Future<void> setClock(int utcMs) async {
    _require(LxWire.capClockSet);
    RangeError.checkValueInInterval(utcMs, 1, 253402300799999);
    await _call<void>(13, [utcMs], 1, (r) {
      if (r.single != utcMs) _bad();
    });
  }

  Future<void> delete(LxFile file) async {
    _files();
    _require(LxWire.capRecordDelete);
    final fresh = await info(file.index);
    if (fresh.key != file.key) {
      _directoryToken = Object();
      await closeFile();
      throw const LxFailure(LxStatus.stale);
    }
    await _call<void>(16, [...file._selector, _unhex(file.hash)], 0, (_) {
      _directoryToken = Object();
      _selected = null;
    });
  }

  /// Typed extension codecs supply the required permission. The provider
  /// independently authorizes the operation, including each sub-command.
  Future<Uint8List> extension(int op, Uint8List body,
      {required int permission, int seconds = 30}) async {
    if (!const {14, 15, 17, 18}.contains(op) ||
        permission == 0 ||
        body.isEmpty ||
        body.length > LxWire.maxRead) {
      throw ArgumentError('module');
    }
    _require(permission);
    final cancelsOffer =
        op == LxWire.opWifi && body.length == 1 && body.first == 0;
    return _call(op, [body], 1, (r) {
      if (r.single is! Uint8List) _bad();
      // WIFI 0 also closes the selection. A recorder can unmount the
      // medium, so cached listings must be retired just as for CANCEL.
      if (cancelsOffer) _reset();
      return r.single as Uint8List;
    }, seconds: seconds);
  }

  Future<void> revoke() async {
    await _call<void>(7, [], 0, (_) {});
    await close();
  }

  Future<void> close() async {
    if (_closed) return;
    _closed = true;
    _reset();
    await _link.close();
  }
}
