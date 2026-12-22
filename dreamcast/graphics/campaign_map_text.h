#ifndef DOTR_CAMPAIGN_MAP_TEXT_H
#define DOTR_CAMPAIGN_MAP_TEXT_H

#include "dreamcast/campaign_map_ui.h"
#include "duel_player_panel_draw.h"
#include "retained_field.h"

/* One page of message words, not a texture or a per-frame heap allocation.
 * Only the immediately following draw may reuse a measurement. */
typedef struct {
    uint16_t words[17 * 53], count, width, pen;
    unsigned line, columns;
    int measured;
} dotr_map_layout_t;

enum { DOTR_MAP_INKS = 3 };
typedef struct {
    pvr_poly_hdr_t ink[DOTR_MAP_INKS];
    uint32_t colors[DOTR_MAP_INKS][16];
} dotr_map_font_t;

int dotr_map_measure(dotr_map_layout_t *layout, int message);
int dotr_map_text_append(dotr_map_layout_t *layout, const dotr_map_font_t *font,
    const dotr_duel_panel_materials_t *panels, const dotr_map_text_t *item,
    dotr_field_packet_buffer_t *ordered);
#endif
