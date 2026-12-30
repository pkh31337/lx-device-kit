// SPDX-License-Identifier: Apache-2.0
import 'dart:typed_data';
import 'client.dart';
import 'profile.dart';

const storagePayload = LxWire.maxRead - 9;

Never badData() => throw const LxFailure(LxStatus.data);
void requireData(bool ok) {
  if (!ok) badData();
}

void requireRange(bool ok) {
  if (!ok) throw const LxFailure(LxStatus.range);
}

void sameVolume(LxClient client, String device, String medium) {
  if (device != client.device ||
      medium != client.profile.medium ||
      medium == '0' * 32 ||
      medium.isEmpty) {
    throw const LxFailure(LxStatus.stale);
  }
}

String hexOf(Iterable<int> bytes) =>
    bytes.map((n) => n.toRadixString(16).padLeft(2, '0')).join();
Uint8List bytesOf(String hex, int n, {bool zero = false}) {
  if (hex.length != n * 2 ||
      !RegExp(r'^[a-f0-9]+$').hasMatch(hex) ||
      (!zero && hex == '0' * (n * 2))) badData();
  return Uint8List.fromList([
    for (int i = 0; i < hex.length; i += 2)
      int.parse(hex.substring(i, i + 2), radix: 16)
  ]);
}

Uint8List le32(int n) {
  requireRange(n >= 0 && n <= 0xffffffff);
  return (ByteData(4)..setUint32(0, n, Endian.little)).buffer.asUint8List();
}

int read32(Uint8List p, [int at = 0]) {
  requireData(at >= 0 && at + 4 <= p.length);
  return ByteData.sublistView(p).getUint32(at, Endian.little);
}

int read16(Uint8List p, int at) {
  requireData(at >= 0 && at + 2 <= p.length);
  return ByteData.sublistView(p).getUint16(at, Endian.little);
}

/// Storage keeps distinct missing, deleted and changed-volume codes.
final class LxStorageError implements Exception {
  const LxStorageError(this.code);
  final int code;
  LxStatus get status => switch (code) {
        1 => LxStatus.recording,
        2 => LxStatus.noMedia,
        3 || 12 || 13 => LxStatus.stale,
        4 => LxStatus.busy,
        5 => LxStatus.cancelled,
        6 => LxStatus.io,
        7 => LxStatus.unsupported,
        9 => LxStatus.conflict,
        10 => LxStatus.range,
        11 => LxStatus.integrity,
        15 => LxStatus.space,
        _ => LxStatus.data,
      };
  @override
  String toString() => 'Storage ${status.name} ($code)';
}

Future<Uint8List> storageCall(
    LxClient client, int op, int permission, List<int> bytes,
    {int maxLength = storagePayload,
    int seconds = 45,
    bool pages = false}) async {
  requireRange(bytes.isNotEmpty &&
      maxLength >= 0 &&
      (!pages || op == 14 && (bytes.first == 9 || bytes.first == 11)));
  // BEGIN checks an existing copy. COMMIT rereads all bytes from disk,
  // including when the receipt for a previous COMMIT was lost. The same
  // budget must apply via the typed SDK and the app's folder bridge.
  final verifyCopy =
      op == LxWire.opCopy && (bytes.first == 0x61 || bytes.first == 0x63);
  final out = BytesBuilder(copy: false);
  int? total;
  do {
    final offset = out.length;
    final command = pages
        ? <int>[bytes.first | 128, ...le32(offset), ...bytes.skip(1)]
        : bytes;
    final packet = await client.extension(op, Uint8List.fromList(command),
        permission: permission, seconds: verifyCopy ? 900 : seconds);
    requireData(packet.length >= 9 && packet.length <= LxWire.maxRead);
    final from = read32(packet, 1), size = read32(packet, 5);
    if (packet[0] != 0) {
      requireData(from == 0 && size == 0 && packet.length == 9);
      throw LxStorageError(packet[0]);
    }
    total ??= size;
    final count = packet.length - 9;
    requireData(offset == from &&
        size == total &&
        size <= maxLength &&
        offset + count <= size &&
        (offset + count == size || (pages && count > 0)));
    out.add(Uint8List.sublistView(packet, 9));
  } while (out.length < total);
  return out.takeBytes();
}

/// Storage payloads shared with existing recorder archives. New applications
/// normally use LxAnalysis and LxCopies. This bridge keeps durable transaction
/// IDs from older clients intact. All requests still use the authenticated LX protocol.
/// Deleting an original always goes through LxClient.delete with a full selector.
final class LxFolderModule {
  LxFolderModule(this.client) : medium = client.profile.medium;
  final LxClient client;
  final String medium;

  static int permission(List<int> data) {
    if (data.isEmpty || data.length > LxWire.maxRead) return 0;
    return switch (data.first) {
      22 when data.length == 33 =>
        LxWire.capRecordRead | LxWire.capAnalysisRead,
      21 when data.length == 17 =>
        LxWire.capRecordRead | LxWire.capAnalysisRead,
      18 when data.length == 109 => LxWire.capAnalysisRead,
      1 || 2 || 7 || 9 || 10 || 11 || 12 || 14 || 16 => LxWire.capAnalysisRead,
      3 || 4 || 5 || 6 || 8 || 17 => LxWire.capAnalysisWrite,
      13 when data.length == 122 && data[1] == 0 => LxWire.capAnalysisRead,
      13 when data.length == 122 && (data[1] == 1 || data[1] == 2) =>
        LxWire.capAnalysisWrite,
      0x60 || 0x64 || 0x65 => LxWire.capCopyRead,
      0x61 || 0x62 || 0x63 => LxWire.capCopyWrite,
      0x66 when data.length == 49 => LxWire.capCopyDelete,
      0x67 when data.length == 53 => LxWire.capCopyDelete,
      _ => 0,
    };
  }

  Future<Uint8List> exchange(List<int> request) async {
    final right = permission(request);
    if (right == 0 || !client.profile.can(right)) {
      throw const LxFailure(LxStatus.denied);
    }
    requireData(request.every((v) => v >= 0 && v <= 255));
    sameVolume(client, client.device, medium);
    final data = Uint8List.fromList(request);
    final sub = data.first;
    final op = sub < 0x60 ? LxWire.opAnalysis : LxWire.opCopy;
    if (sub == 7 || sub == 0x65) {
      requireData(data.length == (sub == 7 ? 81 : 25));
      final p = data.length - 8;
      final start = read32(data, p), size = read32(data, p + 4);
      requireRange(size > 0 && size <= 32768 && start + size <= 0xffffffff);
      final result = BytesBuilder(copy: false);
      while (result.length < size) {
        sameVolume(client, client.device, medium);
        final n = (size - result.length).clamp(1, storagePayload);
        data.setRange(p, p + 4, le32(start + result.length));
        data.setRange(p + 4, p + 8, le32(n));
        final block = await storageCall(client, op, right, data, maxLength: n);
        requireData(block.length == n || sub == 0x65);
        result.add(block);
        if (block.length < n) break;
      }
      return result.takeBytes();
    }
    final page = sub == 9 || sub == 11;
    return storageCall(client, op, right, data,
        seconds: 300,
        pages: page,
        maxLength: !page
            ? storagePayload
            : sub == 9
                ? 140 * 32
                : 180 * 64);
  }
}
