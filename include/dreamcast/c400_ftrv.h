#ifndef DOTR_C400_FTRV_H
#define DOTR_C400_FTRV_H

/* Four in-place XYZW floats per vertex, one aligned column-major matrix,
 * and a disjoint XYZW offset. Restores the caller's XMTRX before returning. */
void dotr_c400_transform_quad(void *corners, const void *matrix, const void *delta);

#endif
