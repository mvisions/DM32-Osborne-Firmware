/* Experimental P25 Phase 1 crypto support for MIURA III 15.1.
 *
 * This module deliberately contains no DES/3DES implementation yet.  AES-256
 * is exposed as a keystream primitive so the P25 frame layer can be validated
 * with independent vectors before it is enabled in the live audio path.
 */
#ifndef P25_CRYPTO_H
#define P25_CRYPTO_H

#include <stdbool.h>
#include <stdint.h>

#include "nxdn_aes.h"

#define P25_CRYPTO_ALG_DES_OFB   0x81
#define P25_CRYPTO_ALG_3DES_3KEY 0x83
#define P25_CRYPTO_ALG_AES256    0x84
#define P25_CRYPTO_ALG_AES128    0x85
#define P25_CRYPTO_ALG_DES_XL    0x9F

#define P25_CRYPTO_KEY_BYTES 32
#define P25_CRYPTO_MI_BYTES 9

typedef struct {
    uint8_t key[P25_CRYPTO_KEY_BYTES];
    uint8_t key_length;
    uint8_t algid;
    uint16_t kid;
    uint8_t mi[P25_CRYPTO_MI_BYTES];
    bool ready;
} p25_crypto_key_t;

typedef struct {
    nxdn_aes_ofb_t aes;
    uint32_t bits;
    bool ready;
} p25_crypto_stream_t;

/* P25 Phase 1 AES voice starts after the 16-byte discard, 8-byte LC and
 * 3-byte reserved portion of the 15-block keystream. */
#define P25_CRYPTO_AES_VOICE_OFFSET_BYTES 27
#define P25_CRYPTO_IMBE_KEYSTREAM_BYTES 11

/* Build the P25 AES-256 OFB feedback block from the 72-bit Encryption Sync MI.
 * P25 implementations historically use the first 64 MI bits as the LFSR
 * seed; the remaining eight bytes are the standard P25 LFSR continuation. */
void p25_crypto_aes256_iv(const uint8_t mi[P25_CRYPTO_MI_BYTES], uint8_t iv[16]);

/* Read one key from the custom-data block.  The block format is version 1,
 * count, then records: KID(16), ALGID(8), length(8), key bytes, padded to
 * 32 bytes.  This API is intentionally separate from the CPS until the CPS
 * can validate and erase these records safely. */
bool p25_crypto_key_read(uint16_t kid, uint8_t algid, p25_crypto_key_t *out);

/* Returns whether this ALGID is implemented and safe to expose. */
bool p25_crypto_algorithm_supported(uint8_t algid);

/* Initialise the validated AES-256 P25 stream.  The stream returns one bit
 * at a time because P25 encryption is applied to the interleaved voice bit
 * sequence, not to the packed bytes used by the CPS. */
bool p25_crypto_stream_init(p25_crypto_stream_t *stream, const p25_crypto_key_t *key,
                            const uint8_t mi[P25_CRYPTO_MI_BYTES]);
void p25_crypto_stream_skip_bytes(p25_crypto_stream_t *stream, uint32_t bytes);
bool p25_crypto_stream_xor_imbe(p25_crypto_stream_t *stream, uint8_t u88[88]);
uint8_t p25_crypto_stream_next(p25_crypto_stream_t *stream);

#endif
