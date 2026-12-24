// SPDX-License-Identifier: Apache-2.0
import 'dart:async';
import 'dart:collection';
import 'dart:io';
import 'dart:math';
import 'dart:typed_data';

/// Adapt an ordered, acknowledged byte stream to the Dart TLS engine. No IP listener.
/// One outbound fragment is in flight. Neither indication nor write boundaries are frames.
final class ByteSocket extends Stream<RawSocketEvent> implements RawSocket {
  ByteSocket(Stream<List<int>> input, this._send, this.fragment) {
    RangeError.checkValueInInterval(fragment, 1, 512);
    _input = input.listen(
        (data) {
          if (_closed || data.isEmpty) return;
          if (_count + data.length > 65536) {
            _error(const FormatException('encrypted backlog'));
            return;
          }
          _queue.add(Uint8List.fromList(data));
          _count += data.length;
          _pump();
        },
        onError: _error,
        onDone: () {
          _ended = true;
          _pump();
        });
  }

  final Future<void> Function(Uint8List) _send;
  final int fragment;
  final _events = StreamController<RawSocketEvent>();
  final _queue = Queue<Uint8List>();
  StreamSubscription<List<int>>? _input;
  int _count = 0;
  bool _closed = false, _ended = false, _reported = false;
  bool _reading = false, _writing = false, _busy = false, _scheduled = false;
  bool _outputClosed = false;

  void _error(Object e, [StackTrace? stack]) {
    if (_closed) return;
    _events.addError(e, stack);
    unawaited(close());
  }

  void _pump() {
    if (_closed || _scheduled) return;
    _scheduled = true;
    scheduleMicrotask(() {
      _scheduled = false;
      if (_closed) return;
      if (_reading && _count > 0) _events.add(RawSocketEvent.read);
      if (_count == 0 && _ended && !_reported) {
        _reported = true;
        _events.add(RawSocketEvent.readClosed);
      }
      if (_writing && !_busy && !_outputClosed) {
        _writing = false;
        _events.add(RawSocketEvent.write);
      }
    });
  }

  @override
  bool get readEventsEnabled => _reading;
  @override
  set readEventsEnabled(bool enabled) {
    _reading = enabled;
    if (enabled) _pump();
  }

  @override
  bool get writeEventsEnabled => _writing;
  @override
  set writeEventsEnabled(bool enabled) {
    _writing = enabled;
    if (enabled) _pump();
  }

  @override
  StreamSubscription<RawSocketEvent> listen(
          void Function(RawSocketEvent)? onData,
          {Function? onError,
          void Function()? onDone,
          bool? cancelOnError}) =>
      _events.stream.listen(onData,
          onError: onError, onDone: onDone, cancelOnError: cancelOnError);

  @override
  int available() => _count;

  @override
  Uint8List? read([int? len]) {
    if (_closed || _count == 0 || len == 0) return null;
    final n = min(len ?? _count, _count);
    final data = Uint8List(n);
    int offset = 0;
    while (offset < n) {
      final next = _queue.removeFirst();
      final size = min(n - offset, next.length);
      data.setRange(offset, offset + size, next);
      offset += size;
      if (size < next.length)
        _queue.addFirst(Uint8List.sublistView(next, size));
    }
    _count -= n;
    if (_count > 0 || _ended) _pump();
    return data;
  }

  @override
  int write(List<int> buffer, [int offset = 0, int? count]) {
    if (_closed || _outputClosed) throw const SocketException('stream closed');
    if (_busy) return 0;
    final n = min(count ?? buffer.length - offset, fragment);
    if (n == 0) return 0;
    final bytes = Uint8List(n)..setRange(0, n, buffer, offset);
    _busy = true;
    Future.sync(() => _send(bytes)).then((_) {
      _busy = false;
      _pump();
    }, onError: _error);
    return n;
  }

  @override
  Future<RawSocket> close() async {
    if (!_closed) {
      _closed = true;
      _queue.clear();
      _count = 0;
      _events.add(RawSocketEvent.closed);
      unawaited(_events.close());
      await _input?.cancel();
    }
    return this;
  }

  @override
  void shutdown(SocketDirection direction) {
    if (direction != SocketDirection.receive) _outputClosed = true;
    if (direction != SocketDirection.send) unawaited(close());
  }

  // RawSecureSocket uses the address as a placeholder for the TLS host only.
  @override
  InternetAddress get address => InternetAddress.loopbackIPv4;
  @override
  InternetAddress get remoteAddress => address;
  @override
  int get port => 443;
  @override
  int get remotePort => 443;
  @override
  bool setOption(SocketOption option, bool enabled) => false;
  @override
  Uint8List getRawOption(RawSocketOption option) =>
      throw UnsupportedError('IP');
  @override
  void setRawOption(RawSocketOption option) => throw UnsupportedError('IP');
  @override
  SocketMessage? readMessage([int? count]) =>
      throw UnsupportedError('datagrams');
  @override
  int sendMessage(List<SocketControlMessage> controls, List<int> data,
          [int offset = 0, int? count]) =>
      throw UnsupportedError('datagrams');
}
