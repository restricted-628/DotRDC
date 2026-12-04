#include "field_model_bounds.h"
#include "practice_field_bounds.inc"

const dotr_model_node_sphere_t *dotr_practice_field_root(unsigned slot) {
    if(slot < 5)
        return &dotr_practice_stage_sphere[slot];
    if(slot >= 74 && slot < 84)
        return &dotr_practice_terrain_sphere[slot - 74];
    return NULL;
}
