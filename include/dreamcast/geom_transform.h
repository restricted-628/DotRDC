#ifndef DOTR_GEOM_TRANSFORM_H
#define DOTR_GEOM_TRANSFORM_H

/* The camera pose is orthonormal plus translation. Draw callers needing
 * both directions supply two distinct 16-float arrays. */
void dotr_camera_pose(float *pose, float *eye, float *direction, int roll);
void dotr_camera_pair(float *view, float *pose, float *eye, float *direction, int roll);

/* Transform count homogeneous vectors in forward order through an explicit
 * column-major matrix. Snapshot its four columns once. Exact or shifted
 * input/output aliasing follows the original per-vector load/store order.
 * The byte buffers need no additional alignment. Zero count touches nothing. */
void dotr_geom_transform_batch(void *out, const void *matrix, const void *src, int count);

/* Same 16-byte stride and aliasing rules for positions. Only XYZ is
 * consumed; add the translation directly instead of scaling it by 1. */
void dotr_geom_transform_points(void *out, const void *matrix, const void *src, int count);

/* Transform float-aligned vectors through the aligned current matrix.
 * The destination is disjoint from the matrix. Load all lanes of each
 * input before storing, in forward order. Borrow XMTRX for this call. */
void dotr_geom_transform_current_ftrv(void *out, const void *src, int count);

/* Long presentation batches only. FTRV may round differently: keep the
 * ordered helpers for game state. Borrow and restore XMTRX once per batch.
 * Matrix and streams may have byte alignment, as for the ordered entries. */
void dotr_geom_draw_vectors(void *out, const void *matrix, const void *src, int count);
void dotr_geom_draw_points(void *out, const void *matrix, const void *src, int count);

typedef struct {
    float sin, cos;
} dotr_geom_sincos_t;

/* Three wrapped 16-bit angles, one full turn per 65536 units. */
void dotr_geom_sincos_xyz(dotr_geom_sincos_t out[3], const int angles[3]);

#endif
