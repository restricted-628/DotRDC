#ifndef DOTR_PRACTICE_NORMAL_BINDING_H
#define DOTR_PRACTICE_NORMAL_BINDING_H

#include "normal_field_draw.h"
#include "practice_assets.h"

typedef struct {
    dotr_retained_field_mesh_t mesh;
    dotr_meadow_pose_t pose;
    dotr_retained_draw_source_t source;
    const dotr_model_pose_node_t *root;
    pvr_poly_hdr_t header;
    const pvr_poly_hdr_t *materials[24];
} dotr_practice_normal_binding_t;

/* Prepare once for the admitted slot-81 asset and pass state. The asset
 * lease must cover the life of the prepared binding. Keep it at the same
 * address, and rebuild it after changing either the asset or pass state. */
int dotr_practice_normal_prepare(dotr_practice_normal_binding_t *out,
                                 const dotr_practice_model_asset_t *model,
                                 const pvr_poly_cxt_t *base);
dotr_normal_field_draw_t dotr_practice_normal_draw(const dotr_practice_normal_binding_t *binding);

#endif
