// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 C31AG
// TETRA direct mode bursts (tetra_burst.h) from one mixer branch of the signal (tetra_iq.h), for the RF chips whose
// discriminator folds TETRA's phase steps.
//
// Search: the frequency correction field of a synchronization burst is a tone 2250 Hz above the carrier. Where it is
// gives the carrier's offset and about where the burst begins. Then the timeslots are known, and once all of one is in,
// the training sequence in its middle is looked for: it gives the instant and the carrier's phase, and the sequence
// detector reads from there to both ends, backwards for the first half.
#ifndef TETRA_BURST_IQ_H
#define TETRA_BURST_IQ_H

#include "tetra_burst.h"
#include "tetra_iq.h"

#define TETRA_TONE_BINS		5u
#define TETRA_TONE_PARTS	6u	// of 8 samples: 27 of the field's 32 symbols
#define TETRA_TRAIN_MAX		20u	// symbols whose phase a training sequence tells
#define TETRA_TRAIN_SLACK	6u

typedef struct {
	bool locked;			// the timeslots are known
	uint32_t bursts;

	// Private from here on
	tetra_burst_fn fn;
	void *ctx;
	uint32_t sps;			// samples a symbol, Q16
	uint32_t w;			// samples so far
	uint32_t grid;			// the next timeslot's start, samples
	uint16_t grid_q16, idle;
	int32_t om;			// the carrier's offset of the last burst, and of the tone's, 2^32 a turn, a symbol
	int32_t found_om;
	uint32_t found;			// the tone's burst: its timeslot's start
	uint32_t best, top;		// how clear the tone is, Q12, where it was clearest so far, and its carrier
	int32_t top_om;
	bool pending;
	uint8_t rising;			// parts it has lasted
	int32_t dc;			// Q14, over the last dc_n samples
	uint16_t dc_n;
	struct {
		uint32_t ph, step;	// 2^32 a turn, a sample
		int32_t part[TETRA_TONE_PARTS][2];
	} tone[TETRA_TONE_BINS];
	uint32_t powers[TETRA_TONE_PARTS];
	uint8_t part;
	int16_t x[TETRA_BURST_RING];
	tetra_iq_t iq;
} tetra_burst_iq_t;

// The rate and the branch as tetra_iq_open takes them; rate_hz up to TETRA_BURST_RATE_MAX
bool tetra_burst_iq_open(tetra_burst_iq_t *m, uint32_t rate_hz, const hal_baseband_raw_t *raw, tetra_burst_fn fn, void *ctx);
void tetra_burst_iq_rx(tetra_burst_iq_t *m, const int16_t *x, uint16_t n);

#endif
