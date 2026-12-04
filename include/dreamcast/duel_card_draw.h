#ifndef DOTR_DUEL_CARD_DRAW_H
#define DOTR_DUEL_CARD_DRAW_H

#include <stdint.h>
#include <stdbool.h>

enum { DOTR_HAND_CARD_COUNT = 6, DOTR_CARD_CORNERS = 10, DOTR_CARD_REQUEST_COUNT = 32 };
enum dotr_duel_card_face {
    DOTR_CARD_BLANK, DOTR_CARD_CONCEALED, DOTR_CARD_BACK, DOTR_CARD_FACE
};

typedef struct {
    uint16_t picture, alternate_picture, name, attack, defense;
    uint8_t face, skin, level, attribute;
    uint8_t large, show_stats, tint_mode, tint[4];
} dotr_duel_card_material_t;

typedef struct {
    float x, y, reciprocal_w, u, v;
    uint32_t argb;
} dotr_duel_card_corner_t;

typedef struct {
    dotr_duel_card_material_t material;
    dotr_duel_card_corner_t corners[DOTR_CARD_CORNERS];
    uint8_t count;
} dotr_duel_card_draw_t;

typedef struct {
    dotr_duel_card_draw_t cards[DOTR_HAND_CARD_COUNT];
    uint8_t count;
} dotr_duel_hand_draw_t;

/* Scene-thread capture. Source is the authored card resource (or NULL),
 * node is the result of the authored card-pose and clip routines. */
int dotr_duel_capture_card_draw(const void *source, const void *node, dotr_duel_card_draw_t *out);

/* Call once at the original hand draw point after applying the game view.
 * The capture owns its values and borrows no game object or picture. */
int dotr_duel_capture_hand_draw(dotr_duel_hand_draw_t *out);

/* Capture in the original request order at the card layer. The authored
 * request supplies its own position or uses the live cell height and
 * terrain offsets. On failure count remains unchanged and the caller
 * discards any partially captured array. */
int dotr_duel_capture_card_requests(dotr_duel_card_draw_t *cards, unsigned capacity,
                                   unsigned *count);

#endif
