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
 * OpenDMR, screen: the VFO screen of the main firmware (uiVFOMode.c drawVfoScreen() and handleEvent(),
 * docs/ui-design.md 5.2): "VFO A", the frequency the keys change (RX or TX) and the step (TETRA: bottom bar; other modes:
 * header); that frequency large (being
 * entered: the next digit underlined); the other frequency (set on its own: no offset); the tone or the contact; the S meter
 * (compact); the bottom bar. The VFO shown is the one the radio receives (radio.c); the PTT transmits (tx_screen.c).
 *
 * Keys (as the main firmware on the DM-32):
 *   UP / DOWN, rotary   the chosen frequency one step up / down (held: repeat); SK2 + UP / DOWN (keymap.c) chooses
 *                       the RX (upper) or the TX (lower) one: in white, its step digit underlined, the one digits enter
 *   0 - 9               frequency entry (8 digits, xxx.xxxxx MHz; not 0 first); then the left key or the 8th digit
 *                       sets it, LEFT deletes a digit, the right key cancels
 *   SK1 + SK2 held      shows the frequencies swapped (reverse repeater)
 *   left key            menu; held: VFO quick menu; SK2 + left key: channel details of the VFO
 *   right key           channel screen; held: the other VFO
 *   the shortcuts of keymap.c (SK2 + UP / DOWN the frequency changed, * DMR timeslot / FM bandwidth / TETRA VFO step,
 *   SK1 + * FM / DMR,
 *   LEFT / RIGHT TG or squelch, SK2 + LEFT / RIGHT power, # number entry ...)
 * The VFO goes to the radio with the timeslot and TG of tx_target.c. The screen doesn't tune the radio: it gives the VFO
 * (radio_channel()) when the UI task asks, after each event (ui_tune()), also while the menus are over it.
 * Scan (keymap.c, SK1 + UP; scan.c, uiVFOMode.c scanning()): the RX frequency in VFO steps from the VFO's low to high
 * scan limit (settings, the quick menu sets them), round again; without limits the band of the frequency. Shown on
 * the TX line while it scans; * on a paused frequency skips it for this scan.
 * The left and right keys act on their release, and only when their press came to this screen (a list that was left
 * with the press of a key doesn't open the menu here with its release).
 *
 * The VFOs are channels of the codeplug (codeplug_write.c), kept in RAM (vfo_screen_vfo()). Changes on this screen
 * are written at power off, the one place they are written (vfo_power_off_save()); the channel details and the quick
 * menu write a VFO at once (vfo_screen_save()).
 */

#include <stdio.h>
#include <string.h>
#include "widgets.h"
#include "draw.h"
#include "fonts.h"
#include "framebuffer.h"
#include "paint.h"
#include "icons.h"
#include "text.h"
#include "settings.h"
#include "codeplug.h"
#include "codeplug_text.h"
#include "battery.h"
#include "datetime.h"
#include "list_screen.h"
#include "tones.h"
#include "menus.h"
#include "channel_screen.h"
#include "lockouts.h"
#include "channel_details.h"
#include "channel_grid.h"
#include "channel_actions.h"
#include "vfo_screen.h"
#include "power.h"
#include "lock_screen.h"
#include "radio.h"
#include "tx_screen.h"
#include "sound.h"
#include "util.h"
#include "dmr.h"
#include "frame_values.h"
#include "qso_panel.h"
#include "cli.h"
#include "keymap.h"
#include "quick_keys.h"
#include "tx_target.h"
#include "ysf_hash.h"
#include "number_entry.h"
#include "fm_radio.h"
#include "scan.h"
#include "dual_watch.h"
#include "contacts.h"
#include "aprs.h"
#include "m17forge_tetra_radio.h"

#define FREQ_DIGITS     8 // xxx.xxxxx MHz: the frequency in 10 Hz
#define FREQ_DOT_AFTER  3
#define POWER_LEVEL_MAX 8 // 10 W; 9 is the user power ("+W-")
#define POWER_USER      9
#define SQUELCH_MIN     1 // codeplug sql: 0 the band default, 1 .. 21: 0 .. 100 %
#define SQUELCH_MAX     21
#define SQUELCH_PERCENT_STEP 5

#define FLAG2_TIMESLOT_2       0x40
#define FLAG4_BANDWIDTH_25K    0x02
#define VFO_STEP_SHIFT         4
#define VFO_STEP_TETRA_25K     5 // steps[] index: 25 kHz tuning increment

#define VFO_INFO_TOP            RADIO_HOME_CARD_Y
#define VFO_INFO_HEIGHT         RADIO_HOME_INFO_HEIGHT
#define VFO_GRID_TOP            RADIO_HOME_GRID_Y
#define VFO_SIGNAL_RAIL_TOP     40
#define VFO_SIGNAL_RAIL_HEIGHT  215

// Channel, VFO and FM use the same primary frequency scale and baseline.
static const freq_style_t VFO_HOME_FREQUENCY_STYLE = {&font_roboto24_bold, NULL, 0};

// The same index means another step in USB and LSB: theirs start at 100 Hz, to tune a voice in (#471)
static const uint16_t steps[VFO_SCREEN_STEPS] = {250, 500, 625, 1000, 1250, 2500, 3000, 5000};
static const uint16_t ssb_steps[VFO_SCREEN_STEPS] = {10, 50, 100, 250, 500, 625, 900, 1000};

unsigned vfo_screen_step_of(const codeplug_channel_t *v)
{
    unsigned index = (v->vfo_flag5 >> VFO_STEP_SHIFT) % VFO_SCREEN_STEPS;

    return codeplug_mode_is_ssb(v->mode) ? ssb_steps[index] : steps[index];
}

void vfo_screen_step_mode_changed(codeplug_channel_t *v, uint8_t old_mode)
{
    if (codeplug_mode_is_ssb(v->mode) != codeplug_mode_is_ssb(old_mode)) {
        v->vfo_flag5 &= (uint8_t)~(0x0F << VFO_STEP_SHIFT); // the first step of the other list
    }
}

// The bands of the radio (codeplug_frequency_is_valid()), to go from the end of one to the next with the knob
static const uint32_t band_edges[][2] = {
    {10800000, 13699750}, {13700000, 18000000}, {20000000, 27997500}, {28000000, 52000000},
    {70000000, 90000000}, // receive-only extension; codeplug_frequency_can_transmit() still refuses Tx
};

static codeplug_channel_t vfos[2];  // 2 x 64 bytes
static codeplug_channel_t radio_ch; // the channel for the radio: the VFO with its TG (tx_target_apply())
static tx_target_t target;          // its TG (DMR)
static bool loaded[2];
static bool home_is_vfo = false;
static bool dirty[2]; // a VFO changed here, for the power off

static bool editing_tx = false; // the TX frequency was stepped last: shown large, digits enter it

static scan_t scan = {.swallow_key = UI_KEY_COUNT};
static uint32_t scan_cursor_freq; // regular VFO scan path, unchanged while visiting a priority frequency
static digit_entry_t entry = {
    .max = FREQ_DIGITS, .dot_after = FREQ_DOT_AFTER, .zero_fill = true, .ok_on_release = true};
static uint8_t held = 0; // UI_MODIFIER_x of the last key or rotary event
static bool green_down = false;
static bool red_down = false;

// What the S meter shows: nothing until there is a receiver (plug the RSSI in here)
static void vfo_screen_signal(s_meter_data_t *meter)
{
    s_meter_set_signal(meter, frame_signal_dbm());
    meter->open = frame_receiving();
}

bool vfo_screen_draw_entry(int32_t x, int32_t y, const font_t *font)
{
    if (!digit_entry_active(&entry)) {
        return false;
    }
    (void)digit_entry_draw_font(&entry, x, y, font);
    return true;
}

bool vfo_screen_editing_tx(void)
{
    return editing_tx;
}

bool vfo_screen_typing(void)
{
    return digit_entry_active(&entry);
}

int vfo_screen_current(void)
{
    return (settings.current_vfo_number == 1) ? 1 : 0;
}

static void vfo_power_off_save(void);
static void changed(void);

codeplug_channel_t *vfo_screen_vfo(int vfo)
{
    vfo = (vfo == 1) ? 1 : 0;
    if (!loaded[vfo]) {
        power_off_save_register(vfo_power_off_save);
        codeplug_read_vfo(vfo, &vfos[vfo]);
        if (vfos[vfo].libre_dmr_power == 0) {
            vfos[vfo].libre_dmr_power = (uint8_t)(settings.tx_power_level + 1); // its own from the default power on
        }
        loaded[vfo] = true;
    }
    return &vfos[vfo];
}

// Power To All (codeplug_set_all_power() wrote it in the codeplug): the VFOs in RAM take it too, keeping their other
// changes for the power off
void vfo_screen_set_power(uint8_t power)
{
    for (int v = 0; v < 2; v++) {
        if (loaded[v]) {
            vfos[v].libre_dmr_power = power;
        }
    }
}

void vfo_screen_save(int vfo)
{
    vfo = (vfo == 1) ? 1 : 0;
    codeplug_write_vfo(vfo, vfo_screen_vfo(vfo));
    dirty[vfo] = false;
}

// At power off (power_off_save_register()): the VFOs changed here
static void vfo_power_off_save(void)
{
    for (int v = 0; v < 2; v++) {
        if (dirty[v] && loaded[v]) {
            dirty[v] = false;
            codeplug_write_vfo(v, &vfos[v]);
        }
    }
}

static codeplug_channel_t *vfo(void)
{
    return vfo_screen_vfo(vfo_screen_current());
}

unsigned vfo_screen_step(void)
{
    return vfo_screen_step_of(vfo());
}

static void compute_radio_channel(void)
{
    memcpy(&radio_ch, vfo(), sizeof(radio_ch)); // with the VFO's own power (0: the radio's), as vfo_power() shows
    tx_target_apply(&radio_ch, &target);
}

// The channel of the screen (ui_screen_t.channel): asked after each event, the same again changes nothing there
static const codeplug_channel_t *radio_channel(void)
{
    compute_radio_channel();
    lockouts_home_channel(&radio_ch);
    return &radio_ch;
}

/* Tone scan (uiVFOMode.c toneScan(), started from the quick menu): the receive tone steps through the tones of the
   type chosen until the squelch opens with one (the speaker on), which becomes the transmit tone too; 200 ms a tone (a
   CTCSS tone 2 ms less a step up the list). A key stops it. */

#define TONE_SCAN_MS 200

static struct {
    bool active;
    int first; // positions of tones.c
    int last;
    int position;
} tone_scan;

static bool tone_in_type(uint16_t tone, int type) // type: 0 all, 1 CTCSS, 2 DCS, 3 inverted DCS
{
    bool dcs = (tone & TONES_DCS) != 0;
    bool inverted = (tone & TONES_DCS_INVERTED) != 0;

    return (type == 0) || ((type == 1) && !dcs) || ((type == 2) && dcs && !inverted) || ((type == 3) && inverted);
}

static void tone_scan_set(void)
{
    uint16_t tone = tones_at(tone_scan.position);

    vfo()->rx_tone = tone;
    ui_timer_start((tone & TONES_DCS) ? TONE_SCAN_MS : (uint32_t)(TONE_SCAN_MS - ((tone_scan.position - 1) * 2)));
}

void vfo_screen_tone_scan(int type)
{
    int current = tones_position(vfo()->rx_tone);

    tone_scan.first = 0;
    tone_scan.last = 0;
    for (int p = 1; p < tones_count(); p++) {
        if (tone_in_type(tones_at(p), type)) {
            tone_scan.first = (tone_scan.first == 0) ? p : tone_scan.first;
            tone_scan.last = p;
        }
    }
    if (tone_scan.first == 0) {
        return;
    }
    // from the tone after the current one when it is of the type, else from the first
    tone_scan.position = ((current >= tone_scan.first) && (current < tone_scan.last)) ? (current + 1) : tone_scan.first;
    tone_scan.active = true;
    settings.analog_filter_level = 1; // trxSetAnalogFilterLevel(ANALOG_FILTER_CSS): the tone opens the squelch
    tone_scan_set();
}

// The timer while scanning: found (the speaker on), else the next tone
static bool tone_scan_step(void)
{
    if (radio_audio_heard()) {
        vfo()->tx_tone = vfo()->rx_tone;
        tone_scan.active = false;
        changed();
        sound_play(SOUND_ACK);
        return true;
    }
    tone_scan.position = (tone_scan.position >= tone_scan.last) ? tone_scan.first : (tone_scan.position + 1);
    tone_scan_set();
    return true;
}

static void changed(void)
{
    dirty[vfo_screen_current()] = true;
}

void vfo_screen_mark_changed(int vfo)
{
    dirty[(vfo == 1) ? 1 : 0] = true;
}

static void set_home_mode(bool is_vfo)
{
    uint8_t number = (is_vfo ? VFO_SCREEN_MENU_VFO : VFO_SCREEN_MENU_CHANNEL);

    home_is_vfo = is_vfo;
    if (settings.initial_menu_number != number) {
        settings.initial_menu_number = number; // saved with the next settings save
        settings_changed();
    }
}

bool vfo_screen_is_home(void)
{
    return home_is_vfo;
}

// From the channel screen: the changes made there with the keys are gone (channel_screen_forget_changes())
void vfo_screen_show(void)
{
    ui_home();
    channel_screen_forget_changes();
    ui_replace(&vfo_screen, NULL);
}

// To the channel screen: the channel as it is in the codeplug, without a TG or timeslot picked on the VFO
void vfo_screen_leave(void)
{
    ui_home(); // from the quick menu (VFO --> New Chan): back on this screen, whose enter() sets the VFO home
    set_home_mode(false);
    channel_screen_forget_changes();
    ui_replace(&channel_screen, NULL);
}

// stepFrequency(): past the end of a band, to the start of the next one (or the end of the one before). The RX and TX
// frequencies are set each on its own (OpenGD77 moves TX with RX)
static void step_frequency(int steps, bool tx_frequency)
{
    codeplug_channel_t *v = vfo();
    int32_t increment = steps * (int32_t)vfo_screen_step_of(v);
    uint32_t rx = v->rx_freq;
    uint32_t tx = v->tx_freq;

    editing_tx = tx_frequency;
    if (editing_tx) {
        tx += increment;
        if (!codeplug_frequency_is_valid(tx)) {
            return;
        }
    } else {
        rx += increment;
        if (!codeplug_frequency_is_valid(rx)) {
            int count = (int)(sizeof(band_edges) / sizeof(band_edges[0]));
            int band = -1;

            for (int i = 0; i < count; i++) {
                if ((increment > 0) ? ((band < 0) && (band_edges[i][0] > rx)) : (band_edges[i][1] < rx)) {
                    band = i;
                }
            }
            if (band < 0) {
                return;
            }
            rx = band_edges[band][(increment > 0) ? 0 : 1];
        }
    }
    v->rx_freq = rx;
    v->tx_freq = tx;
    changed();
}

// updateFrequency(): the entered frequency, RX or TX alone
static bool set_frequency(uint32_t frequency)
{
    codeplug_channel_t *v = vfo();

    if (!codeplug_frequency_is_valid(frequency)) {
        return false;
    }
    if (editing_tx) {
        v->tx_freq = frequency;
    } else {
        v->rx_freq = frequency;
    }
    changed();
    return true;
}

// A key while a frequency is being entered (or a digit that starts one); true: handled
static bool handle_entry(const ui_event_t *ev)
{
    int digit = ui_key_digit(ev->key);
    uint8_t sides = (UI_MODIFIER_SK1 | UI_MODIFIER_SK2);

    if (!digit_entry_active(&entry)) {
        if ((ev->type != UI_EVENT_KEY_PRESS) || (digit <= 0) || (held & sides)) { // nothing under 100 MHz
            return false;
        }
    } else if ((digit >= 0) && (held & sides)) {
        return true;
    } else if ((ev->type == UI_EVENT_KEY_RELEASE) &&
               (((ev->key == UI_KEY_RED) && !red_down) || ((ev->key == UI_KEY_GREEN) && !green_down))) {
        return true; // its press was before the entry
    }
    if (ev->type == UI_EVENT_KEY_RELEASE) {
        red_down = red_down && (ev->key != UI_KEY_RED);
        green_down = green_down && (ev->key != UI_KEY_GREEN);
    }
    if (digit_entry_handle(&entry, ev, set_frequency)) {
        return true;
    }
    return digit_entry_active(&entry) && (ev->key != UI_KEY_SK1) && (ev->key != UI_KEY_SK2); // no other key
}

/* Scan */

// The VFO's scan limits; none set (or not valid): the band of the RX frequency
static void scan_range(uint32_t *low, uint32_t *high)
{
    int n = vfo_screen_current();
    uint32_t rx = vfo()->rx_freq;

    *low = settings.vfo_scan_low[n];
    *high = settings.vfo_scan_high[n];
    if ((*low < *high) && codeplug_frequency_is_valid(*low) && codeplug_frequency_is_valid(*high)) {
        return;
    }
    *low = rx;
    *high = rx;
    for (unsigned i = 0; i < (sizeof(band_edges) / sizeof(band_edges[0])); i++) {
        if ((rx >= band_edges[i][0]) && (rx <= band_edges[i][1])) {
            *low = band_edges[i][0];
            *high = band_edges[i][1];
        }
    }
}

static scan_kind_t scan_kind(void)
{
    return (vfo()->mode == CODEPLUG_MODE_DMR) ? SCAN_DMR : (vfo()->mode == CODEPLUG_MODE_P25) ? SCAN_P25
         : (vfo()->mode == CODEPLUG_MODE_NXDN) ? SCAN_NXDN : SCAN_ANALOG;
}

static uint32_t scan_dwell(void)
{
    return scan_dwell_ms(scan_kind());
}

int vfo_screen_scanning(void)
{
    return scan_on_signal(&scan) ? 2 : (scan.active ? 1 : 0);
}

static uint32_t scan_prio_freq = 0; /* VFO scan priority frequency fallback (#548) */

// Skipped with * (nuisance delete, scan_skipped_frequencies): until cleared in the quick menu or power off
static bool scan_skipped(uint32_t frequency)
{
    return scan_skipped_has(&scan_skipped_frequencies, frequency) || scan_skip_has(frequency);
}

static uint32_t scan_priority_frequency(uint32_t low, uint32_t high)
{
    /* #548: prefer a user-marked priority channel within the scanned range. */
    for (int number = 1; number <= CODEPLUG_CHANNELS_MAX; number++) {
        codeplug_channel_t c;
        uint32_t rx;

        if (!codeplug_channel_in_use(number) || !codeplug_get_channel(number, &c) || !codeplug_channel_priority(&c) ||
            (c.mode != vfo()->mode)) {
            continue;
        }
        /* codeplug_get_channel() already returns RX in 10 Hz units, like the VFO and scan limits. */
        rx = c.rx_freq;
        if ((rx >= low) && (rx <= high) && !scan_skipped(rx)) {
            return rx;
        }
    }
    if ((scan_prio_freq >= low) && (scan_prio_freq <= high) && !scan_skipped(scan_prio_freq)) {
        return scan_prio_freq; /* fallback: frequency on screen when scan started */
    }
    return 0;
}

// One VFO step on in the scan direction, round within the limits (skipped frequencies left out); 0: none left
static uint32_t scan_next(void)
{
    codeplug_channel_t *v = vfo();
    uint32_t step = vfo_screen_step_of(v);
    uint32_t low;
    uint32_t high;
    uint32_t f = scan_cursor_freq;

    scan_range(&low, &high);

    /* Check priority between regular steps without resetting the regular VFO scan path. */
    if (!scan.prio_visited) {
        uint32_t prio = scan_priority_frequency(low, high);
        if ((prio != 0) && (prio != scan_cursor_freq)) {
            scan.prio_visited = true;
            return prio;
        }
        scan.prio_visited = true;
    }

    for (int i = 0; i <= SCAN_SKIPPED_MAX; i++) {
        if (scan.direction > 0) {
            f = ((f + step) > high) ? low : (f + step);
        } else {
            f = ((f < (low + step)) || ((f - step) < low)) ? high : (f - step);
        }
        if ((f != vfo()->rx_freq) && !scan_skipped(f)) {
            scan_cursor_freq = f;
            return f;
        }
    }
    return 0;
}

static void scan_begin(int direction)
{
    uint32_t low;
    uint32_t high;
    codeplug_channel_t *v = vfo();

    scan_range(&low, &high);
    if (low >= high) {
        ui_key_beep(SOUND_ERROR);
        return;
    }
    digit_entry_stop(&entry);
    editing_tx = false;
    if ((v->rx_freq < low) || (v->rx_freq > high)) {
        v->rx_freq = (direction > 0) ? low : high; // into the range
        changed();
    }
    /* Priority frequency for VFO scan (#548, option a): the frequency that was on screen when scan started. */
    scan_prio_freq = v->rx_freq;
    scan_cursor_freq = v->rx_freq;
    scan_start(&scan, scan_dwell(), direction);
}

// On the timer while scanning; true: redraw. The VFO is saved when the scan ends, not at each step
static bool scan_step(void)
{
    bool was_active = scan.active;
    uint32_t f;

    if (!scan_tick(&scan, scan_kind())) {
        return was_active && !scan.active;
    }
    f = scan_next();
    if (f == 0) {
        scan_stop(&scan);
        return true;
    }
    vfo()->rx_freq = f;
    changed();
    scan_moved(&scan, scan_dwell());
    return true;
}

static void switch_vfo(void)
{
    settings.current_vfo_number = (uint8_t)(1 - vfo_screen_current());
    settings_changed();
    editing_tx = false;
}

// The first choice of each gets the first item beep (uiVFOMode.c): FM, TS1, 25 kHz. The mode: FM, AM, USB, LSB, DMR
static void toggle_mode(void)
{
    codeplug_channel_t *v = vfo();

    uint8_t old_mode = v->mode;

    v->mode = codeplug_mode_step(v->mode, 1);
    if (v->mode == CODEPLUG_MODE_TETRA) {
        v->flag4 |= FLAG4_BANDWIDTH_25K; // default TETRA to 25K when entering the mode
    }
    vfo_screen_step_mode_changed(v, old_mode);
    if (v->mode == CODEPLUG_MODE_TETRA) {
        v->vfo_flag5 = (uint8_t)((v->vfo_flag5 & 0x0F) | (VFO_STEP_TETRA_25K << VFO_STEP_SHIFT));
    }
    ui_key_beep((v->mode == CODEPLUG_MODE_FM) ? SOUND_KEY_FIRST_ITEM : SOUND_KEY);
    changed();
}

// DMR: the timeslot, kept as the manual override (tx_target.c); FM: RF bandwidth; TETRA VFO: tuning increment.
static void toggle_ts_or_bandwidth(void)
{
    codeplug_channel_t *v = vfo();
    unsigned step;

    if (v->mode == CODEPLUG_MODE_DMR) {
        tx_target_toggle_timeslot(v);
        compute_radio_channel();
        ui_key_beep((target.timeslot == 2) ? SOUND_KEY_FIRST_ITEM : SOUND_KEY); // back to TS1
        return;
    }
    if (v->mode == CODEPLUG_MODE_TETRA) {
        step = ((v->vfo_flag5 >> VFO_STEP_SHIFT) % VFO_SCREEN_STEPS + 1) % VFO_SCREEN_STEPS;
        v->vfo_flag5 = (uint8_t)((v->vfo_flag5 & 0x0F) | (step << VFO_STEP_SHIFT));
        ui_key_beep((step == 0) ? SOUND_KEY_FIRST_ITEM : SOUND_KEY);
        changed();
        return;
    }
    if (v->mode != CODEPLUG_MODE_FM) {
        return; // AM and SSB have their own filters
    }
    v->flag4 ^= FLAG4_BANDWIDTH_25K;
    ui_key_beep((v->flag4 & FLAG4_BANDWIDTH_25K) ? SOUND_KEY_FIRST_ITEM : SOUND_KEY);
    changed();
}

// The power of a VFO: its own (libre_dmr_power 1 - 10, kept with it), else (0, as written before) the radio's
static int vfo_power(const codeplug_channel_t *v)
{
    int level = (v->libre_dmr_power != 0) ? (v->libre_dmr_power - 1) : settings.tx_power_level;

    return (level <= POWER_USER) ? level : POWER_USER;
}

// Each VFO its own power: A and B apart
static void change_power(int direction, bool to_user)
{
    codeplug_channel_t *v = vfo();
    int level = vfo_power(v);

    if (to_user) {
        level = POWER_USER;
    } else if (direction > 0) {
        level = (level < POWER_LEVEL_MAX) ? (level + 1) : level;
    } else {
        level = (level > 0) ? (((level > POWER_LEVEL_MAX) ? POWER_LEVEL_MAX : level) - 1) : 0;
    }
    if (level != vfo_power(v) || (v->libre_dmr_power == 0)) {
        v->libre_dmr_power = (uint8_t)(level + 1);
        changed();
    }
    if (level == 0) {
        ui_key_beep(SOUND_KEY_FIRST_ITEM); // the lowest power (uiChannelMode.c / uiVFOMode.c)
    }
}

// FM, AM, USB, LSB (the squelch, DTMF entry); else DMR
static bool v_is_fm(void)
{
    return codeplug_mode_is_analog(vfo()->mode);
}

// uiVFOMode.c: from the band's default when the VFO has none (0), then its own (1 .. 21: 0 .. 100 %)
static void change_squelch(int direction)
{
    codeplug_channel_t *v = vfo();
    int sql = (v->sql != 0) ? v->sql : settings.squelch_defaults[radio_band_of(v->rx_freq)];

    v->sql = (uint8_t)CLAMP(sql + direction, SQUELCH_MIN, SQUELCH_MAX);
    if (v->sql == SQUELCH_MIN) {
        ui_key_beep(SOUND_KEY_FIRST_ITEM);
    }
    changed();
}

static void enter(void *arg)
{
    (void)arg;
    ysf_hash_cancel();
    set_home_mode(true);
    green_down = red_down = false;
    held = 0;
    scan_on_boot_enter(dual_watch_show()); // dual watch on: shown over this screen, its selected path this VFO
}

static void leave(void)
{
    ysf_hash_cancel();
    scan_stop(&scan);
    digit_entry_stop(&entry);
}

// SK2 while a call is shown: transmit to its TG (a private call: to the caller) on its timeslot
static void reply_to_call(void)
{
    dmr_call_t call;

    if (v_is_fm() || !dmr_call(&call)) {
        return;
    }

    bool pc = ((call.tg_or_pc >> 24) == TX_TARGET_PC_FLAG);
    uint32_t id = (pc ? call.source : call.tg_or_pc) & CODEPLUG_CONTACT_ID_MAX;
    uint32_t packed = id | (pc ? ((uint32_t)TX_TARGET_PC_FLAG << 24) : 0);

    if ((packed == target.id) && ((call.timeslot + 1) == target.timeslot)) {
        return;
    }
    tx_target_set(id, pc);
    tx_target_set_timeslot(call.timeslot + 1);
    ui_key_beep(SOUND_ACK);
}

// YSF, # (number_entry_open_dgid()): the VFO's DG-ID, kept as its other changes
static void set_dgid(uint8_t dgid)
{
    codeplug_set_ysf_dgid(vfo(), dgid);
    changed();
}

static bool do_action(keymap_action_t action)
{
    switch (action) {
        case KEYMAP_NUMBER_ENTRY:
            if (vfo()->mode == CODEPLUG_MODE_YSF) {
                number_entry_open_dgid(codeplug_ysf_dgid(vfo()), set_dgid); // YSF has no TG: its DG-ID
            } else if (vfo()->mode == CODEPLUG_MODE_DSTAR) {
                // D-STAR: no TG; YOUR is in the D-STAR settings (the CPS)
            } else {
                ui_push(&number_entry_screen, (!v_is_fm()) ? NUMBER_ENTRY_TX_TARGET : NUMBER_ENTRY_DTMF);
            }
            return false;
        case KEYMAP_CONTACT_LIST:
            contacts_open_quick_list(v_is_fm());
            return false;
        case KEYMAP_TS_OR_BANDWIDTH:
            if (!lockouts_followed_group(false)) {
                toggle_ts_or_bandwidth();
            }
            return true;
        case KEYMAP_TS_CLEAR:
            if (!lockouts_followed_group(true) && !v_is_fm()) {
                tx_target_clear_timeslot();
            }
            return true;
        case KEYMAP_TETRA_MODE:
            if (vfo()->mode == CODEPLUG_MODE_TETRA) {
                channel_actions_open_tetra_mode_menu();
            }
            return true;
        case KEYMAP_MODE:
            toggle_mode();
            return true;
        case KEYMAP_TG_OR_SQUELCH_UP:
        case KEYMAP_TG_OR_SQUELCH_DOWN: {
            int step = (action == KEYMAP_TG_OR_SQUELCH_UP) ? 1 : -1;

            if (v_is_fm()) {
                change_squelch(step);
            } else if (tx_target_step_group(vfo(), step) == 0) {
                ui_key_beep(SOUND_KEY_FIRST_ITEM);
            }
            return true;
        }
        case KEYMAP_POWER_UP:
        case KEYMAP_POWER_DOWN:
            change_power(((action == KEYMAP_POWER_UP) ? 1 : -1), false);
            return true;
        case KEYMAP_POWER_USER:
            change_power(1, true);
            return true;
        case KEYMAP_TX_UP: // SK2 + up / down: the RX (upper) or the TX (lower) frequency is the one changed
        case KEYMAP_TX_DOWN:
            editing_tx = (action == KEYMAP_TX_DOWN);
            return true;
        case KEYMAP_TG_FROM_CALL:
            reply_to_call();
            return true;
        case KEYMAP_SCAN:
        case KEYMAP_SCAN_DOWN:
            scan_begin((action == KEYMAP_SCAN) ? 1 : -1);
            return true;
        case KEYMAP_APRS_TOGGLE:
            aprs_toggle();
            return true;
        case KEYMAP_APRS_SEND:
            aprs_send();
            return true;
        case KEYMAP_FM_RADIO:
            ui_push(&fm_radio_screen, NULL);
            return false;
        case KEYMAP_LOCK:
            lock_screen_lock(true, lock_screen_is_ptt_locked());
            return true;
        case KEYMAP_P25_HOLD:
            (void)lockouts_hold_followed_group();
            return true;
        case KEYMAP_MONITOR:
        case KEYMAP_MONITOR_HOLD: {
            bool on = (action == KEYMAP_MONITOR) ? !radio_monitoring() : keymap_held();

            if (on && codeplug_mode_is_digital(vfo()->mode)) {
                ui_notify(TEXT_KEY_MONITOR, TEXT_MONITOR_ANALOG_ONLY, UI_NOTICE_INFO, MONITOR_NOTICE_MS);
            } else {
                radio_monitor(on ? vfo() : NULL);
            }
            return true;
        }
        default:
            return false;
    }
}

static bool handle_key(const ui_event_t *ev)
{
    keymap_action_t action;
    bool press = (ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_REPEAT);

    // SK2+1 is the direct SOS shortcut (the menu's SOS item asks for confirmation).
    if ((ev->key == UI_KEY_1) && (ev->modifiers & UI_MODIFIER_SK2) &&
        ((ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_REPEAT) ||
         (ev->type == UI_EVENT_KEY_LONG) || (ev->type == UI_EVENT_KEY_RELEASE))) {
        (void)keymap_action(ev, KEYMAP_SCREEN_VFO); // keep keymap modifier bookkeeping consistent
        if (ev->type == UI_EVENT_KEY_RELEASE) {
            scan_stop(&scan);
            digit_entry_stop(&entry);
            tone_scan.active = false;
            changed();
            (void)tx_screen_send_sos(&radio_ch);
        }
        return true;
    }
    action = keymap_action(ev, KEYMAP_SCREEN_VFO);

    if (ev->type == UI_EVENT_KEY_PRESS) {
        green_down |= (ev->key == UI_KEY_GREEN);
        red_down |= (ev->key == UI_KEY_RED);
    }

    if (handle_entry(ev)) {
        return true;
    }
    if (action != KEYMAP_NONE) {
        return do_action(action);
    }
    if (quick_keys_home(ev)) {
        return true;
    }

    switch (ev->key) {
        case UI_KEY_SK1:
        case UI_KEY_SK2:
            return true; // SK1 + SK2: the frequencies swapped while held
        case UI_KEY_UP:
        case UI_KEY_DOWN:
            if (!press || (held & (UI_MODIFIER_SK1 | UI_MODIFIER_SK2))) {
                return false;
            }
            step_frequency(((ev->key == UI_KEY_UP) ? 1 : -1), editing_tx); // the one chosen (SK2 + up / down)
            return true;
        case UI_KEY_GREEN:
            // held: the VFO's grid; a press: the main menu (with SK2: the VFO's details)
            if ((ev->type == UI_EVENT_KEY_LONG) && green_down) {
                green_down = false;
                ui_push(&channel_grid_screen, NULL);
            } else if ((ev->type == UI_EVENT_KEY_RELEASE) && green_down) {
                green_down = false;
                if (ev->modifiers & UI_MODIFIER_SK2) {
                    ui_push(&channel_details_screen, NULL);
                } else {
                    ui_push(&list_screen, (void *)&main_menu);
                }
            }
            return false;
        case UI_KEY_RED:
            if ((ev->type == UI_EVENT_KEY_LONG) && red_down) {
                red_down = false;
                switch_vfo();
                return true;
            }
            if ((ev->type == UI_EVENT_KEY_RELEASE) && red_down) {
                red_down = false;
                vfo_screen_leave();
            }
            return false;
        default:
            break;
    }
    return false;
}

static bool handle_event(const ui_event_t *ev)
{
    switch (ev->type) {
        case UI_EVENT_KEY_PRESS:
        case UI_EVENT_KEY_LONG:
        case UI_EVENT_KEY_REPEAT:
        case UI_EVENT_KEY_RELEASE: {
            held = ev->modifiers;
            switch (scan_key(&scan, ev)) {
                case SCAN_KEY_SKIP:
                    ui_key_beep(scan_skipped_add(&scan_skipped_frequencies, vfo()->rx_freq) ? SOUND_KEY : SOUND_ERROR);
                    (void)keymap_action(ev, KEYMAP_SCREEN_VFO);
                    return true;
                case SCAN_KEY_SKIP_SAVED:
                    ui_key_beep(scan_skip_add(vfo()->rx_freq) ? SOUND_ACK : SOUND_ERROR);
                    // fall through
                case SCAN_KEY_USED:
                case SCAN_KEY_STOPPED:
                    (void)keymap_action(ev, KEYMAP_SCREEN_VFO); // keeps the side key state
                    return true;
                case SCAN_KEY_AGAIN:
                    (void)keymap_action(ev, KEYMAP_SCREEN_VFO);
                    scan_begin(scan.direction);
                    scan.move_now = true; // off the frequency it stopped on: its call may still be on
                    return true;
                default:
                    break;
            }
            bool card = scan_card_shown(&scan);

            return handle_key(ev) || (card != scan_card_shown(&scan)); // a key took the scan's card away
        }
        case UI_EVENT_ROTARY:
            held = ev->modifiers;
            switch (scan_rotary(&scan, ev->steps)) {
                case SCAN_KEY_USED:
                    return true;
                case SCAN_KEY_AGAIN:
                    scan_begin(scan.direction);
                    scan.move_now = true; // off the frequency it stopped on: its call may still be on
                    return true;
                default:
                    break;
            }
            if (digit_entry_active(&entry)) {
                return false;
            }
            step_frequency(ev->steps, editing_tx); // the one chosen (SK2 + up / down)
            return true;
        case UI_EVENT_TIMER:
            if (scan_on_boot_take()) {
                scan_begin(1);
                ui_key_beep(SOUND_KEY); // nothing to scan: quiet, no error beep left for the next key
                ui_timer_start(SCAN_TICK_MS);
                return true;
            }
            if (tone_scan.active) {
                (void)tone_scan_step();
                return true;
            }
            if (scan.active) {
                (void)scan_step();
                (void)scan_view_changed(&scan);
                if (scan.active) {
                    ui_timer_start(SCAN_TICK_MS);
                }
            }
            return true;
        case UI_EVENT_DATA:
            if ((ev->what & UI_DATA_CLI_SET) && cli_apply_set(vfo())) {
                changed(); // a test's values (cli_ui.c), as the keys would: saved at power off
                return true;
            }
            if ((ev->what & UI_DATA_AUTOLOCK) && !lock_screen_is_keypad_locked()) {
                lock_screen_auto_lock();
                return false;
            }
            if ((ev->what & UI_DATA_DUAL_WATCH) && dual_watch_show()) {
                return false; // the dual watch back after a scan (dual_watch_scan_ended())
            }
            return true; // the status bar shows the battery and the time, the S meter the signal
        default:
            return false;
    }
}

// The PTT transmits (a frequency being entered is dropped)
static bool handle(const ui_event_t *ev)
{
    bool redraw;

    scan_on_boot_input(ev);
    if (lock_screen_filter(ev)) {
        return false;
    }
    {
        ysf_hash_result_t hash =
            ysf_hash_event(ev, (vfo()->mode == CODEPLUG_MODE_YSF), scan.active || tone_scan.active,
                           keymap_action(ev, KEYMAP_SCREEN_VFO) == KEYMAP_NUMBER_ENTRY);

        if (hash == YSF_HASH_WAIT) {
            return true;
        }
        if (hash == YSF_HASH_DOUBLE) {
            ui_push(&number_entry_screen, NUMBER_ENTRY_YSF_ROOM);
            return true;
        }
        if (hash == YSF_HASH_SINGLE) {
            do_action(KEYMAP_NUMBER_ENTRY);
            return true;
        }
    }
    if (tone_scan.active && ((ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_ROTARY))) {
        tone_scan.active = false; // a key stops it, on the tone it was at
        changed();
        if (ev->key != UI_KEY_PTT) {
            return true;
        }
    }
    if ((ev->type == UI_EVENT_KEY_PRESS) && (ev->key == UI_KEY_PTT)) {
        char name[16];

        scan_stop(&scan);
        digit_entry_stop(&entry);
        snprintf(name, sizeof(name), "VFO %c", (vfo_screen_current() == 0) ? 'A' : 'B');
        tx_screen_open("VFO", name, &radio_ch);
        return false;
    }
    redraw = handle_event(ev);
    return redraw;
}

static void tetra_status_text(char *out, size_t size)
{
    m17forge_tetra_view_t tetra;
    const char *state = "";

    if (m17forge_tetra_radio_get_view(&tetra)) {
        if (tetra.cell) {
            snprintf(out, size, "NAC/ECC %08lX", (unsigned long)tetra.network_code);
            return;
        }
        if (tetra.encrypted) {
            state = "ENC";
        } else if (!m17forge_tetra_radio_voice_tables_available()) {
            state = "NO TBL";
        } else if (!m17forge_tetra_radio_voice()) {
            state = "MUTE";
        } else if (!tetra.voice) {
            state = "NO VOICE";
        } else {
            state = (tetra.quality != 0xFF) ? "SIGNAL" : (tetra.direct ? "DMO" : "TMO");
        }
    }
    snprintf(out, size, "%s", state);
}

static void draw_status_bar(const codeplug_channel_t *v)
{
    bars_status_t status = {0};
    s_meter_data_t meter = {0};

    vfo_screen_signal(&meter);
    status.state = meter.open ? BARS_RECEIVING : BARS_IDLE;
    bars_set_encrypted(frame_channel_encrypted(v));
    // VFO identity is on the large title row; a scan status takes the centre of the header.
    bars_draw_preview_header(NULL, NULL, NULL, status.state);
}

// The power of the bottom bar; "Rx only" when the VFO can't transmit (AM, SSB, the aviation band, a P25 control channel)
static const char *power_text(const codeplug_channel_t *v)
{
    return (codeplug_mode_can_transmit(v->mode) && codeplug_frequency_can_transmit(v->tx_freq) &&
            !codeplug_channel_rx_only(v))
               ? bars_power_label(vfo_power(v))
               : text(TEXT_RX_ONLY);
}

// The digits a step changes, a ^ under each (rows high, its rows 1, 3, 5 ... pixels wide; green RX, red TX): from the largest place of the step to its
// last digit that is not 0 (xxx.xxxxx in 10 Hz units: 12.5 kHz three digits, 25 kHz two, 6.25 kHz three)
void vfo_screen_draw_step_marks(int32_t x, int32_t y, const char *frequency, const freq_style_t *style, unsigned step,
                                bool tx, int rows)
{
    unsigned high = 1; // the largest place not over the step
    unsigned low = 1;  // the last place of the step that is not 0
    int first = 5;     // their decimals
    int last = 5;
    const char *dot = strchr(frequency, '.');

    if ((step == 0) || !dot) {
        return;
    }
    while (((high * 10) <= step) && (first > 1)) {
        high *= 10;
        first--;
    }
    while (((step % (low * 10)) == 0) && (last > first)) {
        low *= 10;
        last--;
    }
    size_t from = (size_t)(dot - frequency) + (size_t)first;
    size_t to = (size_t)(dot - frequency) + (size_t)last + 1;
    const font_t *font = style->large;
    int32_t room = font->line_height - font->ascent; // under the baseline: the marks near it
    int32_t top = y + font->ascent + ((room > rows) ? MIN((room - rows) / 2, 3) : 0);

    for (size_t at = from; at < to; at++) {
        int32_t middle = x + ((freq_text_width(style, frequency, at) + freq_text_width(style, frequency, at + 1)) / 2);

        for (int row = 0; row < rows; row++) {
            draw_fill_rect(middle - row, top + row, (2 * row) + 1, 1, (tx ? THEME_COLOUR_TX : THEME_COLOUR_RX));
        }
    }
}

// Keep VFO RX/TX on the same two fixed rows as the channel screen. VFO A/B owns the shared name row above them.
static void draw_vfo_frequency_row(const codeplug_channel_t *v, uint32_t frequency, bool tx, int32_t y, bool selected)
{
    char buffer[16];
    bool entering = selected && digit_entry_active(&entry);
    bool unavailable = (frequency == 0) ||
                       (tx && (codeplug_channel_rx_only(v) || !codeplug_mode_can_transmit(v->mode)));
    const theme_colour_t label_colour = theme_colour(tx ? THEME_COLOUR_TX : THEME_COLOUR_RX);
    const theme_colour_t value_colour = tx ? THEME_COLOUR_TX : THEME_COLOUR_TEXT;

    if (!fb_window_rows(y, y + font_roboto24_bold.line_height)) {
        return;
    }
    font_draw_text(RADIO_HOME_FREQ_LABEL_X, y, text(tx ? TEXT_UI_TX : TEXT_UI_RX), &font_roboto12_bold,
                   FONT_ALIGN_LEFT, label_colour);
    if (entering) {
        (void)digit_entry_draw_freq(&entry, RADIO_HOME_FREQ_TEXT_X, y, &VFO_HOME_FREQUENCY_STYLE);
    } else if (unavailable) {
        draw_text_fitted(RADIO_HOME_FREQ_TEXT_X, y, "--", &font_roboto24_bold,
                         RADIO_HOME_RIGHT - RADIO_HOME_FREQ_TEXT_X - 34, THEME_COLOUR_TEXT_LABEL);
        return;
    }
    digit_entry_format_frequency(frequency, buffer, sizeof(buffer));
    if (!entering) {
        (void)freq_text_draw(RADIO_HOME_FREQ_TEXT_X, y, buffer, &VFO_HOME_FREQUENCY_STYLE, value_colour);
    }
    draw_text(RADIO_HOME_RIGHT, y + 7, "MHz", &font_roboto12, FONT_ALIGN_RIGHT, THEME_COLOUR_TEXT_DIM);
}

static void format_vfo_step(unsigned step, char *out, size_t size)
{
    static const uint16_t steps_khz[] = {250, 500, 625, 1000, 1250, 2500, 3000, 5000};
    static const char *const labels[] = {"2.5", "5", "6.25", "10", "12.5", "25", "30", "50"};

    snprintf(out, size, "STEP");
    for (int i = 0; i < (int)(sizeof(steps_khz) / sizeof(steps_khz[0])); i++) {
        if (step == steps_khz[i]) {
            snprintf(out, size, "S%sK", labels[i]);
            return;
        }
    }
}

static void format_vfo_status(const codeplug_channel_t *v, int sql, bool monitor, char *status_text, size_t status_size)
{
    char info[56];
    char squelch[24];
    char tone[24];
    info[0] = '\0';
    if (v->mode == CODEPLUG_MODE_DMR) {
        if (target.id) {
            snprintf(info, sizeof(info), "TG %.18s | TS%u CC%u", target.name, target.timeslot,
                     (unsigned)codeplug_colour_code(v));
        } else {
            snprintf(info, sizeof(info), "TS%u CC%u | NO TG", target.timeslot, (unsigned)codeplug_colour_code(v));
        }
    } else if (v->mode == CODEPLUG_MODE_P25) {
        char nac[12];
        codeplug_text_nac(codeplug_p25_nac(v), nac, sizeof(nac));
        snprintf(info, sizeof(info), "%.20s | %s", target.name[0] ? target.name : "NAC", nac);
    } else if (v->mode == CODEPLUG_MODE_NXDN) {
        snprintf(info, sizeof(info), "%.18s | RAN %u", target.name, (unsigned)codeplug_nxdn_ran(v));
    } else if (v->mode == CODEPLUG_MODE_TETRA) {
        info[0] = '\0'; // link state is in the top status strip; do not print DMO/TMO twice
    } else if (v->mode == CODEPLUG_MODE_M17) {
        snprintf(info, sizeof(info), "ALL | CAN %u", (unsigned)codeplug_m17_can(v));
    } else if (v->mode == CODEPLUG_MODE_YSF) {
        snprintf(info, sizeof(info), "ALL | DG-ID %u", (unsigned)codeplug_ysf_dgid(v));
    } else if (v->mode == CODEPLUG_MODE_DSTAR) {
        snprintf(info, sizeof(info), "ALL");
    } else {
        uint16_t css = (v->rx_tone != CODEPLUG_CSS_NONE) ? v->rx_tone : v->tx_tone;
        tone[0] = '\0';
        if (css != CODEPLUG_CSS_NONE) {
            tones_format(css, tone, sizeof(tone));
        }
        if (monitor) {
            snprintf(info, sizeof(info), "%s%s%s", text(TEXT_KEY_MONITOR), tone[0] ? " | " : "", tone);
        } else {
            snprintf(squelch, sizeof(squelch), "%s %d%%", text(TEXT_SQUELCH),
                     (sql - SQUELCH_MIN) * SQUELCH_PERCENT_STEP);
            snprintf(info, sizeof(info), "%s%s%s", squelch, tone[0] ? " | " : "", tone);
        }
    }

    snprintf(status_text, status_size, "%s", info);
}
static void draw(void)
{
    const codeplug_channel_t *v = vfo();
    bool swapped = ((held & (UI_MODIFIER_SK1 | UI_MODIFIER_SK2)) == (UI_MODIFIER_SK1 | UI_MODIFIER_SK2));
    uint32_t rx = (swapped ? v->tx_freq : v->rx_freq);
    uint32_t tx = (swapped ? v->rx_freq : v->tx_freq);
    unsigned step = vfo_screen_step_of(v);
    char buffer[40];
    char step_text[20];
    char status_detail[56] = "";
    const char *tiles[4];
    const char *grid_context = NULL;
    uint32_t grid;
    dmr_call_t call;
    p25_call_t p25;
    nxdn_call_t nxdn;
    m17_call_t m17;
    ysf_call_t ysf;
    dstar_call_t dstar;

    bars_set_scanning(scan.active);
    if ((v->mode == CODEPLUG_MODE_DMR) && !digit_entry_active(&entry) && frame_dmr_call(&call)) {
        snprintf(buffer, sizeof(buffer), "VFO %c", (vfo_screen_current() == 0) ? 'A' : 'B');
        qso_panel_draw(&call, buffer, codeplug_colour_code(v), power_text(v));
        return;
    }
    if ((v->mode == CODEPLUG_MODE_P25) && !digit_entry_active(&entry) && frame_p25_call(&p25) && p25.src_known) {
        snprintf(buffer, sizeof(buffer), "VFO %c", (vfo_screen_current() == 0) ? 'A' : 'B');
        qso_panel_draw_p25(&p25, buffer, power_text(v));
        return;
    }
    if ((v->mode == CODEPLUG_MODE_NXDN) && !digit_entry_active(&entry) && frame_nxdn_call(&nxdn) && (nxdn.src != 0)) {
        snprintf(buffer, sizeof(buffer), "VFO %c", (vfo_screen_current() == 0) ? 'A' : 'B');
        qso_panel_draw_nxdn(&nxdn, buffer, power_text(v));
        return;
    }
    if ((v->mode == CODEPLUG_MODE_M17) && !digit_entry_active(&entry) && frame_m17_call(&m17) && m17.src[0]) {
        snprintf(buffer, sizeof(buffer), "VFO %c", (vfo_screen_current() == 0) ? 'A' : 'B');
        qso_panel_draw_m17(&m17, buffer, power_text(v));
        return;
    }
    if ((v->mode == CODEPLUG_MODE_YSF) && !digit_entry_active(&entry) && frame_ysf_call(&ysf)) {
        snprintf(buffer, sizeof(buffer), "VFO %c", (vfo_screen_current() == 0) ? 'A' : 'B');
        qso_panel_draw_ysf(&ysf, buffer, power_text(v));
        return;
    }
    if ((v->mode == CODEPLUG_MODE_DSTAR) && !digit_entry_active(&entry) && frame_dstar_call(&dstar)) {
        snprintf(buffer, sizeof(buffer), "VFO %c", (vfo_screen_current() == 0) ? 'A' : 'B');
        qso_panel_draw_dstar(&dstar, buffer, power_text(v));
        return;
    }
    if ((v->mode == CODEPLUG_MODE_TETRA) && !digit_entry_active(&entry)) {
        m17forge_tetra_view_t tetra;
        if (m17forge_tetra_radio_get_view(&tetra) && tetra.ssi) {
            snprintf(buffer, sizeof(buffer), "VFO %c", (vfo_screen_current() == 0) ? 'A' : 'B');
            qso_panel_draw_tetra(&tetra, buffer, power_text(v));
            return;
        }
    }
    draw_status_bar(v);

    card_box_draw(RADIO_HOME_X, RADIO_HOME_HEADER_Y, RADIO_HOME_WIDTH, RADIO_HOME_HEADER_HEIGHT, CARD_RADIUS, false, 0);
    card_box_draw(RADIO_HOME_X, RADIO_HOME_CARD_Y, RADIO_HOME_WIDTH, RADIO_HOME_CARD_HEIGHT, CARD_RADIUS, false, 0);

    bool main_is_tx = editing_tx;
    format_vfo_step(step, step_text, sizeof(step_text));
    snprintf(buffer, sizeof(buffer), "VFO %c", (vfo_screen_current() == 0) ? 'A' : 'B');
    draw_text_fitted(RADIO_HOME_LEFT, RADIO_HOME_PRIMARY_Y, buffer, &font_roboto24_bold,
                     RADIO_HOME_RIGHT - RADIO_HOME_LEFT, THEME_COLOUR_TEXT);
    draw_vfo_frequency_row(v, rx, false, RADIO_HOME_ROW1_Y, !main_is_tx);
    draw_vfo_frequency_row(v, tx, true, RADIO_HOME_ROW2_Y, main_is_tx);

    int sql = (v->sql != 0) ? v->sql : settings.squelch_defaults[radio_band_of(v->rx_freq)];
    bool monitor = radio_monitoring_channel(v);
    if (scan_card_shown(&scan)) {
        snprintf(status_detail, sizeof(status_detail), "%s", text(TEXT_SCAN));
    } else {
        format_vfo_status(v, sql, monitor, status_detail, sizeof(status_detail));
        if (v->mode == CODEPLUG_MODE_TETRA) {
            tetra_status_text(status_detail, sizeof(status_detail));
        }
    }

    grid = radio_mode_grid_mask(v->mode, v->flag3, v->flag4, v->unused2, frame_channel_encrypted(v));
    grid |= RADIO_GRID_BIT(RADIO_GRID_RX);
    if (scan.active || tone_scan.active) {
        grid |= RADIO_GRID_BIT(RADIO_GRID_SCAN);
    }
    if (editing_tx) {
        grid |= RADIO_GRID_BIT(RADIO_GRID_TX);
    }
    if (v->mode == CODEPLUG_MODE_TETRA) {
        m17forge_tetra_view_t tetra;
        bool direct = codeplug_channel_tetra_dmo(v);

        if (m17forge_tetra_radio_get_view(&tetra)) {
            direct = tetra.direct;
        }
        grid_context = direct ? "DMO" : "TMO";
    }
    radio_mode_grid_draw(RADIO_HOME_X, VFO_GRID_TOP, RADIO_HOME_WIDTH, grid, grid_context);
    tiles[0] = codeplug_mode_name(v->mode);
    tiles[1] = step_text;
    tiles[2] = power_text(v);
    tiles[3] = status_detail;
    radio_home_status_tiles_draw(RADIO_HOME_X, RADIO_HOME_BOTTOM_Y, RADIO_HOME_WIDTH, tiles, 0x0F);
    const int signal_dbm = frame_signal_dbm();
    s_meter_draw_signal_rail(3, VFO_SIGNAL_RAIL_TOP, S_METER_RAIL_WIDTH, VFO_SIGNAL_RAIL_HEIGHT, signal_dbm);
    s_meter_draw_signal_rail_reading(0, VFO_SIGNAL_RAIL_TOP + VFO_SIGNAL_RAIL_HEIGHT + 7,
                                     S_METER_RAIL_READING_WIDTH, signal_dbm);

    if (digit_entry_active(&entry)) {
        bars_draw_preview_footer(text(TEXT_UI_OK), text(TEXT_UI_DELETE));
        return;
    }

    const char *right_hint = (v->mode == CODEPLUG_MODE_FM) ? "*  BW" :
                             ((v->mode == CODEPLUG_MODE_TETRA) ? "*  STEP" : text(TEXT_CHANNELTOVFO));
    bars_draw_preview_footer(text(TEXT_MENU), right_hint);
}

const ui_screen_t vfo_screen = {
    .enter = enter,
    .leave = leave,
    .handle = handle,
    .draw = draw,
    .channel = radio_channel,
};



