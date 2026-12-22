#ifndef DOTR_PRACTICE_AFTERIMAGE_H
#define DOTR_PRACTICE_AFTERIMAGE_H
#include <stddef.h>
#include "dreamcast/duel_card_draw.h"

typedef struct {
    dotr_duel_effect_cards_t *cards;
    dotr_duel_card_material_t material;
    bool bound, session;
    int error;
} dotr_practice_afterimage_t;

int dotr_practice_afterimage_begin(dotr_practice_afterimage_t *, dotr_duel_effect_cards_t *, size_t offset);
int dotr_practice_afterimage_finish(dotr_practice_afterimage_t *, int status);
#endif
