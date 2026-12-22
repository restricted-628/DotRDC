#ifndef DOTR_CAMPAIGN_MAP_FADE_H
#define DOTR_CAMPAIGN_MAP_FADE_H
#include "campaign_map_world.h"

/* Private mixed-material path. Lists still contain the leader until the
 * color render completes. The caller holds the field and actor leases. */
int dotr_campaign_crop_prepare(dotr_campaign_map_frame_t *frame, const size_t prefix[4]);
int dotr_campaign_crop_finish(dotr_campaign_map_frame_t *frame, const dotr_battle_fields_t *fields,
                              const pvr_render_ticket_t *previous);
int dotr_campaign_crop_retire(dotr_campaign_map_frame_t *frame);
int dotr_map_rival_prepare(dotr_campaign_map_frame_t *, const dotr_map_opponent_t *,
                           dotr_field_packet_buffer_t *);
int dotr_map_rival_finish(dotr_campaign_map_frame_t *, const pvr_render_ticket_t *);
#endif
