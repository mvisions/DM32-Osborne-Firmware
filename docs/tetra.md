# TETRA receive in Osborne

## Scope

The first TETRA milestone is receive-only, unencrypted voice in TMO and DMO on the DM-32UV. Transmit and decryption are out of scope. The existing OpenDMR 22.03 features and interface remain the base of this firmware.

## RF input path

OpenDMR 22.03's normal software-receiver path records 256 samples every 32 ms (8 ksample/s) through `afrec`. That stream cannot carry TETRA's 18 ksymbol/s signal. Osborne must use the HR_C7000 wide tap instead: 32 ksample/s is the documented tested rate, delivered as 256-sample blocks every 8 ms. The path is available on the DM-32UV; other radios must report TETRA as unsupported.

For the DM-32UV, the 32 ksample/s rate is the actual capture rate. The `36,000` value in M17Forge is only the direct-mode decoder's maximum accepted rate, not the radio's configured rate. The 8 ksample/s value is the old narrow capture path (and also the decoded speech PCM rate), not the TETRA RF capture rate. The raw wide tap is inverted and has a measured response loss; the 16-tap Q14 inverse equalizer in `m17forge_tetra_radio.c` is required. Its output scale is 1200 counts/kHz, so that calibration must not be used without the equalizer.

The wide-tap session temporarily changes the HR_C7000 audio-clock divider and the FD6818 receive filter. It must save the original register values, reject unexpected starting state, and restore every value on normal stop, PTT, failure, or mode change. If a soft restart left the known 32 kHz divider behind, normalize it to the normal 8 kHz divider before starting; continue to reject unknown divider values. Existing DMR, FM, P25, NXDN, M17, YSF and D-STAR paths must be unaffected outside that session.

The register and signal-path facts are documented in [M17Forge's TETRA specification](https://github.com/pyopower/M17Forge/blob/3e383b9e04e423e4b1b18edf9c8d66117c0fd8e0/docs/spec/tetra.md) and [HR_C7000 modem notes](https://github.com/pyopower/M17Forge/blob/3e383b9e04e423e4b1b18edf9c8d66117c0fd8e0/docs/spec/modem-hrc7000.md). Osborne will implement its own service interfaces around the HR_C7000 and existing radio drivers.

## Decoder pipeline

1. Capture wide-tap blocks at 32 ksample/s, track gaps, and compensate for the measured discriminator polarity and response.
2. Recover TETRA's differential pi/4-DQPSK symbols and burst timing.
3. Decode clear TMO/DMO signaling and traffic channels; ignore encrypted payloads.
4. Recover 137-bit speech frames and produce 240 PCM samples at 8 kHz per 30 ms frame.
5. Send PCM through the existing `voice_play` queue. Its configurable frame length supports 240-sample frames.
6. Add the receive-only TETRA channel mode, VFO entry and call screen using Osborne's shared UI components.

## Licensing and speech tables

The M17Forge `core/tetra` snapshot at commit `3e383b9e04e423e4b1b18edf9c8d66117c0fd8e0` is copied under `src/third_party/m17forge/tetra`; its per-file SPDX notices and `THIRD_PARTY` attribution are preserved. GPL-3.0-or-later and MIT license texts are in `src/third_party/m17forge/LICENSES`. The Osborne RF drivers and UI remain from the Osborne 1.0 source line. Redistribution rights still need resolving before sharing source or firmware outside the private project.

The TETRA ACELP codebooks are data from ETSI's EN 300 395-2; the normal image reserves their 8,976-byte slot but leaves it erased. `tools/tetra_tables.py` can fill that slot from an ETSI archive the user supplies, or from the matching four tables in the local OpenDMR 0.13 source provided alongside this tree. It only copies the numeric tables into the reserved image slot; it does not import OpenDMR's decoder. The generated table block/image is for the user's own radio, not to pass on; release tooling must never package it. For a private image from the supplied local source:

```sh
# Run in MSYS2 Bash from this source directory:
python tools/tetra_tables.py --opendmr-codebooks ../../OpenDMR-0.13.0/src/services/tetra_codebooks.c --image src/build-osborne-2.4.19/osborne.bin -o ../../.tmp/osbornedmr-tetra-private.bin
python tools/debug/fw_update.py ../../.tmp/osbornedmr-tetra-private.bin --port COM6
```

## ETSI synchronization patterns

`src/services/tetra_sync.c` contains these π/4-DQPSK patterns from EN 300 392-2 V3.8.1. Dibits are stored as `(B1 << 1) | B2`, matching Table 5.1 and `tetra_fm_dibit()`.

| Pattern | Dibits in transmission order | ETSI reference |
|---|---|---|
| NTS1 | `3 1 0 0 3 2 2 1 3 1 0` | §9.4.4.3.2, (9.4) |
| NTS2 | `1 3 2 2 1 0 0 3 1 3 2` | §9.4.4.3.2, (9.5) |
| NTS3 q11–q22 field | `0 1 2 2 3 1` | §9.4.4.3.2, (9.6) |
| NTS3 q1–q10 field | `2 3 1 3 0` | §9.4.4.3.2, (9.6) |
| NTS3 q21–q22 field | `1` | §9.4.4.3.2, (9.6) |
| NTS3 q1–q2 field | `2` | §9.4.4.3.2, (9.6) |
| Extended training sequence (ETS) | `2 1 3 1 0 0 3 2 2 1 3 1 0 0 3` | §9.4.4.3.3, (9.9) |
| STS | `3 0 0 1 2 1 3 0 3 2 2 1 3 0 0 1 2 1 3` | §9.4.4.3.4, (9.11) |

`tetra_sync_occurrences[]` records these 1-based ETSI Bit Number (BN) positions:

| Burst format | Training fields | Table |
|---|---|---|
| Control Uplink Burst | ETS BN 89–118 | 9.3 |
| Normal Uplink Burst | NTS1 or NTS2 BN 221–242 | 9.5 |
| Normal continuous downlink | q11–q22 BN 1–12; NTS1 or NTS2 BN 245–266; q1–q10 BN 501–510 | 9.7 |
| Synchronization continuous downlink | q11–q22 BN 1–12; STS BN 215–252; q1–q10 BN 501–510 | 9.9 |
| Normal discontinuous downlink | q21–q22 BN 1–2; NTS1 or NTS2 BN 235–256; q1–q2 BN 491–492 | 9.10 |
| Synchronization discontinuous downlink | q21–q22 BN 1–2; STS BN 205–242; q1–q2 BN 491–492 | 9.12 |

The split q-fields must be interpreted at their burst positions, not concatenated as one on-air word. M17Forge's `tetra_dmo.c` implements DMO burst handling from EN 300 396-2; Osborne's RF integration still needs hardware validation.

## Integration status

- Osborne 2.4.17 is built from `source/Osborne-2.4.12-source`, the Osborne line matching the 2.4.14 base; no later OpenDMR v20/v22 firmware is imported.
- TETRA wide-tap hooks: the 32 kHz clock, FD6818 filter, and shared receiver timing path are implemented. The session snapshots and checks the register changes, retries failed restores, and refuses to start on unknown/unsupported transceivers; the RX-only TETRA channel mode uses this path. It has not been validated on a radio.
- The M17Forge TETRA core already included in Osborne 1.0 is copied under `src/third_party/m17forge/tetra` and connected through `src/services/m17forge_tetra_radio.c`: the HR_C7000 wide tap feeds TMO/DMO burst decoding, the control-channel parser and trunk follower; the follower requests RF retunes through the radio task.
- The `TETRA` channel/VFO mode is stored with the Osborne tag `0xA9`, marked receive-only, and starts/stops the wide-tap receiver with the channel. Channel details select TMO or DMO. Older CPS versions do not recognize `0xA9`; do not rewrite TETRA channels with one.
- TETRA uses the existing M17Forge π/4-DQPSK receiver and voice decoder. The CPS's `TETRA voice` bit (`flag3`, 0x10) is stored per channel; tuning applies it as the default, while the radio action remains a temporary override. With valid tables, decoded PCM is queued as 240-sample, 8 kHz frames. `MUTE` means voice is disabled; `NO TABLES` means the private image's reserved codebook slot is empty.
- During a TETRA call, the status band shows `TETRA MSK 3/9`; the channel/group/caller/quality layout ends with the shared eight-light RSSI meter and dBm row. No ECG scope or animation timer remains in the UI.
- The core's group marks, group filter, private-call option, saved TETRA memories and band/cell scanner are not yet exposed or persisted through Osborne's UI.
- DM-32UV discriminator calibration is supplied by the measured 16-tap equalizer and 1200 counts/kHz scale. Other transceiver paths require their own measured values and are unsupported. The 2.4.17 package includes the local codebook block privately; the radio still needs a physical test. The reference measurements are not a claim that this build has already been tested on-radio.
