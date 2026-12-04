#ifndef DOTR_GEOM_TRANSFORM_H
#define DOTR_GEOM_TRANSFORM_H

/* Transform count homogeneous vectors in forward order through an explicit
 * column-major matrix. Snapshot its four columns once. Exact or shifted
 * input/output aliasing follows the original per-vector load/store order.
 * The byte buffers need no additional alignment. Zero count touches nothing. */
void dotr_geom_transform_batch(void *out, const void *matrix, const void *src, int count);

#endif
