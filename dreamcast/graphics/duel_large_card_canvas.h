#ifndef DOTR_DUEL_LARGE_CARD_CANVAS_H
#define DOTR_DUEL_LARGE_CARD_CANVAS_H

#include "duel_card_canvas.h"

enum {
    DOTR_LARGE_CARD_WIDTH = 256, DOTR_LARGE_CARD_ROWS = 368, DOTR_LARGE_CARD_HEIGHT = 512,
    DOTR_LARGE_CARD_WORDS = DOTR_LARGE_CARD_WIDTH * DOTR_LARGE_CARD_HEIGHT,
    DOTR_LARGE_CARD_BADGE_WORDS = 16 * 16 + 9 * 24 * 24,
    DOTR_LARGE_CARD_DIGIT_BYTES = 12 * 242,
};

typedef struct {
    const uint16_t *badge_words;
    const uint8_t *digit_masks;
    const uint8_t *name_mask;
    size_t name_bytes;
    uint16_t name_message, name_width;
} dotr_duel_large_card_detail_t;

/* Apply one verified row-major skin extent directly to the final twiddled
 * surface. The caller admits all 368 rows before finishing. A single read
 * scratch can be reused between extents. */
int dotr_duel_large_card_skin(uint16_t *canvas, size_t words, unsigned first_row, unsigned row_count,
                             const uint8_t *indices, size_t bytes, const uint16_t palette[256]);

/* Compose the original 256×368 face. The caller supplies the exact
 * selected PICTURE row and the verified host-prepared detail masks.
 * Concealed, back and blank faces use the already admitted skin alone. */
int dotr_duel_large_card_finish(uint16_t *canvas, size_t words, const dotr_duel_card_material_t *material,
                               const dotr_duel_card_art_view_t *art, const dotr_duel_large_card_detail_t *detail);

#endif
