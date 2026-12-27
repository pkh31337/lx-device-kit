// SPDX-License-Identifier: Apache-2.0
import 'dart:math';

abstract final class LxGatt {
  static const service = '5f2cd356-611a-4e3b-b66c-d78a88c2b09d';
  static const bootstrap = '5f2cd357-611a-4e3b-b66c-d78a88c2b09d';
  static const rx = '5f2cd358-611a-4e3b-b66c-d78a88c2b09d';
  static const tx = '5f2cd359-611a-4e3b-b66c-d78a88c2b09d';
  static const previous = '5f2cd35a-611a-4e3b-b66c-d78a88c2b09d';
  static const handoff = '5f2cd35b-611a-4e3b-b66c-d78a88c2b09d';
  static int fragment(List<int> data, {int mtu = 23}) {
    if (data.length != 6 ||
        data[0] != 76 ||
        data[1] != 88 ||
        data[2] != 2 ||
        data[3] != 0) {
      throw const FormatException('bootstrap');
    }
    final offered = data[4] * 256 + data[5];
    if (offered < 20 || offered > 512 || mtu < 23)
      throw const FormatException('ATT');
    return min(mtu - 3, offered);
  }
}
