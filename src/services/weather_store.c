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

/*
 * OpenDMR, service: the alerts of weather radio kept, weather_store.h.
 */

#include <stdio.h>
#include <string.h>

#include "aprs_radio.h"
#include "codeplug.h"
#include "custom_data.h"
#include "datetime.h"
#include "flash_ring.h"
#include "radio.h"
#include "ui.h"
#include "weather_store.h"

_Static_assert((sizeof(weather_alert_t) == FLASH_RING_PAGE) && (offsetof(weather_alert_t, seq) == 4) &&
                   (offsetof(weather_alert_t, check) == 30), "an alert is a page of the ring");

#define SETTINGS_VERSION 1
#define NOTICE_MS        10000
#define DAY              86400u

static uint32_t held[WEATHER_STORE_MAX / 32];
static flash_ring_t ring = {.base = WEATHER_STORE_BASE, .pages = WEATHER_STORE_MAX, .mark = {'W', 'X'}, .held = held};

void weather_store_open(void)
{
    flash_ring_open(&ring);
}

int weather_store_count(void)
{
    return ring.count;
}

uint32_t weather_store_changes(void)
{
    return ring.changes;
}

bool weather_store_get(int index, weather_alert_t *out)
{
    return flash_ring_get(&ring, index, (uint8_t *)out) && (out->areas <= SAME_AREAS_MAX);
}

bool weather_store_put(weather_alert_t *a)
{
    return flash_ring_put(&ring, (uint8_t *)a);
}

bool weather_store_clear(void)
{
    return flash_ring_clear(&ring);
}

void weather_store_tick(void)
{
    static same_message_t m; // not on the input task's stack
    static weather_alert_t a;
    static codeplug_channel_t channel;
    int dbm;

    if (!aprs_radio_same(&m, &dbm)) {
        return;
    }
    memset(&a, 0, sizeof(a));
    a.dbm = (int8_t)((dbm < -127) ? -127 : ((dbm > 127) ? 127 : dbm));
    a.areas = m.areas;
    a.time = datetime_is_valid() ? datetime_now() : 0;
    a.frequency = radio_get_channel(&channel) ? channel.rx_freq : 0;
    memcpy(a.originator, m.originator, sizeof(a.originator));
    memcpy(a.event, m.event, sizeof(a.event));
    a.valid_min = m.valid_min;
    a.day = m.day;
    a.minute = m.minute;
    a.copies = m.copies;
    memcpy(a.from, m.from, sizeof(a.from));
    for (int i = 0; i < m.areas; i++) {
        memcpy(a.area[i], &m.text[13 + (7 * i)], sizeof(a.area[i]));
    }
    (void)weather_store_put(&a);
    if ((channel.not_in_codeplug_flag & CODEPLUG_WEATHER) == 0) { // the page shows it itself
        char own[4];

        (void)ui_notify_text(TEXT_WEATHER, weather_event_name(&a, own), UI_NOTICE_MAIL, NOTICE_MS);
    }
}

void weather_settings_load(weather_settings_t *s)
{
    if (!custom_data_read(CUSTOM_DATA_TYPE_WEATHER, (uint8_t *)s, sizeof(*s)) || (s->version != SETTINGS_VERSION) ||
        (s->channel > 6) || (s->always > 1)) {
        *s = (weather_settings_t){.version = SETTINGS_VERSION};
    }
}

void weather_settings_save(const weather_settings_t *s)
{
    weather_settings_t now;

    weather_settings_load(&now);
    if (memcmp(&now, s, sizeof(now)) != 0) {
        (void)custom_data_write(CUSTOM_DATA_TYPE_WEATHER, (const uint8_t *)s, sizeof(*s));
    }
}

/* ---- what the codes mean (NWSI 10-1712 A.4, 47 CFR 11.31) ---- */

#define WX_EVENT(code) [TEXT_WX_##code - TEXT_WX_TOR] = #code
static const char EVENTS[][3] = {
    WX_EVENT(TOR), WX_EVENT(TOA), WX_EVENT(SVR), WX_EVENT(SVA), WX_EVENT(SVS), WX_EVENT(SPS), WX_EVENT(SMW),
    WX_EVENT(FFW), WX_EVENT(FFA), WX_EVENT(FFS), WX_EVENT(FLW), WX_EVENT(FLA), WX_EVENT(FLS), WX_EVENT(CFW),
    WX_EVENT(CFA), WX_EVENT(HUW), WX_EVENT(HUA), WX_EVENT(HLS), WX_EVENT(TRW), WX_EVENT(TRA), WX_EVENT(SSW),
    WX_EVENT(SSA), WX_EVENT(TSW), WX_EVENT(TSA), WX_EVENT(WSW), WX_EVENT(WSA), WX_EVENT(BZW), WX_EVENT(SQW),
    WX_EVENT(HWW), WX_EVENT(HWA), WX_EVENT(EWW), WX_EVENT(DSW), WX_EVENT(AVW), WX_EVENT(AVA), WX_EVENT(EQW),
    WX_EVENT(VOW), WX_EVENT(FRW), WX_EVENT(HMW), WX_EVENT(NUW), WX_EVENT(RHW), WX_EVENT(CDW), WX_EVENT(CEM),
    WX_EVENT(LAE), WX_EVENT(LEW), WX_EVENT(EVI), WX_EVENT(SPW), WX_EVENT(CAE), WX_EVENT(BLU), WX_EVENT(TOE),
    WX_EVENT(ADR), WX_EVENT(NMN), WX_EVENT(EAN), WX_EVENT(NIC), WX_EVENT(NPT), WX_EVENT(RMT), WX_EVENT(RWT),
    WX_EVENT(DMO),
};
#undef WX_EVENT
_Static_assert(sizeof(EVENTS) == 57 * 3, "SAME event IDs must be contiguous");

// By the SS of an area: the states and territories, then the marine areas from 57 on; ".." none
static const char STATES[] =
    "..ALAK..AZARCA..COCTDEDCFLGA..HIIDILINIAKSKYLAMEMDMAMIMNMSMOMTNENVNHNJNMNYNCNDOHOKORPA..RISCSDTNTXUTVTVA..WAWVWIWY"
    "PZPKPHASPS......PMGU....MP....PRAN..AM..GMVI........................LSLMLHLC..LELOSL";
static const char *const PARTS[10] = {"", " NW", " N", " NE", " W", " C", " E", " SW", " S", " SE"};

const char *weather_event_name(const weather_alert_t *a, char *own)
{
    for (size_t i = 0; i < (sizeof(EVENTS) / sizeof(EVENTS[0])); i++) {
        if (memcmp(EVENTS[i], a->event, 3) == 0) {
            return text((text_id_t)(TEXT_WX_TOR + i));
        }
    }
    memcpy(own, a->event, 3);
    own[3] = '\0';
    return own;
}

text_id_t weather_originator(const weather_alert_t *a)
{
    static const struct {
        char code[4];
        uint16_t name;
    } BY[] = {{"WXR", TEXT_WX_BY_NWS}, {"EAS", TEXT_WX_BY_EAS}, {"CIV", TEXT_WX_BY_CIV}, {"PEP", TEXT_WX_BY_PEP}};

    for (size_t i = 0; i < (sizeof(BY) / sizeof(BY[0])); i++) {
        if (memcmp(BY[i].code, a->originator, 3) == 0) {
            return (text_id_t)BY[i].name;
        }
    }
    return TEXT_COUNT;
}

void weather_area(const weather_alert_t *a, int i, char *out, size_t size)
{
    const char *code = a->area[i];
    bool number = true;

    for (int k = 0; k < 6; k++) {
        number = number && (code[k] >= '0') && (code[k] <= '9');
    }
    if (number && (memcmp(code, "000000", 6) == 0)) {
        snprintf(out, size, "US");
        return;
    }
    size_t state = number ? (size_t)(((code[1] - '0') * 10) + (code[2] - '0')) : 0;

    if (!number || ((state * 2) >= (sizeof(STATES) - 1)) || (STATES[state * 2] == '.')) {
        snprintf(out, size, "%.6s", code);
        return;
    }
    const char *part = PARTS[code[0] - '0'];

    if (memcmp(&code[3], "000", 3) == 0) {
        snprintf(out, size, "%.2s%s", &STATES[state * 2], part);
    } else {
        snprintf(out, size, "%.2s %.3s%s", &STATES[state * 2], &code[3], part);
    }
}

uint32_t weather_issued(const weather_alert_t *a)
{
    datetime_fields_t f;

    if (a->time == 0) {
        return 0;
    }
    datetime_to_fields(a->time, &f);
    f.year = (uint16_t)(f.year + (((f.month == 1) && (a->day > 300)) ? -1 : (((f.month == 12) && (a->day < 60)) ? 1 : 0)));
    f.month = f.day = 1;
    f.hour = f.minute = f.second = 0;
    return datetime_from_fields(&f) + ((a->day - 1u) * DAY) + (a->minute * 60u);
}
