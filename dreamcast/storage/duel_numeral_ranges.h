#ifndef DOTR_DUEL_NUMERAL_RANGES_H
#define DOTR_DUEL_NUMERAL_RANGES_H

#include "model_range.h"

enum {
    DOTR_DUEL_NUMERAL_PALETTE,
    DOTR_DUEL_NUMERAL_TEXTURE,
    DOTR_DUEL_NUMERAL_RANGE_COUNT,
    DOTR_DUEL_NUMERAL_FILE_BYTES = 4096,
    DOTR_DUEL_NUMERAL_PALETTE_BANK = 61,
    DOTR_DUEL_NUMERAL_WIDTH = 16,
    DOTR_DUEL_NUMERAL_HEIGHT = 256,
};

static const char dotr_duel_numeral_path[] = "UI/DUELNUM.PVR";
static const dotr_model_extent_t dotr_duel_numeral_ranges[DOTR_DUEL_NUMERAL_RANGE_COUNT] = {
    [DOTR_DUEL_NUMERAL_PALETTE] = {
        .offset = 0, .logical_bytes = 2048, .stored_bytes = 2048,
        .sha256 = {
            0xa9, 0xfa, 0x2e, 0x03, 0x17, 0x99, 0xd1, 0xb6,
            0xf6, 0x4e, 0x77, 0xde, 0xe8, 0x7a, 0xd0, 0x06,
            0x38, 0x99, 0x0e, 0x30, 0x1d, 0xe5, 0x8c, 0x9e,
            0x68, 0xcc, 0x23, 0x9b, 0x8e, 0xe9, 0xda, 0x52,
        },
    },
    [DOTR_DUEL_NUMERAL_TEXTURE] = {
        .offset = 2048, .logical_bytes = 2048, .stored_bytes = 2048,
        .sha256 = {
            0x66, 0xa2, 0xe7, 0xca, 0x7f, 0xc5, 0x11, 0x11,
            0x4d, 0xcc, 0x28, 0x4e, 0xc4, 0xe6, 0x8e, 0xb4,
            0xbe, 0x58, 0x4f, 0x4a, 0x80, 0x75, 0xec, 0x4f,
            0x78, 0xbe, 0x18, 0x11, 0xf5, 0xe4, 0x4a, 0x53,
        },
    },
};

#endif
