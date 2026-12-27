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
 *    permission of the copyright holder.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDER AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "nxdn_scrambler.h"

/*
 * NXDN voice scrambler (TS 1-D, cipher type 1 / EHR).
 * The existing experimental MIURA II TX convention uses a 15-bit LFSR with
 * polynomial x^15 + x^14 + 1, shifts left, outputs S14, and inserts S14 XOR
 * S13 at S0. The RX helper below deliberately uses the receive-side bit order
 * (output S0, shift right, insert S1 XOR S0 at S14). Keep them separate until
 * authorized radio captures confirm both directions against the same vectors.
 *
 * The TX helper's sequence is anchored to the 4-frame superframe: offset =
 * (frame_in_superframe * 4 + vch) * 49 bits from the key. The RX helper uses
 * the same SACCH-derived slot offset with its separate receive bit ordering.
 */

void nxdn_scrambler_reset(nxdn_scrambler_t *scrambler, uint16_t key)
{
    scrambler->state = key & 0x7FFFu;
}

uint8_t nxdn_scrambler_next(nxdn_scrambler_t *scrambler)
{
    uint8_t output = (uint8_t)((scrambler->state >> 14) & 1u);
    uint16_t feedback = (uint16_t)(((scrambler->state >> 14) ^ (scrambler->state >> 13)) & 1u);

    scrambler->state = (uint16_t)(((scrambler->state << 1) & 0x7FFFu) | feedback);
    return output;
}

/* Advance by n bits (used to skip data/FACCH positions while keeping sync). */
void nxdn_scrambler_advance(nxdn_scrambler_t *scrambler, unsigned n)
{
    while (n--) {
        (void)nxdn_scrambler_next(scrambler);
    }
}

int nxdn_scrambler_slot(uint16_t key, uint8_t frame, uint8_t vch, uint8_t out[49])
{
    nxdn_scrambler_t s;
    unsigned offset;

    if (!out || key == 0 || key > 0x7FFFu || frame > 3 || vch > 3) {
        return 0;
    }
    nxdn_scrambler_reset(&s, key);
    offset = ((unsigned)frame * 4u + (unsigned)vch) * NXDN_SCRAMBLER_BITS_PER_SLOT;
    nxdn_scrambler_advance(&s, offset);
    for (unsigned i = 0; i < NXDN_SCRAMBLER_BITS_PER_SLOT; i++) {
        out[i] = nxdn_scrambler_next(&s);
    }
    return 1;
}

/* Type-1 RX bit order: emit S0, shift right, and insert S1 XOR S0 at S14.
 * Keep this separate from the experimental TX convention above so an RX
 * interoperability correction does not change the working transmitter. */
static uint8_t rx_next(nxdn_scrambler_t *scrambler)
{
    uint8_t output = (uint8_t)(scrambler->state & 1u);
    uint16_t feedback = (uint16_t)(((scrambler->state >> 1) ^ scrambler->state) & 1u);

    scrambler->state = (uint16_t)((scrambler->state >> 1) | (feedback << 14));
    return output;
}

int nxdn_scrambler_rx_slot(uint16_t key, uint8_t frame, uint8_t vch, uint8_t out[49])
{
    nxdn_scrambler_t s;
    unsigned offset;

    if (!out || key == 0 || key > 0x7FFFu || frame > 3 || vch > 3) {
        return 0;
    }
    nxdn_scrambler_reset(&s, key);
    offset = ((unsigned)frame * 4u + (unsigned)vch) * NXDN_SCRAMBLER_BITS_PER_SLOT;
    while (offset--) {
        (void)rx_next(&s);
    }
    for (unsigned i = 0; i < NXDN_SCRAMBLER_BITS_PER_SLOT; i++) {
        out[i] = rx_next(&s);
    }
    return 1;
}
