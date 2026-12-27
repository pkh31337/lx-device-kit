// SPDX-License-Identifier: Apache-2.0
// The gain between the microphones and the encoder: fixed (a step chosen by the user) or automatic.
//
// Automatic gain follows the people who talk, not the sound as a whole:
//
//   level     how loud each 20 ms frame is where speech is (250 Hz to 3 kHz), before any gain
//   floor     the quietest frame of the last three seconds: the room without speech
//   speech    a frame well above the floor; only such frames move the gain
//   estimate  how loud the talkers are: it rises at a limited pace (a slammed door is over before
//             it has moved far) and comes down slowly while the speech keeps reaching it, so one
//             person's sentences are not pumped up and down; when half a second of speech has
//             stayed well below it, somebody quieter is talking and it comes down within about a
//             second. While nobody speaks it stays where it is: a pause is not filled with
//             amplified room noise
//   gain      what brings the estimate to the target, between 0 and +42 dB, changed smoothly
//             from sample to sample
//   limiter   a frame whose loudest sample would pass -1 dBFS gets less gain for that frame, at
//             once, and the gain comes back over a few hundred milliseconds
//
// Plain C, callable without a hardware driver or operating system.
// Written for 16 kHz samples in frames of 20 ms.
#pragma once

#include <stddef.h>
#include <stdint.h>

#define AGC_SAMPLE_RATE      16000
#define AGC_TARGET_DB        (-22.0f)   // where the estimate of the talkers' level is brought to, dBFS
#define AGC_GAIN_MIN_DB      0.0f
#define AGC_GAIN_MAX_DB      42.0f      // the top step of the fixed gain
#define AGC_START_DB         24.0f      // until somebody has spoken: the default of the fixed gain
#define AGC_SPEECH_OVER_DB   8.0f       // a frame this far above the room counts as speech ...
#define AGC_SPEECH_MIN_DB    (-75.0f)   // ... if it is at least this loud
#define AGC_ATTACK           0.12f      // share of the way up the estimate goes in one frame ...
#define AGC_ATTACK_MAX_DB    0.5f       // ... but never more than this (25 dB a second)
#define AGC_RELEASE          0.0066f    // share of the way down in one frame of speech (3 s) ...
#define AGC_NEAR_DB          3.0f       // ... while speech keeps coming this close to the estimate;
#define AGC_HOLD_FRAMES      25         // after half a second of speech that stays below that,
#define AGC_RELEASE_FAST     0.04f      // somebody quieter is talking: down in earnest (0.5 s)
#define AGC_LIMIT_PEAK       29204.0f   // -1 dBFS
#define AGC_LIMIT_DECAY      0.85f      // what is left of the limiter's cut after one frame (0.12 s)
#define AGC_WARMUP_FRAMES    25         // half a second before the room is known well enough
#define AGC_BLOCK_FRAMES     10         // the floor is kept as the quietest frame of 200 ms stretches,
#define AGC_BLOCKS           15         // fifteen of them: three seconds

typedef struct {
    float b0, b1, b2, a1, a2;
    float z1, z2;
} agc_biquad_t;

typedef struct {
    agc_biquad_t high, low;             // 250 Hz to 3 kHz, for measuring only
    float speech_db;                    // how loud the talkers are, before gain
    float noise_db;                     // the room without speech, before gain
    float limit_db;                     // what the limiter takes off at the moment
    float applied;                      // the gain at the last sample of the last frame, as a factor
    float gain_db;                      // the same in dB
    float block_min[AGC_BLOCKS];
    float current_min;
    uint8_t block_at, block_frames;
    uint16_t below;                     // frames of speech in a row that stayed well below the estimate
    uint32_t frames;
} agc_t;

// Starts afresh with [start_gain_db] of gain (AGC_START_DB, or the gain that was in use).
void agc_init(agc_t *a, float start_gain_db);

// One frame through the automatic gain. [sum] holds the two microphones added together with
// their DC removed (so twice their average), [out] receives 16-bit samples. [peak] is raised to
// the largest magnitude written. Returns how many samples had to be cut off at full scale.
unsigned agc_process(agc_t *a, const int32_t *sum, int16_t *out, size_t n, int16_t *peak);

// One frame through the fixed gain: step 0 mutes, steps 1 to 8 are 0, 6, 12 ... 42 dB. This is
// the firmware's arithmetic from before there was an automatic gain, sample for sample.
unsigned agc_fixed(const int32_t *sum, int16_t *out, size_t n, uint8_t step, int16_t *peak);
