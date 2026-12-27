// SPDX-License-Identifier: Apache-2.0
#include "network_info.h"
#include <string.h>

static void ap_put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

size_t wifi_pack_info(uint8_t *out, size_t room, const wifi_info_t *info)
{
    const size_t n = strlen(info->ssid);
    if (n == 0 || n > WIFI_SSID_MAX || strlen(info->pass) != WIFI_PASS_LEN) {
        return 0;
    }
    const size_t len = 3 + n + WIFI_PASS_LEN + WIFI_BSSID_LEN + 4 + 2 + WIFI_TOKEN_LEN;
    if (room < len) {
        return 0;
    }
    uint8_t *p = out;
    *p++ = WIFI_INFO;
    *p++ = WIFI_WIRE_VERSION;
    *p++ = (uint8_t)n;
    memcpy(p, info->ssid, n);
    p += n;
    memcpy(p, info->pass, WIFI_PASS_LEN);
    p += WIFI_PASS_LEN;
    memcpy(p, info->bssid, WIFI_BSSID_LEN);
    p += WIFI_BSSID_LEN;
    memcpy(p, info->ip, 4);
    p += 4;
    ap_put16(p, info->port);
    p += 2;
    memcpy(p, info->token, WIFI_TOKEN_LEN);
    return len;
}

void wifi_make_ssid(char out[WIFI_SSID_MAX + 1], const uint8_t mac[6])
{
    static const char hex[] = "0123456789abcdef";
    char *p = out;
    *p++ = 'l';
    *p++ = 'x';
    *p++ = '-';
    for (int i = 3; i < 6; i++) {
        *p++ = hex[mac[i] >> 4];
        *p++ = hex[mac[i] & 15];
    }
    *p = '\0';
}

void wifi_fresh_ssid(char out[WIFI_SSID_MAX + 1], const uint8_t random[3], uint32_t *previous)
{
    uint32_t name = ((uint32_t)random[0] << 16) | ((uint32_t)random[1] << 8) | random[2];
    // Store name + 1 so zero means "no previous offer". Never loop waiting for entropy.
    if (*previous == name + 1) name = (name + 1) & 0xffffff;
    *previous = name + 1;
    const uint8_t suffix[6] = {0, 0, 0, (uint8_t)(name >> 16), (uint8_t)(name >> 8), (uint8_t)name};
    wifi_make_ssid(out, suffix);
}

void wifi_make_pass(char out[WIFI_PASS_LEN + 1], const uint8_t random[10])
{
    // base32: five bits a character, 80 bits in all
    static const char letters[] = "abcdefghijklmnopqrstuvwxyz234567";
    uint32_t bits = 0;
    int have = 0, n = 0;
    for (int i = 0; i < 10; i++) {
        bits = (bits << 8) | random[i];
        have += 8;
        while (have >= 5) {
            out[n++] = letters[(bits >> (have - 5)) & 31];
            have -= 5;
        }
    }
    out[n] = '\0';
}
