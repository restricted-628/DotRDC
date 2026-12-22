#ifndef DOTR_C604_NUMERAL_H
#define DOTR_C604_NUMERAL_H

#include <stdint.h>

typedef struct {
    uint16_t left, top, right, bottom; /* GS 12.4 screen coordinates */
    uint16_t row;                     /* Pixel V in the cooked source crop */
    uint8_t gain;                     /* Authored 0..128 */
} dotr_c604_numeral_t;

void dotr_practice_c604_numeral(const dotr_c604_numeral_t *numeral);

#endif
