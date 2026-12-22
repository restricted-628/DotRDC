#ifndef DOTR_CAMPAIGN_STARTER_H
#define DOTR_CAMPAIGN_STARTER_H

#include "dreamcast/duel_card_draw.h"

enum { DOTR_STARTER_CARDS = 3 };
typedef struct {
    uint16_t rows[DOTR_STARTER_CARDS];
    uint16_t decks[DOTR_STARTER_CARDS];
} dotr_campaign_starter_offer_t;


typedef struct {
    dotr_duel_card_draw_t draws[DOTR_STARTER_CARDS];
    uint16_t rows[DOTR_STARTER_CARDS];
    uint16_t decks[DOTR_STARTER_CARDS];
    uint8_t slots[DOTR_STARTER_CARDS];
    uint8_t count, highlighted;
} dotr_campaign_starter_frame_t;

/* Read all three name-derived slots in their original selection order.
 * Available during post-practice/skip dialogue before the first card tick.
 * This never advances the name entry, slide, input, or sound state. */
int dotr_campaign_starter_offer(dotr_campaign_starter_offer_t *out);

/* Capture before the three visual slide ticks. Keep this frame until all
 * portrait transfers and its retained packet bank retire. */
int dotr_campaign_starter_capture(dotr_campaign_starter_frame_t *out);
int dotr_duel_capture_starter_material(unsigned row, dotr_duel_card_material_t *out);
int dotr_duel_capture_starter_card(unsigned row, float x, float y, dotr_duel_card_draw_t *out);

#endif
