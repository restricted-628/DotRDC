#ifndef DOTR_MODEL_DIGEST_H
#define DOTR_MODEL_DIGEST_H

#include "sha256.h"
#include <string.h>

/* Keep a single callback identity in the AFS profile so the sector reader
 * can split large hashes without changing injected one-shot verifiers. */
#ifdef DOTR_DATA_AFS
int dotr_model_sha256(const void *data, size_t bytes, const uint8_t expected[32]);
#endif
#if !defined(DOTR_DATA_AFS) || defined(DOTR_DEFINE_MODEL_DIGEST)
#ifndef DOTR_DATA_AFS
static inline
#endif
int dotr_model_sha256(const void *data, size_t bytes, const uint8_t expected[32]) {
    ovl_sha256_t hash;
    uint8_t actual[32];
    ovl_sha256_init(&hash);
    ovl_sha256_update(&hash, data, bytes);
    ovl_sha256_final(&hash, actual);
    return !memcmp(actual, expected, sizeof(actual));
}
#endif

#endif
