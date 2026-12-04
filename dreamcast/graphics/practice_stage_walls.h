#ifndef DOTR_PRACTICE_STAGE_WALLS_H
#define DOTR_PRACTICE_STAGE_WALLS_H

#include "practice_model_draw.h"

enum { DOTR_PRACTICE_WALL_MODELS = 2, DOTR_PRACTICE_WALL_STRIPS = 3 };

typedef struct {
    dotr_practice_model_draw_t model[DOTR_PRACTICE_WALL_MODELS];
    pvr_poly_hdr_t headers[DOTR_PRACTICE_WALL_MODELS][DOTR_PRACTICE_WALL_STRIPS];
    const pvr_poly_hdr_t *materials[DOTR_PRACTICE_WALL_MODELS][DOTR_PRACTICE_WALL_STRIPS];
    bool bound;
} dotr_practice_wall_binding_t;

/* Prepare the authored translucent wall resources once under the scene's
 * group lease. Keep the binding at the same address while frames borrow it. */
int dotr_practice_stage_walls_bind(dotr_practice_wall_binding_t *out,
                                   const dotr_practice_assets_t *assets, uint32_t lease,
                                   const pvr_poly_cxt_t *base);

/* Capture the after-stage wall contribution. The owner selects the sorted
 * world span and submits the original board lines in their own pass. A
 * refused append leaves the packet extent and fog output unchanged. */
int dotr_practice_capture_stage_walls(const dotr_practice_wall_binding_t *walls,
                                      const dotr_practice_draw_view_t *view,
                                      dotr_practice_model_work_t *work,
                                      void *packets, size_t capacity, size_t *written,
                                      uint8_t fog_rgba[4]);

#endif
