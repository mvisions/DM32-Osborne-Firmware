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

#include <stdio.h>
#include "util.h"
#include "paint.h"
#include "widgets.h"
#include "draw.h"
#include "fonts.h"
#include "text.h"
#include "paint.h"

// S meter of docs/manual (all the time in receive, squelch open or not): the reading, then 13 segments, S1 - S9
// and +10 - +40 dB. Full (channel screen): reading above the segments, scale below. Compact (VFO screen, dual watch):
// reading and segments on one line. The area is cleared when not active (transmitting).
#define SEGMENTS          13 // the scale's steps: S1 - S9, +10 - +40 dB
#define UNLIT_ALPHA_DARK  2  // of FB_ALPHA_OPAQUE: the bar beyond the reading
#define UNLIT_ALPHA_LIGHT 2
#define COMPACT_READING 70 // width of the reading in the compact form
#define SEGMENT_GAP     3  // between the segments (as up to 0.11)
#define SIGNAL_RAIL_SEGMENTS 12
#define SIGNAL_RAIL_RED_FROM 8 // eight green cells, then four red peak cells

// The usual scale: S1 at -121 dBm, 6 dB a unit, S9 at -73 dBm. With no antenna the receiver reads -140 dBm (VHF) and
// -135 dBm (UHF), and a quiet channel outdoors shows S0; indoors, electronics' noise can light S1 (-116 dBm on VHF
// away from a computer). The main firmware's S1 (the raw reading 81: -96 dBm VHF, -86 dBm UHF) left fair signals at
// S0 (issue #42)
#define DBM_S1      (-121)
#define DB_PER_UNIT 6
#define DBM_S9      (DBM_S1 + (8 * DB_PER_UNIT))
#define OVER_S9_MAX 60

void s_meter_set_signal(s_meter_data_t *data, int dbm)
{
    data->s_units = 0;
    data->over_s9 = 0;
    if (dbm >= DBM_S1) {
        data->s_units = (int8_t)MIN(9, 1 + ((dbm - DBM_S1) / DB_PER_UNIT));
        data->over_s9 = (int8_t)CLAMP(dbm - DBM_S9, 0, OVER_S9_MAX);
    }
}

// The 13 segments of a bar w wide from x (as up to 0.11): their width, the left of segment i
static int32_t segment_width(int32_t w)
{
    return (w - ((SEGMENTS - 1) * SEGMENT_GAP)) / SEGMENTS;
}

static int32_t segment_x(int32_t x, int32_t w, int32_t i)
{
    return x + (i * (segment_width(w) + SEGMENT_GAP));
}

void s_meter_draw(int32_t y, const s_meter_data_t *data)
{
    static const char *const scale[SEGMENTS] = {"1",  NULL, "3",  NULL,  "5",  NULL, "7",
                                                NULL, "9",  NULL, "+20", NULL, "+40"};
    const int32_t bar_x = WIDGET_MARGIN + (data->compact ? COMPACT_READING : 0);
    const int32_t width = FB_WIDTH - WIDGET_SAFE - bar_x;
    // compact: as high as the reading's capitals and digits beside it (roboto20: 14 rows from 5 below the top)
    const int32_t bar_height = (data->compact ? 8 : 12);
    const int32_t bar_y = y + (data->compact ? 8 : 30); // compact: on the reading's caps
    char reading[12];

    if (!fb_window_rows(y, y + (data->compact ? S_METER_COMPACT_HEIGHT : S_METER_HEIGHT))) {
        return;
    }
    draw_fill_rect(0, y, FB_WIDTH, (data->compact ? S_METER_COMPACT_HEIGHT : S_METER_HEIGHT), THEME_COLOUR_BACKGROUND);

    if (!data->active) {
        return;
    }

    snprintf(reading, sizeof(reading), "S%d", ((data->over_s9 > 0) ? 9 : data->s_units));
    const font_t *font = (data->compact ? &font_roboto20 : &font_roboto22);
    const font_t *small = &font_roboto12; // as the scale

    draw_text(WIDGET_MARGIN, y, reading, font, FONT_ALIGN_LEFT, (data->open ? THEME_COLOUR_RX : THEME_COLOUR_TEXT));
    if (data->over_s9 > 0) {
        // over S9: "+20dB" as small as the scale and red as its part of the bar, on the same baseline
        snprintf(reading, sizeof(reading), "+%ddB", data->over_s9);
        draw_text(WIDGET_MARGIN + font_text_width(font, "S9") + 2, y + font->ascent - small->ascent, reading, small,
                  FONT_ALIGN_LEFT, THEME_COLOUR_TX);
    }

    s_meter_draw_bar(bar_x, bar_y, width, bar_height, data);
    for (int32_t i = 0; i < SEGMENTS; i++) {
        // under its segment's middle, or its step's
        int32_t x = widgets_classic() ? (segment_x(bar_x, width, i) + (segment_width(width) / 2))
                              : (bar_x + ((i * width) / SEGMENTS) + (width / (2 * SEGMENTS)));

        if (scale[i]) {
            draw_text(MIN(x, FB_WIDTH - WIDGET_SAFE - 8), bar_y + bar_height + (data->compact ? 1 : 4), scale[i],
                      &font_roboto12, FONT_ALIGN_CENTER, (i >= 9) ? THEME_COLOUR_TX : THEME_COLOUR_TEXT_DIM);
        }
    }
}

// The steps lit of the 13
static int32_t lit_steps(const s_meter_data_t *data)
{
    const int32_t lit = (data->over_s9 > 0) ? MIN(SEGMENTS, 9 + ((data->over_s9 + 9) / 10)) : data->s_units;

    return MAX(2, lit); // at least the first two cells stay alive at the receiver's noise floor
}

// Twelve narrow/tall Osborne RF cells, rising from the bottom; eight green, four red. Idle cells stay tinted instead of
// disappearing into gray. Active cells get a compact halo and a bright edge, with no timer or animation.
void s_meter_draw_signal_rail(int32_t x, int32_t y, int32_t w, int32_t h, int dbm)
{
    const int32_t gap = (h >= 150) ? 3 : 1;
    const int32_t cell_height = (h - ((SIGNAL_RAIL_SEGMENTS - 1) * gap)) / SIGNAL_RAIL_SEGMENTS;
    const int32_t cell_width = w - 6;
    const int32_t total_height = (SIGNAL_RAIL_SEGMENTS * cell_height) + ((SIGNAL_RAIL_SEGMENTS - 1) * gap);
    const int32_t cell_x = x + ((w - cell_width) / 2);
    const int32_t first_y = y + h - total_height;
    const uint16_t black = paint_rgb(0x000000);
    const uint16_t white = paint_rgb(0xFFFFFF);
    const uint16_t rx = theme_colour(THEME_COLOUR_RX);
    const uint16_t tx = theme_colour(THEME_COLOUR_TX);
    const uint16_t idle_green = paint_mix(black, rx, 92);
    const uint16_t idle_red = paint_mix(black, tx, 92);
    const uint16_t lit_green = paint_mix(rx, white, 82);
    const uint16_t lit_red = paint_mix(tx, white, 76);
    int32_t lit = 2; // keep the first two green cells alive as a minimum-noise indicator

    if ((w < 8) || (cell_height <= 0) || !fb_window_rows(y - 2, y + h + 2)) {
        return;
    }
    if ((dbm >= DBM_S1) && (dbm <= DBM_S9)) {
        lit = MAX(2, 1 + (((dbm - DBM_S1) * 7) / (DBM_S9 - DBM_S1)));
    } else if (dbm > DBM_S9) {
        lit = MIN(SIGNAL_RAIL_SEGMENTS, 8 + (((dbm - DBM_S9) + 5) / DB_PER_UNIT));
    }

    paint_round_rect(cell_x - 2, first_y - 2, cell_width + 4, total_height + 4, 3,
                     theme_colour(THEME_COLOUR_LINE), FB_ALPHA_OPAQUE);
    paint_round_rect(cell_x - 1, first_y - 1, cell_width + 2, total_height + 2, 2, theme_card(), FB_ALPHA_OPAQUE);
    for (int32_t i = 0; i < SIGNAL_RAIL_SEGMENTS; i++) {
        const int32_t cell_y = first_y + total_height - cell_height - (i * (cell_height + gap));
        const bool red = i >= SIGNAL_RAIL_RED_FROM;
        const bool active = i < lit;
        const uint16_t idle = red ? idle_red : idle_green;
        const uint16_t bright = red ? lit_red : lit_green;

        if (active) {
            paint_fill(cell_x - 1, cell_y - 1, cell_width + 2, cell_height + 2, bright, 4);
            paint_fill(cell_x, cell_y, cell_width, cell_height, bright, FB_ALPHA_OPAQUE);
            if (cell_height > 3) {
                paint_fill(cell_x + 2, cell_y + 1, cell_width - 4, 1, paint_mix(bright, white, 88), 12);
            }
        } else {
            paint_fill(cell_x, cell_y, cell_width, cell_height, idle, FB_ALPHA_OPAQUE);
            if (cell_height > 4) {
                paint_fill(cell_x + 2, cell_y + 1, cell_width - 4, 1, paint_mix(idle, white, 44), 8);
            }
        }
    }
}

void s_meter_draw_signal_rail_reading(int32_t x, int32_t y, int32_t w, int dbm)
{
    char reading[12];

    if (dbm <= -160) {
        snprintf(reading, sizeof(reading), "--");
    } else {
        snprintf(reading, sizeof(reading), "%d", dbm);
    }
    draw_text(x + (w / 2), y, reading, &font_roboto12_bold, FONT_ALIGN_CENTER,
              (dbm <= -160) ? THEME_COLOUR_TEXT_DIM : THEME_COLOUR_RX);
    draw_text(x + (w / 2), y + 11, "dBm", &font_roboto12, FONT_ALIGN_CENTER, THEME_COLOUR_TEXT_DIM);
}

// The scale's 13 steps (S1 - S9, +10 - +40 dB): classic, segments in two colours as up to 0.11 (#368), S1 - S9 in the
// receive colour, over S9 in the transmit colour, the rest unlit (segment_x()); else one bar in the meter's colours
// (green to yellow, over S9 red), lit to the reading, the rest a faint tint of the same (paint.h)
void s_meter_draw_bar(int32_t x, int32_t y, int32_t w, int32_t h, const s_meter_data_t *data)
{
    int32_t lit = lit_steps(data);

    if (!widgets_classic()) {
        paint_meter_bar(x, y, w, h, (lit * w) / SEGMENTS, theme_dark() ? UNLIT_ALPHA_DARK : UNLIT_ALPHA_LIGHT,
                        (9 * w) / SEGMENTS, theme_colour(THEME_COLOUR_TX));
        return;
    }
    for (int32_t i = 0; i < SEGMENTS; i++) {
        theme_colour_t colour = (i >= lit) ? THEME_COLOUR_OFF : ((i < 9) ? THEME_COLOUR_RX : THEME_COLOUR_TX);

        paint_fill(segment_x(x, w, i), y, segment_width(w), h, theme_colour(colour), FB_ALPHA_OPAQUE);
    }
}

void s_meter_draw_column(int32_t x, int32_t y, int32_t w, int32_t h, const s_meter_data_t *data)
{
    paint_meter_column(x, y, w, h, (lit_steps(data) * h) / SEGMENTS,
                       theme_dark() ? UNLIT_ALPHA_DARK : UNLIT_ALPHA_LIGHT, (9 * h) / SEGMENTS,
                       theme_colour(THEME_COLOUR_TX));
}
