#ifndef DOTR_CAMPAIGN_STARTER_DRAW_H
#define DOTR_CAMPAIGN_STARTER_DRAW_H

#include "dreamcast/campaign_starter.h"
#include "duel_card_draw_pvr.h"
#include "retained_field.h"

typedef struct {
    dotr_duel_card_binding_t texture;
    uint16_t row;
} dotr_campaign_starter_binding_t;

/* Bind complete native card faces once per admitted surface generation.
 * Keep all three canvas loans through the final matching render COMPLETE. */
int dotr_campaign_starter_bind(dotr_campaign_starter_binding_t out[DOTR_STARTER_CARDS],
                                const pvr_txr_surface_t *const faces[DOTR_STARTER_CARDS],
                                const uint16_t rows_by_slot[DOTR_STARTER_CARDS]);
int dotr_campaign_starter_append(const dotr_campaign_starter_frame_t *frame,
                                  const dotr_campaign_starter_binding_t by_slot[DOTR_STARTER_CARDS],
                                  dotr_field_packet_buffer_t *ordered);

#endif
