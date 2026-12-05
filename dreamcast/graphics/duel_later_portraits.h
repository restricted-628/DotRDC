#ifndef DOTR_DUEL_LATER_PORTRAITS_H
#define DOTR_DUEL_LATER_PORTRAITS_H

#include "model_range.h"

enum { DOTR_DUEL_LATER_PORTRAIT_BYTES = 16384 };
static const char dotr_duel_later_portrait_path[] = "UI/DUELPT2.PVR";

/* Each extent replaces only the enrolled pair in the existing 128 x 32 surface. */
static const struct {
    int16_t rows[2];
    dotr_model_extent_t extent;
} dotr_duel_later_portraits[] = {
    {
        .rows = {58, 0},
        .extent = {
            .offset = 0,
            .logical_bytes = 8192,
            .stored_bytes = 8192,
            .sha256 = {
                0x01, 0x30, 0xab, 0xf8, 0x2a, 0x4e, 0x19, 0x45,
                0xeb, 0x93, 0x3f, 0xed, 0x3b, 0x52, 0x8d, 0xfe,
                0x74, 0x95, 0xab, 0x41, 0x3d, 0x49, 0x11, 0xe4,
                0xb8, 0x3a, 0x4a, 0x68, 0x87, 0x89, 0xdd, 0xb4,
            },
        },
    },
    {
        .rows = {60, 21},
        .extent = {
            .offset = 8192,
            .logical_bytes = 8192,
            .stored_bytes = 8192,
            .sha256 = {
                0x47, 0xa6, 0x6b, 0xc7, 0xfb, 0x09, 0x87, 0xe0,
                0xd4, 0x55, 0x8c, 0x59, 0x8f, 0xce, 0x05, 0xa7,
                0x76, 0x6b, 0x6e, 0x7a, 0x69, 0xf3, 0xeb, 0xa1,
                0xe8, 0x97, 0x48, 0xf6, 0x13, 0x03, 0xb5, 0x86,
            },
        },
    },
};

#endif
