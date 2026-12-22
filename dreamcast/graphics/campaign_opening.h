#ifndef DOTR_CAMPAIGN_OPENING_H
#define DOTR_CAMPAIGN_OPENING_H

#include "scene_models.h"

enum { DOTR_CAMPAIGN_STONE_FIRST = 34, DOTR_CAMPAIGN_STONE_COUNT = 8 };

typedef dotr_scene_model_frame_t dotr_campaign_opening_frame_t;

/* Metadata only. The world owns both the immutable model bindings and
 * the opaque scratch bytes, never a pointer into a released replay bank. */
typedef struct {
    const dotr_practice_model_draw_t *model;
    dotr_retained_draw_inputs_t input;
    int rotation[3];
    size_t offset, bytes;
} dotr_stone_span_t;

typedef struct {
    dotr_practice_draw_view_t view;
    dotr_stone_span_t slots[DOTR_CAMPAIGN_STONE_COUNT];
    unsigned valid;
} dotr_stone_cache_t;

/* Use with the authenticated cooked slot. The root belongs to the
 * original RH0 node order, which was checked against the cooked skeleton. */
const dotr_model_node_sphere_t *dotr_campaign_opening_model_bounds(unsigned slot, size_t *count);

/* The caller has applied the game view and holds the admitted model set
 * through replay and render retirement. Capture once on the game thread.
 * This prepares the base layer. Append effects and window layers later. */
int dotr_campaign_opening_capture(dotr_campaign_opening_frame_t *frame,
    const dotr_practice_model_draw_t *const models[DOTR_CAMPAIGN_STONE_COUNT],
    dotr_practice_model_work_t *work, bool draw_models, dotr_stone_cache_t *cache);

#endif
