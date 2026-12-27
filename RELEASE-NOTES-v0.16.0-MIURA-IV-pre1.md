# OpenDMR 0.16.0 MIURA IV — pre-release

This source tree contains the NXDN Type-1 scrambler TX implementation used by the DM-32UV and DM32 release packages.

- 15-bit LFSR, polynomial `x^15 + x + 1`.
- Four 49-bit keystream slots per voice superframe.
- Per-superframe LFSR reset.
- NXDN VCALL cipher type 1 and channel key ID announcement.
- AES and legacy scrambler paths are mutually exclusive.

The firmware is experimental. Back up both SPI Flash devices before flashing.
