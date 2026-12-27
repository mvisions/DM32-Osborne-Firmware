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
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#ifndef DM32_TETRA_RX_H
#define DM32_TETRA_RX_H

#include <stdbool.h>
#include <stdint.h>
#include "tetra_sync.h"

// Called synchronously in afrx's receiver task. The arrays are reused after it returns; keep the callback bounded and
// do not stop the receiver from inside it. phase_steps_q32 are unsigned phase differences in turns; confidence_q15 is
// 0 at a decision boundary and 0x8000 at an ideal symbol; symbol_at_q4 is each symbol's sample position for
// afrx_sample_us().
typedef void (*tetra_rx_symbols_fn)(void *context, const uint32_t *phase_steps_q32, const uint16_t *confidence_q15,
                                   const uint8_t *dibits, const uint32_t *symbol_at_q4, uint32_t count);
// Also called synchronously in afrx's task; match is valid only for the callback, and stop must be deferred to the
// radio-control task to avoid waiting on the receiver task itself.
typedef void (*tetra_rx_sync_fn)(void *context, const tetra_sync_match_t *match);

typedef struct {
    int8_t discriminator_polarity; // +1 or -1, measured for the radio
    uint16_t counts_per_khz;       // wide-tap discriminator calibration
    uint32_t symbol_offset_q16;    // initial 18 ksymbol/s timing phase; timing acquisition is upstream
    tetra_rx_symbols_fn symbols;
    const tetra_sync_pattern_t *sync_patterns; // optional custom patterns; keep alive until stop
    uint32_t sync_pattern_count;
    tetra_rx_sync_fn on_sync;       // match pointer valid for this callback only; enables sync search
    uint16_t sync_min_score_q15;     // nonzero thresholds used for the built-in ETSI table when sync_patterns is NULL
    uint16_t sync_min_mean_confidence_q15;
    void *context;
} tetra_rx_config_t;

typedef struct {
    uint32_t samples;
    uint32_t dibits;
    uint32_t halves;
    uint32_t missed_halves;
    uint32_t sync_matches_dropped;
    uint32_t max_busy_us;
    uint32_t busy_us_sum;
} tetra_rx_stats_t;

// Start/stop from the radio-control task, not from the symbol callback. The radio must already be tuned to the receive
// frequency. False: invalid calibration, unsupported RF path or another software receiver owns afrx.
bool tetra_rx_start(const tetra_rx_config_t *config);
void tetra_rx_stop(void);
bool tetra_rx_running(void);
void tetra_rx_get_stats(tetra_rx_stats_t *stats);

#endif
