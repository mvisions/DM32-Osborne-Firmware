#ifndef DM32_DMR_TIER3_H
#define DM32_DMR_TIER3_H

#include "codeplug.h"
#include "dmr_l2.h"

typedef struct {
    uint32_t control, traffic, group, last_ms;
    uint16_t plan;
    uint8_t control_slot, traffic_slot, colour;
    bool confirmed, following, restrict_group;
    volatile bool pending;
} dmr_tier3_t;

extern dmr_tier3_t dmr_tier3;
void tier3_init(const codeplug_channel_t *channel);
void tier3_control(const uint8_t info[12], uint32_t now, bool (*accept)(uint32_t, uint32_t));
bool tier3_voice(const dmr_lc_t *call, uint32_t now);
void tier3_tick(uint32_t now);
uint32_t tier3_switch(bool scanning, uint32_t now);

#endif
