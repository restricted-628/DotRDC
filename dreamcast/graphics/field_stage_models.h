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

enum {
    DOTR_STAGE_MODEL_CAPACITY = 3 + 2 * 2, /* three stage slots, two poses per side */
    DOTR_STAGE_WALL_FIRST = 3, DOTR_STAGE_WALL_COUNT = 2,
    DOTR_STAGE_WALL_CAPACITY = DOTR_STAGE_WALL_COUNT * 2,
};

/* The composer uses the base order after terrain and the sorted wall
 * order at the authored after-stage boundary. The board line has its own
 * producer after the walls. Return the number of placements written. */
int dotr_duel_capture_stage_models(dotr_stage_model_placement_t out[static DOTR_STAGE_MODEL_CAPACITY]);
int dotr_duel_capture_stage_walls(dotr_stage_model_placement_t out[static DOTR_STAGE_WALL_CAPACITY]);

#endif
