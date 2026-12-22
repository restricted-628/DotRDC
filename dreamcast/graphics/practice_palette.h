#ifndef DOTR_PRACTICE_PALETTE_H
#define DOTR_PRACTICE_PALETTE_H

#include "duel_hud_io.h"

#define DOTR_PRACTICE_PALETTE_PATH "UI/PRACPAL.PVR"

typedef struct {
    unsigned extent, bank;
    dotr_model_extent_t indices;
} dotr_indexed_actor_t;

/* Consecutive twiddled ARGB1555 images, covered by one range digest. */
typedef struct {
    unsigned extent;
    dotr_model_extent_t images;
} dotr_actor_pair_t;

/* Leaders identify the preferred lesson pairing, not a binding restriction.
 * The HUD holds both global banks for the selected extents until last replay. */
typedef struct dotr_practice_palette {
    int16_t leaders[2];
    unsigned pack_bytes;
    dotr_model_extent_t colors;
    const dotr_duel_hud_chunk_t *hud;
    const dotr_indexed_actor_t *actors;
    size_t count;
    const dotr_actor_pair_t *pairs;
    size_t pair_count;
} dotr_practice_palette_t;

#endif
