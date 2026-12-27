# Osborne 2.4.6 source baseline

The firmware is built from the Osborne 1.0 source snapshot, which already contains the DM-32UV TETRA receive path. Before creating this tree, all 441 source files under `src/` (excluding generated build outputs) were checked against the local Osborne 1.0 tree and matched byte for byte. The TETRA equalizer and stale-clock corrections from the preceding audit are part of that Osborne 1.0 line; the 1.4.1 changes are layered on it. The archived 1.1 source and separate OpenDMR v20/v22 source snapshots are not build inputs.

RadioFoundry's DM-32 source supplied only the measured 16-tap TETRA wide-tap equalizer and stale-clock recovery reference. The M17Forge TETRA core remains pinned to the snapshot in Osborne 1.0; no RadioFoundry radio drivers, UI, firmware, or later TETRA core are included. The C-SKY 13.3.0 executable is used as a compiler only; the same version is recorded in the existing Osborne 1.0 ELF.

## Preserved Osborne features

- SK2+0 while commercial FM is open shows the hidden main-menu list with Chess as an item; it does not start a game, and FM audio keeps playing.
- Chess remains absent from the normal menu.
- The TETRA VFO defaults to a 25 kHz tuning increment; `*` cycles through 2.5, 5, 6.25, 10, 12.5, 25, 30 and 50 kHz. This increment does not change TETRA channel spacing.
- TETRA remains receive-only and uses Osborne 1.0's 32 ksample/s wide tap. The 36 ksample/s constant is the decoder's DMO limit, not the radio's configured sample rate.
- The boot image, custom image override, Spanish CPS improvements, display layout and firmware-info changes from the Osborne 1.0 line are retained.

## Preserved TETRA fixes

- Pass the DM-32UV's measured 16-tap Q14 wide-tap equalizer to the M17Forge receiver. The 1200 counts/kHz scale is valid after this filter; without it the raw tap is inverted and has a different scale/response.
- If a soft restart leaves the modem audio divider at the known 32 kHz TETRA value, restore the normal 8 kHz divider before starting a fresh TETRA session; continue to reject unknown register states and retry failed restores.

## 2.4.2 display changes

- The status bar uses a larger live battery icon and always keeps its measured percentage visible.
- The VFO and channel screens add a compact modulation scope with a theme-coloured scanning light; the CPS stores adjustable width and height in the codeplug.
- Existing mode identifiers (CC/TG/TS, NAC, RAN, CAN, DG-ID) and the encrypted-call indicator remain in the Osborne screen path. The CPS preview shows example key-slot labels only; secret key material is not displayed on the radio screen.

## 2.4.3 CPS screen parity (retained)

- The VFO and channel home screens use the CPS preview's frequency, channel identity, information card, RF row and modulation-light positions.
- The TETRA VFO information card labels the fixed RF spacing as `ANCHO TETRA 25 kHz`; `* STEP` and its chips remain tuning increments only.
- Broadcast FM keeps its RDS text, RF indication and dial without the microphone-derived modulation trace; the CPS 2.4.2 file remains compatible and unchanged.
- Dual watch uses the preview's two compact path cards, RF bars, adjustable mini scanner and full-width status/soft-key bars. Menu and display-option cards use the same full-width bars and card bounds.
- No codeplug layout or custom-data fields were added for this visual update.

## 2.4.4 receive-signal scope and menu text

- The modulation-light ray is driven by calibrated receiver RSSI for VFO/channel and RDA5807M RSSI for commercial FM; it never uses microphone/TX input. FM labels the view as RX signal.
- The CPS adds persisted RX sensitivity. Higher values respond more strongly to weaker signals. It reuses byte 3 of the existing four-byte modulation-light block; zero remains the legacy/default marker and selects the 80% default, so block type, length, and version are unchanged.
- Empty or `...` custom-language entries fall back to built-in English, preventing blank/placeholder menu row labels.
- The Knight-Rider width and height settings remain independent of the RX sensitivity control.

## 2.4.5 commercial-FM RSSI correction

- The receive-only scope consumes each non-seeking RDA5807M RSSI reading even when the station-detect flag is false, so weak RF signals can reach the CPS-controlled sensitivity response.
- RSSI zero (including a failed read, for which the service initializes the value to zero) maps to the noise floor. The scope remains free of microphone/VOX/TX sources.

## 2.4.6 RX scope, FM audio, codeplug writes, and menu text

- The VFO, channel, and dual-watch RX scope use the latest calibrated receiver RSSI sample instead of the averaged/deadbanded S-meter value, so the trace responds to changing RX levels while retaining the CPS sensitivity setting.
- While commercial FM plays over a VFO, the receiver's channel audio output is muted but signal detection stays active for call interruption; channel audio is restored when broadcast FM stops.
- CPS sector writes preserve all radio-owned `OPT1` data while accepting only the CPS-owned rain/snow flags (bits 13/14). This prevents the `0x6000` sector CRC mismatch and leaves the codeplug layout unchanged.
- Untranslated menu placeholders consisting of dots/ellipsis (including whitespace and mis-decoded UTF-8 forms) fall back to built-in English labels.
- The CPS reports the firmware requirement before retrying a rain/snow write against firmware 2.4.5 or earlier.

## 2.4.11 scope and codeplug cleanup

- The RX scope no longer shifts its waveform phase or draws the horizontal scanner beam. Its fixed trace still changes with calibrated receiver RSSI, and the CPS RX-sensitivity setting remains available.
- The rain and snow overlays, display-menu entries, CPS controls, and 250 ms redraw timer are removed.
- The CPS no longer interprets or saves the old scope width/height values; it writes zero in those two reserved bytes while retaining the four-byte block and RX sensitivity byte for compatibility.
- Rain/snow bits 13 and 14 are retired and ignored. A valid radio-owned OPT1 block is preserved unchanged when a codeplug sector is written.
- The CPS preview no longer animates the scanner in either dual-watch trace or runs a continuous modulation animation loop.

## 2.4.12 left-moving scope and zone label

- The RX waveform phase advances with signal strength so the trace scrolls left again. The separate Knight Rider beam and its size controls stay removed.
- Rain and snow remain removed; no additional overlay animation or full-screen buffer is added.
- The radio's main-menu item that opens the zone picker is labelled `Zones`, matching the screen it opens. The CPS channel-only diagnostic writer from 2.4.11 is carried forward.

The ETSI ACELP speech codebooks are not shipped. The default image can decode TETRA signaling but requires a user-supplied, permitted codebook archive for speech audio; the generated private image must not be redistributed.

## 2.4.19 — Signal Rail

- Replaces the horizontal RSSI row and animated scope on the channel, VFO, FM, dual-watch, call and RSSI views with a left-side vertical 16-cell rail.
- The rail has fourteen green cells and two red peak cells; it keeps at least two green cells lit as a minimum dBm floor and adds a brief static glow only to cells lit by the current reading.
- Channel and VFO badges display protocol/codec, bandwidth, slot or network code, power, and the observed ENC/CLEAR state without key material.
- The scan card owns a reserved region; its text is not covered by codec or bandwidth badges.
- TETRA reception, the per-channel voice-enable field, and the private local OpenDMR 0.13 speech-table block are retained; the codeplug layout is unchanged.

## 2.4.21 — fixed home-screen template

- Channel, VFO, and broadcast FM share the same fixed header, primary-value row, information card, 4×5 mode matrix, and lower strip.
- The primary values use one font size; mode changes only update text and lit/dim matrix cells. Scanning and RDS stay in reserved slots.
- The CPS theme previews are intentionally left unchanged until this screen template is validated on the radio.
