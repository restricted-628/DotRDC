#ifndef DOTR_MODEL_DIGEST_H
#define DOTR_MODEL_DIGEST_H

#include "sha256.h"
#include <string.h>

static inline int dotr_model_sha256(const void *data, size_t bytes, const uint8_t expected[32]) {
    dotr_ram_sha256_t hash;
    uint8_t actual[32];
    dotr_ram_sha256_init(&hash);
    dotr_ram_sha256_update(&hash, data, bytes);
    dotr_ram_sha256_final(&hash, actual);
    return !memcmp(actual, expected, sizeof(actual));
}
#endif
