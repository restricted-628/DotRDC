#ifndef DOTR_GEOM_TRANSFORM_H
#define DOTR_GEOM_TRANSFORM_H

/* Transform count homogeneous vectors in forward order through an explicit
 * column-major matrix. Snapshot its four columns once. Exact or shifted
 * input/output aliasing follows the original per-vector load/store order.
 * The byte buffers need no additional alignment. Zero count touches nothing. */
void dotr_geom_transform_batch(void *out, const void *matrix, const void *src, int count);

typedef struct {
    float sin, cos;
} dotr_geom_sincos_t;

/* Three wrapped 16-bit angles, one full turn per 65536 units. */
void dotr_geom_sincos_xyz(dotr_geom_sincos_t out[3], const int angles[3]);

#endif
