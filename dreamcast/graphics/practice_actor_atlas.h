#ifndef DOTR_PRACTICE_ACTOR_ATLAS_H
#define DOTR_PRACTICE_ACTOR_ATLAS_H

#include "practice_actor_assets.h"
#include "retained_field.h"
#include <errno.h>

/* Each sheet occupies one contiguous range of strips.
 * Its protected cells are not transposed and preserve the source width. */
static inline int dotr_actor_sheet_view(dotr_field_uv_range_t *out, const dotr_practice_actor_plan_t *plan,
                                       const dotr_actor_texture_plan_t *sheet, unsigned view) {
    const dotr_actor_atlas_t *atlas = sheet->atlas;
    const dotr_actor_surface_extent_t *source = plan->surface + sheet->surface;
    if(!atlas || atlas->span_count != 1 || view >= atlas->view_count ||
       atlas->views[view].transpose || source->width != atlas->side)
        return -EBADMSG;
    float scale = 1.0f / atlas->side;
    out->first = atlas->spans[0].first;
    out->end = atlas->spans[0].end;
    out->du = atlas->views[view].u * scale;
    out->dv = atlas->views[view].v * scale;
    out->scale_v = source->height * scale;
    return 0;
}

#endif
