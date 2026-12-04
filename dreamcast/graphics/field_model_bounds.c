#include "field_model_bounds.h"
typedef struct {
    const dotr_model_node_sphere_t *nodes;
    size_t count;
} practice_sphere_range_t;

#include "practice_field_bounds.inc"

const dotr_model_node_sphere_t *dotr_practice_field_root(unsigned slot) {
    if(slot < 5)
        return &dotr_practice_stage_sphere[slot];
    if(slot >= 74 && slot < 84)
        return &dotr_practice_terrain_sphere[slot - 74];
    if(slot == 5 || slot == 6)
        return dotr_practice_leader_ranges[slot - 5].nodes;
    return NULL;
}

const dotr_model_node_sphere_t *dotr_practice_field_nodes(unsigned slot, size_t *count) {
    if(!count)
        return NULL;
    const practice_sphere_range_t *range;
    if(slot < 5)
        range = &dotr_practice_stage_ranges[slot];
    else if(slot >= 74 && slot < 84)
        range = &dotr_practice_terrain_ranges[slot - 74];
    else if(slot == 5 || slot == 6)
        range = &dotr_practice_leader_ranges[slot - 5];
    else
        return NULL;
    if(!range->nodes)
        return NULL;
    *count = range->count;
    return range->nodes;
}
