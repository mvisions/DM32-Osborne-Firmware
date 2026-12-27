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
#include <string.h>
#include "widgets.h"
#include "draw.h"
#include "fonts.h"
#include "battery.h"
#include "datetime.h"
#include "language.h"
#include "settings.h"
#include "gps.h"
#include "aprs_heard.h"
#include "sms.h"
#include "paint.h"
#include "aprs.h"
#include "ui.h"


// The bars of every screen (widgets.h): at the top the status bar or a title, at the bottom the mode's bar or the soft
// keys. The screens give what is on them; where and how it is drawn is decided here, so a change of the bars' design
// is made in this file only.

// What is drawn on the receive colour: white where it shows on it (3:1), else the darker of the theme's background
// and text (a dark theme's green is light)
static theme_colour_t on_receive(void)
{
    if (theme_contrast(THEME_COLOUR_WHITE, THEME_COLOUR_RX) >= 3.0f) {
        return THEME_COLOUR_WHITE;
    }
    return (theme_contrast(THEME_COLOUR_BACKGROUND, THEME_COLOUR_RX) >= theme_contrast(THEME_COLOUR_TEXT, THEME_COLOUR_RX))
               ? THEME_COLOUR_BACKGROUND
               : THEME_COLOUR_TEXT;
}

static bool locked;
static bool encrypted;
static bool scanning;

void bars_set_scanning(bool on)
{
    scanning = on;
}

// One hollow battery is both the charge icon and its numeric readout; no separate percentage label or fill is needed.
static void draw_battery_percent(int32_t x, int32_t y, int percent, theme_colour_t colour)
{
    char value[8];
    const int32_t body_width = 34;
    const int32_t height = 18;

    if (percent < 0) {
        snprintf(value, sizeof(value), "--%%");
    } else {
        snprintf(value, sizeof(value), "%d%%", (percent > 100) ? 100 : percent);
    }

    // A dark empty body keeps the colored outline and percentage readable over RX/TX status bands.
    draw_fill_rect(x + 2, y + 2, body_width - 4, height - 4, THEME_COLOUR_BACKGROUND);
    draw_fill_rect(x, y, body_width, 2, colour);
    draw_fill_rect(x, y + height - 2, body_width, 2, colour);
    draw_fill_rect(x, y, 2, height, colour);
    draw_fill_rect(x + body_width - 2, y, 2, height, colour);
    draw_fill_rect(x + body_width, y + 5, 4, 8, colour);
    draw_text(x + (body_width / 2), y + ((height - font_roboto12_bold.line_height) / 2), value,
              &font_roboto12_bold, FONT_ALIGN_CENTER, colour);
}

// The selected CPS language: a 28 x 18 px flag beside the battery.
static void draw_language_flag(int32_t x, int32_t y)
{
    const char *code = language_code(language_get());
    const uint16_t red = paint_rgb(0xD80027);
    const uint16_t yellow = paint_rgb(0xFFC400);
    const uint16_t blue = paint_rgb(0x003399);
    const uint16_t white = paint_rgb(0xFFFFFF);
    const int32_t w = 28;
    const int32_t h = 18;

    if (strcmp(code, "es") == 0) {
        paint_fill(x, y, w, h, red, FB_ALPHA_OPAQUE);
        paint_fill(x, y + 5, w, 8, yellow, FB_ALPHA_OPAQUE);
    } else if (strcmp(code, "ru") == 0) {
        paint_fill(x, y, w, 6, white, FB_ALPHA_OPAQUE);
        paint_fill(x, y + 6, w, 6, paint_rgb(0x0039A6), FB_ALPHA_OPAQUE);
        paint_fill(x, y + 12, w, 6, red, FB_ALPHA_OPAQUE);
    } else if (strcmp(code, "zh") == 0) {
        paint_fill(x, y, w, h, paint_rgb(0xDE2910), FB_ALPHA_OPAQUE);
        // A coarse five-point star plus four small stars, sized for the 28 x 18 LCD flag.
        paint_fill(x + 8, y + 2, 2, 2, yellow, FB_ALPHA_OPAQUE);
        paint_fill(x + 6, y + 4, 6, 2, yellow, FB_ALPHA_OPAQUE);
        paint_fill(x + 3, y + 6, 12, 2, yellow, FB_ALPHA_OPAQUE);
        paint_fill(x + 5, y + 8, 8, 2, yellow, FB_ALPHA_OPAQUE);
        paint_fill(x + 7, y + 10, 4, 2, yellow, FB_ALPHA_OPAQUE);
        paint_fill(x + 8, y + 12, 2, 1, yellow, FB_ALPHA_OPAQUE);
        paint_fill(x + 18, y + 3, 2, 2, yellow, FB_ALPHA_OPAQUE);
        paint_fill(x + 22, y + 6, 2, 2, yellow, FB_ALPHA_OPAQUE);
        paint_fill(x + 22, y + 10, 2, 2, yellow, FB_ALPHA_OPAQUE);
        paint_fill(x + 18, y + 13, 2, 2, yellow, FB_ALPHA_OPAQUE);
    } else { // English: England's St George's Cross, not the Union Jack.
        const uint16_t england_red = paint_rgb(0xC8102E);

        paint_fill(x, y, w, h, white, FB_ALPHA_OPAQUE);
        paint_fill(x + ((w - 4) / 2), y, 4, h, england_red, FB_ALPHA_OPAQUE);
        paint_fill(x, y + ((h - 4) / 2), w, 4, england_red, FB_ALPHA_OPAQUE);
    }
}

void bars_set_locked(bool on)
{
    locked = on;
}

void bars_set_encrypted(bool on)
{
    encrypted = on;
}

// Signal bars on the left, then the items (time slot, colour code); GPS, time and battery on the right.
// Receiving: the whole bar green; transmitting: red with "TX" (a line under the band was lost next to a light
// theme's dark band). On those fills one colour for everything on them.
void bars_draw_status(const bars_status_t *data)
{
    const font_t *font = &font_roboto17_bold;
    const int32_t text_y = (WIDGET_STATUS_BAR_HEIGHT - font->line_height) / 2;
    bool show_scanning = data->scanning || scanning;
    bool transmitting = (data->state == BARS_TRANSMITTING) || (data->state == BARS_WARNING); // white on the fill
    bool receiving = (data->state == BARS_RECEIVING);
    theme_colour_t fill = ((data->state == BARS_WARNING) ? THEME_COLOUR_WARNING
                           : (transmitting ? THEME_COLOUR_TX : (receiving ? THEME_COLOUR_RX : THEME_COLOUR_PANEL)));
    theme_colour_t on = (transmitting ? THEME_COLOUR_WHITE : on_receive());
    theme_colour_t status_ink = ((transmitting || receiving) ? on : THEME_COLOUR_PANEL_TEXT);
    theme_colour_t label = ((transmitting || receiving) ? on : THEME_COLOUR_PANEL_LABEL);
    int32_t x = WIDGET_SAFE;
    char buffer[16];

    scanning = false;
    if (!fb_window_rows(0, WIDGET_STATUS_BAR_HEIGHT + 2)) {
        return;
    }
    band_draw(0, WIDGET_STATUS_BAR_HEIGHT, theme_colour(fill), true); // the bar only: the 2 rows under it the screen's
    draw_fill_rect(0, WIDGET_STATUS_BAR_HEIGHT, FB_WIDTH, 2, THEME_COLOUR_BACKGROUND);

    // No signal bars: every screen shows its signal itself (the S meters, the dual watch's cards, the FM radio's
    // dBm, the GPS satellites); transmitting: the bar red. The time on the far left (once the clock is set); the
    // The hollow battery contains its percentage; the remaining right-side space is for GPS and status icons.
    // Keep the flag/battery group comfortably inside the bezel and at the same horizontal anchor on every screen.
    int32_t right = FB_WIDTH - WIDGET_SAFE - 8;
    int percent = battery_percent();

    bool has_time = datetime_format_local_time(buffer, sizeof(buffer));

    if (has_time) {
        x = font_draw_text(x, text_y, buffer, &font_roboto17, FONT_ALIGN_LEFT, theme_colour(status_ink)) + 12;
    }

    // The battery and percentage share one outline; low charge changes its ink to the warning colour.
    int unread = sms_unread();
    int stations = aprs_heard_unread();
    bool gps_on = settings_valid() && (settings.gps >= GPS_MODE_ON);
    draw_battery_percent(right - 38, (WIDGET_STATUS_BAR_HEIGHT - 18) / 2, percent,
                         theme_battery_colour(percent));
    right -= 38 + 4;
    draw_language_flag(right - 28, (WIDGET_STATUS_BAR_HEIGHT - 18) / 2);
    right -= 28 + 4;

    // the GPS on: its pin, dim while it searches, lit with a fix
    if (gps_on) {
        icons_draw(right - ICONS_WIDTH, (WIDGET_STATUS_BAR_HEIGHT - ICONS_SIZE) / 2, ICONS_LOCATION,
                   (gps_has_fix() ? status_ink : label));
        right -= ICONS_WIDTH + 4;
    }

    // the keypad locked: a padlock in the band's text colour, as the GPS pin and the time (#193: nothing showed it was;
    // the warning colour was too dark on the band)
    if (locked) {
        icons_draw(right - 16, (WIDGET_STATUS_BAR_HEIGHT - ICONS_SIZE) / 2, ICONS_LOCK, status_ink);
        right -= 16 + 4;
    }
    /* Encryption/scrambler enabled on current channel: key icon. */
    if (encrypted) {
        icons_draw(right - ICONS_WIDTH, (WIDGET_STATUS_BAR_HEIGHT - ICONS_SIZE) / 2, ICONS_ENCRYPT, THEME_COLOUR_WARNING);
        right -= ICONS_WIDTH + 4;
    }

    // text messages not read yet: the envelope and how many (sms.h), before the screen's own items
    if (unread > 0) {
        icons_draw(x, (WIDGET_STATUS_BAR_HEIGHT - ICONS_SIZE) / 2, ICONS_MAIL, status_ink);
        x += ICONS_WIDTH + 2;
        snprintf(buffer, sizeof(buffer), "%d", (unread > 99) ? 99 : unread);
        x = font_draw_text(x, text_y, buffer, &font_roboto17_bold, FONT_ALIGN_LEFT, theme_colour(status_ink)) + 10;
    }
    // APRS stations new since the last heard screen was opened: the pin and how many (aprs_heard.h), as the messages
    if (stations > 0) {
        icons_draw(x, (WIDGET_STATUS_BAR_HEIGHT - ICONS_SIZE) / 2, ICONS_APRS, status_ink);
        x += ICONS_WIDTH + 2;
        snprintf(buffer, sizeof(buffer), "%d", (stations > 99) ? 99 : stations);
        x = font_draw_text(x, text_y, buffer, &font_roboto17_bold, FONT_ALIGN_LEFT, theme_colour(status_ink)) + 10;
    }

    if (show_scanning && (x < right)) {
        draw_text_fitted(x, text_y, text(TEXT_SCAN_SCANNING), &font_roboto12_bold, right - x,
                         theme_colour(THEME_COLOUR_WARNING));
    } else if (data->item1 && (x < right)) {
        const font_t *item_font = data->item1_bold ? &font_roboto17_bold : &font_roboto17;
        int32_t room = right - x;

        if (font_text_width(item_font, data->item1) <= room) {
            x = font_draw_text(x, text_y, data->item1, item_font, FONT_ALIGN_LEFT, theme_colour(status_ink)) + 10;
        } else {
            draw_text_fitted(x, text_y, data->item1, item_font, room, theme_colour(status_ink));
            x = right;
        }
    }

    if (!show_scanning && data->item2 && ((x + font_text_width(&font_roboto17, data->item2)) <= right)) {
        x = font_draw_text(x, text_y, data->item2, &font_roboto17, FONT_ALIGN_LEFT, theme_colour(label)) + 10;
    }
    // the screen's icon after its items (the FM radio's stereo)
    if (!show_scanning && data->has_icon && ((x + ICONS_WIDTH) <= right)) {
        icons_draw(x, (WIDGET_STATUS_BAR_HEIGHT - ICONS_SIZE) / 2, data->icon, status_ink);
    }
    /* one-shot flag: caller sets it before bars_draw_status() */
    encrypted = false;
}

// The inset status card used by the CPS screen previews: page identity on the left, mode/state on the right, and a
// compact live battery readout. Unlike the legacy band it does not put the clock over the page's identity.
void bars_draw_preview_header(const char *left, const char *right, const char *center, bars_state_t state)
{
    const font_t *font = &font_roboto12_bold;
    theme_colour_t ink = THEME_COLOUR_PANEL_TEXT;
    theme_colour_t accent = THEME_COLOUR_ACCENT;
    const int32_t icon_right = FB_WIDTH - WIDGET_SAFE - 8;
    const int32_t text_right = icon_right - 38 - 4 - 28 - 8;
    int percent = battery_percent();
    theme_colour_t battery_ink = theme_battery_colour(percent);
    bool show_encryption = encrypted;
    bool show_scanning = scanning;

    scanning = false;

    if (!fb_window_rows(0, 37)) {
        return;
    }
    draw_fill_rect(0, 0, FB_WIDTH, 37, THEME_COLOUR_BACKGROUND);
    card_box_draw(12, 12, 216, 23, 7, false, 0);

    if (state == BARS_RECEIVING) {
        accent = THEME_COLOUR_RX;
    } else if (state == BARS_TRANSMITTING) {
        accent = THEME_COLOUR_TX;
    } else if (state == BARS_WARNING) {
        accent = THEME_COLOUR_WARNING;
    }

    if (show_scanning) {
        center = text(TEXT_SCAN_SCANNING);
        ink = theme_colour(THEME_COLOUR_WARNING);
    }
    if (center) {
        const int32_t room = text_right - 21;
        const int32_t label_width = font_text_width(font, center);

        if (room > 0) {
            if (label_width <= room) {
                draw_text(21 + (room / 2), 17, center, font, FONT_ALIGN_CENTER, ink);
            } else {
                draw_text_fitted(21, 17, center, font, room, ink);
            }
        }
    } else {
        if (left) {
            int32_t width = text_right - 21;

            if (show_encryption) {
                width -= font_text_width(font, "ENC") + 8;
            }
            draw_text_fitted(21, 17, left, font, width, ink);
        }
        if (show_encryption) {
            draw_text(text_right, 17, "ENC", font, FONT_ALIGN_RIGHT, THEME_COLOUR_WARNING);
        }
        if (right && ((text_right - 124) >= font_text_width(font, right))) {
            draw_text_fitted(124, 17, right, font, text_right - 124, accent);
        }
    }

    draw_battery_percent(icon_right - 38, 15, percent, battery_ink);
    draw_language_flag(icon_right - 38 - 4 - 28, 15);

    encrypted = false; // like bars_draw_status(), the encryption marker is one-shot
}

// The simulator's small inset soft-key strip. The buttons themselves remain the radio's physical SK1/SK2 keys.
void bars_draw_preview_footer(const char *left, const char *right)
{
    if (!fb_window_rows(WIDGET_BOTTOM_BAR_TOP, FB_HEIGHT)) {
        return;
    }
    draw_fill_rect(0, WIDGET_BOTTOM_BAR_TOP, FB_WIDTH, FB_HEIGHT - WIDGET_BOTTOM_BAR_TOP, THEME_COLOUR_BACKGROUND);
    card_box_draw(12, 294, 216, 16, 6, false, 0);
    if (left) {
        draw_text_fitted(23, 293, left, &font_roboto12, 156, THEME_COLOUR_PANEL_TEXT);
    }
    if (right) {
        draw_text(217, 293, right, &font_roboto12, FONT_ALIGN_RIGHT, THEME_COLOUR_PANEL_TEXT);
    }
}

// The menu-family previews use the CPS's full-width status strip, a clock at the left, its page name centred and a
// battery at the right. Home screens retain the inset header above.
void bars_draw_preview_statusbar(const char *center)
{
    char time[16];
    const int32_t icon_right = FB_WIDTH - WIDGET_SAFE - 8;
    const int32_t text_right = icon_right - 38 - 4 - 28 - 8;
    int32_t text_left = 12;
    int percent = battery_percent();
    theme_colour_t battery = theme_battery_colour(percent);

    if (!fb_window_rows(0, 30)) {
        return;
    }
    draw_fill_rect(0, 0, FB_WIDTH, 30, THEME_COLOUR_PANEL);

    if (datetime_format_local_time(time, sizeof(time))) {
        text_left = font_draw_text(text_left, 7, time, &font_roboto12_bold, FONT_ALIGN_LEFT,
                                   THEME_COLOUR_PANEL_TEXT) + 8;
    }
    if (center) {
        int32_t room = text_right - text_left;
        int32_t title_width = font_text_width(&font_roboto12_bold, center);

        if (room > 0) {
            if (title_width <= room) {
                draw_text(text_left + (room / 2), 7, center, &font_roboto12_bold, FONT_ALIGN_CENTER,
                          THEME_COLOUR_PANEL_TEXT);
            } else {
                draw_text_fitted(text_left, 7, center, &font_roboto12_bold, room, THEME_COLOUR_PANEL_TEXT);
            }
        }
    }

    draw_battery_percent(icon_right - 38, 6, percent, battery);
    draw_language_flag(icon_right - 38 - 4 - 28, 6);
    encrypted = false;
}

// Full-width footer for menu/options and dual-watch screens (the home screens use the inset card footer above).
void bars_draw_preview_softkeys(const char *left, const char *right)
{
    if (!fb_window_rows(291, FB_HEIGHT)) {
        return;
    }
    draw_fill_rect(0, 291, FB_WIDTH, FB_HEIGHT - 291, THEME_COLOUR_PANEL);
    draw_fill_rect(0, 291, FB_WIDTH, 1, THEME_COLOUR_LINE);
    if (left) {
        draw_text_fitted(18, 298, left, &font_roboto12_bold, 172, THEME_COLOUR_PANEL_TEXT);
    }
    if (right) {
        draw_text(222, 298, right, &font_roboto12_bold, FONT_ALIGN_RIGHT, THEME_COLOUR_PANEL_TEXT);
    }
}

#define MODE_BOX_HEIGHT 22
// "@" while the APRS beaconing is on (SK1 + 1), at the bottom right, before the right-aligned item
static void draw_aprs_mark(int32_t right, int32_t y)
{
    if (aprs_is_active()) {
        draw_text(right, y, "@", &font_roboto17_bold, FONT_ALIGN_RIGHT, THEME_COLOUR_ACCENT);
    }
}

#define BOTTOM_SHADOW_ROWS 4

// The bottom bar raised over the screen: the card's colour, lighter at its top to darker at its foot, its top row lit,
// a soft shadow over the rows above it (drawn after the screen); its text in the screen's text colours
// The bottom bars' band from top down: a soft shadow over it, a light gradient on the cards' face (the mode bar, the
// hint bar)
static void bottom_band(int32_t top)
{
    static const int32_t shadow[BOTTOM_SHADOW_ROWS] = {1, 2, 3, 4}; // of FB_ALPHA_OPAQUE, toward the bar
    uint16_t face = theme_card();
    uint16_t white = paint_rgb(0xFFFFFF);
    uint16_t black = paint_rgb(0x000000);

    for (int32_t i = 0; i < BOTTOM_SHADOW_ROWS; i++) {
        fb_blend_span(0, FB_WIDTH, top - BOTTOM_SHADOW_ROWS + i, black, shadow[i]);
    }
    paint_vgradient(0, top, FB_WIDTH, FB_HEIGHT - top, paint_mix(face, white, 40), paint_mix(face, black, 48));
    fb_blend_span(0, FB_WIDTH, top, white, 6);
}

const char *bars_power_label(int level)
{
    static const char *const labels[] = {"50mW", "500mW", "1W", "2W", "3W", "4W", "5W", "7W", "10W", "+W-"};
    int count = (int)(sizeof(labels) / sizeof(labels[0]));

    return labels[(level < 0) ? 0 : ((level >= count) ? (count - 1) : level)];
}

void bars_draw_mode(const bars_mode_t *data)
{
    const int32_t bar_top = WIDGET_BOTTOM_BAR_TOP + 2;
    const int32_t bar_height = FB_HEIGHT - bar_top;
    const font_t *font = &font_roboto17;
    const int32_t text_y = bar_top + ((bar_height - font->line_height) / 2);
    const int32_t right_text_x = FB_WIDTH - WIDGET_MARGIN;
    int32_t x = WIDGET_SAFE;
    int32_t right;
    int32_t item2_w = data->item2 ? font_text_width(font, data->item2) : 0;

    if (!fb_window_rows(WIDGET_BOTTOM_BAR_TOP - BOTTOM_SHADOW_ROWS, FB_HEIGHT)) {
        return;
    }
    bottom_band(WIDGET_BOTTOM_BAR_TOP);

    right = right_text_x;
    if (data->right) {
        // keep room for the right-aligned status item and a gap before it
        right -= font_text_width(font, data->right) + 10;
    }

    if (data->mode) {
        // the mode on its box (card.c: the accent colour, one width for all modes)
        x = mode_box_draw(x, bar_top + ((bar_height - MODE_BOX_HEIGHT) / 2), MODE_BOX_HEIGHT, data->mode,
                          &font_roboto17_bold) +
            12;
    }

    if (data->item1) {
        int32_t item1_w = font_text_width(font, data->item1);
        int32_t reserve = item2_w ? (item2_w + 10) : 0;
        int32_t item1_max = right - reserve - x;
        int32_t widest = x + font_text_width(font, "500mW") + 12;

        if (item1_max >= item1_w) {
            x = font_draw_text(x, text_y, data->item1, font, FONT_ALIGN_LEFT, theme_colour(THEME_COLOUR_TEXT)) + 12;
        } else if (item1_max > font_text_width(font, "...")) {
            draw_text_fitted(x, text_y, data->item1, font, item1_max, THEME_COLOUR_TEXT);
            x += item1_max + 12;
        }
        if (data->item2_fixed && (x < widest)) {
            x = widest;
        }
    }

    if (data->item2 && ((x + item2_w) <= right)) {
        draw_text(x, text_y, data->item2, font, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_LABEL);
    }

    if (data->right) {
        draw_text(right_text_x, text_y, data->right, font, FONT_ALIGN_RIGHT, THEME_COLOUR_TEXT_LABEL);
    }
    draw_aprs_mark(right, text_y);
}

void bars_draw_message(const char *message, theme_colour_t colour)
{
    const int32_t bar_top = WIDGET_BOTTOM_BAR_TOP + 2;
    const font_t *font = &font_roboto17;

    if (!fb_window_rows(WIDGET_BOTTOM_BAR_TOP - BOTTOM_SHADOW_ROWS, FB_HEIGHT)) {
        return;
    }
    bottom_band(WIDGET_BOTTOM_BAR_TOP);
    draw_text(FB_WIDTH / 2, bar_top + ((FB_HEIGHT - bar_top - font->line_height) / 2), message, font,
              FONT_ALIGN_CENTER, colour);
}

void bars_draw_keys(const char *left, const char *right)
{
    bars_hint_t menu = {BARS_KEY_MENU, left};
    bars_hint_t back = {BARS_KEY_BACK, right};

    bars_draw_hints(left ? &menu : NULL, NULL, right ? &back : NULL);
}

#define HINT_MARGIN   8 // the title's and the hint bar's text from the screen's sides
#define HINT_FONT     (&font_roboto17) // what a key does (as Chinese: 17 px, the smallest)
#define HINT_KEY_FONT (&font_roboto17_bold)
#define HINT_KEY_GAP  4  // between a key and what it does
#define HINT_BAR_SHADE 20 // of 256: the hint bar's face from the cards' toward black
#define HINT_MARK_W   16 // the arrows', the knob's and the menu key's marks (as 17 px text)

// The arrows: four small triangles around a centre
static void draw_arrows_mark(int32_t x, int32_t cy, theme_colour_t colour)
{
    int32_t cx = x + (HINT_MARK_W / 2);

    for (int32_t d = 0; d < 4; d++) {
        draw_fill_rect(cx - d, cy - 8 + d, (2 * d) + 1, 1, colour); // up
        draw_fill_rect(cx - d, cy + 8 - d, (2 * d) + 1, 1, colour); // down
        draw_fill_rect(cx - 8 + d, cy - d, 1, (2 * d) + 1, colour); // left
        draw_fill_rect(cx + 8 - d, cy - d, 1, (2 * d) + 1, colour); // right
    }
}

// The knob: a ring with a notch at its top
static void draw_knob_mark(int32_t x, int32_t cy, theme_colour_t colour)
{
    int32_t cx = x + (HINT_MARK_W / 2);

    draw_ring(cx, cy, 7 * 4, 7, colour);
    draw_fill_rect(cx - 1, cy - 8, 2, 5, colour);
}

// The menu key: three bars
static void draw_menu_mark(int32_t x, int32_t cy, theme_colour_t colour)
{
    for (int32_t i = -1; i <= 1; i++) {
        draw_fill_rect(x + 1, cy - 1 + (i * 5), HINT_MARK_W - 2, 2, colour);
    }
}

static const char *hint_key_name(bars_key_t key)
{
    return text((key == BARS_KEY_MENU) ? TEXT_MENU : TEXT_UI_BACK);
}

// A key and what it does (the key alone when the two read the same: "Back"); draw false: only its width
static int32_t draw_hint(int32_t x, int32_t text_y, int32_t cy, const bars_hint_t *hint, bool draw)
{
    int32_t start = x;

    if ((hint->key == BARS_KEY_ARROWS) || (hint->key == BARS_KEY_KNOB) || (hint->key == BARS_KEY_MENU)) {
        if (draw) {
            ((hint->key == BARS_KEY_ARROWS) ? draw_arrows_mark
                                            : ((hint->key == BARS_KEY_KNOB) ? draw_knob_mark : draw_menu_mark))(
                x, cy, THEME_COLOUR_TEXT);
        }
        x += HINT_MARK_W + HINT_KEY_GAP;
        if ((hint->key == BARS_KEY_MENU) && (strcmp(hint_key_name(hint->key), hint->action) == 0)) {
            return HINT_MARK_W; // "Menu": the mark says it
        }
    } else {
        const char *name = hint_key_name(hint->key);

        if (draw) {
            draw_text(x, text_y, name, HINT_KEY_FONT, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT);
        }
        x += font_text_width(HINT_KEY_FONT, name);
        if (strcmp(name, hint->action) == 0) {
            return x - start;
        }
        x += HINT_KEY_GAP;
    }
    if (draw) { // on the key's baseline
        draw_text(x, text_y + (HINT_KEY_FONT->ascent - HINT_FONT->ascent), hint->action, HINT_FONT, FONT_ALIGN_LEFT,
                  THEME_COLOUR_TEXT_DIM);
    }
    return x + font_text_width(HINT_FONT, hint->action) - start;
}

void bars_draw_hints(const bars_hint_t *left, const bars_hint_t *middle, const bars_hint_t *right)
{
    const int32_t text_y =
        WIDGET_HINT_BAR_TOP + ((FB_HEIGHT - WIDGET_HINT_BAR_TOP - HINT_KEY_FONT->line_height) / 2) + 1;
    const int32_t cy = WIDGET_HINT_BAR_TOP + ((FB_HEIGHT - WIDGET_HINT_BAR_TOP) / 2) + 1;
    const bars_hint_t *hints[3] = {left, middle, right};
    int32_t widths[3] = {0, 0, 0};
    int32_t room = FB_WIDTH - (2 * HINT_MARGIN);
    int32_t shown = 0;

    if (!fb_window_rows(WIDGET_HINT_BAR_TOP, FB_HEIGHT)) {
        return;
    }
    // a plain face a shade under the cards', a sharp line over it (the mode bar's soft shadow looked blurred here)
    paint_round_rect(0, WIDGET_HINT_BAR_TOP, FB_WIDTH, FB_HEIGHT - WIDGET_HINT_BAR_TOP, 0,
                     paint_mix(theme_card(), paint_rgb(0x000000), HINT_BAR_SHADE), FB_ALPHA_OPAQUE);
    draw_fill_rect(0, WIDGET_HINT_BAR_TOP, FB_WIDTH, 1, THEME_COLOUR_LINE);

    for (int i = 0; i < 3; i++) {
        if (hints[i] && hints[i]->action) {
            widths[i] = draw_hint(0, text_y, cy, hints[i], false);
            room -= widths[i];
            shown++;
        } else {
            hints[i] = NULL;
        }
    }
    // left on the left, right on the right; the middle one with the spaces on its sides the same when all three are
    // there, else centred
    int32_t at[3] = {HINT_MARGIN, (FB_WIDTH - widths[1]) / 2, FB_WIDTH - HINT_MARGIN - widths[2]};
    int32_t edge = hints[2] ? at[2] : (FB_WIDTH - HINT_MARGIN);

    if (shown == 3) {
        at[1] = HINT_MARGIN + widths[0] + (room / 2);
    }
    for (int i = 0; i < 3; i++) {
        if (hints[i]) {
            (void)draw_hint(at[i], text_y, cy, hints[i], true);
        }
    }
    draw_aprs_mark(edge - 10, text_y);
}

#define TITLE_LINE_Y 31 // the line under the title

// The title bar, flat: the title bold on the left, the position dim on the right, a faint line under them
void bars_draw_title(const char *title, const char *position)
{
    const font_t *font = &font_roboto20;
    const int32_t text_y = (TITLE_LINE_Y - font->line_height) / 2;
    int32_t right = FB_WIDTH - HINT_MARGIN;

    if (!fb_window_rows(0, WIDGET_MAIN_TOP)) {
        return;
    }
    draw_fill_rect(0, 0, FB_WIDTH, WIDGET_MAIN_TOP, THEME_COLOUR_BACKGROUND);
    separator_draw(0, TITLE_LINE_Y, FB_WIDTH);
    draw_fill_rect(HINT_MARGIN, TITLE_LINE_Y, 26, 2, THEME_COLOUR_ACCENT);

    if (position) {
        draw_text(right, text_y + (font->ascent - font_roboto17.ascent), position, &font_roboto17, FONT_ALIGN_RIGHT,
                  THEME_COLOUR_TEXT_DIM);
        right -= font_text_width(&font_roboto17, position) + 10;
    }
    if (title) {
        draw_text_fitted(HINT_MARGIN, text_y, title, font, right - HINT_MARGIN, THEME_COLOUR_TEXT);
    }
}

