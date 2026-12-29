# TETRA receive in Osborne

## Scope

TETRA is receive-only: clear TMO and DMO calls can be decoded on the DM-32UV's FD6818 path. The DM-32 FD6818B set-up B raw path supports DMO, which has been confirmed on a physical set-up B radio; set-up B TMO remains unverified. Transmit and decryption are out of scope.

## RF input path

The normal software-receiver path records 256 samples every 32 ms (8 ksample/s) through `afrec`. That stream cannot carry TETRA's 18 ksymbol/s signal. Osborne uses the HR_C7000 wide tap at 32 ksample/s, delivered as 256-sample blocks every 8 ms. The measured FD6818 discriminator path is used on the DM-32UV; the FD6818B set-up B uses a separate raw mixer branch and a one-branch sequence decoder. Other radios remain unsupported.

For the DM-32UV, the raw wide tap is inverted and has a measured response loss; the 16-tap Q14 inverse equalizer in `m17forge_tetra_radio.c` is required. Its output scale is 1200 counts/kHz, so that calibration must not be used without the equalizer. The `36,000` value in M17Forge is only the direct-mode decoder's maximum accepted rate, not the radio's configured rate. The 8 ksample/s value is the old narrow capture path (and also the decoded speech PCM rate), not the TETRA RF capture rate.

## FD6818B set-up B

Set-up B's discriminator folds TETRA's largest phase steps. During a TETRA session the FD6818B therefore sends one raw mixer branch to the same 32 ksample/s wide capture. The receiver tunes 3370 Hz below the requested carrier, disables AFC while raw capture is active, and uses the measured branch pulse in `src/services/m17forge_tetra_raw.h`. The RF registers and carrier are restored when the capture stops. DMO receive was confirmed on a physical set-up B radio; TMO on set-up B remains unverified.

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

The original M17Forge `core/tetra` snapshot at commit `3e383b9e04e423e4b1b18edf9c8d66117c0fd8e0` is copied under `src/third_party/m17forge/tetra`; the raw-branch IQ receiver and its direct-mode integration are updated from the local M17Forge 26.12.37 source. Per-file SPDX notices and `THIRD_PARTY` attributions are preserved. GPL-3.0-or-later and MIT license texts are in `src/third_party/m17forge/LICENSES`. The TETRA table-data redistribution authorization is recorded in `tools/data/THIRD_PARTY.md`; other third-party components retain their own notices and licenses.

The maintainer confirmed that written permission for redistribution of this combined source tree and firmware has been obtained. All upstream SPDX notices and license texts remain part of the distribution.

The four TETRA ACELP codebook arrays from ETSI EN 300 395-2 are included as data in `tools/data/tetra_codebooks.c`, with source attribution and redistribution authorization confirmed to the maintainer. This is table data only; it does not include OpenDMR's decoder. The normal build reserves an 8,976-byte slot; `tools/tetra_tables.py` packs these arrays into that slot for the TETRA-enabled release image. To reproduce that image from a normal source build:

```sh
# Run in MSYS2 Bash from the firmware repository:
make -C src CROSS=csky-elfabiv2- GITVERSION=2.5.40 BUILD=build-osborne-2.5.40 build-osborne-2.5.40/osborne_tetra.bin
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
- TETRA uses the existing M17Forge π/4-DQPSK receiver and voice decoder. The CPS's `TETRA voice` bit (`flag3`, 0x10) is stored per channel; tuning applies it as the default until a manual voice choice is made, which remains in effect across zone/channel changes for the current power session. With valid tables, decoded PCM is queued as 240-sample, 8 kHz frames. `MUTE` means voice is disabled; `NO TABLES` means an image was built without packing the included codebook arrays.
- Holding `*` on a TETRA VFO or channel opens the visible `None` / `DMO` / `TMO` value selector. On a VFO, DMO/TMO also update its stored mode; on a channel they override the channel's saved mode until `None` is selected. Entering an FM channel clears the override.
- TETRA has no P25-style 12-bit NAC. Its decoded network code is the 30-bit extended colour code (ECC), formed from MCC, MNC, and the 6-bit cell colour code (CC). The UI labels this `NAC/ECC` and shows the hexadecimal code plus MCC/MNC/CC when decoded, including on the call screen.
- During a TETRA call, the status band shows `TETRA MSK 3/9`; the channel/group/caller/quality layout ends with the shared eight-light RSSI meter and dBm row. No ECG scope or animation timer remains in the UI.
- The core's group marks, group filter, private-call option, saved TETRA memories and band/cell scanner are not yet exposed or persisted through Osborne's UI.
- DM-32UV discriminator calibration is supplied by the measured 16-tap equalizer and 1200 counts/kHz scale. Other transceiver paths require their own measured values and are unsupported. Firmware 2.4.34 includes the TETRA codebook block; the radio still needs a physical test. The reference measurements are not a claim that this build has already been tested on-radio.
