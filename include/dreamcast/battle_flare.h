#ifndef DOTR_BATTLE_FLARE_H
#define DOTR_BATTLE_FLARE_H

#include "dreamcast/model_shot.h"
#include <stddef.h>

/* Shared Afx04 draw. The in-place timer/anchor and velocity fields remain
 * in the overlay. Only the projected fan and a snapshot key survive it. */
int dotr_battle_flare_draw(void *emitters, int count);

typedef struct {
    uint16_t x, y;                  /* viewport sixteenths */
    uint32_t depth;
    uint8_t center[4], rim[4];      /* RGBA, 128 is unity */
    uint8_t mask, rings, scale, blend;
} dotr_flare_fan_t;

/* Each point is in sixteenths of a logical pixel. Destination edges
 * expand per ring, while the corresponding snapshot UVs stay fixed. */
typedef struct {
    int32_t x, y;
    uint16_t u, v;
} dotr_flare_point_t;

void dotr_flare_ring(const dotr_flare_fan_t *fan, unsigned ring,
                     dotr_flare_point_t rim[8]);

typedef struct {
    dotr_model_shot_sink_t sink;
    dotr_model_shot_key_t key;
    dotr_flare_fan_t *fans;
    size_t capacity, count;
    int error;
    unsigned phase;
} dotr_flare_capture_t;

/* One authored anchor at a time. The caller provides disjoint frame storage
 * and holds the source model, target and packet coverage through retirement. */
int dotr_flare_begin(dotr_flare_capture_t *frame, dotr_flare_fan_t *fans, size_t capacity,
                     const dotr_model_shot_sink_t *sink);
int dotr_flare_finish(dotr_flare_capture_t *frame, int invocation);

#endif
