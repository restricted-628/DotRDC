#ifndef DOTR_EFFECT_QUAD_H
#define DOTR_EFFECT_QUAD_H

#include "dreamcast/geom_transform.h"

/* One SH4ZAM matrix load for all adjacent corners. The point transform
 * supplies W=1 and restores XMTRX before returning to the overlay. */
typedef float dotr_effect_quad_t[4][4];

static inline void dotr_effect_square_points(dotr_effect_quad_t v, float x, float y,
                                             float z, float radius) {
    const float left = x - radius, right = x + radius;
    const float top = y + radius, bottom = y - radius;
    for (unsigned i = 0; i < 4; ++i) {
        v[i][0] = i & 1 ? right : left;
        v[i][1] = i & 2 ? bottom : top;
        v[i][2] = z;
    }
}

/* Same bounds and reciprocal order as dotr_effect_project_xy. Outputs
 * are private to the pending draw and only valid on full acceptance. */
static inline int dotr_effect_quad_xy(const dotr_effect_quad_t v, float x[4],
                                      float y[4], float *w) {
    for (unsigned i = 0; i < 4; ++i) {
        const float q = 1.0f / v[i][3];
        const float sx = v[i][0] * q, sy = v[i][1] * q, z = v[i][2] * q;
        if (!(sx >= 0 && sx <= 4095 && sy >= 0 && sy <= 4095 && z >= 1 && z <= 16777215))
            return 0;
        x[i] = sx;
        y[i] = sy;
        if (w) w[i] = v[i][3];
    }
    return 1;
}

static inline int dotr_effect_square(const void *view, float x, float y, float z,
                                     float radius, float sx[4], float sy[4], float w[4]) {
    _Alignas(16) dotr_effect_quad_t points;
    dotr_effect_square_points(points, x, y, z, radius);
    dotr_geom_transform_points(points, view, points, 4);
    return dotr_effect_quad_xy(points, sx, sy, w);
}
#endif
