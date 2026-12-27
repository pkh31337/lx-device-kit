// SPDX-License-Identifier: Apache-2.0
#ifndef LX_BLE_H
#define LX_BLE_H
// Byte order expected by NimBLE. UUIDs in conventional notation are in protocol/profile.json.
#define LX_UUID_LE(selector) 0x9d,0xb0,0xc2,0x88,0x8a,0xd7,0x6c,0xb6,0x3b,0x4e,0x1a,0x61,selector,0xd3,0x2c,0x5f
#define LX_SERVICE 0x56
#define LX_BOOTSTRAP 0x57
#define LX_RX 0x58
#define LX_TX 0x59
#define LX_PREVIOUS 0x5a
#define LX_HANDOFF 0x5b
// 'L','X', major, required flags (none), maximum inbound fragment (network order).
#define LX_BOOT_BYTES 0x4c,0x58,0x02,0x00,0x02,0x00
#endif
