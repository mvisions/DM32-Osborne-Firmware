/*
 * Copyright (C) 2026 Junqiang Shi, VA3BPF / BG8AM
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 *    disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
 *    following disclaimer in the documentation and/or other materials provided with the distribution.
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
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER AND CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// Generic soft correlation for the known TETRA synchronization dibits supplied by the protocol layer.
#include <string.h>

#include "tetra_fm.h"
#include "tetra_sync.h"

#define TETRA_SYNC_MASK (TETRA_SYNC_HISTORY - 1u)
#define TETRA_CONFIDENCE_MAX 0x8000u

static inline uint8_t rotate_pattern_dibit(uint8_t dibit, uint8_t phase_rotation)
{
    return tetra_fm_phase_quadrant_dibit(tetra_fm_phase_quadrant_dibit(dibit) + phase_rotation);
}

_Static_assert((TETRA_SYNC_HISTORY & TETRA_SYNC_MASK) == 0, "sync ring size must be a power of two");

// On-air training patterns from ETSI EN 300 392-2 V3.8.1. NTS3 is split into q11..q22 and q1..q10 fields in the
// downlink burst structure; the burst parser must use the table position when combining the two fields.
static const uint8_t nts1_dibits[11] = {3, 1, 0, 0, 3, 2, 2, 1, 3, 1, 0};
static const uint8_t nts2_dibits[11] = {1, 3, 2, 2, 1, 0, 0, 3, 1, 3, 2};
static const uint8_t nts3_q11_q22_dibits[6] = {0, 1, 2, 2, 3, 1};
static const uint8_t nts3_q1_q10_dibits[5] = {2, 3, 1, 3, 0};
static const uint8_t nts3_q21_q22_dibits[1] = {1};
static const uint8_t nts3_q1_q2_dibits[1] = {2};
static const uint8_t ets_dibits[15] = {2, 1, 3, 1, 0, 0, 3, 2, 2, 1, 3, 1, 0, 0, 3};
static const uint8_t sts_dibits[19] = {3, 0, 0, 1, 2, 1, 3, 0, 3, 2, 2, 1, 3, 0, 0, 1, 2, 1, 3};

const tetra_sync_sequence_t tetra_sync_sequences[TETRA_SYNC_SEQUENCE_COUNT] = {
    {TETRA_SYNC_NTS1, TETRA_SYNC_SEQUENCE_SEARCHABLE, nts1_dibits, sizeof(nts1_dibits)},
    {TETRA_SYNC_NTS2, TETRA_SYNC_SEQUENCE_SEARCHABLE, nts2_dibits, sizeof(nts2_dibits)},
    {TETRA_SYNC_NTS3_Q11_Q22, 0, nts3_q11_q22_dibits, sizeof(nts3_q11_q22_dibits)},
    {TETRA_SYNC_NTS3_Q1_Q10, 0, nts3_q1_q10_dibits, sizeof(nts3_q1_q10_dibits)},
    {TETRA_SYNC_NTS3_Q21_Q22, 0, nts3_q21_q22_dibits, sizeof(nts3_q21_q22_dibits)},
    {TETRA_SYNC_NTS3_Q1_Q2, 0, nts3_q1_q2_dibits, sizeof(nts3_q1_q2_dibits)},
    {TETRA_SYNC_ETS, TETRA_SYNC_SEQUENCE_SEARCHABLE, ets_dibits, sizeof(ets_dibits)},
    {TETRA_SYNC_STS, TETRA_SYNC_SEQUENCE_SEARCHABLE, sts_dibits, sizeof(sts_dibits)},
};

const tetra_sync_occurrence_t tetra_sync_occurrences[TETRA_SYNC_OCCURRENCE_COUNT] = {
    {TETRA_SYNC_BURST_CONTROL_UPLINK, TETRA_SYNC_ETS, 3, 89, 30},
    {TETRA_SYNC_BURST_NORMAL_UPLINK, TETRA_SYNC_NTS1, 5, 221, 22},
    {TETRA_SYNC_BURST_NORMAL_UPLINK, TETRA_SYNC_NTS2, 5, 221, 22},
    {TETRA_SYNC_BURST_NORMAL_CONT_DOWNLINK, TETRA_SYNC_NTS3_Q11_Q22, 7, 1, 12},
    {TETRA_SYNC_BURST_NORMAL_CONT_DOWNLINK, TETRA_SYNC_NTS1, 7, 245, 22},
    {TETRA_SYNC_BURST_NORMAL_CONT_DOWNLINK, TETRA_SYNC_NTS2, 7, 245, 22},
    {TETRA_SYNC_BURST_NORMAL_CONT_DOWNLINK, TETRA_SYNC_NTS3_Q1_Q10, 7, 501, 10},
    {TETRA_SYNC_BURST_SYNC_CONT_DOWNLINK, TETRA_SYNC_NTS3_Q11_Q22, 9, 1, 12},
    {TETRA_SYNC_BURST_SYNC_CONT_DOWNLINK, TETRA_SYNC_STS, 9, 215, 38},
    {TETRA_SYNC_BURST_SYNC_CONT_DOWNLINK, TETRA_SYNC_NTS3_Q1_Q10, 9, 501, 10},
    {TETRA_SYNC_BURST_NORMAL_DISC_DOWNLINK, TETRA_SYNC_NTS3_Q21_Q22, 10, 1, 2},
    {TETRA_SYNC_BURST_NORMAL_DISC_DOWNLINK, TETRA_SYNC_NTS1, 10, 235, 22},
    {TETRA_SYNC_BURST_NORMAL_DISC_DOWNLINK, TETRA_SYNC_NTS2, 10, 235, 22},
    {TETRA_SYNC_BURST_NORMAL_DISC_DOWNLINK, TETRA_SYNC_NTS3_Q1_Q2, 10, 491, 2},
    {TETRA_SYNC_BURST_SYNC_DISC_DOWNLINK, TETRA_SYNC_NTS3_Q21_Q22, 12, 1, 2},
    {TETRA_SYNC_BURST_SYNC_DISC_DOWNLINK, TETRA_SYNC_STS, 12, 205, 38},
    {TETRA_SYNC_BURST_SYNC_DISC_DOWNLINK, TETRA_SYNC_NTS3_Q1_Q2, 12, 491, 2},
};

void tetra_sync_reset(tetra_sync_t *state)
{
    if (state) {
        memset(state, 0, sizeof(*state));
    }
}

bool tetra_sync_patterns_valid(const tetra_sync_pattern_t *patterns, uint32_t pattern_count)
{
    if (!patterns || (pattern_count == 0) || (pattern_count > TETRA_SYNC_MAX_PATTERNS)) {
        return false;
    }
    uint32_t total_dibits = 0;
    for (uint32_t p = 0; p < pattern_count; p++) {
        const tetra_sync_pattern_t *pattern = &patterns[p];

        if (!pattern->dibits || (pattern->length == 0) || (pattern->length > TETRA_SYNC_HISTORY) ||
            (pattern->min_score_q15 > TETRA_CONFIDENCE_MAX) ||
            (pattern->min_mean_confidence_q15 > TETRA_CONFIDENCE_MAX)) {
            return false;
        }
        total_dibits += pattern->length;
        if (total_dibits > TETRA_SYNC_MAX_TOTAL_PATTERN_DIBITS) {
            return false;
        }
        for (uint16_t i = 0; i < pattern->length; i++) {
            if (pattern->dibits[i] > 3) {
                return false;
            }
        }
    }
    return true;
}

uint32_t tetra_sync_build_patterns(tetra_sync_pattern_t *out, uint32_t capacity, uint16_t min_score_q15,
                                   uint16_t min_mean_confidence_q15)
{
    if (!out || (capacity < TETRA_SYNC_CORRELATABLE_SEQUENCE_COUNT) || (min_score_q15 > TETRA_CONFIDENCE_MAX) ||
        (min_mean_confidence_q15 > TETRA_CONFIDENCE_MAX)) {
        return 0;
    }
    uint32_t written = 0;
    for (uint32_t i = 0; i < TETRA_SYNC_SEQUENCE_COUNT; i++) {
        if (!(tetra_sync_sequences[i].flags & TETRA_SYNC_SEQUENCE_SEARCHABLE)) {
            continue;
        }
        if (written >= capacity) {
            return 0;
        }
        out[written++] = (tetra_sync_pattern_t){
            .id = tetra_sync_sequences[i].id,
            .dibits = tetra_sync_sequences[i].dibits,
            .length = tetra_sync_sequences[i].length,
            .min_score_q15 = min_score_q15,
            .min_mean_confidence_q15 = min_mean_confidence_q15,
        };
    }
    return (written == TETRA_SYNC_CORRELATABLE_SEQUENCE_COUNT) ? written : 0;
}

bool tetra_sync_process(tetra_sync_t *state, const uint8_t *dibits, const uint16_t *confidence_q15,
                        const uint32_t *sample_at_q4, uint32_t count, const tetra_sync_pattern_t *patterns,
                        uint32_t pattern_count, tetra_sync_match_t *matches, uint32_t match_capacity,
                        uint32_t *match_count, uint32_t *dropped_count)
{
    if (!match_count || !dropped_count) {
        return false;
    }
    *match_count = 0;
    *dropped_count = 0;
    if (!state || (state->next >= TETRA_SYNC_HISTORY) || (state->count > TETRA_SYNC_HISTORY) ||
        !tetra_sync_patterns_valid(patterns, pattern_count) ||
        ((count > 0) && (!dibits || !confidence_q15 || !sample_at_q4)) || ((match_capacity > 0) && !matches)) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        if ((dibits[i] > 3) || (confidence_q15[i] > TETRA_CONFIDENCE_MAX)) {
            return false;
        }
    }

    for (uint32_t n = 0; n < count; n++) {
        uint16_t newest = state->next;

        state->dibits[newest] = dibits[n];
        state->confidence_q15[newest] = confidence_q15[n];
        state->sample_at_q4[newest] = sample_at_q4[n];
        state->next = (uint16_t)((newest + 1u) & TETRA_SYNC_MASK);
        if (state->count < TETRA_SYNC_HISTORY) {
            state->count++;
        }

        tetra_sync_match_t best_here = {0};
        for (uint32_t p = 0; p < pattern_count; p++) {
            const tetra_sync_pattern_t *pattern = &patterns[p];
            if (state->count < pattern->length) {
                continue;
            }

            uint16_t start = (uint16_t)((state->next + TETRA_SYNC_HISTORY - pattern->length) & TETRA_SYNC_MASK);
            uint32_t total_confidence = 0;
            for (uint16_t j = 0; j < pattern->length; j++) {
                uint16_t at = (uint16_t)((start + j) & TETRA_SYNC_MASK);
                total_confidence += state->confidence_q15[at];
            }
            if (total_confidence == 0) {
                continue;
            }
            uint16_t mean_confidence = (uint16_t)(total_confidence / pattern->length);
            if (mean_confidence < pattern->min_mean_confidence_q15) {
                continue;
            }
            for (uint8_t rotation = 0; rotation < 4; rotation++) {
                uint32_t matched_confidence = 0;
                uint16_t matched_symbols = 0;
                for (uint16_t j = 0; j < pattern->length; j++) {
                    uint16_t at = (uint16_t)((start + j) & TETRA_SYNC_MASK);
                    if (state->dibits[at] == rotate_pattern_dibit(pattern->dibits[j], rotation)) {
                        matched_confidence += state->confidence_q15[at];
                        matched_symbols++;
                    }
                }
                uint16_t score =
                    (uint16_t)(((uint64_t)matched_confidence * TETRA_CONFIDENCE_MAX) / total_confidence);
                bool reject = score < pattern->min_score_q15;
                if (best_here.found && ((score < best_here.score_q15) ||
                                        ((score == best_here.score_q15) &&
                                         (mean_confidence <= best_here.mean_confidence_q15)))) {
                    reject = true;
                }
                if (reject) {
                    continue;
                }

                best_here.found = true;
                best_here.pattern_id = pattern->id;
                best_here.phase_rotation = rotation;
                best_here.pattern_length = pattern->length;
                best_here.matched_symbols = matched_symbols;
                best_here.score_q15 = score;
                best_here.mean_confidence_q15 = mean_confidence;
                best_here.start_at_q4 = state->sample_at_q4[start];
                best_here.end_at_q4 = state->sample_at_q4[(state->next + TETRA_SYNC_HISTORY - 1u) & TETRA_SYNC_MASK];
            }
        }
        if (best_here.found) {
            if (*match_count < match_capacity) {
                matches[(*match_count)++] = best_here;
            } else {
                (*dropped_count)++;
            }
        }
    }
    return true;
}
