# Osborne Firmware 2.5.42

## Español

- Evita que los pitidos de teclas se mezclen con la voz durante la transmisión.
- Elimina el pitido de cuenta atrás del TOT; el temporizador conserva el cambio visual de color durante los últimos 10 segundos.
- En modo repetidora DMR, el TOT empieza cuando la voz sale al aire, no durante el despertar de la repetidora.
- Recupera volumen AM con la ganancia AGC ajustada y un aumento de DAC de aproximadamente 3 dB, manteniendo control de saturación.
- Aplica los filtros TG/TGL del canal TETRA al grupo seleccionado y a su lista de grupos; conserva las llamadas privadas y el seguimiento de llamadas del núcleo TETRA.
- Añade mensajes APRS por satélite: envío, recepción, acuses y reintentos limitados al pase activo desde **Mensajes** en la pantalla del satélite.
- Conserva la corrección de escaneo FM analógico de 2.4.35, el menú de recuperación de 2.4.40 y las demás funciones de 2.5.40.

## English

- Prevents keypad beeps from mixing into transmitted voice.
- Removes the TOT countdown beep while retaining the timer's visual colour change during its last 10 seconds.
- In DMR repeater mode, the timeout starts when voice goes on air, not while waking the repeater.
- Restores AM receive volume with the adjusted AGC target and about 3 dB of DAC gain, while retaining clipping control.
- Applies the channel's TG/TGL filters to TETRA's selected group and RX group list; private calls and the TETRA core's call following are retained.
- Adds satellite APRS text messages: send, receive, acknowledgements, and retries limited to the active pass from **Messages** on the satellite screen.
- Retains the 2.4.35 analog FM scan fix, the 2.4.40 recovery menu, and the other 2.5.40 features.

Built for CK803S. Firmware build and configuration link checks pass. On-air AM, repeater, TETRA, and satellite behavior still require confirmation on a physical radio; no test transmission was made.
