#ifndef DOTR_PRACTICE_C603_H
#define DOTR_PRACTICE_C603_H

#include "dreamcast/c603_draw.h"
#include "dreamcast/duel_card_draw.h"
#include "retained_field.h"

typedef struct {
    dotr_field_packet_buffer_t *span;
    dotr_duel_effect_cards_t *cards;
    size_t start;
    float x, y;
    uint16_t keys[DOTR_C603_COLUMNS * DOTR_C603_ROWS];
    unsigned count;
    int error;
} dotr_practice_c603_t;

int dotr_practice_c603_begin(dotr_practice_c603_t *capture, dotr_field_packet_buffer_t *span,
                              dotr_duel_effect_cards_t *cards, float x, float y);
int dotr_practice_c603_finish(dotr_practice_c603_t *capture, int invocation);

#endif
