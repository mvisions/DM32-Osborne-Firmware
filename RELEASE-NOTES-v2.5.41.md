# Osborne Firmware 2.5.41

## Español

- Al abrir el menú principal con **OK**, silencia el audio recibido del canal/VFO y de FM mientras mantiene activa la recepción. El audio vuelve al cerrar la pila de menús; los pitidos de teclas permanecen.
- El audio TETRA depende del ajuste **TETRA voice** del canal. `MUTE` indica que el ajuste está apagado; `NO TABLES` indica que el bloque de tablas ACELP no es válido. La imagen 2.5.41 incluye las tablas con CRC validado; no están cifradas.
- En TETRA, espera 200 µs y revalida el FIFO del HR_C7000 antes de escribir PCM; los demás modos conservan la temporización normal.
- Mantiene las funciones de 2.5.40, incluidos TETRA DMO en FD6818B set-up B, NOAA Weather Radio y ACARS.

## English

- Opening the main menu with **OK** mutes channel/VFO and FM received audio while keeping reception active. Audio resumes when the menu stack closes; UI key beeps remain audible.
- TETRA speech output depends on the channel's **TETRA voice** setting. `MUTE` means the setting is off; `NO TABLES` means the ACELP table block is invalid. The 2.5.41 image includes the tables with a valid CRC; they are not encrypted.
- For TETRA, waits 200 µs and rechecks the HR_C7000 FIFO before writing PCM; other modes keep their normal timing.
- Retains the 2.5.40 features, including TETRA DMO on FD6818B set-up B, NOAA Weather Radio and ACARS.
