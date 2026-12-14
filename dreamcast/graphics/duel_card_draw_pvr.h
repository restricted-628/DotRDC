#ifndef DOTR_DUEL_CARD_DRAW_PVR_H
#define DOTR_DUEL_CARD_DRAW_PVR_H

#include <dc/pvr.h>
#include "dreamcast/duel_card_draw.h"

typedef struct {
    pvr_poly_hdr_t header;
    float inv_width, inv_height;
    uint16_t content_width, content_height;
    pvr_list_t list;
} dotr_duel_card_binding_t;

/* Bind a finished card canvas under the caller's sample lease. The canvas
 * contains the authored skin, picture, labels, stats and tint when present.
 * Extend its right/bottom texel into padding for the original region clamp. */
int dotr_duel_card_bind(dotr_duel_card_binding_t *out, const pvr_txr_surface_t *canvas,
                       bool large, pvr_list_t list, bool depth_write);

/* Sample 64×128 field storage at the same normalized UVs as its
 * authored 256×512 source canvas. Only the texture detail changes. */
int dotr_duel_card_bind_field(dotr_duel_card_binding_t *out, const pvr_txr_surface_t *canvas,
                             pvr_list_t list, bool depth_write);
int dotr_duel_card_bind_reward(dotr_duel_card_binding_t *out, const pvr_txr_surface_t *canvas);

/* Keep source corner UV/color and reciprocal W through native submission.
 * The caller chooses the list/order and retains canvas custody through the
 * last replay and matching render COMPLETE. Failure preserves *written. */
/* A card drawn by an effect anchor has no depth write. The C605 erase
 * sprite replaces the destination with its source-alpha-scaled color. */
int dotr_duel_card_bind_effect(dotr_duel_card_binding_t *out, const pvr_txr_surface_t *canvas,
                              bool large, enum dotr_duel_card_draw_mode mode);

int dotr_duel_card_append(const dotr_duel_card_draw_t *card,
                          const dotr_duel_card_binding_t *binding,
                          void *packets, size_t capacity, size_t *written);

#endif
