# P25 crypto status for MIURA III 15.1

This branch contains the **experimental** P25 crypto foundation. It is not a
claim of interoperability with every P25 radio or trunked system.

## Implemented in source

- P25 ALGID constants and KID-aware key records.
- AES-256 OFB feedback construction from the P25 Encryption Sync MI.
- A bit-oriented keystream API suitable for the P25 interleaved voice path.
- A separate custom-data block (`0x4454000B`) so P25 keys do not share the
  NXDN key block.
- AES-256 RX voice integration: FEC decode, 88-bit IMBE decryption and IMBE
  synthesis, with the P25 27-byte voice keystream offset.

## Not enabled yet

- DES-OFB (`0x81`), 3-key 3DES (`0x83`) and DES-XL (`0x9F`).
- AES-128 and AES-CBC variants.
- CPS editing/import/export of P25 keys.
- Live TX encryption in `p25_radio.c` (TX remains clear until CPS can provide
  an explicit KID and MI policy).

The RX path is still experimental: encrypted audio is decoded only when a
matching AES-256 key record is present in custom data; otherwise it is muted.
Independent P25 vectors and a real DM-32/MMDVM-to-radio test are still
required before calling this interoperable. DES/3DES/DES-XL are deliberately
not advertised as implemented yet.
