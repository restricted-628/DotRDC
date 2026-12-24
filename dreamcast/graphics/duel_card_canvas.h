#ifndef DOTR_DUEL_CARD_CANVAS_H
#define DOTR_DUEL_CARD_CANVAS_H

#include <stddef.h>
#include "dreamcast/duel_card_draw.h"

enum {
    DOTR_SMALL_CARD_WIDTH = 128, DOTR_SMALL_CARD_HEIGHT = 256,
    DOTR_SMALL_CARD_WORDS = DOTR_SMALL_CARD_WIDTH * DOTR_SMALL_CARD_HEIGHT,
    DOTR_CARD_SKIN_BYTES = DOTR_SMALL_CARD_WORDS,
    DOTR_CARD_ART_BYTES = 18432,
};

typedef struct {
    const uint8_t *pixels;
    const uint16_t *palette;
    uint8_t face, skin;
    bool cropped; /* In-place face frame with whole covered tiles removed. */
} dotr_duel_card_skin_view_t;

typedef struct {
    const uint8_t *payload;
    size_t bytes;
    uint16_t row;
} dotr_duel_card_art_view_t;

/* Assemble one small card into a native twiddled ARGB1555 canvas.
 * The skin is a verified exact crop and its matching 256-entry ARGB1555
 * palette. Physical backs carry their own face route and palette.
 * The optional picture is the exact 128x128 gallery payload; its row
 * must be the selected native-resident alternate or the normal picture.
 * A visible face waits for picture admission before writing its canvas.
 * Pose and viewport changes reuse the already composed texture. A verified
 * padded CARDSKIN crop can occupy the first 32 KiB of canvas before in-place
 * expansion. Pass a separate view for skin sources without transparent padding. */
int dotr_duel_small_card_canvas(uint16_t *canvas, size_t words,
                                 const dotr_duel_card_material_t *material,
                                 const dotr_duel_card_skin_view_t *skin,
                                 const dotr_duel_card_art_view_t *art);

#endif
