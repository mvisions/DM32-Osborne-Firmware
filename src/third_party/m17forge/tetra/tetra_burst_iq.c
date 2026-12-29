// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 C31AG
// TETRA direct mode bursts from one mixer branch (tetra_burst_iq.h). Integer only
#include <string.h>
#include "tetra_burst_iq.h"

#define SLOT_SYMS	255
#define FIRST		17		// the burst's symbols in its timeslot
#define SYMS		235
#define LAST		(FIRST + SYMS - 1)
#define TRAIN_LAST	142		// the last symbol of any training sequence
#define FIELD_MID	44		// the middle of the frequency correction field's 32 symbols of tone, in the timeslot
#define SLACK		((int)TETRA_TRAIN_SLACK)	// symbols a burst may be off its expected place
#define FINE		4		// instants tried in a symbol
#define TONE_LONG	10u		// parts in a row the field looks like one; a bare carrier does for longer
#define TRY		16		// then finer: so many instants in a symbol
#define TRIES		8		// at most, to one side
#define FIELD_END	64
#define DC_Q		14
#define DC_SHIFT	12		// 128 ms: a burst's own symbols average to too much in less
#define MAX_IDLE	288		// empty timeslots before searching again: 4 s
#define PART		8u		// samples
#define TONE_HZ		2250
#define TONE_STEP	670		// Hz from one bin to the next: the window's own width. Halves are tried too
#define TONE_NEAR	150		// Hz
#define TONE_N		48u
#define TONE_MIN	2400u		// Q12: a tone is 4096, less what is off its bin
#define LOOK_MIN	600u		// Q12: a training sequence may be there
#define TRAIN_MIN	2600u		// and it is: as much of the samples is that
#define ERR_MAX		200u		// Q12 of the signal's power, a sample; noise 230 up
#define RING		(TETRA_BURST_RING - 1u)
#define TRAIN_SAMPLES	72u		// a synchronization burst's training sequence, SLACK and the pulse

static int32_t om_of_hz(int32_t hz) { return hz * (int32_t)(0x80000000u / (TETRA_FM_SYM_RATE / 2u)); }

bool tetra_burst_iq_open(tetra_burst_iq_t *m, uint32_t rate_hz, const hal_baseband_raw_t *raw, tetra_burst_fn fn, void *ctx)
{
	memset(m, 0, sizeof *m);
	if (rate_hz > TETRA_BURST_RATE_MAX || !tetra_iq_open(&m->iq, rate_hz, raw))
		return false;
	m->sps = (uint32_t)(((uint64_t)rate_hz << 16) / TETRA_FM_SYM_RATE);
	for (int i = 0; i < (int)TETRA_TONE_BINS; i++)
		m->tone[i].step = (uint32_t)((((int64_t)raw->off_hz + TONE_HZ + (i - (int)TETRA_TONE_BINS / 2) * TONE_STEP) << 32) /
					     (int32_t)rate_hz);
	m->fn = fn;
	m->ctx = ctx;
	return true;
}

// tetra_angle takes sums up to 18 bits or so
static uint32_t angle(int64_t re, int64_t im)
{
	uint32_t ang;
	int32_t c, s;
	int64_t x;

	while (re > 0x3FFFF || re < -0x3FFFF || im > 0x3FFFF || im < -0x3FFFF) {
		re /= 2;
		im /= 2;
	}
	ang = tetra_angle((int32_t)re, (int32_t)im);
	// That is one of its 64 steps: the rest by how far beside it the sum points
	c = tetra_sin_q12(ang + 0x40000000u);
	s = tetra_sin_q12(ang);
	x = (re * c + im * s) >> 12;
	return x <= 0 ? ang : ang + (uint32_t)(int32_t)(((im * c - re * s) >> 12) * 683565276 / x);
}

static uint64_t square(int32_t re, int32_t im) { return (uint64_t)((int64_t)re * re) + (uint64_t)((int64_t)im * im); }

// Each symbol's phase in a training sequence, in 45 degrees, the one before its first step 0. Returns how many
static unsigned phases(uint8_t type, uint8_t ph[TETRA_TRAIN_MAX])
{
	static const uint8_t turn[4] = { 1, 3, 7, 5 };
	uint64_t v = type == TETRA_BURST_SYNC ? 0x30673A7067ull : type == TETRA_BURST_FULL ? 0x343A74u : 0x1E90DEu;
	unsigned n = type == TETRA_BURST_SYNC ? 19 : 11;

	ph[0] = 0;
	for (unsigned i = 0; i < n; i++)
		ph[i + 1] = (ph[i] + turn[(v >> (2u * (n - 1u - i))) & 3u]) & 7u;
	return n + 1u;
}

// Multiples of 45 degrees: cosine, and two on the sine's, Q12
static const int16_t eighth[10] = { 4096, 2896, 0, -2896, -4096, -2896, 0, 2896, 4096, 2896 };
#define COS8(p)		((int32_t)eighth[(p) & 7u])
#define SIN8(p)		((int32_t)eighth[((p) + 6u) & 7u])

typedef struct {
	int32_t t;			// the training sequence's last symbol, samples from the base, Q16
	uint32_t fit;			// how much of the samples it is, Q12
	uint8_t type;
} train_t;

// One more place among the n best ones; places closer than near are the same one
static void keep(train_t *b, unsigned n, train_t c, int32_t near)
{
	unsigned low = 0;

	for (unsigned i = 0; i < n; i++) {
		if (b[i].fit && b[i].t - c.t < near && c.t - b[i].t < near) {
			low = i;
			break;
		}
		if (b[i].fit < b[low].fit)
			low = i;
	}
	if (c.fit > b[low].fit)
		b[low] = c;
}

// The training sequences around where the last symbol is expected: the best place of the two normal bursts' each, or the
// three best ones of a synchronization burst's. What the branch folds onto the signal can make a wrong one look better
// here. Only the pulse's real part counts, and no product needs 64 bits
static void look_train(const tetra_burst_iq_t *m, uint32_t base, int32_t t, uint32_t turn, bool sync, int32_t dc, int32_t mul,
		       unsigned shift, train_t *b)
{
	const unsigned slack = sync ? TETRA_TRAIN_SLACK : 1u, len = sync ? 20u : 12u, all = len + 2u * slack;
	const int32_t step = (int32_t)m->iq.step, sps = (int32_t)m->sps, half = sps * 5 / 2;
	const int32_t start = t - ((int32_t)(slack + len) - 1) * sps - sps / 2;
	const int32_t i0 = (start - half) >> 16;
	int16_t u[TRAIN_SAMPLES][2];
	int32_t z[TETRA_TRAIN_MAX + 2u * TETRA_TRAIN_SLACK][2];
	uint8_t ph[2][TETRA_TRAIN_MAX];

	for (uint8_t k = 0; k < 3; k++) {
		b[k].fit = 0;
		b[k].type = sync ? TETRA_BURST_SYNC : k == 0 ? TETRA_BURST_FULL : TETRA_BURST_HALVES;
	}
	(void)phases(b[0].type, ph[0]);
	(void)phases(b[1].type, ph[1]);
	// The samples with the carrier turned back, once for all
	for (unsigned i = 0; i < TRAIN_SAMPLES && i0 + (int32_t)i <= (start + (int32_t)all * sps + half) >> 16; i++) {
		int32_t at = i0 + (int32_t)i, v = ((m->x[(base + (uint32_t)at) & RING] - dc) * mul) >> shift;
		const int16_t *g = m->iq.circle[((uint32_t)at * turn + 0x00800000u) >> 24];

		v = v > 16383 ? 16383 : v < -16383 ? -16383 : v;
		u[i][0] = (int16_t)((v * g[0]) >> 12);
		u[i][1] = (int16_t)(-(v * g[1]) >> 12);
	}
	for (int32_t f = 0; f < FINE; f++) {
		for (unsigned i = 0; i < all; i++) {
			int32_t at = start + sps / FINE * f + (int32_t)i * sps, first = (at - half + 0xFFFF) >> 16, re = 0, im = 0;
			int32_t k = (((first * 65536 - at) >> 4) * (step >> 4) >> 8) + (int32_t)(HAL_RAW_PULSE_HALF << 16) + 1024;

			for (const int16_t *x = u[first - i0]; k < (int32_t)((2u * HAL_RAW_PULSE_HALF - 1u) << 16) + 0x8000; x += 2, k += step) {
				int32_t p = m->iq.pulse[(uint32_t)k >> 11][0];

				re += (x[0] * p) >> 12;
				im += (x[1] * p) >> 12;
			}
			z[i][0] = re;
			z[i][1] = im;
		}
		for (unsigned k = 0; k < (sync ? 1u : 2u); k++)
			for (unsigned o = 0; o <= 2u * slack; o++) {
				int32_t re = 0, im = 0;
				uint32_t p = 0;
				train_t c = { .t = start + sps / FINE * f + (int32_t)(o + len - 1u) * sps, .type = b[k].type };

				for (unsigned i = 0; i < len; i++) {
					int32_t x = z[o + i][0] >> 1, y = z[o + i][1] >> 1, cs = COS8(ph[k][i]), sn = SIN8(ph[k][i]);

					p += (uint32_t)(x * x + y * y) >> 5;
					re += (x * cs + y * sn) >> 12;
					im += (y * cs - x * sn) >> 12;
				}
				re >>= 3;
				im >>= 3;
				c.fit = ((uint32_t)(re * re + im * im) / len * 2u) / ((p >> 12) + 1u);
				if (sync)
					keep(b, 3, c, sps * 3 / 4);
				else if (c.fit > b[k].fit)
					b[k] = c;
			}
	}
}

// The phase of the training sequence with what the branch folds onto it taken off: y = Re(a r) has two unknowns.
// Its last symbol tried at t; the same samples whatever t is. Returns how much of them it explains, Q12
static uint32_t settle(const tetra_burst_iq_t *m, uint32_t base, const train_t *b, int32_t t, uint32_t turn, int32_t dc, int32_t mul,
		       unsigned shift, const uint8_t *ph, unsigned n, uint32_t *th)
{
	const int32_t len = (int32_t)((n - 1u) * m->sps), from = t - len, step = (int32_t)m->iq.step;
	int32_t i = ((b->t - len) >> 16) + 1, rr = 0, ri = 0, ii = 0, yr = 0, yi = 0, yy = 0;
	// The sample's time in the sequence, Q16 symbols
	int32_t at = ((i * 65536 - from) >> 4) * (step >> 4) >> 8;
	int64_t are, aim, det;

	for (; i <= b->t >> 16; i++, at += step) {
		int32_t re = 0, im = 0, v = ((m->x[(base + (uint32_t)i) & RING] - dc) * mul) >> shift, c, s;
		const int16_t *g = m->iq.circle[((uint32_t)i * turn + 0x00800000u) >> 24];
		// Only the symbols whose pulse reaches it
		int32_t k = (at >> 16) - (int32_t)HAL_RAW_PULSE_HALF + 1, last = (at >> 16) + (int32_t)HAL_RAW_PULSE_HALF;

		v = v > 16383 ? 16383 : v < -16383 ? -16383 : v;
		if (k < 0)
			k = 0;
		if (last > (int32_t)n - 1)
			last = (int32_t)n - 1;
		for (; k <= last; k++) {
			const int16_t *p = m->iq.pulse[(uint32_t)(at - k * 65536 + (int32_t)(HAL_RAW_PULSE_HALF << 16) + 1024) >> 11];
			int32_t cs = COS8(ph[k]), sn = SIN8(ph[k]);

			re += p[0] * cs - p[1] * sn;
			im += p[0] * sn + p[1] * cs;
		}
		re >>= 12;
		im >>= 12;
		c = (re * g[0] - im * g[1]) >> 12;
		s = (re * g[1] + im * g[0]) >> 12;
		rr += (c * c) >> 6;
		ri += (c * s) >> 6;
		ii += (s * s) >> 6;
		yr += (v * c) >> 6;
		yi += (v * s) >> 6;
		yy += (v * v) >> 6;
	}
	// y = x c - w s: the angle of (x, w)
	rr >>= 6;
	ri >>= 6;
	ii >>= 6;
	yr >>= 6;
	yi >>= 6;
	det = (int64_t)rr * ii - (int64_t)ri * ri;
	if (det <= 0)
		return 0;
	are = (int64_t)yr * ii - (int64_t)yi * ri;
	aim = (int64_t)yr * ri - (int64_t)yi * rr;
	if (th != NULL)
		*th = angle(are, aim);
	are = (yr * are - yi * aim) / det;
	return are > 0 ? ((uint32_t)are << 12) / ((uint32_t)(yy >> 6) + 1u) : 0u;
}

// The one that explains the samples best, and its place finer
static unsigned pick(const tetra_burst_iq_t *m, uint32_t base, train_t *b, uint32_t turn, int32_t dc, int32_t mul, unsigned shift)
{
	const int32_t by = (int32_t)(m->sps / TRY);
	uint8_t ph[TETRA_TRAIN_MAX];
	uint32_t q[3];
	unsigned best = 0, n;
	int32_t t;
	int a, c;

	for (unsigned i = 0; i < 3; i++) {
		n = phases(b[i].type, ph);
		b[i].fit = b[i].fit < LOOK_MIN ? 0u : settle(m, base, &b[i], b[i].t, turn, dc, mul, shift, ph, n, NULL);
		if (b[i].fit > b[best].fit)
			best = i;
	}
	b += best;
	if (b->fit < TRAIN_MIN / 2u)
		return best;
	n = phases(b->type, ph);
	t = b->t;
	// Uphill from there, what is folded onto it can hide the top by a quarter of a symbol
	q[1] = b->fit;
	q[0] = settle(m, base, b, b->t - by, turn, dc, mul, shift, ph, n, NULL);
	q[2] = settle(m, base, b, b->t + by, turn, dc, mul, shift, ph, n, NULL);
	for (int j = 0; j < TRIES && (q[0] > q[1] || q[2] > q[1]); j++) {
		const int up = q[2] > q[0] ? 1 : -1;
		uint32_t next;

		t += up * by;
		next = settle(m, base, b, t + up * by, turn, dc, mul, shift, ph, n, NULL);
		q[1 - up] = q[1];
		q[1] = q[1 + up];
		q[1 + up] = next;
	}
	b->fit = q[1];
	b->t = t;
	a = (int)(q[0] - q[1]);			// the parabola through it and the ones beside it
	c = (int)(q[2] - q[1]);
	if (a < 0 && c < 0)
		b->t += by / 256 * ((a - c) * 128 / (a + c));
	return best;
}

// The burst of the timeslot that starts about sample at; a synchronization one if its tone was there. False: none
static bool take(tetra_burst_iq_t *m, uint32_t at, int32_t om, bool sync)
{
	tetra_burst_t b;
	uint8_t dibit[SYMS] = { 0 }, ph[TETRA_TRAIN_MAX];
	uint32_t turn = (uint32_t)(((int64_t)om * (int32_t)m->iq.step) >> 16), th = 0, err;
	int32_t dc = (m->dc + (1 << (DC_Q - 1))) >> DC_Q, mul, t0 = (int32_t)(TRAIN_LAST * m->sps), om2;
	uint32_t level = 0;
	unsigned shift, k, n, first, wrong = 0, count = ((LAST - FIELD_END) * m->sps) >> 16;
	uint32_t from = at + ((FIELD_END * m->sps) >> 16);
	train_t tr[3];
	tetra_iq_run_t r = { .x = m->x, .mask = RING };

	// The burst after its frequency correction field, for its level: a tone's isn't the symbols' one
	for (unsigned i = 0; i < count; i++) {
		int32_t v = m->x[(from + i) & RING] - dc;

		level += (uint32_t)(v < 0 ? -v : v);
	}
	if (!tetra_iq_gain(&m->iq, level / count, &mul, &shift))
		return false;
	look_train(m, at, t0, turn, sync, dc, mul, shift, tr);
	k = pick(m, at, tr, turn, dc, mul, shift);
	if (tr[k].fit < TRAIN_MIN)
		return false;
	tr[0] = tr[k];
	n = phases(tr->type, ph);
	// The carrier's phase, turned back to sample at
	(void)settle(m, at, tr, tr->t, turn, dc, mul, shift, ph, n, &th);
	b.type = tr->type;
	first = TRAIN_LAST + 1u - n;		// the symbol before its first step
	r.dc = dc;
	r.mul = mul;
	r.shift = (uint8_t)shift;
	r.om = om;
	{
		int32_t t = tr->t + (int32_t)m->sps;	// the first symbol after it

		r.t = -t;
		r.at = at;
		r.back = false;
		r.th = th + (uint32_t)(((int64_t)t * (int32_t)turn) >> 16);
		r.odd = (ph[n - 1] & 1u) == 0;
		r.path = 0;
		for (unsigned i = 0; i < n; i++)
			r.path = r.path << 2 | (ph[i] >> 1);
		(void)tetra_iq_run(&m->iq, &r, LAST - TRAIN_LAST, &dibit[TRAIN_LAST + 1 - FIRST]);
	}
	// Now the instant and the carrier are known well: back from the end over all of it
	tetra_iq_turn(&m->iq, &r);
	n = LAST - TETRA_IQ_TURN - FIRST + 1u;
	err = tetra_iq_run(&m->iq, &r, n, &dibit[n]);
	n = TRAIN_LAST + 1u - first;
	om2 = m->iq.om;
	if (err > ERR_MAX)
		return false;
	for (unsigned i = 1; i < n; i++) {
		static const uint8_t bits[8] = { 0, 0, 0, 1, 0, 3, 0, 2 };

		uint8_t *d = &dibit[first + i - FIRST], sent = bits[(ph[i] - ph[i - 1]) & 7u];

		wrong += (*d & 3u) != sent;
		*d = sent | 0xFCu;
	}
	if (wrong > n / 2u)			// it only looked like one
		return false;
	memset(b.bits, 0, sizeof b.bits);
	for (unsigned i = 0; i < SYMS; i++)
		b.bits[(FIRST + i) >> 2] |= (uint8_t)((dibit[i] & 3u) << (6u - 2u * ((FIRST + i) & 3u)));
	b.soft = dibit;
	b.err_deg = (uint8_t)(err * 21u / ERR_MAX);
	b.at = at + (uint32_t)((tr->t - t0 + 0x8000) >> 16);
	m->om = om2;
	b.off_hz = (int16_t)(om2 / om_of_hz(1) - m->iq.off_hz);
	m->bursts++;
	m->idle = 0;
	if (!m->locked) {
		m->locked = true;
		m->grid = b.at;
		m->grid_q16 = 0;
	} else {
		m->grid += (uint32_t)((int32_t)(b.at - m->grid) / 4);	// others may be a little off the timing
	}
	m->fn(m->ctx, &b);
	return true;
}

// The tone's frequency to a few Hz: the samples around its middle, weighed so that what the branch folds onto it doesn't
// lean on it, against three frequencies and the top of the parabola through them. om and the result: the carrier
static int32_t finer(const tetra_burst_iq_t *m, uint32_t mid, int32_t om)
{
	const int32_t dc = m->dc >> DC_Q;

	for (unsigned pass = 0; pass < 2; pass++) {
		int64_t p[3], den;

		for (int k = 0; k < 3; k++) {
			uint32_t step = (uint32_t)(((int64_t)(om + om_of_hz(TONE_HZ + (k - 1) * TONE_NEAR)) * (int32_t)m->iq.step) >> 16);
			uint32_t ph = 0x00800000u;
			int32_t re = 0, im = 0;

			for (unsigned i = 0; i < TONE_N; i++, ph += step) {
				const int16_t *g = m->iq.circle[ph >> 24];
				int32_t w = 4096 - m->iq.circle[(256u * i + 128u) / TONE_N][0];	// 0 to 8192 and back
				int32_t v = ((m->x[(mid - TONE_N / 2u + i) & RING] - dc) * w) >> 13;

				re += (v * g[0]) >> 12;
				im -= (v * g[1]) >> 12;
			}
			p[k] = (int64_t)(square(re, im) >> 8);
		}
		den = p[0] + p[2] - 2 * p[1];
		if (den >= 0)
			break;
		{
			int32_t d = (int32_t)((p[0] - p[2]) * 128 / den);	// Q8 of TONE_NEAR

			d = d > 256 ? 256 : d < -256 ? -256 : d;
			om += om_of_hz(TONE_NEAR) / 256 * d;
		}
	}
	return om;
}

// Every PART samples: is it a tone? The clearest moment counts, once it is over
static void look(tetra_burst_iq_t *m)
{
	// Half a bin on, a part turns 30 degrees more than the one before
	static const int16_t half[TETRA_TONE_PARTS][2] = { { 4096, 0 }, { 3547, 2048 }, { 2048, 3547 }, { 0, 4096 }, { -2048, 3547 },
							   { -3547, 2048 } };
	const int32_t dc = m->dc >> DC_Q;
	const unsigned now = m->part;
	uint32_t top = 0, p = 0;
	unsigned bin = 0;
	int16_t x[PART];
	int32_t sum = 0;

	for (unsigned k = 0; k < PART; k++) {
		int32_t v = m->x[(m->w - PART + k) & RING] - dc;

		x[k] = (int16_t)(v > 16383 ? 16383 : v < -16383 ? -16383 : v);
		sum += v;
		p += (uint32_t)(x[k] * x[k]) >> 6;
	}
	m->powers[now] = p;
	p = 0;
	// At first the average of all so far
	if (m->dc_n < (1u << DC_SHIFT))
		m->dc_n = (uint16_t)(m->dc_n + PART);
	m->dc += sum * ((1 << DC_Q) / (int32_t)m->dc_n);
	for (unsigned k = 0; k < TETRA_TONE_PARTS; k++)
		p += m->powers[k];
	for (unsigned i = 0; i < TETRA_TONE_BINS; i++) {
		int32_t re = 0, im = 0, hr = 0, hi = 0;

		{
			uint32_t ph = m->tone[i].ph;
			const uint32_t step = m->tone[i].step;

			for (unsigned k = 0; k < PART; k++, ph += step) {
				const int16_t *g = m->iq.circle[ph >> 24];
				int32_t v = x[k];

				re += v * g[0];
				im -= v * g[1];
			}
			m->tone[i].ph = ph;
			m->tone[i].part[now][0] = re >> 15;
			m->tone[i].part[now][1] = im >> 15;
			re = im = 0;
		}
		for (unsigned k = 0; k < TETRA_TONE_PARTS; k++) {
			const int32_t *z = m->tone[i].part[(now + 1u + k) % TETRA_TONE_PARTS];

			re += z[0];
			im += z[1];
			hr += (z[0] * half[k][0] + z[1] * half[k][1]) >> 12;
			hi += (z[1] * half[k][0] - z[0] * half[k][1]) >> 12;
		}
		// A tone A cos: the sum N A / 2, the power N A^2 / 2
		for (unsigned h = 0; h < 2; h++) {
			int32_t a = (h ? hr : re) >> 2, c = (h ? hi : im) >> 2;
			uint32_t v = (uint32_t)(a * a + c * c) / 3u * 2u / ((p >> 12) + 1u);

			if (v > top) {
				top = v;
				bin = 2u * i + h;
			}
		}
	}
	m->part = (uint8_t)((now + 1u) % TETRA_TONE_PARTS);
	if (top >= TONE_MIN) {
		if (!m->rising || top > m->best) {
			m->top_om = om_of_hz(m->iq.off_hz + ((int32_t)bin - (int32_t)TETRA_TONE_BINS + 1) * (TONE_STEP / 2));
			m->top = m->w - PART * TETRA_TONE_PARTS / 2u;
			m->best = top;
		}
		if (m->rising < 0xFFu)
			m->rising++;
		return;
	}
	if (m->rising && m->rising <= TONE_LONG && !m->pending) {
		m->pending = true;
		m->found = m->top - ((FIELD_MID * m->sps) >> 16);
		m->found_om = finer(m, m->top, m->top_om);
	}
	m->rising = 0;
}

static void next_slot(tetra_burst_iq_t *m)
{
	uint32_t v = m->grid_q16 + m->sps * SLOT_SYMS;

	m->grid += v >> 16;
	m->grid_q16 = (uint16_t)v;
}

void tetra_burst_iq_rx(tetra_burst_iq_t *m, const int16_t *x, uint16_t n)
{
	const uint32_t due = (((FIRST + SYMS + SLACK + 1) * m->sps) >> 16) + 4;

	for (uint16_t i = 0; i < n; i++) {
		m->x[m->w & RING] = x[i];
		if ((++m->w % PART) == 0)
			look(m);
		if (m->locked && (int32_t)(m->w - m->grid - due) >= 0) {
			uint32_t at = m->grid;
			int32_t om = m->om, d = (int32_t)(m->found - at);
			bool tone = false;

			// The same burst the tone announced: its carrier is the one to read it with
			if (m->pending && (d < 0 ? -d : d) <= (int32_t)((SLACK * m->sps) >> 16)) {
				m->pending = false;
				om = m->found_om;
				tone = true;
			}
			if (!take(m, at, om, tone) && ++m->idle >= MAX_IDLE) {
				m->locked = m->pending = false;
				m->idle = 0;
			}
			next_slot(m);
		}
		if (m->pending && (int32_t)(m->w - m->found - due) >= 0) {
			bool was = m->locked;

			// Someone else's timing: the timeslots are theirs from now on
			m->pending = m->locked = false;
			if (take(m, m->found, m->found_om, true))
				next_slot(m);
			else
				m->locked = was;
		}
	}
}
