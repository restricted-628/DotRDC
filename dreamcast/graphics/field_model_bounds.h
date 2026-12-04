#ifndef DOTR_FIELD_MODEL_BOUNDS_H
#define DOTR_FIELD_MODEL_BOUNDS_H

#include "dreamcast/model_pose.h"

/* Original root sphere for MODEL group 0/set 0 or 6/set 0. The practice
 * owner uses it only with the matching verified model and publishes it
 * before making the slot visible. Leader and other sets have separate data. */
const dotr_model_node_sphere_t *dotr_practice_field_root(unsigned slot);

/* Full authored traversal, including the root and nodes with no exported
 * joint. Return NULL for other sets. On refusal leave count unchanged. */
const dotr_model_node_sphere_t *dotr_practice_field_nodes(unsigned slot, size_t *count);

#endif
