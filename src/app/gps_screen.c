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
 * OpenDMR, screen: GPS (uiGPS.c, the DM-32 GPS screen; docs/manual gps.png): a lightweight world outline with the
 * current position marker, satellite signal, position, satellite count, height, UTC / local times, and Maidenhead
 * locator. The map is drawn from compact coastline paths in flash; it needs no downloaded tiles or bitmap buffer.
 * The left key turns the GPS on / off (settings.gps, as the general options), the right key goes back,
 * LEFT / RIGHT switch the position between decimal degrees and degrees, minutes, seconds (not saved: decimal each
 * time the screen opens). Redrawn once a second (the seconds of the times).
 */

#include <stdio.h>
#include "util.h"
#include "widgets.h"
#include "draw.h"
#include "fonts.h"
#include "battery.h"
#include "datetime.h"
#include "settings.h"
#include "gps.h"
#include "position.h"
#include "list_screen.h"
#include "gps_screen.h"
#include "gps_world_map.h"

#define BARS_Y       162
#define BARS_H       30
#define BAR_LABELS_Y 193
#define BAR_MAX_W    14 // a level bar is filled at least as high as it is wide (its round ends): narrow, the SNR shows
#define BAR_GAP      2
#define BAR_SNR_MAX  50  // dB-Hz at the top of a bar
#define INFO_LINE_Y  209 // the separator above the position, the satellites, the height and the times: 3 lines of 2
#define INFO_Y       215
#define INFO_LINE    20
#define COL2_X       132
#define LABEL_GAP    4  // a column's values just after its widest label
#define GRID_LABEL_Y 38 // the locator in the top left corner, above the world map
#define GRID_Y       52
#define REFRESH_MS   1000
#define MAP_LEFT     (WIDGET_SAFE + 6)
#define MAP_RIGHT    (FB_WIDTH - WIDGET_SAFE - 7)
#define MAP_TOP      75
#define MAP_BOTTOM   155
#define MAP_NORTH    80
#define MAP_SOUTH    (-60)

static gps_data_t gps; // about 210 bytes: not on the UI task stack
static bool dms;       // the position in degrees, minutes, seconds (LEFT / RIGHT); decimal degrees when false

// sin(degrees) * 1024 (Bhaskara's approximation, within 0.2 %: enough for pixels)
static int32_t sin_1024(int32_t degrees)
{
    int32_t sign = 1;
    int32_t a;

    degrees %= 360;
    if (degrees < 0) {
        degrees += 360;
    }
    if (degrees >= 180) {
        degrees -= 180;
        sign = -1;
    }
    a = degrees * (180 - degrees);
    return sign * ((4096 * a) / (40500 - a));
}

void gps_screen_sky_point(int32_t cx, int32_t cy, int32_t r, int32_t azimuth, int32_t elevation, int32_t *x, int32_t *y)
{
    int32_t distance = (r * (90 - CLAMP(elevation, 0, 90))) / 90;

    *x = cx + ((distance * sin_1024(azimuth)) / 1024);
    *y = cy - ((distance * sin_1024(azimuth + 90)) / 1024);
}

void gps_screen_draw_sky(int32_t cx, int32_t cy, int32_t r, bool labels)
{
    const char *symbols = text(TEXT_SYMBOLS); // N S E W
    char c[2] = {0, 0};

    for (int i = 1; i <= 3; i++) {
        draw_ring(cx, cy, (r * i * 4) / 3, 4, THEME_COLOUR_TEXT_DIM);
    }
    draw_fill_rect(cx, cy - r, 1, 2 * r, THEME_COLOUR_TEXT_DIM);
    draw_hline(cx - r, cy, 2 * r, THEME_COLOUR_TEXT_DIM);

    c[0] = symbols[0];
    draw_text(cx, cy - r + 2, c, &font_roboto12, FONT_ALIGN_CENTER, THEME_COLOUR_TEXT_DIM);
    if (!labels) {
        return;
    }
    c[0] = symbols[1];
    draw_text(cx, cy + r - 15, c, &font_roboto12, FONT_ALIGN_CENTER, THEME_COLOUR_TEXT_DIM);
    c[0] = symbols[2];
    draw_text(cx + r - 8, cy - 16, c, &font_roboto12, FONT_ALIGN_CENTER, THEME_COLOUR_TEXT_DIM);
    c[0] = symbols[3];
    draw_text(cx - r + 8, cy - 16, c, &font_roboto12, FONT_ALIGN_CENTER, THEME_COLOUR_TEXT_DIM);
}

static bool gps_is_on(void)
{
    return settings.gps >= GPS_MODE_ON;
}

static void enter(void *arg)
{
    (void)arg;
    dms = false;
    ui_timer_start(REFRESH_MS);
}

static bool handle(const ui_event_t *ev)
{
    if (ev->type == UI_EVENT_TIMER) {
        ui_timer_start(REFRESH_MS);
        return true;
    }
    if (ev->type == UI_EVENT_DATA) {
        return true;
    }
    if ((ev->type == UI_EVENT_KEY_PRESS) && (ev->key == UI_KEY_GREEN)) {
        settings.gps = (gps_is_on() ? GPS_MODE_OFF : GPS_MODE_ON);
        settings_changed();
        settings_save_if_changed();
        gps_set_enabled(gps_is_on());
        return true;
    }
    if ((ev->type == UI_EVENT_KEY_PRESS) && ((ev->key == UI_KEY_LEFT) || (ev->key == UI_KEY_RIGHT))) {
        dms = !dms;
        return true;
    }
    list_handle_back(ev);
    return false;
}

static int32_t map_longitude_x(int32_t longitude)
{
    longitude = CLAMP(longitude, -1800000, 1800000);
    return MAP_LEFT + (((longitude + 1800000) * (MAP_RIGHT - MAP_LEFT)) / 3600000);
}

static int32_t map_latitude_y(int32_t latitude)
{
    latitude = CLAMP(latitude, MAP_SOUTH * 10000, MAP_NORTH * 10000);
    return MAP_TOP + (((MAP_NORTH * 10000 - latitude) * (MAP_BOTTOM - MAP_TOP)) /
                      ((MAP_NORTH - MAP_SOUTH) * 10000));
}

static void map_project(int32_t latitude, int32_t longitude, int32_t *x, int32_t *y)
{
    *x = map_longitude_x(longitude);
    *y = map_latitude_y(latitude);
}

static void draw_world_outline(void)
{
    for (size_t p = 0; p < GPS_WORLD_MAP_PATHS_COUNT; p++) {
        const gps_world_map_path_t *path = &GPS_WORLD_MAP_PATHS[p];

        for (uint8_t i = 1; i < path->count; i++) {
            const gps_world_map_point_t *first = &GPS_WORLD_MAP_POINTS[path->start + i - 1];
            const gps_world_map_point_t *second = &GPS_WORLD_MAP_POINTS[path->start + i];
            int32_t x0 = MAP_LEFT + (((int32_t)first->x * (MAP_RIGHT - MAP_LEFT)) / 255);
            int32_t y0 = MAP_TOP + (((int32_t)first->y * (MAP_BOTTOM - MAP_TOP)) / 255);
            int32_t x1 = MAP_LEFT + (((int32_t)second->x * (MAP_RIGHT - MAP_LEFT)) / 255);
            int32_t y1 = MAP_TOP + (((int32_t)second->y * (MAP_BOTTOM - MAP_TOP)) / 255);

            draw_line(x0, y0, x1, y1, THEME_COLOUR_TEXT_LABEL, false);
        }
    }
}

static void draw_world_map(bool position, int32_t latitude, int32_t longitude)
{
    for (int lon = -120; lon <= 120; lon += 60) {
        int32_t x = map_longitude_x(lon * 10000);
        draw_line(x, MAP_TOP, x, MAP_BOTTOM, THEME_COLOUR_LINE, false);
    }
    for (int lat = -30; lat <= 60; lat += 30) {
        int32_t y = map_latitude_y(lat * 10000);
        draw_line(MAP_LEFT, y, MAP_RIGHT, y, THEME_COLOUR_LINE, false);
    }
    draw_world_outline();

    if (position) {
        int32_t x, y;

        map_project(latitude, longitude, &x, &y);
        draw_ring(x, y, 5 * 4, 6, THEME_COLOUR_RX);
        draw_fill_circle(x, y, 2 * 4, THEME_COLOUR_ACCENT);
    }
}
// One level bar per satellite in view, GPS then BeiDou; the SNR is the level
static void draw_bars(void)
{
    int gp = MIN(gps.gps_count, GPS_SATELLITES_MAX);
    int count = gp + MIN(gps.beidou_count, GPS_SATELLITES_MAX);
    const int32_t width = FB_WIDTH - (2 * WIDGET_SAFE);

    if (count == 0) {
        return;
    }

    int32_t bar_w = MIN(BAR_MAX_W, (width - ((count - 1) * BAR_GAP)) / count);

    for (int i = 0; i < count; i++) {
        const gps_satellite_t *s = ((i < gp) ? &gps.gps[i] : &gps.beidou[i - gp]);
        int32_t x = WIDGET_SAFE + (i * (bar_w + BAR_GAP));

        level_bar_draw_vertical(x, BARS_Y, bar_w, BARS_H, (s->snr * 100) / BAR_SNR_MAX,
                                ((i < gp) ? THEME_COLOUR_ACCENT : THEME_COLOUR_WARNING));
        if (bar_w >= 14) {
            char label[6];

            snprintf(label, sizeof(label), "%u", s->number);
            draw_text(x + (bar_w / 2), BAR_LABELS_Y, label, &font_roboto12, FONT_ALIGN_CENTER, THEME_COLOUR_TEXT_DIM);
        }
    }
}

static int satellites_received(void)
{
    int n = 0;

    for (int i = 0; i < MIN(gps.gps_count, GPS_SATELLITES_MAX); i++) {
        n += (gps.gps[i].snr > 0) ? 1 : 0;
    }
    for (int i = 0; i < MIN(gps.beidou_count, GPS_SATELLITES_MAX); i++) {
        n += (gps.beidou[i].snr > 0) ? 1 : 0;
    }
    return n;
}

// Degrees with 4 decimals and the hemisphere letter
static void format_degrees(char *buffer, size_t size, int32_t value, char positive, char negative)
{
    uint32_t magnitude = (uint32_t)((value < 0) ? -value : value);

    snprintf(buffer, size, "%lu.%04lu°%c", (unsigned long)(magnitude / 10000), (unsigned long)(magnitude % 10000),
             ((value < 0) ? negative : positive));
}

// Degrees, minutes and seconds (43°39'12"N), the seconds rounded (1/10000 degree is 0.36")
static void format_dms(char *buffer, size_t size, int32_t value, char positive, char negative)
{
    uint32_t magnitude = (uint32_t)((value < 0) ? -value : value);
    uint32_t seconds = ((magnitude * 36U) + 50U) / 100U; // 1/10000 degree * 3600 / 10000, rounded

    snprintf(buffer, size, "%lu°%02lu'%02lu\"%c", (unsigned long)(seconds / 3600U),
             (unsigned long)((seconds / 60U) % 60U), (unsigned long)(seconds % 60U),
             ((value < 0) ? negative : positive));
}

// The position as chosen with LEFT / RIGHT, "--" without one
static void format_position(char *buffer, size_t size, bool valid, int32_t value, char positive, char negative)
{
    if (!valid) {
        snprintf(buffer, size, "--");
    } else if (dms) {
        format_dms(buffer, size, value, positive, negative);
    } else {
        format_degrees(buffer, size, value, positive, negative);
    }
}

// HH:MM:SS of the clock with an offset in seconds, "--" when it was never set
static void format_time(char *buffer, size_t size, int32_t offset)
{
    datetime_fields_t t;

    if (!datetime_is_valid()) {
        snprintf(buffer, size, "--");
        return;
    }
    datetime_to_fields(datetime_now() + offset, &t);
    snprintf(buffer, size, "%02u:%02u:%02u", t.hour, t.minute, t.second);
}

// A line of the info grid: the label small in the label colour, the value on its baseline
static void draw_info(int32_t x, int32_t y, int32_t value_dx, const char *label, const char *value)
{
    draw_text(x, y + font_roboto17.ascent - font_roboto14.ascent, label, &font_roboto14, FONT_ALIGN_LEFT,
              THEME_COLOUR_TEXT_LABEL);
    draw_text(x + value_dx, y, value, &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT);
}

// A column's values just after its widest label (Lat, Lon, UTC / Sats, Alt, Local in the language shown)
static int32_t value_dx(text_id_t a, text_id_t b, text_id_t c)
{
    int32_t widest = MAX(font_text_width(&font_roboto14, text(a)), font_text_width(&font_roboto14, text(b)));

    return MAX(widest, font_text_width(&font_roboto14, text(c))) + LABEL_GAP;
}

static void draw(void)
{
    char buffer[32];
    bars_status_t bar = {0};
    bool on = gps_is_on();
    bool position;
    int received;
    int32_t left_dx;
    int32_t right_dx;
    const int32_t left_x = WIDGET_SAFE;

    gps_read(&gps);
    received = satellites_received();

    bar.state = (gps.fix ? BARS_RECEIVING : BARS_IDLE);
    bar.item1 = "GPS";
    bar.item1_bold = true;
    bar.item2 = (!on ? text(TEXT_OFF) : (gps.fix ? (gps.fix_3d ? "3D" : "2D") : text(TEXT_UI_NO_FIX)));
    bars_draw_status(&bar);

    position = gps.fix && gps.has_position;
    draw_world_map(position, gps.latitude, gps.longitude);
    draw_bars();

    left_dx = value_dx(TEXT_UI_LATITUDE, TEXT_UI_LONGITUDE, TEXT_UTC);
    right_dx = value_dx(TEXT_UI_SATS, TEXT_ALTITUDE, TEXT_LOCAL);

    // the locator of the fix (1/10000 degree here, 1/100000 for position_locator())
    if (position) {
        position_locator(buffer, gps.latitude * 10, gps.longitude * 10);
    } else {
        snprintf(buffer, sizeof(buffer), "--");
    }
    draw_text(WIDGET_SAFE, GRID_LABEL_Y, text(TEXT_UI_GRID), &font_roboto12, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_LABEL);
    draw_text(WIDGET_SAFE, GRID_Y, buffer, &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT);

    // The info grid under a separator: the position, the satellites received of those in view, the height, UTC and
    // the local time
    separator_draw(WIDGET_SAFE, INFO_LINE_Y, FB_WIDTH - (2 * WIDGET_SAFE));
    format_position(buffer, sizeof(buffer), position, gps.latitude, 'N', 'S');
    draw_info(left_x, INFO_Y, left_dx, text(TEXT_UI_LATITUDE), buffer);

    snprintf(buffer, sizeof(buffer), "%d / %d", received, gps.gps_count + gps.beidou_count);
    draw_info(COL2_X, INFO_Y, right_dx, text(TEXT_UI_SATS), buffer);

    format_position(buffer, sizeof(buffer), position, gps.longitude, 'E', 'W');
    draw_info(left_x, INFO_Y + INFO_LINE, left_dx, text(TEXT_UI_LONGITUDE), buffer);

    if (gps.fix && gps.has_height) {
        snprintf(buffer, sizeof(buffer), "%d m", gps.height_m);
    } else {
        snprintf(buffer, sizeof(buffer), "--");
    }
    draw_info(COL2_X, INFO_Y + INFO_LINE, right_dx, text(TEXT_ALTITUDE), buffer);

    // UTC and the local time of the timezone setting
    format_time(buffer, sizeof(buffer), 0);
    draw_info(left_x, INFO_Y + (2 * INFO_LINE), left_dx, text(TEXT_UTC), buffer);
    format_time(buffer, sizeof(buffer), datetime_local_offset(datetime_now()));
    draw_info(COL2_X, INFO_Y + (2 * INFO_LINE), right_dx, text(TEXT_LOCAL), buffer);

    snprintf(buffer, sizeof(buffer), "GPS %s", text(on ? TEXT_ON : TEXT_OFF));
    bars_draw_keys(buffer, text(TEXT_UI_BACK));
}

const ui_screen_t gps_screen = {
    .enter = enter,
    .handle = handle,
    .draw = draw,
};
