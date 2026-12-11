#ifndef DOTR_MODEL_TRAILS_H
#define DOTR_MODEL_TRAILS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Saved values, not pointers into a model or the effect work window. */
typedef struct {
    float position[4];
    int32_t local_rotation[4], rotation[4];
    float scale[4];
} dotr_trail_transform_t;

typedef struct {
    dotr_trail_transform_t transform;
    struct { float speed, frame, weight; } motion[2];
    int8_t clip[2];
    uint8_t rgba[4]; /* native RGBA, in the game's 0..128 gain convention */
    uint8_t model, blend;
} dotr_model_trail_t;

enum { DOTR_MODEL_TRAIL_LIMIT = 31 };
typedef struct {
    const dotr_model_trail_t *poses;
    unsigned count;
    int boundary;
    bool captured;
} dotr_model_trail_pass_t;

/* One zero-initialized pass per authored invocation, not per model lifetime.
 * -1 captures alternate trails; 0..83 captures this model's ordinary trails.
 * Storage is caller-owned and disjoint from pass and game state. ENOSPC has
 * no side effects. Once captured, the same pass/storage can be retried without
 * ticking a timer or sampling the current pool again. A new call boundary,
 * even in the same frame, gets its own pass. No allocation or device access. */
int dotr_szmodel_take_trails(int boundary, dotr_model_trail_pass_t *pass,
                            dotr_model_trail_t *storage, size_t capacity);

#endif
