// SPDX-License-Identifier: Apache-2.0
// Local network offer inside an authenticated session. This subformat has its own version.
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define WIFI_INFO           0x0A
#define WIFI_WIRE_VERSION   1
#define WIFI_SSID_MAX       16
#define WIFI_PASS_LEN       16
#define WIFI_TOKEN_LEN      16
#define WIFI_BSSID_LEN      6
#define WIFI_INFO_MAX       (3 + WIFI_SSID_MAX + WIFI_PASS_LEN + WIFI_BSSID_LEN + 4 + 2 + WIFI_TOKEN_LEN)
#define WIFI_PORT           4717

typedef struct {
    char     ssid[WIFI_SSID_MAX + 1];
    char     pass[WIFI_PASS_LEN + 1];
    uint8_t  bssid[WIFI_BSSID_LEN];
    uint8_t  ip[4];                              // as it is written: 192, 168, 4, 1
    uint16_t port;
    uint8_t  token[WIFI_TOKEN_LEN];
} wifi_info_t;

// The frame that says where to connect. Returns its length, 0 when [room] is too small or the
// name or passphrase is not of the length it must have.
size_t wifi_pack_info(uint8_t *out, size_t room, const wifi_info_t *info);

// Existing wire formatter. Only the final three bytes are used.
void wifi_make_ssid(char out[WIFI_SSID_MAX + 1], const uint8_t mac[6]);

// One name per AP lifetime, never per socket. Supply independent random bytes and
// a zero-initialized per-radio state. Keep the actual BSSID in the offer.
void wifi_fresh_ssid(char out[WIFI_SSID_MAX + 1], const uint8_t random[3], uint32_t *previous);

// A passphrase from ten random bytes: 16 characters of a-z and 2-7 (no look-alikes to mistype,
// though nobody types it).
void wifi_make_pass(char out[WIFI_PASS_LEN + 1], const uint8_t random[10]);
#ifdef __cplusplus
}
#endif
