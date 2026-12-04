#ifndef DOTR_DUEL_PANEL_RANGES_H
#define DOTR_DUEL_PANEL_RANGES_H

#include "model_range.h"

enum {
    DOTR_DUEL_PANEL_PALETTE,
    DOTR_DUEL_PANEL_DIGITS,
    DOTR_DUEL_PANEL_PORTRAITS,
    DOTR_DUEL_PANEL_RANGE_COUNT,
    DOTR_DUEL_PANEL_FILE_BYTES = 14336,
    DOTR_DUEL_PANEL_STAGING_BYTES = 8192,
    DOTR_DUEL_PANEL_PALETTE_BYTES = 16 * 4
};

/* Verified DUELPNL.PVR (SHA-256 a018628a416a784d6949505a839e90ecfcb2dd9885f810e64f652f1b7c79c0cb).
 * The palette extent verifies the whole sector. Only the first 64 bytes
 * are ARGB8888 entries. The portrait atlas contains the approved rows
 * 60 and 0 in left/right order; the caller validates actual row selection.
 * Pass one extent at a time to dotr_model_begin. Keep scratch through
 * release after consumption, or discard after request retirement. */
static const char dotr_duel_panel_path[] = "UI/DUELPNL.PVR";

static const dotr_model_extent_t dotr_duel_panel_ranges[DOTR_DUEL_PANEL_RANGE_COUNT] = {
    [DOTR_DUEL_PANEL_PALETTE] = {
        .offset = 0,
        .logical_bytes = 2048,
        .stored_bytes = 2048,
        .sha256 = {
            0x8b, 0x07, 0xb1, 0x16, 0x85, 0x4b, 0x19, 0xb8,
            0x1a, 0x2f, 0x51, 0x01, 0x44, 0x60, 0x72, 0x37,
            0x07, 0x72, 0x80, 0x4d, 0x5a, 0x48, 0xa9, 0x84,
            0xd0, 0x97, 0x14, 0x66, 0x7f, 0x75, 0x9c, 0xd9,
        },
    },
    [DOTR_DUEL_PANEL_DIGITS] = {
        .offset = 2048,
        .logical_bytes = 4096,
        .stored_bytes = 4096,
        .sha256 = {
            0xd1, 0x24, 0x86, 0x29, 0x7d, 0xe0, 0xb8, 0xd1,
            0x61, 0xb4, 0x9c, 0x84, 0x95, 0xe3, 0x98, 0xcb,
            0x32, 0x74, 0x9e, 0x5a, 0x4a, 0x28, 0xee, 0x7a,
            0x66, 0x7c, 0x88, 0x27, 0x4a, 0x63, 0xac, 0x9e,
        },
    },
    [DOTR_DUEL_PANEL_PORTRAITS] = {
        .offset = 6144,
        .logical_bytes = 8192,
        .stored_bytes = 8192,
        .sha256 = {
            0x4e, 0x23, 0x99, 0xac, 0xf8, 0xc6, 0x6f, 0x1f,
            0x45, 0x7c, 0x2e, 0x1e, 0x47, 0x20, 0x23, 0xe9,
            0x01, 0xa5, 0x01, 0x84, 0x5c, 0x75, 0x12, 0xbd,
            0x9d, 0xc8, 0xc9, 0xeb, 0xf3, 0x06, 0x0c, 0x56,
        },
    },
};

#endif
