#ifndef DOTR_DUEL_LEADER_BASE_DRAW_H
#define DOTR_DUEL_LEADER_BASE_DRAW_H

#include <dc/pvr.h>
#include "dreamcast/duel_leader_base.h"
#include "dreamcast/model_view.h"

typedef struct {
    pvr_poly_hdr_t fill, outline;
} dotr_duel_leader_material_t;

/* The scene supplies the address and palette bank under the same retained
 * loan used by the recorded card layer. Create once per texture address. */
int dotr_duel_leader_bind(dotr_duel_leader_material_t *out, pvr_ptr_t atlas,
                          unsigned bank, pvr_filter_mode_t filter, pvr_uv_clamp_t clamp);

/* Append both bases and the optional selected base to the ordered
 * card list. The selected card itself uses the native card canvas path. */
int dotr_duel_leader_append(const dotr_duel_leader_material_t *material,
                            const dotr_duel_leader_layer_t *layer,
                            const dotr_model_view_t *view, void *packets,
                            size_t capacity, size_t *written);

#endif
