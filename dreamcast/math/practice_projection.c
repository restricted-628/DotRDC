#include "practice_projection.h"

#include <dc/sh4zam.h>

int dotr_practice_projection(pvr_frustum_t *out, const matrix_t *world_to_view,
                             float focal_x, float focal_y, float center_x, float center_y,
                             float left, float top, float right, float bottom,
                             float near_z, float far_z)
{
    matrix_t view_to_screen = {
        {focal_x, 0, 0, 0},
        {0, focal_y, 0, 0},
        {center_x, center_y, 0, 1},
        {0, 0, 0, 0}
    };
    matrix_t world_to_screen;
    shz_kos_matrix_compose_unchecked(&world_to_screen, &view_to_screen, world_to_view);
    return pvr_frustum_init(out, &world_to_screen, left, top, right, bottom, near_z, far_z);
}
