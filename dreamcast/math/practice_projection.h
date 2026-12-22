#ifndef DOTR_PRACTICE_PROJECTION_H
#define DOTR_PRACTICE_PROJECTION_H

#include <dc/pvr_frustum.h>

/* The caller owns the frame's matrix and frustum. Supply the authored
 * column-major view with positive forward Z, separate pixel focal scales,
 * viewport coordinates and a positive near/far view-Z interval. Use the
 * resulting frustum for both visibility and reciprocal-W projection. */
int dotr_practice_projection(pvr_frustum_t *out, const matrix_t *world_to_view,
                             float focal_x, float focal_y, float center_x, float center_y,
                             float left, float top, float right, float bottom,
                             float near_z, float far_z);

#endif
