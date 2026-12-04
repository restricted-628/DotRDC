#ifndef DOTR_FIELD_STAGE_MODELS_H
#define DOTR_FIELD_STAGE_MODELS_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    float position[3];
    int rotation[3];
    unsigned char slot;
    bool use_position, use_rotation;
} dotr_stage_model_placement_t;

enum { DOTR_STAGE_MODEL_CAPACITY = 7, DOTR_STAGE_WALL_CAPACITY = 4 };

/* The composer uses the base order after terrain and the sorted wall
 * order at the authored after-stage boundary. The board line has its own
 * producer after the walls. These snapshots retain no asset or PVR state.
 * A full-capacity destination is required. Return -1 for invalid storage. */
int dotr_duel_capture_stage_models(dotr_stage_model_placement_t *out, size_t capacity);
int dotr_duel_capture_stage_walls(dotr_stage_model_placement_t *out, size_t capacity);

#endif
