/*
 * Copyright (C) 2026 Osborne contributors
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "ui.h"
#include "display.h"
#include "framebuffer.h"
#include "paint.h"
#include "flashlight_screen.h"

static void enter(void *arg)
{
    (void)arg;
    display_flashlight_set(true);
}

static void leave(void)
{
    display_flashlight_set(false);
}

static bool handle(const ui_event_t *ev)
{
    if ((ev->type == UI_EVENT_KEY_RELEASE) && (ev->key == UI_KEY_RED)) {
        ui_pop(); // Back/Home returns to the menu that opened the flashlight.
        return false;
    }
    return false;
}

static void draw(void)
{
    if (fb_window_rows(0, FB_HEIGHT)) {
        paint_fill(0, 0, FB_WIDTH, FB_HEIGHT, paint_rgb(0xFFFFFF), FB_ALPHA_OPAQUE);
    }
}

const ui_screen_t flashlight_screen = {
    .enter = enter,
    .leave = leave,
    .handle = handle,
    .draw = draw,
};
