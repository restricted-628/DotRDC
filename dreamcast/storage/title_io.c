#include "dreamcast/title_state.h"
#ifdef DOTR_TEST_ASSET_HASHES
#include "sha256.h"
#endif

#include <string.h>

int dotr_title_state_matches(const void *data, size_t bytes) {
#ifndef DOTR_TEST_ASSET_HASHES
    return data && bytes == DOTR_TITLE_STATE_BYTES;
#else
    static const uint8_t expected[32] = {
        0x4d, 0xc0, 0xc0, 0xbf, 0xbc, 0x76, 0xc5, 0x02,
        0x16, 0x15, 0x00, 0xd4, 0xf7, 0x5a, 0x6f, 0x38,
        0x17, 0x2e, 0x9d, 0x7d, 0x17, 0x6e, 0x5b, 0x79,
        0x6b, 0x46, 0x60, 0xa2, 0xfa, 0x8f, 0x86, 0xa3,
    };
    if(!data || bytes != DOTR_TITLE_STATE_BYTES)
        return 0;
    dotr_ram_sha256_t hash;
    uint8_t actual[32];
    dotr_ram_sha256_init(&hash);
    dotr_ram_sha256_update(&hash, data, bytes);
    dotr_ram_sha256_final(&hash, actual);
    return memcmp(actual, expected, sizeof(actual)) == 0;
#endif
}
