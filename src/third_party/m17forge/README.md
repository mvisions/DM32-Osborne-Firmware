# M17Forge TETRA source snapshot

Source: <https://github.com/pyopower/M17Forge/tree/3e383b9e04e423e4b1b18edf9c8d66117c0fd8e0/core/tetra>

Imported into `tetra/` at commit `3e383b9e04e423e4b1b18edf9c8d66117c0fd8e0`. The upstream file contents and their SPDX headers are preserved. `tetra/THIRD_PARTY` identifies the ACELP decoder (mbelib-neo, GPL-2.0-or-later) and Reed-Muller decoder (tetra-kit, GPL-3.0-or-later). The core's GPL-3.0-or-later and MIT texts are kept in `LICENSES/`.

The TETRA raw-branch receiver files `tetra_iq.*`, `tetra_burst_iq.*`, the updated `tetra_rx.*`, and `hal_raw.h` retain their upstream GPL-3.0-or-later headers from the local M17Forge 26.12.37 source. The set-up B RF pulse calibration is attributed separately in `src/services/m17forge_tetra_raw.h` under its upstream MIT notice.

`tools/tetra_tables.py` is copied to Osborne's `tools/`; the ETSI EN 300 395-2 codebook archive and generated table data are intentionally not included.

The maintainer confirmed that written permission for redistribution of this combined source tree and firmware has been obtained. All upstream SPDX notices and license texts remain part of the distribution.
