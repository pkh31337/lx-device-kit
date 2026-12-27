// SPDX-License-Identifier: Apache-2.0
// Public, certificate-bound USB setup codes. Not a grant, secret, or signature.
#pragma once
#include "lx_profile.h"
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
enum {LX_REQUEST_TEXT=49, LX_REPLY_ROOM=141};
// Accept exactly "LX2:P:" and a canonical 32-byte public phone fingerprint.
// Pass a length excluding the console line ending. Never echo invalid input.
bool lx_phone_request(const char *,size_t n,uint8_t phone[32]);
// Format a reply only after a successful local lx_link_prepare(). A null
// image is for a confirmed device. A trial carries the measured image digest.
bool lx_device_reply(char text[LX_REPLY_ROOM],const uint8_t phone[32],
                     const uint8_t device[32],uint32_t rights,const uint8_t *image);
#ifdef __cplusplus
}
#endif
