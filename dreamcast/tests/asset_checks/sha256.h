/* Test-only asset checks, from restricted-628/KallistiOS 54250fce, addons/libOVL.
   Copyright (C) 2026 Joseph Black
*/
#ifndef DOTR_TEST_SHA256_H
#define DOTR_TEST_SHA256_H

#include <stddef.h>
#include <stdint.h>

typedef struct dotr_ram_sha256 {
    uint32_t state[8];
    uint64_t bytes;
    uint8_t block[64];
    size_t used;
} dotr_ram_sha256_t;

/* Standalone integrity fixtures only. Not part of the game or SDK. */
void dotr_ram_sha256_init(dotr_ram_sha256_t *hash);
void dotr_ram_sha256_update(dotr_ram_sha256_t *hash, const void *data, size_t bytes);
void dotr_ram_sha256_final(dotr_ram_sha256_t *hash, uint8_t digest[32]);

#endif
