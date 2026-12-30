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
 * OpenDMR, screen: saved GPS destinations ("Ir a casa") in Utilities. GPS turns on when the feature opens; points are
 * kept in custom data. The arrow is relative to GPS course while moving: this radio has no magnetic compass.
 */

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "custom_data.h"
#include "codeplug_text.h"
#include "draw.h"
#include "fonts.h"
#include "gps.h"
#include "gps_screen.h"
#include "home_memory.h"
#include "list_screen.h"
#include "message_box.h"
#include "settings.h"
#include "sound.h"
#include "text.h"
#include "text_entry.h"
#include "widgets.h"

#define HOME_MEMORY_MAX       8
#define HOME_MEMORY_NAME_SIZE 16
#define HOME_MEMORY_VERSION   1
#define HOME_REFRESH_MS       1000
#define HOME_ARRIVED_M        5
#define HOME_SCALE_MAX_KM     20000
#define HOME_HEADING_CKN      50 // 0.5 knots: below this, GPS course is too noisy to orient the arrow
#define HOME_PI               3.14159265358979323846
#define HOME_EARTH_M          6371000.0
#define HOME_METER_SEGMENTS   10

typedef struct {
    int32_t latitude;  // 1/10000 degree
    int32_t longitude; // 1/10000 degree
    char name[HOME_MEMORY_NAME_SIZE + 1];
} home_point_t;

typedef struct {
    uint8_t version;
    uint8_t count;
    uint16_t distance_scale_km; // 0 preserves the original Go Home meter scale; otherwise 100% is this distance
    home_point_t points[HOME_MEMORY_MAX];
} home_memory_data_t;

_Static_assert(sizeof(home_point_t) == 28, "home memory CPS record layout");
_Static_assert(sizeof(home_memory_data_t) == 228, "home memory CPS block layout");

static home_memory_data_t memory;
static bool memory_loaded;
static int point_selection;
static int action_point;
static int navigation_point;
static home_point_t pending_point;
static text_entry_t pending_name_entry;
static message_box_t delete_question;

static const ui_pick_list_t home_points;
static const ui_screen_t name_screen;
static const ui_screen_t actions_screen;
static const ui_screen_t navigation_screen;

static void load_memory(void)
{
    if (memory_loaded) {
        return;
    }
    memset(&memory, 0, sizeof(memory));
    memory.version = HOME_MEMORY_VERSION;
    if (custom_data_read(CUSTOM_DATA_TYPE_HOME_MEMORY, (uint8_t *)&memory, sizeof(memory)) &&
        (memory.version == HOME_MEMORY_VERSION) && (memory.count <= HOME_MEMORY_MAX)) {
        if (memory.distance_scale_km > HOME_SCALE_MAX_KM) {
            memory.distance_scale_km = 0;
        }
        for (int i = 0; i < memory.count; i++) {
            memory.points[i].name[HOME_MEMORY_NAME_SIZE] = '\0';
        }
    } else {
        memset(&memory, 0, sizeof(memory));
        memory.version = HOME_MEMORY_VERSION;
    }
    memory_loaded = true;
}

static bool save_memory(void)
{
    memory.version = HOME_MEMORY_VERSION;
    return custom_data_write(CUSTOM_DATA_TYPE_HOME_MEMORY, (const uint8_t *)&memory, sizeof(memory));
}

static void enable_gps_if_needed(void)
{
    if (settings.gps < GPS_MODE_ON) {
        settings.gps = GPS_MODE_ON;
        settings_changed();
        settings_save_if_changed();
        gps_set_enabled(true);
    }
}

void home_memory_open(void)
{
    load_memory();
    point_selection = 0;
    enable_gps_if_needed();
    ui_push(&pick_list_screen, (void *)&home_points);
}

static void format_coordinate(int32_t value, char positive, char negative, char *out, size_t size)
{
    uint32_t magnitude = (uint32_t)((value < 0) ? -(int64_t)value : value);

    snprintf(out, size, "%lu.%04lu%c", (unsigned long)(magnitude / 10000),
             (unsigned long)(magnitude % 10000), ((value < 0) ? negative : positive));
}

static void format_coordinates(int32_t latitude, int32_t longitude, char *out, size_t size)
{
    char lat[20];
    char lon[20];

    format_coordinate(latitude, 'N', 'S', lat, sizeof(lat));
    format_coordinate(longitude, 'E', 'W', lon, sizeof(lon));
    snprintf(out, size, "%s %s", lat, lon);
}

static void display_point_name(const home_point_t *point, char *out, size_t size)
{
    codeplug_text_name(point->name, HOME_MEMORY_NAME_SIZE, out, size);
}

static int point_count(void)
{
    load_memory();
    return memory.count + 2; // saved points, Memorize, Exit
}

static int point_current(void)
{
    return point_selection;
}

static void point_name(int index, char *out, size_t size)
{
    load_memory();
    if ((index >= 0) && (index < memory.count)) {
        char name[48];

        display_point_name(&memory.points[index], name, sizeof(name));
        snprintf(out, size, "%d. %s", index + 1, name);
    } else if (index == memory.count) {
        snprintf(out, size, "%s", text(TEXT_HOME_MEMORIZE));
    } else {
        snprintf(out, size, "%s", text(TEXT_HOME_EXIT));
    }
}

static void point_value(int index, char *out, size_t size)
{
    load_memory();
    if ((index >= 0) && (index < memory.count)) {
        format_coordinates(memory.points[index].latitude, memory.points[index].longitude, out, size);
    } else {
        out[0] = '\0';
    }
}

static bool gps_current_position(gps_data_t *data)
{
    gps_read(data);
    return data->fix && data->has_position;
}

static void begin_memorize(void)
{
    gps_data_t current;

    load_memory();
    if (memory.count >= HOME_MEMORY_MAX) {
        ui_notify(TEXT_GO_HOME, TEXT_HOME_MEMORY_FULL, UI_NOTICE_ERROR, 2500);
        return;
    }
    if (!gps_current_position(&current)) {
        ui_notify(TEXT_GO_HOME, TEXT_HOME_GPS_WAIT, UI_NOTICE_INFO, 2500);
        return;
    }

    memset(&pending_point, 0, sizeof(pending_point));
    pending_point.latitude = current.latitude;
    pending_point.longitude = current.longitude;
    text_entry_start(&pending_name_entry, pending_point.name, HOME_MEMORY_NAME_SIZE, false);
    ui_push(&name_screen, NULL);
}

static void point_pick(int index)
{
    if ((index >= 0) && (index < memory.count)) {
        point_selection = index;
        ui_push(&actions_screen, (void *)(uintptr_t)(index + 1));
    } else if (index == memory.count) {
        begin_memorize();
    } else if (index == (memory.count + 1)) {
        ui_pop();
    }
}

static const ui_pick_list_t home_points = {
    .title = TEXT_GO_HOME,
    .icon = ICONS_LOCATION,
    .count = point_count,
    .current = point_current,
    .name = point_name,
    .value = point_value,
    .pick = point_pick,
    .action = TEXT_UI_SELECT,
};

static bool name_handle(const ui_event_t *ev)
{
    if (text_entry_handle(&pending_name_entry, ev)) {
        return true;
    }
    if ((ev->type == UI_EVENT_KEY_PRESS) && (ev->key == UI_KEY_GREEN)) {
        home_memory_data_t previous;

        text_entry_commit(&pending_name_entry);
        if (pending_point.name[0] == '\0') {
            ui_key_beep(SOUND_ERROR);
            ui_notify(TEXT_GO_HOME, TEXT_HOME_NAME_REQUIRED, UI_NOTICE_INFO, 2000);
            return true;
        }
        load_memory();
        if (memory.count >= HOME_MEMORY_MAX) {
            ui_notify(TEXT_GO_HOME, TEXT_HOME_MEMORY_FULL, UI_NOTICE_ERROR, 2500);
            return true;
        }
        previous = memory;
        memcpy(&memory.points[memory.count], &pending_point, sizeof(pending_point));
        memory.count++;
        int saved = memory.count - 1;
        if (!save_memory()) {
            memory = previous;
            ui_notify(TEXT_GO_HOME, TEXT_ERROR, UI_NOTICE_ERROR, 2500);
            return true;
        }
        point_selection = saved;
        ui_pop();
        ui_notify(TEXT_GO_HOME, TEXT_HOME_SAVED, UI_NOTICE_OK, 1800);
        return false;
    }
    if ((ev->type == UI_EVENT_KEY_RELEASE) && (ev->key == UI_KEY_RED) && !ev->long_press) {
        ui_pop();
        return false;
    }
    if ((ev->type == UI_EVENT_KEY_LONG) && (ev->key == UI_KEY_RED)) {
        ui_home();
        return true;
    }
    return false;
}

static void name_draw(void)
{
    char coordinates[48];
    list_view_row_t name = {.icon = ICONS_CONTACT,
                            .name = text(TEXT_NAME),
                            .value = pending_point.name,
                            .selected = true,
                            .cursor = text_entry_cursor(&pending_name_entry, 0)};
    list_view_row_t position = {.icon = ICONS_LOCATION,
                                .name = text(TEXT_HOME_COORDINATES),
                                .value = coordinates};

    format_coordinates(pending_point.latitude, pending_point.longitude, coordinates, sizeof(coordinates));
    bars_draw_title(text(TEXT_HOME_MEMORIZE), NULL);
    list_view_draw_row(0, &name);
    list_view_draw_row(1, &position);
    bars_draw_keys(text(TEXT_UI_OK), text(TEXT_UI_BACK));
}

static const ui_screen_t name_screen = {
    .handle = name_handle,
    .draw = name_draw,
};

static const text_id_t action_labels[] = {TEXT_HOME_GO, TEXT_UI_DELETE, TEXT_HOME_EXIT};

static void action_enter(void *arg)
{
    if (arg) {
        action_point = (int)(uintptr_t)arg - 1;
    }
    *ui_state() = 0;
}

static void delete_answered(bool yes)
{
    if (!yes || (action_point < 0) || (action_point >= memory.count)) {
        return;
    }
    home_memory_data_t previous = memory;

    for (int i = action_point; i + 1 < memory.count; i++) {
        memory.points[i] = memory.points[i + 1];
    }
    memory.count--;
    memset(&memory.points[memory.count], 0, sizeof(memory.points[memory.count]));
    if (!save_memory()) {
        memory = previous;
        ui_notify(TEXT_GO_HOME, TEXT_ERROR, UI_NOTICE_ERROR, 2500);
        return;
    }
    point_selection = (action_point < memory.count) ? action_point : memory.count;
    ui_pop(); // the actions page: return to the saved points list
    ui_notify(TEXT_GO_HOME, TEXT_HOME_DELETED, UI_NOTICE_OK, 1800);
}

static void ask_delete(void)
{
    static char delete_title[48];

    display_point_name(&memory.points[action_point], delete_title, sizeof(delete_title));
    delete_question = (message_box_t){.title = delete_title,
                                      .line1 = text(TEXT_HOME_DELETE_QM),
                                      .buttons = MESSAGE_BOX_YES_NO,
                                      .answered = delete_answered};
    ui_push(&message_box_screen, &delete_question);
}

static bool actions_handle(const ui_event_t *ev)
{
    int32_t *selected = ui_state();

    if (((ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_REPEAT)) &&
        ((ev->key == UI_KEY_UP) || (ev->key == UI_KEY_DOWN))) {
        *selected = (*selected + ((ev->key == UI_KEY_DOWN) ? 1 : 2)) % 3;
        return true;
    }
    if ((ev->type == UI_EVENT_KEY_PRESS) && (ev->key == UI_KEY_GREEN) &&
        (action_point >= 0) && (action_point < memory.count)) {
        switch (*selected) {
            case 0:
                ui_push(&navigation_screen, (void *)(uintptr_t)(action_point + 1));
                break;
            case 1:
                ask_delete();
                break;
            default:
                ui_pop();
                break;
        }
        return false;
    }
    list_handle_back(ev);
    return false;
}

static void actions_draw(void)
{
    int32_t selected = *ui_state();
    char name[48];

    if ((action_point >= 0) && (action_point < memory.count)) {
        display_point_name(&memory.points[action_point], name, sizeof(name));
    } else {
        snprintf(name, sizeof(name), "%s", text(TEXT_GO_HOME));
    }
    bars_draw_title(name, NULL);
    for (int row = 0; row < 3; row++) {
        list_view_row_t data = {.icon = ICONS_COUNT,
                                .name = text(action_labels[row]),
                                .selected = (row == selected)};
        list_view_draw_row(row, &data);
    }
    bars_draw_keys(text(TEXT_UI_SELECT), text(TEXT_UI_BACK));
}

static const ui_screen_t actions_screen = {
    .enter = action_enter,
    .handle = actions_handle,
    .draw = actions_draw,
};

static double distance_and_bearing(int32_t from_lat, int32_t from_lon, int32_t to_lat, int32_t to_lon,
                                   double *bearing)
{
    double lat1 = ((double)from_lat / 10000.0) * (HOME_PI / 180.0);
    double lat2 = ((double)to_lat / 10000.0) * (HOME_PI / 180.0);
    double dlat = lat2 - lat1;
    double dlon = ((double)(to_lon - from_lon) / 10000.0) * (HOME_PI / 180.0);
    double sin_lat = sin(dlat / 2.0);
    double sin_lon = sin(dlon / 2.0);
    double a = (sin_lat * sin_lat) + (cos(lat1) * cos(lat2) * sin_lon * sin_lon);
    double y;
    double x;

    if (a > 1.0) {
        a = 1.0;
    }
    y = sin(dlon) * cos(lat2);
    x = (cos(lat1) * sin(lat2)) - (sin(lat1) * cos(lat2) * cos(dlon));
    *bearing = atan2(y, x) * (180.0 / HOME_PI);
    if (*bearing < 0.0) {
        *bearing += 360.0;
    }
    return HOME_EARTH_M * 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
}

static uint8_t distance_percent(uint32_t distance)
{
    if (memory.distance_scale_km == 0) {
        // A zero value is the reserved-field value used by existing radios and keeps their original display.
        if (distance <= HOME_ARRIVED_M) return 100;
        if (distance <= 20) return 90;
        if (distance <= 100) return 80;
        if (distance <= 500) return 70;
        if (distance <= 1000) return 60;
        if (distance <= 2000) return 50;
        if (distance <= 5000) return 40;
        if (distance <= 10000) return 30;
        if (distance <= 20000) return 20;
        if (distance <= 50000) return 10;
        return 0;
    }
    const uint64_t range_m = (uint64_t)memory.distance_scale_km * 1000U;
    if ((uint64_t)distance >= range_m) return 100;
    return (uint8_t)(((uint64_t)distance * 100U + (range_m / 2U)) / range_m);
}

static void draw_person_icon(int32_t x, int32_t y)
{
    theme_colour_t colour = THEME_COLOUR_ACCENT;

    // A simple profile bust (head over shoulders), like the standard user silhouette icon.
    draw_fill_circle(x, y - 7, 3 * 4, colour);
    draw_fill_circle(x, y + 7, 9 * 4, colour);
    draw_fill_rect(x - 9, y + 7, 18, 6, colour);
}

static void draw_house_icon(int32_t x, int32_t y)
{
    theme_colour_t colour = THEME_COLOUR_RX;

    draw_line(x - 11, y - 2, x, y - 12, colour, true);
    draw_line(x, y - 12, x + 11, y - 2, colour, true);
    draw_line(x - 8, y - 3, x - 8, y + 10, colour, true);
    draw_line(x + 8, y - 3, x + 8, y + 10, colour, true);
    draw_line(x - 8, y + 10, x + 8, y + 10, colour, true);
    draw_line(x - 2, y + 10, x - 2, y + 2, colour, true);
    draw_line(x + 2, y + 10, x + 2, y + 2, colour, true);
    draw_line(x - 2, y + 2, x + 2, y + 2, colour, true);
}

static void draw_proximity_meter(uint8_t percent)
{
    const int32_t width = 10;
    const int32_t height = 12;
    const int32_t gap = 3;
    const int32_t total = (HOME_METER_SEGMENTS * width) + ((HOME_METER_SEGMENTS - 1) * gap);
    const int32_t left = (FB_WIDTH - total) / 2;
    const int32_t y = 206;
    uint8_t lit = percent / 10;

    for (int i = 0; i < HOME_METER_SEGMENTS; i++) {
        theme_colour_t colour = (i < lit) ? theme_battery_colour(percent) : THEME_COLOUR_OFF;
        draw_fill_rect(left + (i * (width + gap)), y, width, height, colour);
    }
    char value[8];
    snprintf(value, sizeof(value), "%u%%", percent);
    draw_text(FB_WIDTH / 2, y + height + 4, value, &font_roboto14, FONT_ALIGN_CENTER, THEME_COLOUR_TEXT_LABEL);
}

static void navigation_enter(void *arg)
{
    if (arg) {
        navigation_point = (int)(uintptr_t)arg - 1;
    }
    ui_timer_start(HOME_REFRESH_MS);
}

static bool navigation_handle(const ui_event_t *ev)
{
    if (ev->type == UI_EVENT_TIMER) {
        ui_timer_start(HOME_REFRESH_MS);
        return true;
    }
    if ((ev->type == UI_EVENT_KEY_PRESS) && (ev->key == UI_KEY_GREEN)) {
        ui_pop(); // navigation -> actions -> saved points -> Utilities
        ui_pop();
        ui_pop();
        return false;
    }
    if ((ev->type == UI_EVENT_KEY_RELEASE) && (ev->key == UI_KEY_RED) && !ev->long_press) {
        ui_pop(); // back to Go / Delete / Exit
        return false;
    }
    if ((ev->type == UI_EVENT_KEY_LONG) && (ev->key == UI_KEY_RED)) {
        ui_home();
        return true;
    }
    return false;
}

static void navigation_draw(void)
{
    gps_data_t current;
    bars_status_t status = {0};
    char buffer[48];
    double bearing = 0.0;
    double distance = 0.0;
    bool have_position;
    bool have_heading;
    uint32_t metres;
    uint8_t percent;
    const home_point_t *point;
    char point_name[48];
    const int32_t cx = FB_WIDTH / 2;
    const int32_t cy = 133;
    const int32_t radius = 42;

    if ((navigation_point < 0) || (navigation_point >= memory.count)) {
        bars_draw_title(text(TEXT_GO_HOME), NULL);
        list_view_draw_text(text(TEXT_ERROR), NULL, THEME_COLOUR_TEXT_LABEL);
        bars_draw_keys(text(TEXT_HOME_EXIT), text(TEXT_UI_BACK));
        return;
    }
    point = &memory.points[navigation_point];
    display_point_name(point, point_name, sizeof(point_name));
    gps_read(&current);
    have_position = current.fix && current.has_position;
    status.state = current.fix ? BARS_RECEIVING : BARS_IDLE;
    status.item1 = "GPS";
    status.item1_bold = true;
    status.item2 = current.fix ? (current.fix_3d ? "3D" : "2D") : text(TEXT_UI_NO_FIX);
    bars_draw_status(&status);
    bars_draw_title(point_name, NULL);

    if (!have_position) {
        draw_text(FB_WIDTH / 2, 130, text(TEXT_HOME_GPS_WAIT), &font_roboto17, FONT_ALIGN_CENTER,
                  THEME_COLOUR_TEXT_LABEL);
        bars_draw_keys(text(TEXT_HOME_EXIT), text(TEXT_UI_BACK));
        return;
    }

    distance = distance_and_bearing(current.latitude, current.longitude, point->latitude, point->longitude, &bearing);
    metres = (uint32_t)(distance + 0.5);
    percent = distance_percent(metres);
    have_heading = current.has_speed && (current.speed_ckn >= HOME_HEADING_CKN);
    gps_screen_draw_sky(cx, cy, radius, true);

    if (metres <= HOME_ARRIVED_M) {
        draw_text(FB_WIDTH / 2, 181, text(TEXT_HOME_ARRIVED), &font_roboto17_bold, FONT_ALIGN_CENTER,
                  THEME_COLOUR_RX);
    } else if (have_heading) {
        double relative = bearing - ((double)current.course_cdeg / 100.0);
        double radians;
        int32_t tip_x;
        int32_t tip_y;

        while (relative < 0.0) relative += 360.0;
        while (relative >= 360.0) relative -= 360.0;
        radians = relative * (HOME_PI / 180.0);
        tip_x = cx + (int32_t)(sin(radians) * (radius - 8));
        tip_y = cy - (int32_t)(cos(radians) * (radius - 8));
        draw_line(cx, cy, tip_x, tip_y, THEME_COLOUR_ACCENT, true);
        for (int arm = -1; arm <= 1; arm += 2) {
            double back = radians + HOME_PI + (arm * 0.55);
            int32_t x = tip_x + (int32_t)(sin(back) * 11.0);
            int32_t y = tip_y - (int32_t)(cos(back) * 11.0);
            draw_line(tip_x, tip_y, x, y, THEME_COLOUR_ACCENT, true);
        }
        draw_fill_circle(cx, cy, 2 * 4, THEME_COLOUR_TX);
    } else {
        draw_text(FB_WIDTH / 2, 181, text(TEXT_HOME_MOVE_TO_ORIENT), &font_roboto14, FONT_ALIGN_CENTER,
                  THEME_COLOUR_TEXT_LABEL);
    }

    draw_person_icon(25, 211);
    draw_proximity_meter(percent);
    draw_house_icon(FB_WIDTH - 25, 211);
    snprintf(buffer, sizeof(buffer), text(TEXT_HOME_DISTANCE_TO), point->name, (unsigned long)metres);
    if (font_text_width(&font_roboto14, buffer) > (FB_WIDTH - (2 * WIDGET_SAFE))) {
        draw_text_fitted(WIDGET_SAFE, 240, buffer, &font_roboto12, FB_WIDTH - (2 * WIDGET_SAFE),
                         THEME_COLOUR_TEXT);
    } else {
        draw_text(FB_WIDTH / 2, 240, buffer, &font_roboto14, FONT_ALIGN_CENTER, THEME_COLOUR_TEXT);
    }
    snprintf(buffer, sizeof(buffer), "%s: %03lu°", text(TEXT_HOME_BEARING), (unsigned long)(bearing + 0.5));
    draw_text(FB_WIDTH / 2, 261, buffer, &font_roboto14, FONT_ALIGN_CENTER, THEME_COLOUR_TEXT_LABEL);
    bars_draw_keys(text(TEXT_HOME_EXIT), text(TEXT_UI_BACK));
}

static const ui_screen_t navigation_screen = {
    .enter = navigation_enter,
    .handle = navigation_handle,
    .draw = navigation_draw,
};
