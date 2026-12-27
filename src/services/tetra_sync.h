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

#ifndef DM32_TETRA_SYNC_H
#define DM32_TETRA_SYNC_H

#include <stdbool.h>
#include <stdint.h>

#define TETRA_SYNC_HISTORY 256u
#define TETRA_SYNC_SEQUENCE_COUNT 8u
#define TETRA_SYNC_CORRELATABLE_SEQUENCE_COUNT 4u
#define TETRA_SYNC_OCCURRENCE_COUNT 17u

enum { TETRA_SYNC_SEQUENCE_SEARCHABLE = 1u << 0 };
#define TETRA_SYNC_MAX_PATTERNS 16u
#define TETRA_SYNC_MAX_TOTAL_PATTERN_DIBITS 256u

typedef enum {
    TETRA_SYNC_NTS1 = 1,
    TETRA_SYNC_NTS2,
    TETRA_SYNC_NTS3_Q11_Q22, // first field in the downlink burst
    TETRA_SYNC_NTS3_Q1_Q10,  // last field in the downlink burst
    TETRA_SYNC_NTS3_Q21_Q22,
    TETRA_SYNC_NTS3_Q1_Q2,
    TETRA_SYNC_ETS,
    TETRA_SYNC_STS,
} tetra_sync_sequence_id_t;

typedef struct {
    uint8_t id;
    uint8_t flags;
    const uint8_t *dibits; // transmitted bit pairs encoded as (b1 << 1) | b2
    uint8_t length;
} tetra_sync_sequence_t;

// ETSI EN 300 392-2 V3.8.1, clauses 9.4.4.3.2-9.4.4.3.4; dibit packing follows Table 5.1.
extern const tetra_sync_sequence_t tetra_sync_sequences[TETRA_SYNC_SEQUENCE_COUNT];

enum {
    TETRA_SYNC_BURST_CONTROL_UPLINK = 1,
    TETRA_SYNC_BURST_NORMAL_UPLINK,
    TETRA_SYNC_BURST_NORMAL_CONT_DOWNLINK,
    TETRA_SYNC_BURST_SYNC_CONT_DOWNLINK,
    TETRA_SYNC_BURST_NORMAL_DISC_DOWNLINK,
    TETRA_SYNC_BURST_SYNC_DISC_DOWNLINK,
};

typedef struct {
    uint8_t burst_type;
    uint8_t pattern_id;
    uint8_t etsi_table;
    uint16_t first_bit; // ETSI Bit Number (BN), 1-based
    uint16_t bit_length;
} tetra_sync_occurrence_t;

// Occurrences of training fields in the EN 300 392-2 V3.8.1 π/4-DQPSK burst tables.
extern const tetra_sync_occurrence_t tetra_sync_occurrences[TETRA_SYNC_OCCURRENCE_COUNT];

typedef struct {
    uint8_t id;
    const uint8_t *dibits; // the normative pattern, each value 0..3
    uint16_t length;
    uint16_t min_score_q15;          // weighted exact-dibit correlation, 0..0x8000
    uint16_t min_mean_confidence_q15; // reject a match made only of weak symbols
} tetra_sync_pattern_t;

typedef struct {
    bool found;
    uint8_t pattern_id;
    uint8_t phase_rotation; // rotation applied to the pattern; de-rotate received dibits by (4 - phase_rotation) & 3
    uint16_t pattern_length;
    uint16_t matched_symbols;
    uint16_t score_q15;
    uint16_t mean_confidence_q15;
    uint32_t start_at_q4;
    uint32_t end_at_q4;
} tetra_sync_match_t;

typedef struct {
    uint8_t dibits[TETRA_SYNC_HISTORY];
    uint16_t confidence_q15[TETRA_SYNC_HISTORY];
    uint32_t sample_at_q4[TETRA_SYNC_HISTORY];
    uint16_t next;
    uint16_t count;
} tetra_sync_t;

// Required before first use; a reset also drops any partial pattern window.
void tetra_sync_reset(tetra_sync_t *state);
bool tetra_sync_patterns_valid(const tetra_sync_pattern_t *patterns, uint32_t pattern_count);
// Copies the searchable normative sequences into matcher descriptors using caller-selected thresholds (ETSI defines
// patterns, not receiver thresholds). Short NTS3 fields remain available for burst parsing, not standalone correlation.
// Returns the number built, or 0 for invalid arguments/insufficient capacity.
uint32_t tetra_sync_build_patterns(tetra_sync_pattern_t *out, uint32_t capacity, uint16_t min_score_q15,
                                   uint16_t min_mean_confidence_q15);

// Appends one dibit block and evaluates candidate windows ending in this block against caller-supplied normative
// patterns. Returns matches in stream order (one best pattern/rotation per ending symbol); excess matches are counted
// in dropped_count. The state keeps only the last TETRA_SYNC_HISTORY symbols; Q4 positions wrap as in afrx_sample_us().
bool tetra_sync_process(tetra_sync_t *state, const uint8_t *dibits, const uint16_t *confidence_q15,
                        const uint32_t *sample_at_q4, uint32_t count, const tetra_sync_pattern_t *patterns,
                        uint32_t pattern_count, tetra_sync_match_t *matches, uint32_t match_capacity,
                        uint32_t *match_count, uint32_t *dropped_count);

#endif
