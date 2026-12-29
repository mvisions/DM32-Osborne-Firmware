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

// Osborne TETRA receive: integrate the wide-tap FM discriminator, sample at 18 ksymbol/s, and differentially decode.
#include <string.h>

#include "tetra_fm.h"

#define TETRA_PHASE_ONE       0x100000000ULL
#define TETRA_DC_SHIFT        10 // about 32 ms at 32 ksample/s

_Static_assert(TETRA_FM_SAMPLE_RATE_HZ * TETRA_FM_SYMBOL_PERIOD_DEN ==
                   TETRA_FM_SYMBOL_RATE_HZ * TETRA_FM_SYMBOL_PERIOD_NUM,
               "TETRA symbol period ratio");

bool tetra_fm_reset(tetra_fm_t *state, int8_t polarity, uint16_t counts_per_khz, uint32_t offset_q16)
{
    if (!state || ((polarity != 1) && (polarity != -1)) || (counts_per_khz == 0)) {
        return false;
    }
    memset(state, 0, sizeof(*state));
    state->symbol_period_q16 = TETRA_FM_SYMBOL_PERIOD_Q16;
    state->symbol_period_remainder = TETRA_FM_SYMBOL_PERIOD_Q16_REM;
    uint64_t exact_period = ((uint64_t)state->symbol_period_q16 * TETRA_FM_SYMBOL_PERIOD_DEN) +
                            state->symbol_period_remainder;
    uint64_t exact_offset = ((uint64_t)offset_q16 * TETRA_FM_SYMBOL_PERIOD_DEN) % exact_period;
    state->next_symbol_q16 = exact_offset / TETRA_FM_SYMBOL_PERIOD_DEN;
    state->next_symbol_remainder = (uint16_t)(exact_offset % TETRA_FM_SYMBOL_PERIOD_DEN);
    state->counts_per_khz = counts_per_khz;
    state->polarity = polarity;
    state->phase_gain_q32 = (uint32_t)(((TETRA_PHASE_ONE * 1000u) +
                                        ((uint64_t)counts_per_khz * TETRA_FM_SAMPLE_RATE_HZ) / 2u) /
                                       ((uint64_t)counts_per_khz * TETRA_FM_SAMPLE_RATE_HZ));
    return true;
}

static void advance_symbol_clock(tetra_fm_t *state)
{
    uint32_t remainder = (uint32_t)state->next_symbol_remainder + state->symbol_period_remainder;

    state->next_symbol_q16 += state->symbol_period_q16;
    if (remainder >= TETRA_FM_SYMBOL_PERIOD_DEN) {
        state->next_symbol_q16++;
        remainder -= TETRA_FM_SYMBOL_PERIOD_DEN;
    }
    state->next_symbol_remainder = (uint16_t)remainder;
}

void tetra_fm_discontinuity(tetra_fm_t *state, uint64_t missing_samples)
{
    if (!state || !state->symbol_period_q16 || !state->phase_gain_q32) {
        return;
    }
    uint64_t first_sample = state->sample_index_q16 +
                            ((missing_samples + (state->have_sample ? 1u : 0u)) << 16);
    state->sample_index_q16 = first_sample;
    state->phase_q32 = 0;
    state->previous_symbol_phase = 0;
    state->previous_frequency = 0;
    state->have_sample = false;
    state->have_symbol = false;

    if (state->next_symbol_q16 < first_sample) {
        uint64_t gap_q16 = first_sample - state->next_symbol_q16;
        uint64_t gap_num = (gap_q16 * TETRA_FM_SYMBOL_PERIOD_DEN) - state->next_symbol_remainder;
        uint64_t period_num = ((uint64_t)state->symbol_period_q16 * TETRA_FM_SYMBOL_PERIOD_DEN) +
                              state->symbol_period_remainder;
        uint64_t periods = (gap_num + period_num - 1u) / period_num;
        uint64_t remainder = state->next_symbol_remainder + (periods * state->symbol_period_remainder);

        state->next_symbol_q16 += (periods * state->symbol_period_q16) +
                                  (remainder / TETRA_FM_SYMBOL_PERIOD_DEN);
        state->next_symbol_remainder = (uint16_t)(remainder % TETRA_FM_SYMBOL_PERIOD_DEN);
    }
}

static int32_t remove_dc(tetra_fm_t *state, int32_t sample)
{
    int32_t sample_q8 = sample * 256;

    state->dc_q8 += (sample_q8 - state->dc_q8) >> TETRA_DC_SHIFT;
    return sample - (state->dc_q8 >> 8);
}

uint32_t tetra_fm_process(tetra_fm_t *state, const int16_t *samples, uint32_t count, uint32_t *phase_steps,
                          uint32_t *symbol_at_q4, uint32_t capacity)
{
    uint32_t written = 0;

    if (!state || !samples || (!phase_steps && capacity) || !state->symbol_period_q16 || !state->phase_gain_q32) {
        return 0;
    }
    for (uint32_t i = 0; i < count; i++) {
        int32_t frequency = remove_dc(state, (int32_t)samples[i] * state->polarity);
        if (!state->have_sample) {
            state->previous_frequency = frequency;
            state->have_sample = true;
            continue;
        }

        uint32_t previous_phase = state->phase_q32;
        uint64_t previous_index = state->sample_index_q16;
        int32_t average = (state->previous_frequency + frequency) / 2;
        int64_t increment = (int64_t)average * state->phase_gain_q32;
        state->phase_q32 += (uint32_t)increment;
        state->sample_index_q16 += 1u << 16;

        while ((state->next_symbol_q16 < state->sample_index_q16) ||
               ((state->next_symbol_q16 == state->sample_index_q16) && (state->next_symbol_remainder == 0))) {
            uint64_t fraction_num = ((state->next_symbol_q16 - previous_index) * TETRA_FM_SYMBOL_PERIOD_DEN) +
                                    state->next_symbol_remainder;
            uint64_t fraction_den = (uint64_t)TETRA_FM_SYMBOL_PERIOD_DEN << 16;
            int32_t sample_phase_delta = (int32_t)(state->phase_q32 - previous_phase);
            int32_t phase_offset = (int32_t)(((int64_t)sample_phase_delta * (int64_t)fraction_num) /
                                             (int64_t)fraction_den);
            uint32_t symbol_phase = previous_phase + (uint32_t)phase_offset;

            if (state->have_symbol && (written < capacity)) {
                phase_steps[written] = symbol_phase - state->previous_symbol_phase;
                if (symbol_at_q4) {
                    symbol_at_q4[written] = (uint32_t)(state->next_symbol_q16 >> 12);
                }
                written++;
            }
            state->previous_symbol_phase = symbol_phase;
            state->have_symbol = true;
            advance_symbol_clock(state);
        }
        state->previous_frequency = frequency;
    }
    return written;
}

uint8_t osborne_tetra_fm_dibit(uint32_t phase_step_q32)
{
    return tetra_fm_phase_quadrant_dibit((uint8_t)(phase_step_q32 >> 30));
}

uint8_t tetra_fm_rotate_dibit(uint8_t dibit, uint8_t phase_rotation)
{
    if (dibit > 3) {
        return 0xFF;
    }
    return tetra_fm_phase_quadrant_dibit(tetra_fm_phase_quadrant_dibit(dibit) + phase_rotation);
}

uint16_t tetra_fm_confidence_q15(uint32_t phase_step_q32)
{
    const uint32_t ideal_offset = 0x20000000u; // 45 degrees inside each 90 degree decision sector
    uint32_t within_sector = phase_step_q32 & 0x3FFFFFFFu;
    uint32_t distance = (within_sector > ideal_offset) ? (within_sector - ideal_offset) : (ideal_offset - within_sector);

    return (uint16_t)((ideal_offset - distance) >> 14);
}
