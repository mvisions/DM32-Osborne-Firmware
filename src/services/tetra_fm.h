/*
 * Copyright (C) 2026 Junqiang Shi, VA3BPF / BG8AM
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 *    disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following
 *    disclaimer in the documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote
 *    products derived from this software without specific prior written permission.
 *
 * 4. Use of this source code or binary releases for commercial purposes is strictly forbidden without the written
 *    permission of the copyright holder. This includes, without limitation, incorporation in a commercial product or
 *    incorporation into a product or project which allows commercial use.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDER AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// Osborne TETRA receive: equalized FM-discriminator samples to phase transitions (ETSI EN 300 392-2, clauses 5 and 9).
#ifndef DM32_TETRA_FM_H
#define DM32_TETRA_FM_H

#include <stdbool.h>
#include <stdint.h>

#define TETRA_FM_SAMPLE_RATE_HZ 32000u
#define TETRA_FM_SYMBOL_RATE_HZ 18000u
#define TETRA_FM_COUNTS_PER_KHZ 1200u // wide-tap calibration; the board may calibrate within 10 %
#define TETRA_FM_SYMBOL_PERIOD_NUM 16u // 32000 / 18000 reduces exactly to 16 / 9
#define TETRA_FM_SYMBOL_PERIOD_DEN 9u
#define TETRA_FM_SYMBOL_PERIOD_Q16_NUM ((uint64_t)TETRA_FM_SYMBOL_PERIOD_NUM << 16)
#define TETRA_FM_SYMBOL_PERIOD_Q16 \
    ((uint32_t)(TETRA_FM_SYMBOL_PERIOD_Q16_NUM / TETRA_FM_SYMBOL_PERIOD_DEN))
#define TETRA_FM_SYMBOL_PERIOD_Q16_REM \
    ((uint16_t)(TETRA_FM_SYMBOL_PERIOD_Q16_NUM % TETRA_FM_SYMBOL_PERIOD_DEN))

static inline uint8_t tetra_fm_phase_quadrant_dibit(uint8_t quadrant)
{
    static const uint8_t mapping[4] = {0, 1, 3, 2}; // Table 5.1; this permutation is its own inverse

    return mapping[quadrant & 3u];
}

typedef struct {
    uint32_t phase_q32;              // integrated phase in turns, modulo 1
    uint32_t previous_symbol_phase;  // the last phase sampled at the symbol clock
    uint64_t sample_index_q16;       // sample-clock position, Q16
    uint64_t next_symbol_q16;        // next symbol-clock position, Q16
    uint32_t symbol_period_q16;      // 32 ksample/s divided by 18 ksymbol/s
    uint16_t symbol_period_remainder; // fractional Q16 numerator, denominator TETRA_FM_SYMBOL_PERIOD_DEN
    uint16_t next_symbol_remainder;   // accumulated period remainder
    uint32_t phase_gain_q32;         // turns per discriminator count
    int32_t dc_q8;                   // slow carrier-offset estimate, Q8
    int32_t previous_frequency;
    uint16_t counts_per_khz;
    int8_t polarity;
    bool have_sample;
    bool have_symbol;
} tetra_fm_t;

// Samples must be normalized to counts_per_khz. This stage does not equalize the wide tap or acquire timing; the caller
// supplies polarity (+1 or -1) and the initial symbol-clock phase in offset_q16.
bool tetra_fm_reset(tetra_fm_t *state, int8_t polarity, uint16_t counts_per_khz, uint32_t offset_q16);
// Call before the first block after a known gap. Skips missing wide-tap samples, resets differential history, and keeps
// the rational symbol clock aligned to the continuous RF sample clock.
void tetra_fm_discontinuity(tetra_fm_t *state, uint64_t missing_samples);
// Output phase differences are unsigned Q0.32 turns; optional symbol_at_q4 gives each symbol's Q4 sample position
// since reset (low 32 bits, matching afrx_sample_us()). Returns the number written (excess symbols are dropped).
uint32_t tetra_fm_process(tetra_fm_t *state, const int16_t *samples, uint32_t count, uint32_t *phase_steps,
                          uint32_t *symbol_at_q4, uint32_t capacity);
// EN 300 392-2 table 5.1: returns the mapped dibit (00, 01, 11, 10); use tetra_fm_confidence_q15() for a soft score.
uint8_t osborne_tetra_fm_dibit(uint32_t phase_step_q32);
// Rotate a dibit by 0..3 quadrants of residual differential phase, using the same table as tetra_fm_dibit().
uint8_t tetra_fm_rotate_dibit(uint8_t dibit, uint8_t phase_rotation);
// Distance from the nearest π/4-DQPSK decision boundary, Q1.15-like unsigned score: 0 at a boundary, 0x8000 at an
// ideal constellation point. Useful for weighted burst synchronization and soft channel decoding.
uint16_t tetra_fm_confidence_q15(uint32_t phase_step_q32);

#endif
