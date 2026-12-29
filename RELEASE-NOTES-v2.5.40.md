# Osborne Firmware 2.5.40

## Español

- Añade recepción TETRA DMO mediante la entrada raw de una rama del mezclador para radios DM-32 con FD6818B set-up B, probada en una radio física. TMO en set-up B aún no está validado.
- Mejora la búsqueda de emisoras FM débiles: recorre pasos de 100 kHz, adapta el umbral al nivel de ruido y confirma candidatos con las indicaciones persistentes de emisora, estéreo o RDS.
- `SK2 + 0` abre el menú oculto desde VFO o canal y mantiene activa la recepción subyacente mientras se navega por el menú.
- Conserva las funciones de 2.4.39, incluidos NOAA Weather Radio y ACARS.

## English

- Adds TETRA DMO receive through a raw mixer-branch input on DM-32 radios with FD6818B set-up B, tested on a physical radio. TMO on set-up B remains unverified.
- Improves weak FM station search: sweeps in 100 kHz steps, adapts the threshold to the noise floor, and confirms candidates using persistent station, stereo, or RDS indications.
- `SK2 + 0` opens the hidden menu from the VFO or a channel and keeps the underlying receiver active while browsing the menu.
- Retains the 2.4.39 features, including NOAA Weather Radio and ACARS.
