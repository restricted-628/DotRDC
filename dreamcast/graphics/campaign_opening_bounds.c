#include "campaign_opening.h"
#include "campaign_opening_bounds.inc"

#define BOUNDS(slot) {dotr_opening_slot_##slot##_bounds, \
                      sizeof(dotr_opening_slot_##slot##_bounds) / sizeof(dotr_model_node_sphere_t)}

const dotr_model_node_sphere_t *dotr_campaign_opening_model_bounds(unsigned slot, size_t *count) {
    static const struct {
        const dotr_model_node_sphere_t *spheres;
        size_t count;
    } bindings[DOTR_CAMPAIGN_STONE_COUNT] = {
        BOUNDS(34), BOUNDS(35), BOUNDS(36), BOUNDS(37),
        BOUNDS(38), BOUNDS(39), BOUNDS(40), BOUNDS(41),
    };
    if(!count)
        return NULL;
    const unsigned index = slot - DOTR_CAMPAIGN_STONE_FIRST;
    if(index >= DOTR_CAMPAIGN_STONE_COUNT) {
        *count = 0;
        return NULL;
    }
    *count = bindings[index].count;
    return bindings[index].spheres;
}
