/*
 * Private-development bridge from Osborne's HR_C7000 wide tap to the pinned M17Forge TETRA receive core.
 * See src/third_party/m17forge/README.md before sharing this combined firmware or source tree.
 */
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"
#include "afrx.h"
#include "codeplug.h"
#include "custom_data.h"
#include "dmr_compat.h"
#include "p25_phy.h"
#include "radio.h"
#include "settings.h"
#include "systime.h"
#include "vocoder.h"
#include "voice_play.h"
#include "m17forge_tetra_radio.h"
#include "m17forge_tetra_raw.h"
#include "trx.h"

// Distinct from Osborne's experimental services/tetra_rx.c API.
#define tetra_rx_start m17forge_tetra_rx_start
#include "../third_party/m17forge/tetra/tetra_rx.h"
#include "../third_party/m17forge/tetra/tetra_mem.h"
#undef tetra_rx_start

#define TETRA_SAMPLE_RATE_HZ 32000u
#define TETRA_COUNTS_PER_KHZ 1200u // calibrated scale after the DM-32UV wide-tap equalizer below
#define TETRA_WIDE_EQ_TAPS   16u
#define TETRA_PCM_FRAMES     16u
#define TETRA_PLAY_START     2u
#define TETRA_PLAY_START_MS  50u
#define TETRA_OVERLAY_BSS    __attribute__((section(".aprs_bss"))) // shared receiver overlay (ckcpu.ld)
#define TETRA_MEMORY_VERSION 1u
#define TETRA_MEMORY_STORE_BYTES (1u + (TETRA_MEMS * TETRA_MEM_REC))
#define TETRA_CHANNEL_GROUPS_MAX (CODEPLUG_RX_GROUP_CONTACTS + 1u) // selected contact plus its RX group list

// Measured inverse for the DM-32UV HR_C7000 wide tap, Q14, newest sample first. It also inverts the discriminator;
// the resulting scale is 1200 counts/kHz, which is the value used by tetra_tap_open().
static const int16_t tetra_wide_eq_q14[TETRA_WIDE_EQ_TAPS] = {
    691, -2510, 4512, -4832, 2921, 3821, -13069, 17,
    3362, -3634, 3119, -1440, 297, 285, -305, 128,
};

static tetra_rx_t receiver TETRA_OVERLAY_BSS;
static int16_t pcm[TETRA_PCM_FRAMES][TETRA_PCM_SAMPLES] TETRA_OVERLAY_BSS;
static volatile uint32_t play_underruns;
static volatile uint32_t play_writes;
static volatile uint32_t halves_seen;
static volatile uint32_t halves_missed;
static volatile uint32_t busy_us_max;
static volatile uint32_t busy_us_sum;
static uint32_t start_frequency_hz;
static bool start_direct;
static volatile bool receiver_ready;
static bool playback_prepared;
static uint32_t last_tick_ms TETRA_OVERLAY_BSS;
static uint32_t missed_halves_seen TETRA_OVERLAY_BSS;
static m17forge_tetra_view_t cached_view TETRA_OVERLAY_BSS;
static tetra_mem_t memories[TETRA_MEMS] TETRA_OVERLAY_BSS;
static tetra_mem_t active_memory TETRA_OVERLAY_BSS;
static uint8_t memory_store[TETRA_MEMORY_STORE_BYTES] TETRA_OVERLAY_BSS;
static uint32_t channel_groups[TETRA_CHANNEL_GROUPS_MAX] TETRA_OVERLAY_BSS;
static uint8_t channel_groups_n TETRA_OVERLAY_BSS;
static uint32_t channel_selected_group TETRA_OVERLAY_BSS;
static uint8_t filter_mode_applied = UINT8_MAX;
static uint8_t private_mode_applied = UINT8_MAX;
static int8_t active_memory_slot = -1;
static bool memory_dirty;
static volatile bool tetra_voice_on;
static volatile bool tetra_voice_override; // manual voice choice survives zone/channel changes until reboot
static volatile m17forge_tetra_mode_override_t tetra_mode_override;
static bool receiver_voice_bound;   // receiver-task-owned: the core currently has an audio callback
static bool voice_tables_checked;
static bool voice_tables_present;

static const voice_play_cfg_t play_cfg = {
    .frames = &pcm[0][0],
    .count = TETRA_PCM_FRAMES,
    .frame_samples = TETRA_PCM_SAMPLES,
    .start = TETRA_PLAY_START,
    .start_ms = TETRA_PLAY_START_MS,
    .underruns = &play_underruns,
    .writes = &play_writes,
    .agc = true,
};

static uint32_t now_ms(void)
{
    return systime_get_us() / 1000u;
}

static bool voice_tables_available(void)
{
    if (!voice_tables_checked) {
        voice_tables_present = tetra_tables_ok(tetra_tables_room());
        voice_tables_checked = true;
    }
    return voice_tables_present;
}

void m17forge_tetra_radio_set_voice(bool on)
{
    tetra_voice_on = on;
    tetra_voice_override = true;
}

void m17forge_tetra_radio_set_voice_default(bool on)
{
    if (!tetra_voice_override) {
        tetra_voice_on = on;
    }
}

void m17forge_tetra_radio_clear_voice_override(void)
{
    tetra_voice_override = false;
}

bool m17forge_tetra_radio_voice(void)
{
    return tetra_voice_on;
}

void m17forge_tetra_radio_set_mode_override(m17forge_tetra_mode_override_t mode)
{
    tetra_mode_override = (mode <= M17FORGE_TETRA_MODE_TMO) ? mode : M17FORGE_TETRA_MODE_NONE;
}

m17forge_tetra_mode_override_t m17forge_tetra_radio_mode_override(void)
{
    return tetra_mode_override;
}

bool m17forge_tetra_radio_voice_tables_available(void)
{
    return voice_tables_available();
}

static bool memory_decode_slot(uint8_t slot, tetra_mem_t *memory)
{
    const uint8_t *record = &memory_store[1u + ((uint32_t)slot * TETRA_MEM_REC)];

    return tetra_mem_decode(record, TETRA_MEM_REC, memory);
}

static void memory_load(uint32_t frequency_hz, bool direct)
{
    memset(memories, 0, sizeof(memories));
    memset(memory_store, 0xFF, sizeof(memory_store));
    memory_store[0] = TETRA_MEMORY_VERSION;
    if (!custom_data_read(CUSTOM_DATA_TYPE_TETRA_MEM, memory_store, sizeof(memory_store)) ||
        (memory_store[0] != TETRA_MEMORY_VERSION)) {
        memset(memory_store, 0xFF, sizeof(memory_store));
        memory_store[0] = TETRA_MEMORY_VERSION;
    }

    active_memory_slot = -1;
    memset(&active_memory, 0, sizeof(active_memory));
    active_memory.hz = frequency_hz;
    active_memory.direct = direct;
    for (uint8_t i = 0; i < TETRA_MEMS; i++) {
        tetra_mem_t saved;
        if (!memory_decode_slot(i, &saved)) {
            if (active_memory_slot < 0) {
                active_memory_slot = (int8_t)i;
            }
            continue;
        }
        memories[i] = saved;
        if ((saved.hz == frequency_hz) && (saved.direct == direct)) {
            active_memory = saved;
            active_memory_slot = (int8_t)i;
            break;
        }
    }
    memory_dirty = false;

    memset(channel_groups, 0, sizeof(channel_groups));
    channel_groups_n = 0;
    channel_selected_group = 0;
    codeplug_channel_t channel;
    if (radio_get_channel(&channel) && (channel.mode == CODEPLUG_MODE_TETRA)) {
        codeplug_contact_t selected;
        if (channel.contact && codeplug_get_contact(channel.contact, &selected) &&
            (selected.call_type == CODEPLUG_CALL_GROUP)) {
            channel_selected_group = selected.id;
        }
        codeplug_rx_group_t rx_group;
        if (channel.rx_group_list && codeplug_get_rx_group(channel.rx_group_list, &rx_group)) {
            for (int i = 0; (i < rx_group.contact_count) && (channel_groups_n < TETRA_CHANNEL_GROUPS_MAX); i++) {
                codeplug_contact_t contact;
                if (!codeplug_get_contact(rx_group.contacts[i], &contact) ||
                    (contact.call_type != CODEPLUG_CALL_GROUP) || (contact.id == 0)) {
                    continue;
                }
                bool duplicate = (contact.id == channel_selected_group);
                for (uint8_t j = 0; !duplicate && (j < channel_groups_n); j++) {
                    duplicate = (channel_groups[j] == contact.id);
                }
                if (!duplicate) {
                    channel_groups[channel_groups_n++] = contact.id;
                }
            }
        }
    }
}

bool m17forge_tetra_radio_save_memory(void)
{
    if (!memory_dirty) {
        return true;
    }
    if (active_memory_slot < 0) {
        return false; // the 16 TETRA memories are full
    }
    tetra_mem_encode(&active_memory, &memory_store[1u + ((uint32_t)active_memory_slot * TETRA_MEM_REC)]);
    if (!custom_data_write(CUSTOM_DATA_TYPE_TETRA_MEM, memory_store, sizeof(memory_store))) {
        return false;
    }
    memories[(uint8_t)active_memory_slot] = active_memory;
    memory_dirty = false;
    return true;
}

static void apply_memory(void)
{
    for (uint8_t i = 0; i < active_memory.n; i++) {
        tetra_rx_remember(&receiver, active_memory.group[i], false);
        (void)tetra_rx_mark(&receiver, active_memory.group[i], true);
    }
    bool dmr_group_filter = (settings.dmr_destination_filter == DMR_DESTINATION_FILTER_TG) ||
                            (settings.dmr_destination_filter == DMR_DESTINATION_FILTER_RXG);
    if (dmr_group_filter) {
        // Match OpenDMR's DMR filt: TG is the selected channel contact; TGL adds that channel's RX group list.
        // No selected group means every call, as it does for the DMR filter itself.
        tetra_rx_filter(&receiver, false);
        if (channel_selected_group) {
            uint32_t groups[TETRA_CHANNEL_GROUPS_MAX];
            uint8_t count = 0;
            groups[count++] = channel_selected_group;
            if (settings.dmr_destination_filter == DMR_DESTINATION_FILTER_RXG) {
                for (uint8_t i = 0; (i < channel_groups_n) && (count < TETRA_CHANNEL_GROUPS_MAX); i++) {
                    groups[count++] = channel_groups[i];
                }
            }
            tetra_follow_groups(&receiver.follow, groups, count);
            receiver.filter = true;
        } else {
            tetra_follow_groups(&receiver.follow, NULL, 0);
            receiver.filter = false;
        }
    } else {
        tetra_rx_filter(&receiver, active_memory.filter);
        active_memory.filter = receiver.filter;
    }
    tetra_rx_private(&receiver, active_memory.private_calls || (settings.private_calls != ALLOW_PRIVATE_CALLS_OFF));
    filter_mode_applied = settings.dmr_destination_filter;
    private_mode_applied = settings.private_calls;
}

// M17Forge's trunk follower asks the radio task to retune; the receiver task never touches the RF driver directly.
static void tune_frequency(void *context, uint32_t frequency_hz)
{
    (void)context;
    (void)radio_tetra_follow_frequency(frequency_hz);
}

static void decoded_pcm(void *context, const int16_t samples[TETRA_PCM_SAMPLES])
{
    (void)context;
    int16_t *frame = voice_play_frame();
    if (!frame) {
        return;
    }
    if (!playback_prepared) {
        voice_play_prepare();
        playback_prepared = true;
    }
    memcpy(frame, samples, TETRA_PCM_SAMPLES * sizeof(*samples));
    voice_play_put();
}

static void cache_view(void)
{
    m17forge_tetra_view_t next = {0};

    if (receiver_ready) {
        tetra_view_t core;
        tetra_rx_view(&receiver, &core);
        next.direct = core.direct;
        next.cell = core.cell;
        next.sysinfo = core.sysinfo;
        next.network = core.network;
        next.playing = core.playing;
        next.encrypted = core.enc;
        next.voice = core.voice;
        next.quality = core.quality;
        next.calls = core.calls;
        next.cc = core.cc;
        next.mcc = core.mcc;
        next.mnc = core.mnc;
        next.la = core.la;
        next.network_code = ((uint32_t)core.mcc << 20) | ((uint32_t)core.mnc << 6) | core.cc;
        next.frequency_hz = core.hz;
        next.main_frequency_hz = core.main_hz;
        next.ssi = core.ssi;
        next.party = core.party;
        next.rssi_dbm = core.rssi_dbm;
        next.offset_hz = core.off_hz;
    }
    taskENTER_CRITICAL();
    cached_view = next;
    taskEXIT_CRITICAL();
}

// Apply UI changes in the receiver task, not from the UI task. Signalling keeps running with voice muted.
static void apply_voice_setting(void)
{
    if (!receiver_ready) {
        return;
    }
    if (tetra_voice_on) {
        if (!receiver_voice_bound && voice_tables_available()) {
            receiver_voice_bound = tetra_rx_voice(&receiver, tetra_tables_room(), decoded_pcm, NULL);
        }
        return;
    }
    if (receiver_voice_bound) {
        receiver.on_pcm = NULL;
        receiver.pcm_ctx = NULL;
        receiver_voice_bound = false;
        if (playback_prepared) {
            voice_play_end();
        }
        playback_prepared = false;
    }
}

static void receive_init(void)
{
    taskENTER_CRITICAL();
    receiver_ready = false;
    taskEXIT_CRITICAL();
    playback_prepared = false;
    receiver_voice_bound = false;
    memset(&receiver, 0, sizeof(receiver));
    bool ready = tetra_rx_open(&receiver, TETRA_SAMPLE_RATE_HZ, TETRA_COUNTS_PER_KHZ, tetra_wide_eq_q14,
                               (uint8_t)TETRA_WIDE_EQ_TAPS, tune_frequency, NULL);
    if (ready && trx_tetra_raw_supported()) {
        // FD6818 set-up B's discriminator folds TETRA's largest phase steps; its measured raw mixer branch is required.
        ready = tetra_rx_raw(&receiver, &osborne_tetra_raw);
    }
    if (ready) {
        if (start_direct) {
            ready = tetra_rx_start_direct(&receiver, start_frequency_hz, now_ms());
        } else {
            m17forge_tetra_rx_start(&receiver, start_frequency_hz, now_ms());
        }
    }
    if (ready) {
        if (tetra_voice_on && voice_tables_available()) {
            receiver_voice_bound = tetra_rx_voice(&receiver, tetra_tables_room(), decoded_pcm, NULL);
        }
        apply_memory();
    }
    taskENTER_CRITICAL();
    receiver_ready = ready;
    taskEXIT_CRITICAL();
    last_tick_ms = now_ms();
    missed_halves_seen = halves_missed;
    cache_view();
}

static void receive_samples(int16_t *samples, int count)
{
    if (!receiver_ready || !samples || (count <= 0)) {
        return;
    }
    apply_voice_setting();
    if ((filter_mode_applied != settings.dmr_destination_filter) ||
        (private_mode_applied != settings.private_calls)) {
        apply_memory();
    }
    uint32_t missed_now = halves_missed;
    if (missed_now != missed_halves_seen) {
        if (playback_prepared) {
            voice_play_end();
        }
        playback_prepared = false;
        missed_halves_seen = missed_now;
        uint32_t tuned_frequency = radio_rx_frequency();
        if (tuned_frequency) {
            start_frequency_hz = tuned_frequency;
        }
        receive_init(); // the tap lost samples: reacquire symbol and burst timing instead of decoding through the gap
        if (!receiver_ready) {
            return;
        }
    }
    tetra_rx_samples(&receiver, samples, (uint16_t)count);
    uint32_t now = now_ms();
    if ((uint32_t)(now - last_tick_ms) >= 25u) { // the core's trunk follower expects a 20–50 ms service tick
        tetra_rx_tick(&receiver, now, (int16_t)radio_signal_dbm());
        last_tick_ms = now;
    }
    cache_view();
    if (playback_prepared) {
        if (!cached_view.playing) {
            voice_play_end();
            playback_prepared = false;
        }
    }
}

static const afrx_ops_t receiver_ops = {
    .bw = AFREC_BW_TETRA,
    .overlay = OVERLAY_APRS,
    .rx_init = receive_init,
    .samples = receive_samples,
    .wide_tap = true,
    .play = &play_cfg,
    .stats = {
        .halves = &halves_seen,
        .missed = &halves_missed,
        .busy_us_max = &busy_us_max,
        .busy_us_sum = &busy_us_sum,
    },
};

bool m17forge_tetra_radio_start(uint32_t frequency_hz, bool direct)
{
    m17forge_tetra_mode_override_t mode = m17forge_tetra_radio_mode_override();

    if (!frequency_hz || afrx_running(&receiver_ops)) {
        return false;
    }
    if (mode != M17FORGE_TETRA_MODE_NONE) {
        direct = (mode == M17FORGE_TETRA_MODE_DMO);
    }
    start_frequency_hz = frequency_hz;
    start_direct = direct;
    memory_load(frequency_hz, direct);
    receiver_ready = false;
    playback_prepared = false;
    play_underruns = play_writes = halves_seen = halves_missed = busy_us_max = busy_us_sum = 0;
    if (!afrx_start(&receiver_ops)) {
        return false;
    }
    if (!receiver_ready) {
        afrx_stop();
        return false;
    }
    return true;
}

void m17forge_tetra_radio_stop(void)
{
    if (afrx_running(&receiver_ops)) {
        afrx_stop();
    }
    (void)m17forge_tetra_radio_save_memory();
    playback_prepared = false;
    taskENTER_CRITICAL();
    receiver_ready = false;
    memset(&cached_view, 0, sizeof(cached_view));
    taskEXIT_CRITICAL();
}

bool m17forge_tetra_radio_running(void)
{
    return afrx_running(&receiver_ops);
}

bool m17forge_tetra_radio_get_view(m17forge_tetra_view_t *view)
{
    if (!view) {
        return false;
    }
    taskENTER_CRITICAL();
    bool ready = receiver_ready;
    *view = cached_view;
    taskEXIT_CRITICAL();
    return ready;
}
