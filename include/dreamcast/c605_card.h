#ifndef DOTR_C605_CARD_H
#define DOTR_C605_CARD_H

#include <stdint.h>

typedef struct {
    uint16_t x[4], y[4];
    uint16_t rows;
    uint8_t gain;
} dotr_c605_erase_t;

/* The overlay retains neither the temporary node nor the face pointer. */
void dotr_practice_c605_card(const void *source, const void *node, const dotr_c605_erase_t *erase);
void dotr_duel_effect_card_session(void);

#endif
