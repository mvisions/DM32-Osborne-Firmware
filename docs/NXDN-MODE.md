# NXDN mode in MIURA IV

**Important:** the NXDN Type-1 scrambler in OpenDMR 0.16.0 MIURA IV is an experimental transmission mode. It is different from ordinary clear NXDN and different from the AES/legacy paths: it uses the channel Type-1 key, announces cipher type 1 and the key ID, and generates a 15-bit LFSR keystream over four 49-bit voice slots per superframe.

This is not a claim of interoperability with every NXDN radio or CPS. Test radio-to-radio with the same key and key ID before using it operationally.

## MIURA IX receive work

The Type-1 RX path uses the receive bit order (output S0, shift right, feedback S1 XOR S0 into S14) and anchors each 49-bit voice position to the SACCH superframe structure: 3, 2, 1, 0 map to frames 0, 1, 2, 3. All four positions are accounted for, including FACCH/data steals. The TX sequence generator is unchanged. RX remains experimental until checked against an authorized radio capture.

**Español:** el NXDN Type-1 de esta versión es un modo de transmisión experimental y diferente del NXDN claro normal y de los modos AES/legacy. Usa la clave Type-1 del canal, anuncia el tipo de cifrado 1 y el ID de clave, y genera la secuencia LFSR de 15 bits sobre cuatro bloques de 49 bits por supertrama. No se debe asumir compatibilidad con cualquier radio NXDN o CPS.
