# DM32 Osborne Firmware 2.4.33

Firmware source for the Baofeng DM-32/DM-32UV (HR_C7000 / CK803S). This is the firmware repository; the web CPS and language packs are in [Osborne-CPS](https://github.com/mvisions/Osborne-CPS).

## TETRA

- TETRA Voice is available in both VFO and channel mode.
- Each channel stores TMO/DMO in its channel details.
- In a TETRA VFO, holding `*` toggles TMO/DMO; this shortcut does not affect channel mode.
- The source includes the receiver, ACELP decoder, and attributed TETRA Voice codebook tables.

## Online DMR Chess

Play by DMR SMS between two radios. To open it from broadcast FM, tune to your favourite station and hold **SK2 + 0** to open the hidden menu; the station keeps playing while you open **Menu → Chess** and play. Choose **2 Players / Online** to invite the other DMR ID.

Guides: [Español](docs/chess-online.es.md) · [English](docs/chess-online.en.md) · [Русский](docs/chess-online.ru.md) · [中文](docs/chess-online.zh.md).

## Build

MSYS2 `make` and the C-SKY GCC toolchain for CK803S are required. Add the MSYS2 and C-SKY `bin` directories to `PATH`, then run from PowerShell:

```powershell
cd src
make CROSS=csky-elfabiv2- GITVERSION=2.4.34 BUILD=build-osborne-2.4.34
```

The build uses size optimization for the CK803S flash limit; the linker rejects images that exceed the application area. The base output is `src/build-osborne-2.4.34/osborne.bin`. To build the TETRA-voice image, run `make CROSS=csky-elfabiv2- GITVERSION=2.4.34 BUILD=build-osborne-2.4.34 build-osborne-2.4.34/osborne_tetra.bin`; see [docs/tetra.md](docs/tetra.md).

## Release

Version 2.4.33 retains the 2.4.32 graphics, CPS, manual, and languages, and adds the VFO TMO/DMO switch. See [RELEASE-NOTES-v2.4.33.md](RELEASE-NOTES-v2.4.33.md) and [VERSION.txt](VERSION.txt).

For automatic CPS installation, each firmware Release must publish `osbornedmr.bin`, `updater.bin`, `dumper.bin`, and `VERSION.txt` with those exact names. The CPS syncs the latest stable release every hour.

## Automatic CPS updates

The Osborne web CPS syncs the latest stable release from this repository every hour. To make a new firmware version install automatically, attach these four assets with these exact names to every Release: `osbornedmr.bin`, `updater.bin`, `dumper.bin`, and `VERSION.txt`. The first line of `VERSION.txt` must be `Osborne X.Y.Z` and match the tag.

File-specific notices and licenses are preserved in [LICENSE](LICENSE) and [NOTICE](NOTICE).
