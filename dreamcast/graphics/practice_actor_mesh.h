#ifndef DOTR_PRACTICE_ACTOR_MESH_H
#define DOTR_PRACTICE_ACTOR_MESH_H

#include "practice_actor_slot.h"
#include "practice_model_draw.h"

typedef struct dotr_practice_actor_mesh dotr_practice_actor_mesh_t;

/* The slot must own private writable skeleton and skin spans exclusively.
 * Compact their joint indices in place before publishing the immutable draw.
 * The slot retains the bound mesh and sampled surfaces through frame release.
 * Board clip spans need only survive synchronous sampling, not packet replay.
 * Failed admission leaves *out untouched; discard private spans on failure. */
int dotr_practice_actor_mesh_open(dotr_practice_actor_mesh_t **out,
                                  const dotr_practice_actor_view_t *view,
                                  const pvr_poly_cxt_t *base);
const dotr_practice_model_draw_t *dotr_practice_actor_mesh_draw(const dotr_practice_actor_mesh_t *mesh);
const dotr_practice_model_draw_t *dotr_practice_actor_mesh_animated_draw(const dotr_practice_actor_mesh_t *mesh);
const dotr_practice_model_draw_t *dotr_practice_actor_mesh_phase(const dotr_practice_actor_mesh_t *mesh,
                                                               unsigned phase);
/* Only pair with this mesh's board_lod, never the full strips. */
const dotr_practice_actor_binding_t *dotr_practice_actor_board_skin(const dotr_practice_actor_mesh_t *mesh);
void dotr_practice_actor_mesh_close(dotr_practice_actor_mesh_t *mesh);

#endif
