#ifndef OSBORNE_M17FORGE_TETRA_RADIO_H
#define OSBORNE_M17FORGE_TETRA_RADIO_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool direct;
    bool cell;
    bool sysinfo;
    bool network;
    bool playing;
    bool encrypted;
    bool voice;
    uint8_t quality;
    uint8_t calls;
    uint16_t mcc, mnc, la;
    uint32_t frequency_hz, main_frequency_hz;
    uint32_t ssi, party;
    int16_t rssi_dbm, offset_hz;
} m17forge_tetra_view_t;

// Osborne RF/voice bridge around the pinned M17Forge core; receive only.
bool m17forge_tetra_radio_start(uint32_t frequency_hz, bool direct);
void m17forge_tetra_radio_stop(void);
bool m17forge_tetra_radio_running(void);
bool m17forge_tetra_radio_get_view(m17forge_tetra_view_t *view);
void m17forge_tetra_radio_set_voice(bool on); // menu override, kept across TETRA scan hops until leaving TETRA
void m17forge_tetra_radio_set_voice_default(bool on); // channel's CPS default; does not replace a live override
void m17forge_tetra_radio_clear_voice_override(void); // entering/leaving TETRA; the next channel uses its CPS default
bool m17forge_tetra_radio_voice(void);
bool m17forge_tetra_radio_voice_tables_available(void); // true only when the reserved ETSI tables block is valid
bool m17forge_tetra_radio_filter(void);
bool m17forge_tetra_radio_set_filter(bool on);
bool m17forge_tetra_radio_private_calls(void);
bool m17forge_tetra_radio_set_private_calls(bool on);
bool m17forge_tetra_radio_current_group_marked(void);
bool m17forge_tetra_radio_toggle_current_group(void);
bool m17forge_tetra_radio_save_memory(void);

#endif
