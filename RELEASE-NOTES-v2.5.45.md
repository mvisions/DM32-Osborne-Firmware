# Osborne Firmware 2.5.45

## Español

- Añade roaming DMR automático. Marca los canales DMR compatibles con **Roaming** en el CPS y ponlos en la misma zona; el canal debe compartir TG/contacto, lista RX y timeslot con los candidatos.
- Cuando la señal del canal actual cae por debajo de −108 dBm y el canal está libre, el radio mide los candidatos compatibles y, tras una vuelta, hace handoff al canal con la mayor señal que mostró sincronía DMR. Al perder la señal, vuelve a explorar la lista.
- El handoff cambia canales DMR completos entre repetidores; no es FHSS por ráfaga ni interoperable como una secuencia de salto propietaria.
- Conserva la recepción/escaneo 700–900 MHz RX-only de 2.5.44 y el bloqueo de TX.

## English

- Adds automatic DMR roaming. Mark compatible DMR channels with **Roaming** in CPS and put them in the same zone; candidates must share talkgroup/contact, RX group list, and timeslot.
- When the current channel falls below −108 dBm and is idle, the radio measures compatible candidates and, after one sweep, hands off to the channel with the strongest signal that showed DMR sync. It scans the list again when the signal is lost.
- Handoff switches complete DMR channels between repeaters; it is not per-burst FHSS or a proprietary hopping sequence.
- Retains the 2.5.44 RX-only 700–900 MHz extension and transmit block.

Built for CK803S. Automatic roaming requires physical multi-channel DMR testing before release.
