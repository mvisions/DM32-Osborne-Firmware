#include <string.h>

#include "custom_data.h"
#include "nxdn_aes.h"
#include "p25_crypto.h"

#define P25_KEYS_VERSION 1
#define P25_KEYS_MAX 32
#define P25_KEY_RECORD_BYTES 36
#define P25_KEYS_MAX_BYTES (2 + P25_KEYS_MAX * P25_KEY_RECORD_BYTES)
#define P25_KEYS_LEGACY_TYPE 0x4454000B // collided with NXDN AES keys in early builds

static uint64_t mi_seed(const uint8_t mi[9])
{
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) v = (v << 8) | mi[i];
    return v;
}

void p25_crypto_aes256_iv(const uint8_t mi[9], uint8_t iv[16])
{
    uint64_t lfsr = mi_seed(mi);
    for (int i = 0; i < 8; i++) iv[i] = mi[i];
    for (int i = 8; i < 16; i++) {
        uint8_t b = 0;
        for (int j = 0; j < 8; j++) {
            uint8_t bit = (uint8_t)(((lfsr >> 63) ^ (lfsr >> 61) ^ (lfsr >> 45) ^
                                     (lfsr >> 37) ^ (lfsr >> 26) ^ (lfsr >> 14)) & 1U);
            lfsr = (lfsr << 1) | bit;
            b = (uint8_t)((b << 1) | bit);
        }
        iv[i] = b;
    }
}

bool p25_crypto_algorithm_supported(uint8_t algid)
{
    return algid == P25_CRYPTO_ALG_AES256;
}

bool p25_crypto_key_read(uint16_t kid, uint8_t algid, p25_crypto_key_t *out)
{
    uint8_t data[P25_KEYS_MAX_BYTES];
    if (!out || algid != P25_CRYPTO_ALG_AES256 || kid == 0 ||
        (!custom_data_read(CUSTOM_DATA_TYPE_P25_KEYS, data, sizeof(data)) &&
         !custom_data_read(P25_KEYS_LEGACY_TYPE, data, sizeof(data))) ||
        data[0] != P25_KEYS_VERSION || data[1] > P25_KEYS_MAX) return false;
    for (uint8_t i = 0; i < data[1]; i++) {
        const uint8_t *r = &data[2 + i * P25_KEY_RECORD_BYTES];
        uint16_t record_kid = (uint16_t)((r[0] << 8) | r[1]);
        if (record_kid != kid || r[2] != algid || r[3] != 32) continue;
        memset(out, 0, sizeof(*out));
        memcpy(out->key, r + 4, 32);
        out->key_length = 32;
        out->algid = r[2];
        out->kid = record_kid;
        out->ready = true;
        return true;
    }
    return false;
}

bool p25_crypto_stream_init(p25_crypto_stream_t *stream, const p25_crypto_key_t *key, const uint8_t mi[9])
{
    uint8_t iv[16];
    if (!stream || !key || !mi || !key->ready || key->algid != P25_CRYPTO_ALG_AES256 || key->key_length != 32) {
        return false;
    }
    p25_crypto_aes256_iv(mi, iv);
    nxdn_aes_ofb_reset_block(&stream->aes, key->key, 32, iv);
    stream->bits = 0;
    stream->ready = true;
    p25_crypto_stream_skip_bytes(stream, P25_CRYPTO_AES_VOICE_OFFSET_BYTES);
    return true;
}

void p25_crypto_stream_skip_bytes(p25_crypto_stream_t *stream, uint32_t bytes)
{
    if (!stream || !stream->ready) return;
    for (uint32_t i = 0; i < bytes * 8U; i++) {
        (void)p25_crypto_stream_next(stream);
    }
}

bool p25_crypto_stream_xor_imbe(p25_crypto_stream_t *stream, uint8_t u88[88])
{
    if (!stream || !stream->ready || !u88) return false;
    for (uint32_t i = 0; i < 88; i++) {
        u88[i] ^= p25_crypto_stream_next(stream);
    }
    return true;
}

uint8_t p25_crypto_stream_next(p25_crypto_stream_t *stream)
{
    if (!stream || !stream->ready) return 0;
    stream->bits++;
    return nxdn_aes_ofb_next(&stream->aes);
}
