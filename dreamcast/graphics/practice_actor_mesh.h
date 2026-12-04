#ifndef DOTR_PRACTICE_ACTOR_MESH_H
#define DOTR_PRACTICE_ACTOR_MESH_H

#include "practice_actor_slot.h"
#include "practice_model_draw.h"

typedef struct dotr_practice_actor_mesh dotr_practice_actor_mesh_t;

/* Compile the immutable base draw from the current verified asset view.
 * Hold the slot asset lease through mesh close and every frame that can
 * sample the bound surfaces. Failed admission leaves *out untouched. */
int dotr_practice_actor_mesh_open(dotr_practice_actor_mesh_t **out,
                                  const dotr_practice_actor_view_t *view,
                                  const pvr_poly_cxt_t *base);
const dotr_practice_model_draw_t *dotr_practice_actor_mesh_draw(const dotr_practice_actor_mesh_t *mesh);
const dotr_practice_model_draw_t *dotr_practice_actor_mesh_animated_draw(const dotr_practice_actor_mesh_t *mesh);
void dotr_practice_actor_mesh_close(dotr_practice_actor_mesh_t *mesh);

#endif
