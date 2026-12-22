#ifndef DOTR_BATTLE_GUST_CAPTURE_H
#define DOTR_BATTLE_GUST_CAPTURE_H
#include "dreamcast/battle_gust.h"
#include <stddef.h>

/* Corners follow source UV order: TL, TR, BL, BR. Keep unclamped gain;
 * material selection needs cell-local clamping and the model's opacity. */
typedef struct {
    uint16_t xy[4][2];
    uint8_t rgba[4], cell;
    uint32_t depth24, order;
} dotr_battle_gust_quad_t;

typedef struct {
    float view[16], lens_scale;
    dotr_battle_gust_quad_t *out;
    size_t capacity, used;
    int error;
} dotr_battle_gust_capture_t;

/* The frame owns this disjoint output until finish. Publish the returned
 * count only on success. The camera and lens are snapshotted once. */
int dotr_battle_gust_begin(dotr_battle_gust_capture_t *, dotr_battle_gust_quad_t *, size_t,
                           const float matrix[16], float screen_distance);
int dotr_battle_gust_finish(dotr_battle_gust_capture_t *, int invocation, size_t *count);
#endif
