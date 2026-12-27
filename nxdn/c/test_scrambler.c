/* Host-side checks for the NXDN type-1 15-bit scrambler. */
#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "nxdn_scrambler.h"

static void test_sequence_and_slots(void)
{
    nxdn_scrambler_t stream;
    uint8_t expected[4 * NXDN_SCRAMBLER_BITS_PER_SLOT];
    uint8_t slot[NXDN_SCRAMBLER_BITS_PER_SLOT];
    const uint16_t key = 0x1234;

    nxdn_scrambler_reset(&stream, key);
    for (unsigned i = 0; i < sizeof(expected); i++) {
        expected[i] = nxdn_scrambler_next(&stream);
    }
    for (unsigned frame = 0; frame < 4; frame++) {
        for (unsigned vch = 0; vch < 4; vch++) {
            assert(nxdn_scrambler_slot(key, (uint8_t)frame, (uint8_t)vch, slot));
            assert(!memcmp(slot, &expected[(frame * 4 + vch) * NXDN_SCRAMBLER_BITS_PER_SLOT],
                           NXDN_SCRAMBLER_BITS_PER_SLOT));
        }
    }
}

static void test_invalid_inputs(void)
{
    uint8_t slot[NXDN_SCRAMBLER_BITS_PER_SLOT];

    assert(!nxdn_scrambler_slot(0, 0, 0, slot));
    assert(!nxdn_scrambler_slot(0x8000, 0, 0, slot));
    assert(!nxdn_scrambler_slot(1, 4, 0, slot));
    assert(!nxdn_scrambler_slot(1, 0, 4, slot));
    assert(!nxdn_scrambler_slot(1, 0, 0, NULL));
}

int main(void)
{
    test_sequence_and_slots();
    test_invalid_inputs();
    return 0;
}
