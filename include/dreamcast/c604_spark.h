#ifndef DOTR_C604_SPARK_H
#define DOTR_C604_SPARK_H

#include <stdint.h>

typedef struct {
    uint16_t x[4], y[4];
    uint8_t gain;
} dotr_c604_spark_t;

void dotr_practice_c604_spark(const dotr_c604_spark_t *spark);

#endif
