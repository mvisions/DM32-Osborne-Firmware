# OpenDMR MIURA X 22.01 — development pre-release

## Español

Actualización visual para Baofeng DM-32UV y DM32.

- **Ajedrez:** tablero en tonos cálidos de madera y piezas clásicas tipo Staunton, con siluetas más distinguibles y contraste marfil/ébano. Se conserva el tamaño del tablero, los controles y las marcas de destinos/capturas.
- **TETRA:** no está implementado. La ruta de captura disponible sigue siendo de 8 kHz; una ruta de muestreo más rápida aún requiere validación en hardware.
- **CPS y codeplug:** sin cambios; no se añade modo ni campos TETRA.
- **Validación:** firmware compilado; la apariencia nueva debe confirmarse visualmente en una radio DM-32/DM-32UV.

Antes de instalar, respalda las dos memorias SPI y el codeplug; la memoria de datos contiene la calibración individual de la radio. Sigue la guía de instalación incluida.

## English

Visual update for Baofeng DM-32UV and DM32.

- **Chess:** warm wood-tone board and classic Staunton-style pieces, with clearer silhouettes and contrasting ivory/ebony colors. Board size, controls, destination markers, and capture indicators are unchanged.
- **TETRA:** not implemented. The available capture path remains 8 kHz; a higher-rate sampling path still needs hardware validation.
- **CPS and codeplug:** unchanged; no TETRA mode or fields are added.
- **Validation:** firmware builds successfully; the new appearance still needs visual confirmation on a DM-32/DM-32UV radio.

Before installing, back up both SPI flashes and the codeplug; the data flash contains radio-specific calibration. Follow the included installation guide.

## Nota sobre el código fuente de GitHub

El tag apunta al commit base `04998df`. Usa el asset personalizado `OpenDMR-22.01-MIURA-X-source.zip`; los ZIP/TAR automáticos “Source code” de GitHub no contienen este snapshot de v22.

## GitHub source archive note

This tag points to baseline commit `04998df`. Use the custom `OpenDMR-22.01-MIURA-X-source.zip`; GitHub's automatic “Source code” archives do not contain this v22 snapshot.
