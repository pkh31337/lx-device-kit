// SPDX-License-Identifier: Apache-2.0
#include "agc.h"

#include <math.h>
#include <string.h>

#define PI_F        3.14159265f
#define LEVEL_MIN   (-100.0f)           // what digital silence counts as
#define FLOOR_UNSET 100.0f              // no frame is this loud

// Second-order Butterworth sections (the "cookbook" forms), high-pass or low-pass at [hz].
static void biquad_set(agc_biquad_t *q, float hz, int high_pass)
{
    const float w = 2.0f * PI_F * hz / AGC_SAMPLE_RATE;
    const float c = cosf(w);
    const float alpha = sinf(w) / (2.0f * 0.70710678f);
    const float a0 = 1.0f + alpha;
    if (high_pass) {
        q->b0 = (1.0f + c) / 2.0f / a0;
        q->b1 = -(1.0f + c) / a0;
    } else {
        q->b0 = (1.0f - c) / 2.0f / a0;
        q->b1 = (1.0f - c) / a0;
    }
    q->b2 = q->b0;
    q->a1 = -2.0f * c / a0;
    q->a2 = (1.0f - alpha) / a0;
    q->z1 = q->z2 = 0.0f;
}

static inline float biquad_run(agc_biquad_t *q, float x)
{
    const float y = q->b0 * x + q->z1;
    q->z1 = q->b1 * x - q->a1 * y + q->z2;
    q->z2 = q->b2 * x - q->a2 * y;
    return y;
}

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

void agc_init(agc_t *a, float start_gain_db)
{
    memset(a, 0, sizeof(*a));
    biquad_set(&a->high, 250.0f, 1);
    biquad_set(&a->low, 3000.0f, 0);
    start_gain_db = clampf(start_gain_db, AGC_GAIN_MIN_DB, AGC_GAIN_MAX_DB);
    a->speech_db = AGC_TARGET_DB - start_gain_db;
    a->noise_db = LEVEL_MIN;
    a->gain_db = start_gain_db;
    a->applied = powf(10.0f, start_gain_db / 20.0f);
    a->current_min = FLOOR_UNSET;
    for (int i = 0; i < AGC_BLOCKS; i++) {
        a->block_min[i] = FLOOR_UNSET;
    }
}

// The quietest frame of the last three seconds. Speech has dips between its syllables and a
// steady room has none, so this settles on the room whatever its level, also in the middle of talk.
static float floor_follow(agc_t *a, float level)
{
    if (level < a->current_min) {
        a->current_min = level;
    }
    float floor = a->current_min;
    for (int i = 0; i < AGC_BLOCKS; i++) {
        if (a->block_min[i] < floor) {
            floor = a->block_min[i];
        }
    }
    if (++a->block_frames >= AGC_BLOCK_FRAMES) {
        a->block_min[a->block_at] = a->current_min;
        a->block_at = (uint8_t)((a->block_at + 1) % AGC_BLOCKS);
        a->block_frames = 0;
        a->current_min = FLOOR_UNSET;
    }
    return floor;
}

unsigned agc_process(agc_t *a, const int32_t *sum, int16_t *out, size_t n, int16_t *peak)
{
    if (n == 0) {
        return 0;
    }
    // how loud the frame is where speech is, and its largest sample over the whole band
    float energy = 0.0f;
    int32_t top = 0;
    for (size_t i = 0; i < n; i++) {
        const float x = (float)sum[i] * (0.5f / 32768.0f);
        const float band = biquad_run(&a->low, biquad_run(&a->high, x));
        energy += band * band;
        const int32_t mag = sum[i] < 0 ? -sum[i] : sum[i];
        if (mag > top) {
            top = mag;
        }
    }
    float level = 10.0f * log10f(energy / (float)n + 1e-10f);
    if (!(level > LEVEL_MIN)) {                                  // also catches a filter gone wrong
        level = LEVEL_MIN;
        a->high.z1 = a->high.z2 = a->low.z1 = a->low.z2 = 0.0f;
    }

    a->noise_db = floor_follow(a, level);
    a->frames++;
    const int speech = a->frames > AGC_WARMUP_FRAMES
                       && level >= a->noise_db + AGC_SPEECH_OVER_DB && level >= AGC_SPEECH_MIN_DB;
    if (speech) {
        const float d = level - a->speech_db;
        if (d >= -AGC_NEAR_DB) {
            a->below = 0;
        } else if (a->below < AGC_HOLD_FRAMES) {
            a->below++;
        }
        if (d > 0.0f) {
            const float up = d * AGC_ATTACK;
            a->speech_db += up > AGC_ATTACK_MAX_DB ? AGC_ATTACK_MAX_DB : up;
        } else {
            a->speech_db += d * (a->below >= AGC_HOLD_FRAMES ? AGC_RELEASE_FAST : AGC_RELEASE);
        }
        // kept inside what the gain can follow, so that nothing has to be unwound later
        a->speech_db = clampf(a->speech_db, AGC_TARGET_DB - AGC_GAIN_MAX_DB, AGC_TARGET_DB - AGC_GAIN_MIN_DB);
    }

    const float wanted_db = AGC_TARGET_DB - a->speech_db;
    a->limit_db *= AGC_LIMIT_DECAY;
    if (a->limit_db < 0.05f) {
        a->limit_db = 0.0f;
    }
    float g0 = a->applied;
    float g1 = powf(10.0f, (wanted_db - a->limit_db) / 20.0f);
    const float loudest = (float)top * 0.5f;
    if (loudest * (g0 > g1 ? g0 : g1) > AGC_LIMIT_PEAK) {
        // The whole frame is known before any of it is written, so it never passes the limit.
        const float cap = AGC_LIMIT_PEAK / loudest;
        if (g0 > cap) {
            g0 = cap;
        }
        if (g1 > cap) {
            g1 = cap;
        }
        a->limit_db = wanted_db - 20.0f * log10f(g1);
    }

    // from the gain of the last sample to this frame's, in equal steps: no jump to be heard
    const float step = (g1 - g0) / (float)n;
    float g = g0;
    unsigned clipped = 0;
    int16_t pk = *peak;
    for (size_t i = 0; i < n; i++) {
        g += step;
        const float f = (float)sum[i] * 0.5f * g;
        int32_t v = (int32_t)(f < 0.0f ? f - 0.5f : f + 0.5f);
        if (v > INT16_MAX) {
            v = INT16_MAX;
            clipped++;
        } else if (v < INT16_MIN) {
            v = INT16_MIN;
            clipped++;
        }
        out[i] = (int16_t)v;
        const int16_t mag = (int16_t)(v < 0 ? (v == INT16_MIN ? INT16_MAX : -v) : v);
        if (mag > pk) {
            pk = mag;
        }
    }
    *peak = pk;
    a->applied = g1;
    a->gain_db = 20.0f * log10f(g1);
    return clipped;
}

unsigned agc_fixed(const int32_t *sum, int16_t *out, size_t n, uint8_t step, int16_t *peak)
{
    const int32_t gain = step ? (1 << (step - 1)) : 0;          // 0, 6, 12 ... 42 dB
    unsigned clipped = 0;
    int16_t pk = *peak;
    for (size_t i = 0; i < n; i++) {
        int32_t v = (int32_t)(((int64_t)sum[i] * gain) >> 1);    // >> 1: average of the two microphones
        if (v > INT16_MAX) {
            v = INT16_MAX;
            clipped++;
        } else if (v < INT16_MIN) {
            v = INT16_MIN;
            clipped++;
        }
        out[i] = (int16_t)v;
        const int16_t mag = (int16_t)(v < 0 ? (v == INT16_MIN ? INT16_MAX : -v) : v);
        if (mag > pk) {
            pk = mag;
        }
    }
    *peak = pk;
    return clipped;
}
