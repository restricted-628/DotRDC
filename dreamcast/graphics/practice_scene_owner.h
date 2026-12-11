#ifndef DOTR_PRACTICE_SCENE_OWNER_H
#define DOTR_PRACTICE_SCENE_OWNER_H

#include "practice_field_marks.h"
#include "practice_opaque_stage.h"
#include "practice_stage_walls.h"

struct dotr_practice_scene_bindings;
typedef struct {
    dotr_practice_assets_t assets;
    struct dotr_practice_scene_bindings *bindings;
    uint32_t last_frame;
    int failure;
    bool closing;
} dotr_practice_scene_owner_t;

typedef struct {
    const dotr_practice_opaque_stage_t *stage;
    const dotr_practice_wall_binding_t *walls;
    const dotr_practice_mark_materials_t *marks;
    uint32_t generation;
    dotr_practice_stage_cache_t *stage_cache;
} dotr_practice_scene_frame_t;

/* Keep one zero-initialized owner on the scene thread. Setup passes the
 * original selected leaders. -ENOENT declines an unenrolled pair before
 * I/O. A successful claim owns the request until close has drained it. */
int dotr_practice_scene_begin(dotr_practice_scene_owner_t *owner, uint32_t medium,
                              dotr_model_verify_t verify, const int leaders[2]);

/* Called by the mode's readiness tick even when SzFile has no work. The
 * caller has already prepared the model slots and kept them hidden.
 * Returns 0 after uploads, render bindings and slot numeric state are
 * ready, -EAGAIN during admission or a sticky negative failure. */
int dotr_practice_scene_poll(dotr_practice_scene_owner_t *owner, uint32_t medium);
const dotr_practice_model_asset_t *dotr_practice_scene_model(const dotr_practice_scene_owner_t *owner,
                                                             unsigned slot);

/* Frame borrowers keep materials and all sampled textures alive through
 * bank replay and matching render retirement. Release takes the exact
 * generation. Acquisition never changes the game readiness flags. */
int dotr_practice_scene_acquire(dotr_practice_scene_owner_t *owner, uint32_t medium,
                                dotr_practice_scene_frame_t *out);
int dotr_practice_scene_release(dotr_practice_scene_owner_t *owner, uint32_t generation);

/* Remove gameplay admission before calling close. It stops acquisitions
 * immediately, and returns -EAGAIN while a range or frame borrows the
 * scene. Preserve the same owner across retries and media changes. */
int dotr_practice_scene_close(dotr_practice_scene_owner_t *owner);

#endif
