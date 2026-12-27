// SPDX-License-Identifier: Apache-2.0
#include "pcm.h"

#include <string.h>

bool lx_pcm_open(lx_pcm *q, lx_pcm_map map)
{
    *q = (lx_pcm){0};
    if (!map.qualified || (map.channels != 2 && map.channels != LX_CHANNELS) ||
        (map.first_mic != 0 && map.first_mic != 2) || map.first_mic >= map.channels) return false;
    unsigned used = 0;
    for (unsigned i = 0; i < map.channels; ++i) {
        unsigned lane = map.slot[i];
        if (lane >= map.channels || (used & (1u << lane))) return false;
        used |= 1u << lane;
    }
    q->map = map;
    q->active = true;
    return true;
}

static int32_t sample(const lx_pcm *q, unsigned mic)
{
    const uint8_t *p = q->partial + 2u * q->map.slot[mic];
    int32_t unsigned_word = (int32_t)p[0] + 256 * (int32_t)p[1];
    return unsigned_word >= 32768 ? unsigned_word - 65536 : unsigned_word;
}

size_t lx_pcm_take(lx_pcm *q, const uint8_t *bytes, size_t count)
{
    if (!q->active || q->closed || !bytes) return 0;
    size_t used = 0, stride = 2u * q->map.channels;
    while (used < count && q->valid < LX_SAMPLES) {
        size_t n = stride - q->pending;
        if (n > count - used) n = count - used;
        memcpy(q->partial + q->pending, bytes + used, n);
        used += n;
        q->pending += n;
        if (q->pending == stride) {
            q->sum[q->valid++] = sample(q, q->map.first_mic) + sample(q, q->map.first_mic + 1);
            q->pending = 0;
        }
    }
    return used;
}

bool lx_pcm_ready(const lx_pcm *q)
{
    return q->active && q->valid && (q->closed || q->valid == LX_SAMPLES);
}

bool lx_pcm_release(lx_pcm *q)
{
    if (!lx_pcm_ready(q) || q->first_sample > UINT64_MAX - q->valid) return false;
    q->first_sample += q->valid;
    q->valid = 0;
    return true;
}

void lx_pcm_close(lx_pcm *q, bool overrun)
{
    if (!q->active || q->closed) return;
    q->closed = true;
    q->discontinuity = overrun || q->pending != 0;
}
