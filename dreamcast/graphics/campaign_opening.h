#ifndef DOTR_CAMPAIGN_OPENING_H
#define DOTR_CAMPAIGN_OPENING_H

#include "practice_model_draw.h"

enum { DOTR_CAMPAIGN_STONE_FIRST = 34, DOTR_CAMPAIGN_STONE_COUNT = 8 };

typedef struct {
    dotr_field_packet_buffer_t opaque, cutout, ordered;
    float gs_origin_x, gs_origin_y;
    uint8_t fog_rgba[4];
    bool has_fog;
} dotr_campaign_opening_frame_t;

/* Use with the authenticated cooked slot. The root belongs to the
 * original RH0 node order, which was checked against the cooked skeleton. */
const dotr_model_node_sphere_t *dotr_campaign_opening_model_bounds(unsigned slot, size_t *count);

/* The caller has applied the game view and holds the admitted model set
 * through replay and render retirement. Capture once on the game thread.
 * This prepares the base layer. Append effects and window layers later. */
int dotr_campaign_opening_capture(dotr_campaign_opening_frame_t *frame,
    const dotr_practice_model_draw_t *const models[DOTR_CAMPAIGN_STONE_COUNT],
    dotr_practice_model_work_t *work, bool draw_models);

#endif
