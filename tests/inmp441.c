// SPDX-License-Identifier: Apache-2.0
#include "../examples/esp32s3/main/inmp441.h"
#include <assert.h>
int main(void) {
    uint32_t words[640];
    int16_t samples[322] = {0};
    samples[321]=13;
    for (unsigned block=0;block<205;block++) {
        for(unsigned i=0;i<320;i++) {
            words[i*2]=((320*block+i)<<16) | 0xa5ff;
            words[i*2+1]=~words[i*2];
        }
        lx_inmp441_left(words, samples+1, 320);
        for(unsigned i=0;i<320;i++) {
            int32_t high=(int32_t)((320*block+i)&65535);
            assert(samples[i+1]==(high>=32768 ? high-65536 : high));
        }
        assert(samples[0]==0 && samples[321]==13);
    }
    return 0;
}
