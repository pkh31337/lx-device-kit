// SPDX-License-Identifier: Apache-2.0
// Each accepted frame is written back from parsed fields. Never echo raw input.
#include "lx_wire.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    uint64_t seq;
    char line[2*(LX_MAX_MESSAGE+1)+1];
    uint8_t bytes[LX_MAX_MESSAGE+1], out[LX_MAX_MESSAGE];
    const char *const args[] = LX_ARG_SHAPES;
    while (scanf("%" SCNu64 " %9218s", &seq, line) == 2) {
        size_t count = strlen(line)/2;
        if (count > sizeof(bytes)) return 2;
        for (size_t i=0;i<count;i++)
            if (sscanf(line+2*i, "%2hhx", &bytes[i]) != 1) return 2;
        lx_request q;
        if (!lx_decode(&q, bytes, count, seq)) {
            puts("-");
            continue;
        }
        const char *shape = q.op < sizeof(args)/sizeof(*args) ? args[q.op] : "";
        lx_writer w = {out,0,false};
        lx_array(&w, (unsigned)strlen(shape)+3);
        lx_uint(&w, LX_WIRE);
        lx_uint(&w, q.seq);
        lx_uint(&w, q.op);
        for (unsigned i=0;shape[i];i++) {
            if (shape[i]=='u') lx_uint(&w,q.arg[i]);
            else if (shape[i]=='i') lx_bytes(&w,q.id,16);
            else lx_bytes(&w,q.blob,q.size);
        }
        if (w.failed) return 3;
        for (size_t i=0;i<w.used;i++) printf("%02x",out[i]);
        putchar('\n');
    }
    return 0;
}
