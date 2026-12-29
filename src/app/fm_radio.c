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
 * OpenDMR, screen: the FM broadcast radio (uiFMRadio.c, docs/manual fm-radio.png): a card with the frequency
 * large and the RDS station name, the signal (estimated dBm with RX LED rays), the 87 - 108 MHz dial, the RDS
 * radio text, stereo in the status bar.
 *
 *   rotary, LEFT / RIGHT: 100 kHz steps; # / *: seek up / down; digits: a frequency (999 is 99.9 MHz, 1071 107.1 MHz);
 *   left key: squelch on / off (muted when the receiver finds no station); right key, SK1 or PTT: back (the receiver
 *   off). The frequency and the squelch are saved (CUSTOM_DATA_TYPE_FM_STATE; the main firmware kept them until
 *   power off only) when the screen is left and at power off. So is "playing": switched off on this screen, the
 *   radio starts on it again (fm_radio_was_playing()).
 *
 * The channel first (#135): a call on it (the squelch and tone open; on a digital channel any signal, which isn't
 * received while the radio plays) takes the radio home, the receiver paused (muted, still tuned); once the channel is
 * quiet (RADIO_QUIET_MS) the radio comes back. A key or the rotary in between, or another screen, switches it off.
 * Busy already when the radio starts (a squelch always open) is no call: the radio stays.
 *
 * The receiver is services/fm_broadcast.c (drivers/rda5807.c). Its status and RDS are read on the
 * screen's timer: the RDS group comes every 88 ms (read every 20 ms, none lost), the status is enough every 300 ms
 * except during the weak-station sweep, when each 20 ms sample is used to confirm a candidate.
 */

#include <stdio.h>
#include <string.h>
#include "util.h"
#include "widgets.h"
#include "paint.h"
#include "draw.h"
#include "fonts.h"
#include "battery.h"
#include "datetime.h"
#include "fm_broadcast.h"
#include "custom_data.h"
#include "power.h"
#include "list_screen.h"
#include "menus.h"
#include "fm_radio.h"
#include "radio.h"
#include "sound.h"
#include "channel_screen.h"
#include "vfo_screen.h"

#define POLL_MS          20 // RDS: a group every 88 ms, the chip keeps the last one only
#define STATUS_EVERY     15 // polls: the status every 300 ms
// The Osborne FM composition keeps the same signal rail as the digital home screens, with frequency, RDS and dial
// filling the right-hand column.
#define FREQ_X           RADIO_HOME_LEFT
#define NAME_Y           (RADIO_HOME_CARD_Y + 1)
#define FM_FREQUENCY_Y   RADIO_HOME_PRIMARY_Y
#define CURSOR_ROWS      3  // the place of the next digit typed, under the baseline
#define DIAL_LABEL_Y     (RADIO_HOME_CARD_Y + 37)
#define DIAL_BASE_Y      (RADIO_HOME_CARD_Y + 61)
#define DIAL_HINT_Y      (RADIO_HOME_CARD_Y + 64)
#define SIGNAL_RAIL_TOP  40
#define SIGNAL_RAIL_H    215
#define TEXT_Y           (RADIO_HOME_CARD_Y + 22)
#define TEXT_LINES       1
#define DIGITS_MAX       4
// The receiver's RSSI (dBuV, uncalibrated) as an estimated dBm into 50 ohms (0 dBm is 107 dBuV); measured here:
// -87 dBm on an empty channel, -42 dBm on a strong local station
#define DBUV_TO_DBM    107

// Keep the main number at the same size and position as channel and VFO names/frequencies.
static const freq_style_t FREQ_STYLE_FM = {&font_roboto24_bold, NULL, 0};

#define FM_STATE_VERSION 1

static uint16_t frequency = 999; // 100 kHz units
static bool squelch = false;
static bool keep_audio_on_cover = false;

// What is saved, and as last read or written
static struct {
    uint16_t version;
    uint16_t frequency;
    uint8_t squelch;
    uint8_t playing; // this screen was on: switched off here
    uint8_t unused[2];
} saved;
static bool saved_read = false;
static bool playing = false;
static bool interrupted = false;           // home for a call, back once the channel is quiet
static const ui_screen_t *call_screen;     // the screen the call went to
static bool heard = false;                 // the channel's audio when last looked

static void load(void)
{
    if (saved_read) {
        return;
    }
    saved_read = true;
    if (custom_data_read(CUSTOM_DATA_TYPE_FM_STATE, (uint8_t *)&saved, sizeof(saved)) &&
        (saved.version == FM_STATE_VERSION) &&
        (saved.frequency >= FM_BROADCAST_FREQ_MIN) && (saved.frequency <= FM_BROADCAST_FREQ_MAX)) {
        frequency = saved.frequency;
        squelch = (saved.squelch != 0);
    }
}

static bool unsaved(void)
{
    return (saved.version != FM_STATE_VERSION) || (saved.frequency != frequency) || ((saved.squelch != 0) != squelch) ||
           ((saved.playing != 0) != playing);
}

static void save(void)
{
    if (!unsaved()) {
        return;
    }
    saved.version = FM_STATE_VERSION;
    saved.frequency = frequency;
    saved.squelch = squelch;
    saved.playing = playing;
    custom_data_write(CUSTOM_DATA_TYPE_FM_STATE, (const uint8_t *)&saved, sizeof(saved));
}

bool fm_radio_was_playing(void)
{
    load();
    return (saved.version == FM_STATE_VERSION) && (saved.playing != 0);
}
static char digits[DIGITS_MAX + 1];
static int digit_count = 0;
static int polls = 0;
static fm_broadcast_status_t status;

// Reads the receiver; true when something shown changed
static bool update(void)
{
    fm_broadcast_status_t now;
    bool changed;

    fm_broadcast_get_status(&now);
    changed = (memcmp(&now, &status, sizeof(now)) != 0);
    status = now;
    frequency = status.frequency;
    fm_broadcast_mute(squelch && (status.seeking || !status.station));
    return changed;
}

static void tune(uint16_t to)
{
    digit_count = 0;
    fm_broadcast_tune(to);
}

// The digits typed so far as a frequency: 3 digits (87.0 - 99.9 MHz) or 4 starting with 1 (100.0 - 108.0 MHz);
// 0 while not complete
static uint16_t entered_frequency(void)
{
    int value = 0;

    if (digit_count < ((digits[0] == '1') ? 4 : 3)) {
        return 0;
    }
    for (int i = 0; i < digit_count; i++) {
        value = (value * 10) + (digits[i] - '0');
    }
    return (uint16_t)value;
}

static void enter_digit(int digit)
{
    uint16_t entered;

    if ((digit_count == 0) && (digit != 8) && (digit != 9) && (digit != 1)) {
        ui_key_beep(SOUND_ERROR); // a frequency starts with 8, 9 or 1
        return;
    }
    digits[digit_count++] = (char)('0' + digit);
    digits[digit_count] = '\0';
    entered = entered_frequency();
    if (entered != 0) {
        digit_count = 0;
        if ((entered >= FM_BROADCAST_FREQ_MIN) && (entered <= FM_BROADCAST_FREQ_MAX)) {
            tune(entered);
        } else {
            ui_key_beep(SOUND_ERROR);
        }
    }
}

// Pushed (its state 0) or back on top (the receiver was stopped when it was covered, paused for a call)
static void enter(void *arg)
{
    int32_t *started = ui_state();

    (void)arg;
    if (*started == 0) {
        *started = 1;
        digit_count = 0;
    }
    polls = 0;
    load();
    interrupted = false;
    keep_audio_on_cover = false;
    heard = radio_channel_busy(); // busy already (a squelch always open): no call
    if (fm_broadcast_is_on()) {
        fm_broadcast_pause(false); // back after a call
    } else if (!fm_broadcast_start(frequency)) {
        sound_play(SOUND_ERROR); // no receiver
        ui_pop();
        return;
    }
    playing = true;
    save();
    power_off_save_register(save); // the last frequency, and "playing", kept when switched off here
    update();
    ui_timer_start(POLL_MS);
}

// The receiver off, saved as not playing
static void stop(void)
{
    interrupted = false;
    fm_broadcast_stop();
    playing = false;
    save();
}

// Popped, home, or covered: stopped; home for a call: paused
static void leave(void)
{
    if (keep_audio_on_cover) {
        keep_audio_on_cover = false;
        return; // keep the commercial FM audio while another screen is shown (SK2+0 path)
    }
    if (interrupted) {
        fm_broadcast_pause(true);
    } else {
        stop();
    }
}

bool fm_radio_hook(const ui_event_t *ev)
{
    bool now = radio_channel_busy();
    bool call = now && !heard; // a squelch always open: no call
    const ui_screen_t *top = ui_top_screen();

    // The secret menu is also available over an ordinary channel or VFO. Keep reception running while the main-menu
    // overlay mutes its speaker output; audio resumes when the menu stack closes.
    if ((ev->type == UI_EVENT_KEY_PRESS) && (ev->key == UI_KEY_0) &&
        (ev->modifiers & UI_MODIFIER_SK2) && ((top == &channel_screen) || (top == &vfo_screen))) {
        ui_push(&list_screen, (void *)&main_menu_secret);
        return true;
    }

    heard = now;
    if (top == &fm_radio_screen) {
        if (call) {
            interrupted = true;
            ui_home(); // leave(): paused
            call_screen = ui_top_screen();
        }
    } else if (interrupted) {
        if ((top != call_screen) || (ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_ROTARY)) {
            stop(); // the channel taken (the PTT too), or another screen (a lock screen ...): the radio not back
        } else if (radio_channel_quiet()) {
            ui_push(&fm_radio_screen, NULL);
        }
    }
    return false;
}

static bool handle(const ui_event_t *ev)
{
    bool press = (ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_REPEAT);

    switch (ev->type) {
        case UI_EVENT_TIMER: {
            bool changed = fm_broadcast_poll_rds();
            if (status.seeking || (++polls >= STATUS_EVERY)) {
                polls = 0;
                changed |= update();
            }
            ui_timer_start(POLL_MS);
            return changed;
        }
        case UI_EVENT_DATA:
            return true; // battery, time
        case UI_EVENT_ROTARY:
            tune(frequency + ev->steps);
            break;
        case UI_EVENT_KEY_LONG:
            if (ev->key == UI_KEY_RED) {
                keep_audio_on_cover = false;
                ui_home();
            }
            return false;
        case UI_EVENT_KEY_RELEASE:
            if ((ev->key == UI_KEY_SK1) && !ev->long_press) {
                keep_audio_on_cover = false;
                ui_pop();
            } else if ((ev->key == UI_KEY_RED) && !ev->long_press) {
                if (digit_count > 0) {
                    digit_count = 0;
                    return true;
                }
                keep_audio_on_cover = false;
                ui_pop();
            }
            return false;
        default:
            if (!press) {
                return false;
            }
            if (ev->key == UI_KEY_PTT) {
                keep_audio_on_cover = false;
                ui_pop();
                return false;
            } else if ((ev->key == UI_KEY_GREEN) && (ev->type == UI_EVENT_KEY_PRESS)) {
                squelch = !squelch;
            } else if ((ev->key == UI_KEY_0) && (ev->type == UI_EVENT_KEY_PRESS) &&
                       ((ev->modifiers & UI_MODIFIER_SK2) != 0)) {
                digit_count = 0;
                keep_audio_on_cover = true;
                ui_push(&list_screen, (void *)&main_menu_secret);
                return true; // consume SK2+0: show the menu list (Chess is one row), never launch Chess directly
            } else if ((ev->key == UI_KEY_LEFT) || (ev->key == UI_KEY_RIGHT)) {
                tune(frequency + ((ev->key == UI_KEY_RIGHT) ? 1 : -1));
            } else if (((ev->key == UI_KEY_HASH) || (ev->key == UI_KEY_STAR)) && (ev->type == UI_EVENT_KEY_PRESS)) {
                digit_count = 0;
                fm_broadcast_seek(ev->key == UI_KEY_HASH);
            } else if ((ui_key_digit(ev->key) >= 0) && (ev->type == UI_EVENT_KEY_PRESS)) {
                enter_digit(ui_key_digit(ev->key));
            } else {
                return false;
            }
            break;
    }
    update();
    return true;
}

// Text on up to TEXT_LINES lines between the safe margins, broken at spaces when it can
static void draw_wrapped(int32_t y, const char *text_in, const font_t *font, theme_colour_t colour)
{
    const int32_t width = FB_WIDTH - FREQ_X - WIDGET_SAFE;
    char line[FM_BROADCAST_RDS_TEXT + 1];

    for (int l = 0; (l < TEXT_LINES) && (*text_in != '\0'); l++) {
        int length = 0;
        int last_space = -1;

        while ((text_in[length] != '\0') && (length < FM_BROADCAST_RDS_TEXT)) {
            memcpy(line, text_in, length + 1);
            line[length + 1] = '\0';
            if (font_text_width(font, line) > width) {
                break;
            }
            if (text_in[length] == ' ') {
                last_space = length;
            }
            length++;
        }
        if ((text_in[length] != '\0') && (last_space > 0)) {
            length = last_space + 1;
        }
        memcpy(line, text_in, length);
        line[length] = '\0';
        draw_text(FREQ_X, y + (l * font->line_height), line, font, FONT_ALIGN_LEFT, colour);
        text_in += length;
        while (*text_in == ' ') {
            text_in++;
        }
    }
}

// Horizontal FM tuner scale: labelled 4 MHz marks, 0.5 MHz ticks and a red pointer at the tuned frequency.
static void draw_dial(uint16_t at)
{
    static const uint16_t major[] = {880, 920, 960, 1000, 1040, 1080};
    static const char *const labels[] = {"88", "92", "96", "100", "104", "108"};
    const int32_t x0 = FREQ_X;
    const int32_t right = RADIO_HOME_RIGHT;
    const int32_t width = right - x0;
    const int32_t span = FM_BROADCAST_FREQ_MAX - FM_BROADCAST_FREQ_MIN;
    const int32_t line_y = DIAL_BASE_Y;

    separator_draw(x0, line_y, width);
    for (size_t i = 0; i < (sizeof(major) / sizeof(major[0])); i++) {
        int32_t x = x0 + (((int32_t)major[i] - FM_BROADCAST_FREQ_MIN) * width) / span;
        font_align_t align = (i == 0) ? FONT_ALIGN_LEFT :
                             (i == ((sizeof(major) / sizeof(major[0])) - 1)) ? FONT_ALIGN_RIGHT : FONT_ALIGN_CENTER;

        draw_text(x, DIAL_LABEL_Y, labels[i], &font_roboto12_bold, align, THEME_COLOUR_TEXT);
        draw_fill_rect(x, DIAL_LABEL_Y + 13, 1, line_y - (DIAL_LABEL_Y + 13), THEME_COLOUR_LINE);
    }
    for (int32_t value = FM_BROADCAST_FREQ_MIN; value <= FM_BROADCAST_FREQ_MAX; value += 5) {
        int32_t x = x0 + (((value - FM_BROADCAST_FREQ_MIN) * width) / span);
        bool major_tick = (value >= major[0]) && (((value - major[0]) % 40) == 0);
        bool whole_mhz = ((value % 10) == 0);
        int32_t height = major_tick ? 9 : (whole_mhz ? 6 : 3);

        draw_fill_rect(x, line_y - height, 1, height,
                       major_tick ? THEME_COLOUR_RX : THEME_COLOUR_TEXT_DIM);
    }
    int32_t needle_x = x0 + ((((int32_t)at - FM_BROADCAST_FREQ_MIN) * width) / span);
    draw_fill_rect(needle_x - 1, DIAL_LABEL_Y + 13, 3, line_y - (DIAL_LABEL_Y + 13) + 2,
                   THEME_COLOUR_TX);
    for (int32_t d = 0; d <= 3; d++) {
        draw_fill_rect(needle_x - d, line_y + d + 1, (2 * d) + 1, 1, THEME_COLOUR_TX);
    }
    draw_text_fitted(FREQ_X, DIAL_HINT_Y, "FLECHAS: SINTONIZAR", &font_roboto12,
                     right - FREQ_X, THEME_COLOUR_TEXT_LABEL);
}

// The FM screen's compact RF row: signal label, calibrated dBm estimate and RX LED rays.
static void draw_signal(void)
{
    const int32_t dbm = (!status.seeking && status.rssi != 0) ? ((int32_t)status.rssi - DBUV_TO_DBM) : -130;
    s_meter_draw_signal_rail(3, SIGNAL_RAIL_TOP, S_METER_RAIL_WIDTH, SIGNAL_RAIL_H, dbm);
    s_meter_draw_signal_rail_reading(0, SIGNAL_RAIL_TOP + SIGNAL_RAIL_H + 7, S_METER_RAIL_READING_WIDTH, dbm);
}

// Top left: the frequency (or the digits being typed, the place of the next one underlined) with MHz, the RDS station
// name or "seeking" under it
static void draw_frequency(void)
{
    const freq_style_t *style = &FREQ_STYLE_FM;
    const int32_t y = FM_FREQUENCY_Y;
    char buffer[16];
    int32_t x;

    if (digit_count > 0) {
        x = freq_text_draw(FREQ_X, y, digits, style, THEME_COLOUR_ACCENT);
        draw_fill_rect(x + 2, y + style->large->ascent + 2, font_text_width(style->large, "0") - 4, CURSOR_ROWS,
                       THEME_COLOUR_ACCENT);
    } else {
        snprintf(buffer, sizeof(buffer), "%d.%02d", status.frequency / 10, (status.frequency % 10) * 10);
        x = freq_text_draw(FREQ_X, y, buffer, style, THEME_COLOUR_TEXT);
        (void)x;
    }
    draw_text(RADIO_HOME_RIGHT, y + 7, "MHz", &font_roboto12, FONT_ALIGN_RIGHT, THEME_COLOUR_TEXT_DIM);

    if (status.seeking) {
        draw_text(FREQ_X, NAME_Y, text(TEXT_UI_SEEKING), &font_roboto12_bold, FONT_ALIGN_LEFT,
                  THEME_COLOUR_WARNING);
    } else if (fm_broadcast_rds_name()[0] != '\0') {
        draw_text_fitted(FREQ_X, NAME_Y, fm_broadcast_rds_name(), &font_roboto17_bold,
                         RADIO_HOME_RIGHT - FREQ_X, THEME_COLOUR_TEXT_LABEL);
    }
}

static void draw(void)
{
    bars_status_t bar = {0};

    bar.state = (status.station ? BARS_RECEIVING : BARS_IDLE);
    // The changing mode and stereo state are shown once in the lower tiles.
    bars_draw_preview_header("RADIO", NULL, NULL, bar.state);

    card_box_draw(RADIO_HOME_X, RADIO_HOME_HEADER_Y, RADIO_HOME_WIDTH, RADIO_HOME_HEADER_HEIGHT, CARD_RADIUS, false, 0);
    card_box_draw(RADIO_HOME_X, RADIO_HOME_CARD_Y, RADIO_HOME_WIDTH, RADIO_HOME_CARD_HEIGHT, CARD_RADIUS, false, 0);

    draw_frequency();
    draw_wrapped(TEXT_Y, fm_broadcast_rds_text(), &font_roboto12, THEME_COLOUR_TEXT_SECOND);
    separator_draw(FREQ_X, RADIO_HOME_GRID_Y - 2, RADIO_HOME_RIGHT - FREQ_X);
    uint32_t grid = radio_mode_grid_mask(CODEPLUG_MODE_FM, 0, 0, 0, false);
    grid &= ~(RADIO_GRID_BIT(RADIO_GRID_BW_625) | RADIO_GRID_BIT(RADIO_GRID_BW_125) |
              RADIO_GRID_BIT(RADIO_GRID_BW_25) | RADIO_GRID_BIT(RADIO_GRID_BW_100));
    if (status.station) {
        grid |= RADIO_GRID_BIT(RADIO_GRID_RX);
    }
    if (status.seeking) {
        grid |= RADIO_GRID_BIT(RADIO_GRID_SCAN);
    }
    radio_mode_grid_draw(RADIO_HOME_X, RADIO_HOME_GRID_Y, RADIO_HOME_WIDTH, grid, NULL);
    draw_dial(status.frequency);
    draw_signal();
    const char *tiles[4] = {"FM", "S100K", status.stereo ? "STEREO" : "MONO",
                            status.seeking ? "SEEK" : (status.station ? "RDS" : "READY")};
    radio_home_status_tiles_draw(RADIO_HOME_X, RADIO_HOME_BOTTOM_Y, RADIO_HOME_WIDTH, tiles, 0x0F);

    bars_draw_preview_footer(text(TEXT_UI_BACK), "#  BUSCAR");
}

const ui_screen_t fm_radio_screen = {
    .enter = enter,
    .leave = leave,
    .handle = handle,
    .draw = draw,
};


