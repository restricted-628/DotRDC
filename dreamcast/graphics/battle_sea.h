#ifndef DOTR_BATTLE_SEA_H
#define DOTR_BATTLE_SEA_H
#include "battle_fields.h"
#include <sh4der_kos_world.h>

typedef enum {
    DOTR_SEA_FIVE_LAYERS,  /* authored offsets and opacities */
    DOTR_SEA_WAVES         /* single weighted sample with animated slopes */
} dotr_sea_style_t;

typedef struct {
    dotr_battle_mirror_t mirror;
    dotr_practice_draw_view_t camera;
    const dotr_practice_model_draw_t *ring, *ship;
    dotr_scene_model_frame_t pending;
    size_t offset, corners;
    unsigned layers;
    bool ready;
} dotr_battle_sea_t;

/* Zero initialize. Capture once per game draw into exclusive, borrowed frame
 * storage; the caller's byte counts stay unchanged until finish. Supply
 * simulation time in seconds (held during pause). Return the leased field's
 * immutable surface table for the reflected camera. 1 requests one reflected
 * RGB565 render from sea->mirror; 0 needs no render. Discard on error. */
int dotr_battle_sea_begin(dotr_battle_sea_t *sea, const dotr_battle_fields_t *owner,
                          uint32_t lease, dotr_practice_model_work_t *work,
                          const dotr_scene_model_frame_t *frame,
                          dotr_sea_style_t style, float seconds,
                          const dotr_scene_surface_t **surfaces);

/* Retry finish, never begin, while the exact producer is pending. Use the
 * full 640:448 view in the history's content rectangle, without scanout bars.
 * As with other retained fields, hold the history, slots and palette through
 * the last reader COMPLETE. Do not overwrite a sampled target on replay. */
int dotr_battle_sea_finish(dotr_battle_sea_t *sea, dotr_scene_model_frame_t *frame,
                           const sh4der_kos_trail_history_t *history,
                           sh4der_kos_frame_id_t expected, pvr_ptr_t destination);
#endif
