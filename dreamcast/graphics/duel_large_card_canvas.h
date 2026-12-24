#ifndef DOTR_DUEL_LARGE_CARD_CANVAS_H
#define DOTR_DUEL_LARGE_CARD_CANVAS_H

#include "duel_card_canvas.h"

enum {
    DOTR_LARGE_CARD_WIDTH = 256, DOTR_LARGE_CARD_ROWS = 368, DOTR_LARGE_CARD_HEIGHT = 512,
    DOTR_LARGE_CARD_WORDS = DOTR_LARGE_CARD_WIDTH * DOTR_LARGE_CARD_HEIGHT,
    DOTR_LARGE_CARD_BADGE_WORDS = 16 * 16 + 9 * 24 * 24,
    DOTR_LARGE_CARD_BAND_ROWS = 128,
    DOTR_LARGE_CARD_BANDS = DOTR_LARGE_CARD_HEIGHT / DOTR_LARGE_CARD_BAND_ROWS,
    DOTR_LARGE_CARD_BAND_WORDS = DOTR_LARGE_CARD_WIDTH * DOTR_LARGE_CARD_BAND_ROWS,
    DOTR_LARGE_CARD_TILE_BYTES = DOTR_LARGE_CARD_BAND_WORDS * sizeof(uint16_t) / 2,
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

enum {
    DOTR_FIELD_CARD_WIDTH = 64, DOTR_FIELD_CARD_HEIGHT = 128,
    DOTR_FIELD_CARD_ROWS = DOTR_LARGE_CARD_ROWS / 4,
    DOTR_FIELD_CARD_WORDS = DOTR_FIELD_CARD_WIDTH * DOTR_FIELD_CARD_HEIGHT,
    DOTR_FIELD_RECORD_BYTES = 3072,
};

typedef struct {
    uint16_t palette[256];
    uint8_t indices[48*48], name[5*48], pad[16];
} dotr_field_face_t;
_Static_assert(sizeof(dotr_field_face_t) == DOTR_FIELD_RECORD_BYTES, "field face stride");

int dotr_duel_field_layers(uint16_t *canvas, const dotr_duel_card_material_t *material,
                           const dotr_field_face_t *face, const dotr_duel_card_art_view_t *override);

/* Add the live layers to a freshly loaded, pre-twiddled field base.
 * Sample the same source coordinates used by the host cooker. */
int dotr_duel_field_card_finish(uint16_t *canvas, size_t words, const dotr_duel_card_material_t *material,
                               const dotr_duel_card_art_view_t *art, const dotr_duel_large_card_detail_t *detail);

/* Only for a verified, unsampled field base with no dynamic layers. */
void dotr_duel_field_card_extend_vram(volatile uint32_t *texture);

/* Compose one band into two consecutive 32 KiB PVR tiles. The caller
 * uploads them to the returned byte offsets of one private 256×512
 * surface. Band 3 has no authored index rows. Keep read/detail views
 * through composition and keep tiles through upload retirement. */
int dotr_duel_large_card_band(uint16_t *tiles, size_t words, unsigned band, const uint8_t *indices,
                              size_t bytes, const uint16_t palette[256],
                              const dotr_duel_card_material_t *material, const dotr_duel_card_art_view_t *art,
                              const dotr_duel_large_card_detail_t *detail, size_t offsets[2]);

#endif
