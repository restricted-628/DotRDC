#ifndef DOTR_C400_FTRV_H
#define DOTR_C400_FTRV_H

#include "dreamcast/c400_draw.h"

/* Four in-place XYZW floats per vertex, one aligned column-major matrix,
 * and a disjoint XYZW offset. Restores the caller's XMTRX before returning. */
void dotr_c400_transform_quad(void *corners, const void *matrix, const void *delta);

/* The authored opening builds a Z-only rotation and centered square.
 * Write the four packed coordinates in submission order. */
void dotr_c400_pack_xy(dotr_c400_quad_t *quad, const float matrix[4][4],
                      float half, float center_x, float center_y);

#endif
