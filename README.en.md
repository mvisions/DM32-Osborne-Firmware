# DM32 Osborne Firmware 2.4.33

Firmware source for the Baofeng DM-32/DM-32UV (HR_C7000 / CK803S). This is the firmware repository; the web CPS and language packs are in [Osborne-CPS](https://github.com/mvisions/Osborne-CPS).

## TETRA

- TETRA Voice is available in both VFO and channel mode.
- Each channel stores TMO/DMO in its channel details.
- In a TETRA VFO, holding `*` toggles TMO/DMO; this shortcut does not affect channel mode.
- The source includes the receiver and ACELP decoder. Third-party codebook data is not distributed in the source; official firmware 2.4.33 retains the voice block restored in 2.4.32.

## Build

MSYS2 `make` and the C-SKY GCC toolchain for CK803S are required. Add the MSYS2 and C-SKY `bin` directories to `PATH`, then run from PowerShell:

```powershell
cd src
make CROSS=csky-elfabiv2- GITVERSION=2.4.33 BUILD=build-osborne-2.4.33
```

The output is `src/build-osborne-2.4.33/osborne.bin`. A source build leaves the TETRA codebook area empty; see [docs/tetra.md](docs/tetra.md) and use only data you are permitted to use for a private image.

## Release

Version 2.4.33 retains the 2.4.32 graphics, CPS, manual, and languages, and adds the VFO TMO/DMO switch. See [RELEASE-NOTES-v2.4.33.md](RELEASE-NOTES-v2.4.33.md) and [VERSION.txt](VERSION.txt).

File-specific notices and licenses are preserved in [LICENSE](LICENSE) and [NOTICE](NOTICE).
