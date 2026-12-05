#ifndef DOTR_DUEL_FX_RANGES_H
#define DOTR_DUEL_FX_RANGES_H

#include "model_range.h"

enum {
    DOTR_DUEL_FX_PALETTE,
    DOTR_DUEL_FX_CLASH_0,
    DOTR_DUEL_FX_CLASH_1,
    DOTR_DUEL_FX_DEFEAT,
    DOTR_DUEL_FX_RANGE_COUNT,
    DOTR_DUEL_FX_FILE_BYTES = 83968,
    DOTR_DUEL_FX_STAGING_BYTES = 32768,
    DOTR_DUEL_FX_PALETTE_BANK = 3,
    DOTR_DUEL_FX_PALETTE_FIRST = 48,
    DOTR_DUEL_FX_PALETTE_COUNT = 33,
    DOTR_DUEL_FX_PALETTE_BYTES = 132
};

/* Pass one range to dotr_model_begin with a 32-byte aligned buffer.
 * Retain scratch until release after consumption or discard after retirement.
 * Only PALETTE_BYTES from the verified first sector belong in palette RAM. */
static const char dotr_duel_fx_path[] = "UI/DUELFX.PVR";

static const dotr_model_extent_t dotr_duel_fx_ranges[DOTR_DUEL_FX_RANGE_COUNT] = {
    [DOTR_DUEL_FX_PALETTE] = {
        .offset = 0, .logical_bytes = 2048, .stored_bytes = 2048,
        .sha256 = {
            0xc6, 0xdb, 0x10, 0xcb, 0x34, 0x1e, 0xeb, 0xd1,
            0x9a, 0x3e, 0x41, 0x48, 0x34, 0xe6, 0x8c, 0x34,
            0x44, 0x44, 0x40, 0xa3, 0x45, 0x51, 0xa5, 0x18,
            0x04, 0x1a, 0xd9, 0xd0, 0xad, 0x27, 0x75, 0xb7,
        },
    },
    [DOTR_DUEL_FX_CLASH_0] = {
        .offset = 2048, .logical_bytes = 32768, .stored_bytes = 32768,
        .sha256 = {
            0x51, 0xe9, 0x1e, 0xcd, 0x4e, 0xf4, 0x8e, 0xa2,
            0xa3, 0x8d, 0x67, 0x2f, 0x65, 0x44, 0x60, 0xe8,
            0x5e, 0x3c, 0xff, 0x8a, 0x1b, 0xc4, 0x5b, 0x25,
            0x8b, 0x40, 0x87, 0xf0, 0x2d, 0x5f, 0x71, 0x4a,
        },
    },
    [DOTR_DUEL_FX_CLASH_1] = {
        .offset = 34816, .logical_bytes = 32768, .stored_bytes = 32768,
        .sha256 = {
            0xf8, 0xa5, 0xe5, 0xec, 0xb1, 0x88, 0x28, 0x5d,
            0xce, 0x0b, 0xcc, 0xfb, 0x76, 0x0e, 0xe6, 0x89,
            0x92, 0x1e, 0x53, 0xe0, 0xb5, 0xbf, 0x7b, 0x0a,
            0x1c, 0x69, 0xc1, 0x38, 0xc5, 0x69, 0xad, 0x60,
        },
    },
    [DOTR_DUEL_FX_DEFEAT] = {
        .offset = 67584, .logical_bytes = 16384, .stored_bytes = 16384,
        .sha256 = {
            0xeb, 0xe3, 0xd5, 0x6b, 0x24, 0x46, 0x45, 0x7c,
            0x6c, 0x17, 0x40, 0x86, 0x51, 0xec, 0xf3, 0xd0,
            0x20, 0xc1, 0xde, 0xb1, 0xd3, 0xf8, 0x3b, 0x52,
            0xae, 0xf6, 0xd9, 0x1a, 0x4a, 0x65, 0x96, 0x2d,
        },
    },
};

static const uint32_t dotr_duel_fx_destination_offsets[DOTR_DUEL_FX_RANGE_COUNT] = {
    [DOTR_DUEL_FX_PALETTE] = 0,
    [DOTR_DUEL_FX_CLASH_0] = 0,
    [DOTR_DUEL_FX_CLASH_1] = 32768,
    [DOTR_DUEL_FX_DEFEAT] = 0,
};

#endif
