#ifndef DOTR_C604_GLOW_H
#define DOTR_C604_GLOW_H

#include "dreamcast/c604_spark.h"

enum dotr_c604_glow_kind {
    DOTR_C604_QUAD_SPARK, DOTR_C604_QUAD_ROTATED, DOTR_C604_QUAD_RING,
    DOTR_C604_QUAD_RADIAL0, DOTR_C604_QUAD_RADIAL1, DOTR_C604_QUAD_SLASH, DOTR_C604_QUAD_ACTIVATION_RING,
    DOTR_C604_QUAD_CREST, DOTR_C604_QUAD_BOARD0, DOTR_C604_QUAD_BOARD1, DOTR_C604_QUAD_COUNT,
};

void dotr_practice_c604_slash(const dotr_c604_spark_t *quad, uint8_t r, uint8_t g, uint8_t b);
void dotr_practice_c604_glow(enum dotr_c604_glow_kind kind, const dotr_c604_spark_t *quad);

#endif
