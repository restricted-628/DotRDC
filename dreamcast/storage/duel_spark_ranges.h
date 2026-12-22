#ifndef DOTR_DUEL_SPARK_RANGES_H
#define DOTR_DUEL_SPARK_RANGES_H

#include "model_range.h"

enum {
    DOTR_DUEL_SPARK_SIZE = 32, DOTR_DUEL_SPARK_BYTES = 1024,
    DOTR_DUEL_SPARK_OFFSET = 128, DOTR_DUEL_SPARK_PALETTE_FIRST = 224,
    DOTR_DUEL_SPARK_PALETTE_COUNT = 31, DOTR_DUEL_SPARK_FILE_BYTES = 2048,
};

static const char dotr_duel_spark_path[] = "UI/DUELSPRK.PVR";
static const dotr_model_extent_t dotr_duel_spark_extent = {
    .logical_bytes = DOTR_DUEL_SPARK_FILE_BYTES, .stored_bytes = DOTR_DUEL_SPARK_FILE_BYTES,
    .sha256 = {
        0x2e,0x38,0x69,0x3c,0xa4,0x58,0x5a,0xd9,0xb5,0x83,0x06,0x7b,0xeb,0x4a,0x87,0x21,
        0x58,0x3c,0xb3,0x09,0x97,0x81,0xb0,0x13,0x00,0x5e,0xa0,0xfc,0xfb,0x21,0x41,0x7e,
    },
};

#endif
