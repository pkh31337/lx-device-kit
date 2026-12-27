// SPDX-License-Identifier: Apache-2.0
// A host-only channel to tests/session.c. Never use plaintext on a radio.
import 'dart:async';
import 'dart:io';
import 'dart:typed_data';

import 'package:lx_device/lx_device.dart';
import 'package:lx_device/wire.dart';

void check(bool ok) {
  if (!ok) throw StateError('product contract');
}

final class _Local implements LxChannel {
  _Local(this.process, this.fault);
  final Process process;
  late final input = StreamIterator(process.stdout);
  final String fault;
  bool closed = false;
  @override
  String get device => '01' * 32;

  @override
  Future<Uint8List> exchange(Uint8List body,
      {required Duration timeout}) async {
    process.stdin.add([body.length >> 8, body.length & 255, ...body]);
    await process.stdin.flush();
    final data = BytesBuilder();
    while (await input.moveNext().timeout(timeout)) {
      data.add(input.current);
      if (data.length < 2) continue;
      final bytes = data.toBytes();
      if (data.length < 2 + (bytes[0] << 8) + bytes[1]) continue;
      final reply = decodeBody(Uint8List.sublistView(bytes, 2));
      if (reply[3] == 0 && reply[2] == LxWire.opDescribe) {
        switch (fault) {
          case 'bad-text':
            reply[4] = 'unsafe\nlabel';
          case 'bad-path':
            reply[11] = LxWire.pathUsb;
          case 'missing':
            reply[12] = <Object>[];
          case 'suffix':
            reply[7] = Uint8List(7);
          case 'duplicate':
            (reply[12] as List).last = (reply[12] as List).first;
          case 'wide':
            (reply[12] as List).first = <Object>[1, 0, 255, 1];
          case 'choice-empty':
          case 'choice-odd':
          case 'choice-too-many':
          case 'choice-repeated':
          case 'choice-step':
          case 'choice-reversed':
            final choices = switch (fault) {
              'choice-empty' => Uint8List(0),
              'choice-odd' => Uint8List(1),
              'choice-too-many' => Uint8List(66),
              'choice-repeated' => Uint8List.fromList([5, 0, 5, 0]),
              'choice-step' => Uint8List.fromList([4, 0]),
              _ => Uint8List.fromList([10, 0, 5, 0]),
            };
            (reply[12] as List).first = <Object>[1, 0, 100, 5, choices];
          case 'not-aligned':
            (reply[12] as List).first = <Object>[1, 0, 100, 3];
        }
      }
      if (reply[3] == 0 && reply[2] == LxWire.opActivity) {
        switch (fault) {
          case 'elevated':
            reply[9] = 32767;
          case 'exposed':
            reply[6] = Uint8List(16)..first = 1;
          case 'lie':
            reply[7] = 10;
          case 'lease':
            reply[8] = 3601;
        }
      }
      return encodeBody(reply);
    }
    throw StateError('lost pipe');
  }

  @override
  Future<void> close() async {
    if (closed) return;
    closed = true;
    await process.stdin.close();
    await input.cancel();
    check(await process.exitCode == 0);
  }
}

Future<void> main(List<String> args) async {
  Future<void> run(
      String fault, int grants, Future<void> Function(LxClient) task) async {
    final p = await Process.start(
        args.first, ['1', fault, grants.toString(), args.last]);
    unawaited(p.stderr.forEach(stderr.add));
    final channel = _Local(p, fault);
    try {
      await task(await LxClient.open(channel));
    } finally {
      await channel.close();
    }
  }

  await run('normal', LxWire.known, (client) async {
    final controller = LxHandoff.controller('2a' * 32);
    final offer = await client.invite(LxHandoff.parse(controller.code), 1);
    final handoff = LxHandoff.parse(offer.handoff.code);
    check(offer.lifetime.inSeconds == 120 &&
        handoff.device == client.device &&
        handoff.phone == controller.phone &&
        handoff.rights == 1);
    final trial =
        LxHandoff.bound(controller.phone, client.device, 5, image: '46' * 32);
    await client.confirmTrial(LxHandoff.parse(trial.code).image!);
    for (final bad in [
      trial.code + '=',
      trial.code.substring(1),
      controller.code + 'a',
      'LX2:P:' + 'A' * 43,
      'LX2:D:',
      ' ' + controller.code,
      'LX2:Q:' + controller.code
    ]) {
      try {
        LxHandoff.parse(bad);
        throw StateError('accepted bad code');
      } on FormatException {/* expected */}
    }
    for (final mask in [0, 8192, LxWire.capPeerInvite, 65536]) {
      try {
        await client.invite(controller, mask);
        throw StateError('invitation');
      } on LxFailure catch (e) {
        check(e.status == LxStatus.denied);
      }
    }
    final card = await client.catalog();
    check(card.recorder &&
        card.count == 100000 &&
        card.free == 1 << 32 &&
        card.recordings == 1 << 36 &&
        card.newest == 100000);
    for (final zone in [-840, 540, 840]) {
      await client.setLocalClock(1767000000000, zone);
      check((await client.state()).utcMs == 1767000000000);
    }
    final d = await client.describe();
    check(d.model == 'Signal' &&
        d.wake == 9 &&
        d.suffix == '1122' &&
        d.ranges.length == 10);
    check(!d.ranges[1]!.accepts(73));
    final display = d.ranges[7]!;
    check(display.choices.length == 8 &&
        display.readable(10) &&
        !display.accepts(10));
    check(await client.setting(7) == 10);
    try {
      await client.setting(7, value: 10);
      throw StateError('write of previous value');
    } on RangeError {/* expected */}
    check(await client.setting(7, value: 75) == 75);
    try {
      await client.setting(1, value: 73);
      throw StateError('invalid step');
    } on RangeError {/* expected */}
    check(await client.setting(1, value: 85) == 85 &&
        await client.setting(1) == 85);
    check(!(await client.activity()).recording);
    await client.startLive();
    check((await client.catalog()).current == 100001);
    final active = await client.activity();
    check(active.recording &&
        active.frames == 21 &&
        active.capture!.startsWith('000b'));
    await client.stopLive();
    check(!(await client.activity()).recording);
  });
  await run('minimal', 4, (c) async {
    try {
      await c.describe();
      throw StateError('optional descriptor');
    } on LxFailure catch (e) {
      check(e.status == LxStatus.unsupported);
    }
    check((await c.state()).percent == 80);
  });
  await run('local-capture', 4, (c) async {
    final a = await c.activity();
    check(
        a.recording && a.frames == 0 && a.capture == null && a.available == 4);
  });
  for (final fault in [
    'bad-text',
    'bad-path',
    'missing',
    'suffix',
    'duplicate',
    'wide',
    'not-aligned',
    'choice-empty',
    'choice-odd',
    'choice-too-many',
    'choice-repeated',
    'choice-step',
    'choice-reversed',
    'elevated',
    'exposed',
    'lie',
    'lease'
  ]) {
    await run(fault, 4, (c) async {
      try {
        await c.describe();
        await c.activity();
        throw StateError(fault);
      } on FormatException {
        check(c.closed);
      }
    });
  }
  print(
      'Product descriptor and activity, restricted settings and malformed replies OK');
}
