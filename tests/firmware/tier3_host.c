#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "dmr_tier3.h"

bool codeplug_frequency_is_valid(uint32_t frequency)
{
    return frequency >= 28000000 && frequency <= 52000000;
}

static bool allowed(uint32_t group, uint32_t source)
{
    return group == 123 && source == 456;
}

static bool accept_all(uint32_t group, uint32_t source)
{
    return group != 0 && source <= 0xffffff;
}

static void feed(uint8_t opcode, unsigned carrier, unsigned slot, uint32_t now)
{
    uint8_t payload[10] = {opcode, 0, (uint8_t)(carrier >> 4), (uint8_t)((carrier << 4) | (slot << 3)),
                           0, 0, 123, 0, 1, 200};
    uint8_t info[12], burst[33], decoded[12], colour, type;
    dmr_crc_ccitt_make(payload, DMR_MASK_CSBK, info);
    dmr_burst_data(burst, info, 7, DMR_DT_CSBK, DMR_SYNC_BS_DATA);
    assert(dmr_slot_type(burst, &colour, &type) && colour == 7 && type == DMR_DT_CSBK);
    assert(dmr_bptc196(burst, decoded) && memcmp(info, decoded, 12) == 0);
    tier3_control(decoded, now, allowed);
}

int main(void)
{
    codeplug_channel_t channel = {.mode = CODEPLUG_MODE_DMR, .rx_freq = 45000000, .tx_colour = 7,
        .flag4 = CODEPLUG_FLAG4_DMR_ROAM, .vfo_offset_freq = 100};
    assert(offsetof(codeplug_channel_t, unused2) == 42 && offsetof(codeplug_channel_t, flag3) == 50 &&
           offsetof(codeplug_channel_t, vfo_offset_freq) == 52);
    channel.flag3 = 0x20;
    assert(!codeplug_channel_rx_only(&channel) && codeplug_channel_dmr_roaming(&channel));
    channel.unused2 = 0x35;
    assert(codeplug_channel_rx_only(&channel) && !codeplug_channel_dmr_roaming(&channel));
    channel.not_in_codeplug_flag = 1;
    assert(!codeplug_channel_tier3(&channel));
    channel.not_in_codeplug_flag = 0;
    tier3_init(&channel);
    feed(0xb1, 101, 1, 0);
    assert(!dmr_tier3.pending);
    feed(0x99, 0, 0, 1);
    feed(0xb1, 0, 1, 2);
    feed(0xb1, 4095, 1, 3);
    feed(0xb1, 100, 0, 4);
    feed(0xf1, 101, 1, 5);
    feed(0x31, 101, 1, 6);
    feed(0xb0, 101, 1, 7);
    feed(0xb1, 101, 1, 5001);
    assert(!dmr_tier3.pending);
    feed(0x99, 0, 0, UINT32_MAX - 10);
    feed(0xb1, 101, 1, 5);
    assert(dmr_tier3.pending && dmr_tier3.traffic_slot == 1);
    assert(tier3_switch(false, 6) == 45001250);
    dmr_lc_t call = {.dst = 123, .src = 456, .options = 0x40};
    assert(!tier3_voice(&call, 10));
    call.options = 0;
    call.dst = 124;
    assert(!tier3_voice(&call, 11));
    call.dst = 123;
    assert(tier3_voice(&call, 1000));
    tier3_tick(2499);
    assert(!dmr_tier3.pending);
    tier3_tick(2500);
    assert(dmr_tier3.pending && tier3_switch(false, 2501) == channel.rx_freq);
    feed(0xb1, 101, 1, 2502);
    assert(!dmr_tier3.pending);
    feed(0x99, 0, 0, 2503);
    feed(0xb2, 100, 1, 2504);
    assert(dmr_tier3.pending && tier3_switch(true, 2505) == channel.rx_freq && !dmr_tier3.following);
    for (unsigned step = 0; step < 4; step++) {
        channel.vfo_offset_freq = (uint16_t)(100 | (step << 12));
        tier3_init(&channel);
        feed(0x99, 0, 0, 1);
        feed(0xb2, 99, 0, 2);
        assert(dmr_tier3.pending == (step < 3));
        if (step < 3) {
            const uint32_t offsets[] = {1250, 2500, 625};
            assert(tier3_switch(false, 3) == channel.rx_freq - offsets[step]);
        }
    }
    channel.vfo_offset_freq = 100;
    channel.rx_freq = 52000000;
    tier3_init(&channel);
    feed(0x99, 0, 0, 1);
    feed(0xb1, 101, 1, 2);
    assert(!dmr_tier3.pending);
    channel.rx_freq = 45000000;
    unsigned count = 0, opcode, carrier, slot, group;
    char hex[25];
    while (scanf("%24s %u %u %u %u", hex, &opcode, &carrier, &slot, &group) == 5) {
        assert(strlen(hex) == 24);
        uint8_t bytes[12];
        for (unsigned index = 0; index < 12; index++) {
            unsigned octet;
            assert(sscanf(hex + index * 2, "%2x", &octet) == 1);
            bytes[index] = (uint8_t)octet;
        }
        tier3_init(&channel);
        if (opcode != 25) feed(0x99, 0, 0, 1);
        bytes[11] ^= 1;
        tier3_control(bytes, 2, accept_all);
        assert(!dmr_tier3.pending && (opcode != 25 || !dmr_tier3.confirmed));
        bytes[11] ^= 1;
        tier3_control(bytes, 3, accept_all);
        if (opcode == 25) {
            assert(dmr_tier3.confirmed);
        } else {
            assert(dmr_tier3.pending && dmr_tier3.traffic_slot + 1u == slot && dmr_tier3.group == group);
            assert(dmr_tier3.traffic == channel.rx_freq + ((int)carrier - 100) * 1250);
        }
        count++;
    }
    tier3_init(NULL);
    assert(!dmr_tier3.pending && !dmr_tier3.control && !dmr_tier3.following);
    printf("Tier III: host cases OK, %u additional CSBK vectors + damaged CRCs OK\n", count);
    return 0;
}
