/*
 * Copyright (C) 2026 Junqiang Shi, VA3BPF / BG8AM
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 *    disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following
 *    disclaimer in the documentation and/or other materials provided with the distribution.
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
 * Osborne: factory reset of user-managed state. The factory RF calibration, its backup, stock resources and firmware
 * are outside the erased ranges. A marker in the settings sector lets the next boot finish after a power cut.
 */

#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"
#include "flash.h"
#include "debug_log.h"
#include "radio.h"
#include "systime.h"
#include "hal.h"
#include "ui.h"
#include "text.h"
#include "factory_reset.h"

#define RESET_MARKER_ADDRESS 0x6180
#define RESET_MARKER_MAGIC   0x3152534Fu // "OSR1"
#define RESET_MARKER_VERSION 1u
#define RESET_SETTINGS_SECTOR 0x6000
#define RESET_STACK_WORDS    512
#define RESET_RADIO_STOP_MS  200
#define RESET_TX_WAIT_MS     2000
#define RESET_POLL_MS        10
#define RESET_ERASE_YIELD    1

#define RESET_CODEPLUG_LOW_END   0x06000u
#define RESET_CODEPLUG_HIGH_FROM 0x07000u
#define RESET_CODEPLUG_HIGH_TO   0x10000u
#define RESET_LEGACY_DMR_IDS_HEADER 0x50000u
#define RESET_CUSTOM_FROM        0x20000u
#define RESET_SMS_TO             0x40000u
#define RESET_CHANNELS_FROM      0x9B000u
#define RESET_CHANNELS_TO        0xAF000u

typedef struct {
    uint32_t magic;
    uint32_t inverse;
    uint32_t version;
    uint32_t inverse_version;
} reset_marker_t;

typedef struct {
    uint32_t from;
    uint32_t to;
} reset_range_t;

_Static_assert(sizeof(reset_marker_t) == 16, "reset marker size");

// User codeplug/settings, custom blocks, SMS and downloaded DMR-ID databases. Erase both DMR database headers so neither
// database is loaded after reset; their reference-data payloads and stock resources are not scrubbed. The factory
// calibration copy at 0x10000 and firmware/bootloader are outside the erased ranges.
static const reset_range_t USER_RANGES[] = {
    {0x00000, RESET_CODEPLUG_LOW_END},
    {RESET_CODEPLUG_HIGH_FROM, RESET_CODEPLUG_HIGH_TO},
    {RESET_CUSTOM_FROM, RESET_SMS_TO}, // OpenGD77 custom data and SMS inbox/outbox/presets
    {RESET_CHANNELS_FROM, RESET_CHANNELS_TO}, // channels 129..1024, contacts and RX groups
    {RESET_LEGACY_DMR_IDS_HEADER, RESET_LEGACY_DMR_IDS_HEADER + FLASH_SECTOR_SIZE}, // OpenGD77 DMR-ID header
    {FLASH_WINDOW_SIZE - FLASH_SECTOR_SIZE, FLASH_WINDOW_SIZE}, // Osborne DMR-ID database header
};

static StaticTask_t reset_tcb;
static StackType_t reset_stack[RESET_STACK_WORDS];
static TaskHandle_t reset_task;

static bool marker_valid(const reset_marker_t *marker)
{
    return (marker->magic == RESET_MARKER_MAGIC) && (marker->inverse == ~RESET_MARKER_MAGIC) &&
           (marker->version == RESET_MARKER_VERSION) && (marker->inverse_version == ~RESET_MARKER_VERSION);
}

static bool marker_write(void)
{
    const reset_marker_t marker = {
        .magic = RESET_MARKER_MAGIC,
        .inverse = ~RESET_MARKER_MAGIC,
        .version = RESET_MARKER_VERSION,
        .inverse_version = ~RESET_MARKER_VERSION,
    };

    return flash_write(RESET_MARKER_ADDRESS, (const uint8_t *)&marker, sizeof(marker));
}

static bool erase_range(uint32_t from, uint32_t to)
{
    if (((from % FLASH_SECTOR_SIZE) != 0) || ((to % FLASH_SECTOR_SIZE) != 0) ||
        (from >= to) || (to > FLASH_WINDOW_SIZE)) {
        return false;
    }
    for (uint32_t address = from; address < to; address += FLASH_SECTOR_SIZE) {
        if (!flash_erase_sector_raw(FLASH_WINDOW_BASE + address)) {
            return false;
        }
        if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
            vTaskDelay(RESET_ERASE_YIELD);
        }
    }
    return true;
}

static bool erase_user_data(void)
{
    for (uint32_t i = 0; i < (sizeof(USER_RANGES) / sizeof(USER_RANGES[0])); i++) {
        if (!erase_range(USER_RANGES[i].from, USER_RANGES[i].to)) {
            return false;
        }
    }
    // The marker is in the settings/PIN/options sector, which is erased last. No user state remains after this point.
    return flash_erase_sector_raw(FLASH_WINDOW_BASE + RESET_SETTINGS_SECTOR);
}

bool factory_reset_resume(void)
{
    reset_marker_t marker;

    if (!flash_read(RESET_MARKER_ADDRESS, (uint8_t *)&marker, sizeof(marker))) {
        return false;
    }
    if (!marker_valid(&marker)) {
        return true;
    }
    (void)debug_log_clear(); // diagnostic logs are best-effort; do not block resetting the user's radio data
    return erase_user_data();
}

static void reset_task_main(void *arg)
{
    (void)arg;
    radio_transmit(false);
    radio_set_scanning(false);
    radio_set_channel(NULL);
    vTaskDelay(pdMS_TO_TICKS(RESET_RADIO_STOP_MS));
    for (int i = 0; (i < RESET_TX_WAIT_MS / RESET_POLL_MS) && radio_is_transmitting(); i++) {
        vTaskDelay(pdMS_TO_TICKS(RESET_POLL_MS));
    }
    if (radio_is_transmitting()) {
        ui_notify(TEXT_FACTORY_RESET_FAILED, TEXT_FACTORY_RESET_RETRY, UI_NOTICE_ERROR, UI_NOTICE_MS_MAX);
        reset_task = NULL;
        vTaskDelete(NULL);
        return;
    }

    if (!marker_write()) {
        ui_notify(TEXT_FACTORY_RESET_FAILED, TEXT_FACTORY_RESET_RETRY, UI_NOTICE_ERROR, UI_NOTICE_MS_MAX);
        reset_task = NULL;
        vTaskDelete(NULL);
        return;
    }
    (void)debug_log_clear(); // the settings reset takes priority over diagnostic logs
    flash_hold(); // this task may still write; other tasks cannot add data during the reset
    if (!erase_user_data()) {
        systime_mark_restart();
        watchdog_reset(); // the marker remains, so the next boot resumes
    }
    systime_mark_restart();
    watchdog_reset();
}

bool factory_reset_start(void)
{
    if (reset_task) {
        return false;
    }
    reset_task = xTaskCreateStatic(reset_task_main, "factory-reset", RESET_STACK_WORDS, NULL,
                                   tskIDLE_PRIORITY + 1, reset_stack, &reset_tcb);
    return reset_task != NULL;
}
