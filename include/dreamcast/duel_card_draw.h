#ifndef DOTR_DUEL_CARD_DRAW_H
#define DOTR_DUEL_CARD_DRAW_H

#include <stdint.h>
#include <stdbool.h>

enum { DOTR_HAND_CARD_COUNT = 6, DOTR_CARD_CORNERS = 10, DOTR_CARD_REQUEST_COUNT = 32,
       DOTR_RULE_CARD_COUNT = 2 };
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

enum dotr_duel_card_draw_mode {
    DOTR_CARD_BOARD_DRAW, DOTR_CARD_EFFECT_DRAW, DOTR_CARD_EFFECT_ERASE, DOTR_CARD_EFFECT_ADD,
    DOTR_CARD_HAND_FOREGROUND,
};

typedef struct {
    dotr_duel_card_material_t material;
    dotr_duel_card_corner_t corners[DOTR_CARD_CORNERS];
    uint8_t count, mode;
    bool settled; /* Only the unit's own stationary board request. */
} dotr_duel_card_draw_t;

/* One source order-table anchor, positioned within its retained field span. */
enum { DOTR_CLASH_CARD_COUNT = 2, DOTR_EFFECT_CARD_COUNT = 8 };
typedef struct {
    dotr_duel_card_draw_t cards[DOTR_EFFECT_CARD_COUNT];
    uint32_t offset;
    uint8_t count;
    bool fragments;
} dotr_duel_effect_cards_t;

typedef struct {
    dotr_duel_card_draw_t cards[DOTR_HAND_CARD_COUNT];
    uint8_t count;
} dotr_duel_hand_draw_t;

/* Card work is borrowed until the next pose on this game thread. A
 * convex quad clipped by six planes has at most ten corners. The 48-byte
 * stride is shared with the remaining module ABI, not a TA packet. */
typedef struct {
    float position[4];
    uint32_t reserved[2];
    uint8_t rgba[4];
    float weight, u, v;
    uint32_t padding[2];
} dotr_card_vertex_t;

int dotr_card_clip(int count, void *vertices, void *scratch);
typedef struct {
    float fx, fy, x, y;
} dotr_card_lens_t;
int dotr_rhview_card_lens(dotr_card_lens_t *lens);
int dotr_duel_card_world(void *node, int clip);
int dotr_duel_card_screen(void *node, int clip, float x, float y);

/* Capture view-space corners immediately after the pose. Only the
 * resulting draw survives reuse of the shared clip buffers. */
int dotr_duel_capture_card_draw(const void *source, const void *node, dotr_duel_card_draw_t *out);
/* Board and hand calls append only a complete, projectable card. */
int dotr_duel_capture_board_card(const void *source, const void *node, dotr_duel_card_draw_t *out);
void dotr_duel_report_card_skip(void);
int dotr_duel_capture_rule_card(const void *source, const void *node, dotr_duel_card_draw_t *out);
/* Compatibility boundary for already projected module vertices. */
int dotr_duel_capture_effect_card_draw(const void *source, const void *node, dotr_duel_card_draw_t *out);
/* Zero preserves perspective; otherwise use the authored 24-bit priority. */
int dotr_duel_capture_bound_card_draw(const dotr_duel_card_material_t *material, const void *node,
                                      unsigned depth, dotr_duel_card_draw_t *out);
int dotr_duel_capture_join_card(const void *source, float x, unsigned alpha, dotr_duel_card_draw_t *out);
/* Map victory animation. Zero means fully clipped; back-facing is blank. */
int dotr_duel_capture_map_reward(int side, int x, int rotation, dotr_duel_card_draw_t *out);
/* Returns two authored cards, zero when the join layer is idle, or an error. */
int dotr_duel_capture_join_cards(dotr_duel_card_draw_t cards[2]);
/* A treasure card or the five positions of a revealed hand. */
int dotr_duel_capture_popup_cards(dotr_duel_card_draw_t cards[5]);
int dotr_duel_capture_card_material(const void *source, const void *node, dotr_duel_card_material_t *out);

/* Call once at the original hand draw point after applying the game view.
 * The capture owns its values and borrows no game object or picture. */
int dotr_duel_capture_hand_draw(dotr_duel_hand_draw_t *out);
/* Lesson loading only: materials for the predictable opening cards, no draw. */
int dotr_duel_opening_hand(dotr_duel_hand_draw_t *out);
/* Already dealt, local cards only. Never draw or inspect the next deck card. */
unsigned dotr_duel_dealt_rows(uint16_t rows[5]);

/* Hand rules project their pair during ModeAct, before the effect manager.
 * Per-tick values only: no borrowed source pointers or cache loans. */
void dotr_rule_cards_begin_tick(void);
int dotr_rule_cards_snapshot(dotr_duel_card_draw_t out[DOTR_RULE_CARD_COUNT]);

/* Capture in the original request order at the card layer. The authored
 * request supplies its own position or uses the live cell height and
 * terrain offsets. On failure count remains unchanged and the caller
 * discards any partially captured array. */
int dotr_duel_capture_card_requests(dotr_duel_card_draw_t *cards, unsigned capacity,
                                   unsigned *count);

#endif
