// SPDX-License-Identifier: Apache-2.0
// Padded 20 ms mono Opus silence at a fixed 24 kbit/s. No audio device required.
#include "ogg_opus.h"
#include <stdio.h>
#include <stdlib.h>

static int save(void *stream, const void *p, size_t n) {
    return fwrite(p,1,n,stream) != n;
}
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const uint8_t packet[60] = {0xfb, 0x41, 55, 0xff, 0xfe};
    unsigned long n = strtoul(argv[2], NULL, 10);
    if (!n || n > 8u*3600*50) return 3;
    FILE *f = fopen(argv[1], "wb");
    if (!f) return 4;
    ogg_opus_t stream;
    if (ogg_opus_begin(&stream, save, f, 0x4c580000u, 312, 16000, 50)) return 5;
    for (unsigned i=0; i<n; ++i)
        if (ogg_opus_write(&stream, packet, sizeof(packet))) return 6;
    if (ogg_opus_end(&stream)) return 7;
    if (stream.granule != n*960) return 8;
    return fclose(f) != 0;
}
