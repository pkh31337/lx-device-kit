// SPDX-License-Identifier: Apache-2.0
#include "lx_handoff.h"
#include <string.h>

static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static bool usable(const uint8_t *id) { return id && memcmp(id,(uint8_t[32]){0},32); }

bool lx_phone_request(const char *text,size_t n,uint8_t phone[32]) {
    if (!phone) return false;
    memset(phone,0,32);
    if (!text || n!=LX_REQUEST_TEXT || memcmp(text,"LX2:P:",6)) return false;
    uint8_t pin[32];
    unsigned rest=0, bits=0, at=0;
    for (size_t i=6;i<n;i++) {
        const char *digit=strchr(alphabet,(unsigned char)text[i]);
        if (!digit || !*digit) return false;
        rest=(rest<<6)|(unsigned)(digit-alphabet);
        bits+=6;
        if (bits>=8) {
            bits-=8;
            if (at>=sizeof pin) return false;
            pin[at++]=(uint8_t)(rest>>bits);
            rest&=(1u<<bits)-1;
        }
    }
    if (at!=sizeof pin || rest || !usable(pin)) return false;
    memcpy(phone,pin,32);
    return true;
}

bool lx_device_reply(char text[LX_REPLY_ROOM],const uint8_t phone[32],
                     const uint8_t device[32],uint32_t rights,const uint8_t *image) {
    if (!text) return false;
    text[0]=0;
    if (!usable(phone) || !usable(device) || !memcmp(phone,device,32) ||
        !rights || (rights&~LX_KNOWN) || (image && !usable(image))) return false;
    uint8_t data[100];
    memcpy(data,phone,32);
    memcpy(data+32,device,32);
    for (int i=0;i<4;i++) data[64+i]=(uint8_t)(rights>>(24-i*8));
    if (image) memcpy(data+68,image,32);
    memcpy(text,"LX2:D:",6);
    unsigned rest=0,bits=0,at=6;
    for (size_t i=0;i<(image?100u:68u);i++) {
        rest=(rest<<8)|data[i];
        bits+=8;
        while (bits>=6) {
            bits-=6;
            text[at++]=alphabet[(rest>>bits)&63];
        }
        rest&=(1u<<bits)-1;
    }
    if (bits) text[at++]=alphabet[rest<<(6-bits)];
    text[at]=0;
    return true;
}
