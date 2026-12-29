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

// The TETRA front-end on the shared afrx task: wide-tap FM discriminator samples to phase steps and mapped dibits.
#include <stddef.h>
#include <string.h>

#include "afrx.h"
#include "p25_phy.h"
#include "tetra_fm.h"
#include "tetra_rx.h"
#include "vocoder.h"

#define TETRA_RX_MAX_DIBITS_PER_HALF 160u // ceil(256 * 18 ksymbol/s / 32 ksample/s), with timing margin
#define TETRA_RX_MAX_SYNC_MATCHES_PER_HALF 16u

_Static_assert(TETRA_RX_MAX_DIBITS_PER_HALF >= 146u, "TETRA half-buffer dibit capacity");

static tetra_fm_t fm;
static uint32_t phase_steps[TETRA_RX_MAX_DIBITS_PER_HALF];
static uint16_t confidence_q15[TETRA_RX_MAX_DIBITS_PER_HALF];
static uint8_t dibits[TETRA_RX_MAX_DIBITS_PER_HALF];
static uint32_t symbol_at_q4[TETRA_RX_MAX_DIBITS_PER_HALF];
static tetra_sync_match_t sync_matches[TETRA_RX_MAX_SYNC_MATCHES_PER_HALF];
static tetra_sync_pattern_t etsi_sync_patterns[TETRA_SYNC_SEQUENCE_COUNT];
static int8_t rx_polarity;
static uint16_t rx_counts_per_khz;
static uint32_t rx_offset_q16;
static uint32_t missed_halves_seen;
static uint32_t dropped_samples_q4;
static tetra_rx_symbols_fn symbols_callback;
static const tetra_sync_pattern_t *rx_sync_patterns;
static uint32_t rx_sync_pattern_count;
static tetra_rx_sync_fn sync_callback;
static void *symbols_context;
static bool fm_ready;
static tetra_sync_t sync_state;

static volatile uint32_t samples_seen;
static volatile uint32_t dibits_seen;
static volatile uint32_t halves_seen;
static volatile uint32_t halves_missed;
static volatile uint32_t sync_matches_dropped;
static volatile uint32_t busy_us_max;
static volatile uint32_t busy_us_sum;

static void receive_init(void)
{
    fm_ready = tetra_fm_reset(&fm, rx_polarity, rx_counts_per_khz, rx_offset_q16);
    missed_halves_seen = halves_missed;
    dropped_samples_q4 = 0;
    tetra_sync_reset(&sync_state);
}

static void receive_samples(int16_t *samples, int count)
{
    if (!fm_ready || !samples || (count <= 0)) {
        return;
    }
    uint32_t missed_now = halves_missed;
    uint32_t missed_delta = missed_now - missed_halves_seen;
    missed_halves_seen = missed_now;
    if (missed_delta) {
        uint64_t missing_samples = (uint64_t)missed_delta * 256u;
        tetra_fm_discontinuity(&fm, missing_samples);
        dropped_samples_q4 += (uint32_t)(missing_samples << 4);
        tetra_sync_reset(&sync_state);
    }
    samples_seen += (uint32_t)count;
    uint32_t n = tetra_fm_process(&fm, samples, (uint32_t)count, phase_steps, symbol_at_q4,
                                  TETRA_RX_MAX_DIBITS_PER_HALF);
    for (uint32_t i = 0; i < n; i++) {
        symbol_at_q4[i] -= dropped_samples_q4;
        dibits[i] = osborne_tetra_fm_dibit(phase_steps[i]);
        confidence_q15[i] = tetra_fm_confidence_q15(phase_steps[i]);
    }
    dibits_seen += n;
    if (n && sync_callback && rx_sync_pattern_count) {
        uint32_t matches = 0;
        uint32_t dropped = 0;
        if (tetra_sync_process(&sync_state, dibits, confidence_q15, symbol_at_q4, n, rx_sync_patterns,
                               rx_sync_pattern_count, sync_matches, TETRA_RX_MAX_SYNC_MATCHES_PER_HALF, &matches,
                               &dropped)) {
            sync_matches_dropped += dropped;
            for (uint32_t i = 0; i < matches; i++) {
                sync_callback(symbols_context, &sync_matches[i]);
            }
        }
    }
    if (n && symbols_callback) {
        symbols_callback(symbols_context, phase_steps, confidence_q15, dibits, symbol_at_q4, n);
    }
}

// TETRA has no code overlay yet. OVERLAY_APRS reserves the shared overlay RAM while afrx owns the receiver, without
// loading the AMBE/IMBE/M17 decoder over another task.
static const afrx_ops_t tetra_ops = {
    .bw = AFREC_BW_TETRA,
    .overlay = OVERLAY_APRS,
    .rx_init = receive_init,
    .samples = receive_samples,
    .wide_tap = true,
    .stats = {
        .halves = &halves_seen,
        .missed = &halves_missed,
        .busy_us_max = &busy_us_max,
        .busy_us_sum = &busy_us_sum,
    },
};

bool tetra_rx_start(const tetra_rx_config_t *config)
{
    bool has_sync = config && (config->on_sync != NULL);
    bool use_etsi_patterns = has_sync && !config->sync_patterns && (config->sync_pattern_count == 0);
    uint32_t etsi_pattern_count = 0;

    if (!config || (!config->symbols && !has_sync) || afrx_running(&tetra_ops) ||
        (config->sync_pattern_count && (!config->sync_patterns || !config->on_sync ||
                                        !tetra_sync_patterns_valid(config->sync_patterns,
                                                                   config->sync_pattern_count))) ||
        (!config->sync_pattern_count && config->sync_patterns)) {
        return false;
    }
    if (use_etsi_patterns) {
        if (!config->sync_min_score_q15 || !config->sync_min_mean_confidence_q15) {
            return false;
        }
        etsi_pattern_count = tetra_sync_build_patterns(etsi_sync_patterns, TETRA_SYNC_SEQUENCE_COUNT,
                                                       config->sync_min_score_q15,
                                                       config->sync_min_mean_confidence_q15);
        if (!etsi_pattern_count) {
            return false;
        }
    }
    if (!tetra_fm_reset(&fm, config->discriminator_polarity, config->counts_per_khz, config->symbol_offset_q16)) {
        return false;
    }
    rx_polarity = config->discriminator_polarity;
    rx_counts_per_khz = config->counts_per_khz;
    rx_offset_q16 = config->symbol_offset_q16;
    missed_halves_seen = 0;
    dropped_samples_q4 = 0;
    symbols_callback = config->symbols;
    rx_sync_patterns = use_etsi_patterns ? etsi_sync_patterns : config->sync_patterns;
    rx_sync_pattern_count = use_etsi_patterns ? etsi_pattern_count : config->sync_pattern_count;
    sync_callback = config->on_sync;
    symbols_context = config->context;
    samples_seen = 0;
    dibits_seen = 0;
    halves_seen = 0;
    halves_missed = 0;
    sync_matches_dropped = 0;
    busy_us_max = 0;
    busy_us_sum = 0;
    fm_ready = true;

    if (!afrx_start(&tetra_ops)) {
        fm_ready = false;
        symbols_callback = NULL;
        rx_sync_patterns = NULL;
        rx_sync_pattern_count = 0;
        sync_callback = NULL;
        symbols_context = NULL;
        return false;
    }
    return true;
}

void tetra_rx_stop(void)
{
    if (afrx_running(&tetra_ops)) {
        afrx_stop();
    }
    fm_ready = false;
    symbols_callback = NULL;
    rx_sync_patterns = NULL;
    rx_sync_pattern_count = 0;
    sync_callback = NULL;
    symbols_context = NULL;
}

bool tetra_rx_running(void)
{
    return afrx_running(&tetra_ops);
}

void tetra_rx_get_stats(tetra_rx_stats_t *stats)
{
    if (!stats) {
        return;
    }
    stats->samples = samples_seen;
    stats->dibits = dibits_seen;
    stats->halves = halves_seen;
    stats->missed_halves = halves_missed;
    stats->sync_matches_dropped = sync_matches_dropped;
    stats->max_busy_us = busy_us_max;
    stats->busy_us_sum = busy_us_sum;
}
