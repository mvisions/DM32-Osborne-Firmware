# DM32 Osborne Firmware 2.5.42

Firmware source for the Baofeng DM-32/DM-32UV (HR_C7000 / CK803S). This is the firmware repository; the web CPS and language packs are in [Osborne-CPS](https://github.com/mvisions/Osborne-CPS).

## TETRA

- TETRA Voice is available in both VFO and channel mode.
- Each channel stores TMO/DMO in its channel details.
- In a TETRA VFO, holding `*` opens the visible **None / DMO / TMO** selector. DMO/TMO updates the VFO's saved mode; on channels it applies a temporary override. Tuning FM clears the override.
- A manual TETRA Voice choice is retained across zone/channel changes for the current session. The TETRA network code (**NAC/ECC**) and MCC/MNC/CC are shown when decoded.
- TETRA DMO receive has an FD6818B set-up B raw-mixer path, tested on a physical radio; TMO on set-up B remains unverified.
- The source includes the receiver, ACELP decoder, and attributed TETRA Voice codebook tables.

## NOAA and Aircraft

- **Weather Radio** and **ACARS** are available under `Menu → Utilities`.
- Weather Radio receives the seven NOAA channels, decodes and stores SAME alerts, and can play continuously or remain muted until an alert is detected.
- ACARS receives aircraft data messages in AM, supports stepping or entering a frequency, and stores received messages.

## Online DMR Chess

Play by DMR SMS between two radios. Hold **SK2 + 0** from broadcast FM, a channel, or the VFO to open the hidden menu. Broadcast FM or the underlying channel/VFO remains active while you browse the menu and open a utility. Choose **2 Players / Online** to invite the other DMR ID.

Guides: [Español](docs/chess-online.es.md) · [English](docs/chess-online.en.md) · [Русский](docs/chess-online.ru.md) · [中文](docs/chess-online.zh.md).

## Build

MSYS2 `make` and the C-SKY GCC toolchain for CK803S are required. Add the MSYS2 and C-SKY `bin` directories to `PATH`, then run from PowerShell:

```powershell
cd src
make CROSS=csky-elfabiv2- OPTIMIZE=-Os GITVERSION=2.5.42 BUILD=build-osborne-2.5.42
```

The build uses `-Os` to fit the CK803S flash limit; the linker rejects images that exceed the application area. The base output is `src/build-osborne-2.5.42/osborne.bin`. To build the TETRA-voice image, run `make CROSS=csky-elfabiv2- OPTIMIZE=-Os GITVERSION=2.5.42 BUILD=build-osborne-2.5.42 build-osborne-2.5.42/osborne_tetra.bin`; see [docs/tetra.md](docs/tetra.md).

## Release

Version 2.5.42 integrates the OpenDMR 0.13.4 fixes: local beeps are kept off-air, the TOT countdown beep is removed, the repeater-mode timeout starts when voice goes on air, AM receive volume is restored, TETRA TG/TGL filters use the channel group, and satellite APRS messaging is added. It retains the 2.5.40 improvements and the 2.4.39 NOAA/ACARS features. See [RELEASE-NOTES-v2.5.42.md](RELEASE-NOTES-v2.5.42.md) and [VERSION.txt](VERSION.txt).

For automatic CPS installation, each firmware Release must publish `osbornedmr.bin`, `updater.bin`, `dumper.bin`, and `VERSION.txt` with those exact names. The CPS syncs the latest stable release every hour.

## Automatic CPS updates

The Osborne web CPS syncs the latest stable release from this repository every hour. To make a new firmware version install automatically, attach these four assets with these exact names to every Release: `osbornedmr.bin`, `updater.bin`, `dumper.bin`, and `VERSION.txt`. The first line of `VERSION.txt` must be `Osborne X.Y.Z` and match the tag.

## Donations

If Osborne is useful to you, you can help maintain and grow the project with a [PayPal donation](https://paypal.me/recmega/10).

File-specific notices and licenses are preserved in [LICENSE](LICENSE) and [NOTICE](NOTICE).
