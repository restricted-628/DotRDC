#ifndef DOTR_DUEL_CARD_DRAW_PVR_H
#define DOTR_DUEL_CARD_DRAW_PVR_H

#include <dc/pvr.h>
#include "dreamcast/duel_card_draw.h"

typedef struct {
    pvr_poly_hdr_t header;
    float inv_width, inv_height;
    uint16_t content_width, content_height;
    pvr_list_t list;
    uint32_t offset_rgb;
} dotr_duel_card_binding_t;

/* The selected hand card pulses additively over a uniformly shaded face.
 * Keep the source draw immutable across retries. The texture then matches
 * its warm, unselected version and only the vertex offset changes. */
static inline const dotr_duel_card_material_t *dotr_hand_texture(
        const dotr_duel_card_draw_t *draw, dotr_duel_card_material_t *base, uint32_t *offset) {
    const dotr_duel_card_material_t *m = &draw->material;
    *offset = 0;
    if(draw->mode != DOTR_CARD_HAND_FOREGROUND || m->large ||
       m->tint_mode != 1 || !m->tint[3] || draw->count != 4)
        return m;
    const unsigned shade = draw->corners[0].argb & 0xffffffu;
    if(shade != 0xffffffu && shade != 0x808080u)
        return m;
    for(unsigned i = 1; i < 4; ++i)
        if((draw->corners[i].argb & 0xffffffu) != shade)
            return m;

    /* The deal dims the selected card. PVR adds the offset after
     * modulation, so dim the pulse too. Round the 5-bit canvas increment
     * to 8 bits before scaling by 128/255. Bright texels now saturate
     * after filtering and modulation, as on the undimmed path. */
    for(unsigned i = 0; i < 3; ++i) {
        unsigned delta = (m->tint[i] * m->tint[3]) >> 10;
        if(delta > 31) delta = 31;
        unsigned channel = (delta << 3) | (delta >> 2);
        if(shade == 0x808080u)
            channel = (channel + 1) >> 1;
        *offset = (*offset << 8) | channel;
    }
    *base = *m;
    base->tint_mode = 0;
    return base;
}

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
