#include "dmr_tier3.h"

#define ALOHA_MS 5000u
#define TRAFFIC_MS 1500u

dmr_tier3_t dmr_tier3;

void tier3_init(const codeplug_channel_t *channel)
{
    dmr_tier3 = (dmr_tier3_t){0};
    if (channel && codeplug_channel_tier3(channel) && codeplug_frequency_is_valid(channel->rx_freq)) {
        dmr_tier3.control = channel->rx_freq;
        dmr_tier3.control_slot = (channel->flag2 & 0x40) != 0;
        dmr_tier3.colour = codeplug_colour_code(channel);
        dmr_tier3.plan = channel->vfo_offset_freq;
        dmr_tier3.restrict_group = channel->rx_group_list != 0;
    }
}

static uint32_t id24(const uint8_t *bytes)
{
    return ((uint32_t)bytes[0] << 16) | ((uint32_t)bytes[1] << 8) | bytes[2];
}

void tier3_control(const uint8_t info[12], uint32_t now, bool (*accept)(uint32_t, uint32_t))
{
    dmr_tier3_t *state = &dmr_tier3;
    if (!state->control || state->following || state->pending || info[1] || !dmr_crc_ccitt_check(info, DMR_MASK_CSBK)) {
        return;
    }
    if (info[0] == 0x99) {
        state->confirmed = true;
        state->last_ms = now;
        return;
    }
    if ((info[0] != 0xb1 && info[0] != 0xb2) || !state->confirmed || now - state->last_ms >= ALOHA_MS) {
        return;
    }
    static const int32_t steps[] = {1250, 2500, 625};
    unsigned spacing = state->plan >> 12;
    int32_t reference = state->plan & 0xfff;
    int32_t carrier = (info[2] << 4) | (info[3] >> 4);
    unsigned slot = (info[3] >> 3) & 1;
    if (!reference || reference == 4095 || !carrier || carrier == 4095 || spacing >= sizeof(steps) / sizeof(steps[0]) ||
        (carrier == reference && slot == state->control_slot)) {
        return;
    }
    int32_t frequency = (int32_t)state->control + (carrier - reference) * steps[spacing];
    uint32_t group = id24(info + 4);
    if (frequency <= 0 || !codeplug_frequency_is_valid(frequency) || !group || !accept(group, id24(info + 7))) {
        return;
    }
    state->group = group;
    state->traffic = frequency;
    state->traffic_slot = slot;
    state->pending = true;
}

bool tier3_voice(const dmr_lc_t *call, uint32_t now)
{
    if (!dmr_tier3.following || dmr_tier3.pending || call->flco != DMR_FLCO_GROUP || call->fid ||
        (call->options & 0x40) || call->dst != dmr_tier3.group) {
        return false;
    }
    dmr_tier3.last_ms = now;
    return true;
}

void tier3_tick(uint32_t now)
{
    if (dmr_tier3.following) {
        if (now - dmr_tier3.last_ms >= TRAFFIC_MS) {
            dmr_tier3.pending = true;
        }
    } else if (now - dmr_tier3.last_ms >= ALOHA_MS) {
        dmr_tier3.confirmed = false;
    }
}

uint32_t tier3_switch(bool scanning, uint32_t now)
{
    dmr_tier3.following = !scanning && !dmr_tier3.following && dmr_tier3.pending && dmr_tier3.confirmed &&
                          now - dmr_tier3.last_ms < ALOHA_MS;
    dmr_tier3.pending = false;
    dmr_tier3.confirmed = false;
    dmr_tier3.last_ms = now;
    return dmr_tier3.following ? dmr_tier3.traffic : dmr_tier3.control;
}
