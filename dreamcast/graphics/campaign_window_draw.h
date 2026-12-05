#ifndef DOTR_CAMPAIGN_WINDOW_DRAW_H
#define DOTR_CAMPAIGN_WINDOW_DRAW_H

#include "dreamcast/campaign_window.h"
#include "dreamcast/campaign_name.h"
#include "duel_window_icon.h"
#include "retained_field.h"

typedef struct {
    dotr_duel_icon_materials_t icons;
    pvr_poly_hdr_t solid;
} dotr_campaign_window_materials_t;

int dotr_campaign_window_bind(dotr_campaign_window_materials_t *materials,
                              const dotr_duel_window_view_t *windows);
/* Same scoped render lease as the underlying window view. The span is
 * published only after all authored parts fit the ordered list. */
int dotr_campaign_window_append(const dotr_campaign_window_materials_t *materials,
                                const dotr_campaign_window_rect_t *rect, unsigned style,
                                int x, int y, unsigned alpha, dotr_field_packet_buffer_t *ordered);

/* Assemble the complete name draw in source order using leased materials.
 * The caller retains all three texture owners through COMPLETE. */
int dotr_campaign_name_append(const dotr_campaign_window_materials_t *windows,
                              const pvr_poly_hdr_t *font, const pvr_poly_hdr_t *tiles,
                              const dotr_campaign_name_frame_t *frame, dotr_field_packet_buffer_t *ordered);

#endif
