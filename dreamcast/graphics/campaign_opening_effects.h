#ifndef DOTR_CAMPAIGN_OPENING_EFFECTS_H
#define DOTR_CAMPAIGN_OPENING_EFFECTS_H

#include "campaign_stone_entry.h"

enum {
    DOTR_OPENING_SAMPLES_SPARKS = 1,
    DOTR_OPENING_SAMPLES_RIBBON = 2,
};

/* Advance the real group-0 draw once. Append captures in authored slot
 * order and keep their usage mask with the replayable opening frame.
 * The output span may move inside its allocation; its end stays fixed. */
int dotr_campaign_opening_effects(const dotr_campaign_opening_view_t *assets,
    float gs_origin_x, float gs_origin_y, dotr_field_packet_buffer_t *ordered, unsigned *samples);

#endif
