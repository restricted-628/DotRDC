#ifndef DOTR_PRACTICE_ACTOR_BINDING_H
#define DOTR_PRACTICE_ACTOR_BINDING_H

#include "retained_model_draw.h"

typedef struct {
    const void *skeleton, *skin, *bounds;
    size_t skeleton_bytes, skin_bytes, bounds_bytes;
    size_t node_count, sample_count;
} dotr_practice_actor_source_t;

typedef struct {
    retained_packed_model_t topology;
    const dotr_model_node_sphere_t *spheres;
    float translation_factor;
} dotr_practice_actor_binding_t;

/* Bind one authenticated MONSTER skin stream in Compact vertex order.
 * The input CPU spans and prepared material array are borrowed until
 * the actor is retired. The material owner may refresh the same array
 * between CPU draws. The array address and skin topology stay fixed.
 * A refused bind leaves the caller's previous view untouched. */
int dotr_practice_actor_bind(dotr_practice_actor_binding_t *out,
                              const dotr_practice_actor_source_t *source,
                              const dotr_model_material_t *materials, size_t material_count);

/* Once, immediately after a successful bind and before scheduling. The
 * caller owns the writable skeleton and skin exclusively. No pose, track,
 * material, node or sample order changes. Joint zero remains reserved. */
int dotr_practice_actor_compact_joints(retained_packed_model_t *packed,
                                       void *skeleton, void *skin);

/* Once after binding. The mesh owns the returned allocation, shared by
 * both texture variants. NULL keeps native sequential evaluation. */
retained_skin_run_t *dotr_practice_actor_schedule(retained_packed_model_t *packed);

#endif
