#ifndef DOTR_PRACTICE_C605_FLAKES_H
#define DOTR_PRACTICE_C605_FLAKES_H

#include "retained_field.h"
#include "dreamcast/duel_card_draw.h"

typedef struct {
    pvr_sprite_hdr_t cells[8];
    pvr_poly_hdr_t flame;
} dotr_practice_c605_materials_t;

typedef struct {
    const dotr_practice_c605_materials_t *materials;
    dotr_duel_effect_cards_t *cards;
    dotr_field_packet_buffer_t *span;
    uint8_t *next, *end;
    size_t original_bytes, remaining;
    float origin_x, origin_y;
    unsigned cell, gain, count, flames;
    enum { C605_NO_RUN, C605_FLAKE_RUN, C605_FLAME_RUN } run;
    int error;
} dotr_practice_c605_flakes_t;

/* The eight headers all borrow addresses in one existing 128x64 DUELFX
 * surface. Keep its render generation through the last sample. */
int dotr_practice_c605_flakes_bind(dotr_practice_c605_materials_t *out,
                                   const pvr_txr_surface_t *defeat);
/* Capture zero-key flake and flame emissions in one run. The caller
 * owns span until finish and orders any other C605 primitives with it. */
int dotr_practice_c605_flakes_begin(dotr_practice_c605_flakes_t *capture,
                                    const dotr_practice_c605_materials_t *materials,
                                    dotr_field_packet_buffer_t *span, float origin_x, float origin_y);
/* Attach the two-card bank before invoking a native card-capable member.
 * The sorted anchor precedes the particles in this capture. */
int dotr_practice_c605_capture_cards(dotr_practice_c605_flakes_t *capture, dotr_duel_effect_cards_t *cards);
int dotr_practice_c605_flakes_finish(dotr_practice_c605_flakes_t *capture, int invocation);

#endif
