#ifndef DOTR_CAMPAIGN_WINDOW_DRAW_H
#define DOTR_CAMPAIGN_WINDOW_DRAW_H

#include "dreamcast/campaign_window.h"
#include "dreamcast/campaign_name.h"
#include "dreamcast/campaign_speaker.h"
#include "dreamcast/campaign_choice.h"
#include "dreamcast/campaign_starter_stats.h"
#include "campaign_dialogue_media.h"
#include "duel_window_icon.h"
#include "retained_field.h"

typedef struct {
    dotr_duel_icon_materials_t icons;
    pvr_poly_hdr_t solid;
    const pvr_poly_hdr_t *buttons, *start;
} dotr_campaign_window_materials_t;

int dotr_campaign_window_bind(dotr_campaign_window_materials_t *materials,
                              const dotr_duel_window_view_t *windows);

/* One zero-initialized writer per capture. Other map layers append to the
 * same ordered buffer; a changed byte count breaks material reuse. */
typedef struct {
    const dotr_campaign_window_materials_t *materials;
    dotr_field_packet_buffer_t *ordered;
    size_t last_end;
    unsigned last;
} dotr_map_quad_writer_t;

int dotr_campaign_map_quad_append(dotr_map_quad_writer_t *writer, const dotr_campaign_ui_quad_t *quad);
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

typedef struct {
    pvr_poly_hdr_t header[DOTR_CHOICE_LABELS], start, buttons;
    dotr_campaign_label_shape_t shape[DOTR_CHOICE_LABELS];
    unsigned event;
} dotr_campaign_choice_materials_t;

int dotr_campaign_prompt_append(const dotr_campaign_choice_materials_t *materials,
                                const dotr_duel_window_icon_t *icon, dotr_field_packet_buffer_t *ordered);

void dotr_campaign_label_bind(pvr_poly_hdr_t *header, const pvr_txr_surface_t *surface,
                              unsigned pal4_bank);
int dotr_campaign_choice_bind(dotr_campaign_choice_materials_t *out, unsigned event,
                              const pvr_txr_surface_t *const captions[DOTR_CHOICE_LABELS], unsigned pal4_bank,
                              const pvr_txr_surface_t *start, unsigned start_bank);
int dotr_campaign_choice_append(const dotr_campaign_window_materials_t *windows,
                                const dotr_campaign_choice_materials_t *captions,
                                const dotr_campaign_choice_frame_t *frame, dotr_field_packet_buffer_t *ordered);

typedef struct {
    pvr_poly_hdr_t header;
    dotr_campaign_label_shape_t shape;
} dotr_campaign_starter_tile_t;

typedef struct {
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    dotr_campaign_starter_tile_t caption[DOTR_STARTER_AVERAGE];
#else
    dotr_campaign_starter_tile_t caption[DOTR_STARTER_LEADER];
#endif
    dotr_campaign_starter_tile_t start, digits, leader;
    unsigned leader_row;
} dotr_campaign_starter_stats_materials_t;

/* The digit sheet starts at the authored glyph-grid origin. Keep the
 * selected surfaces and palettes borrowed through the final render. */
int dotr_campaign_starter_stats_append(const dotr_campaign_window_materials_t *windows,
    const dotr_campaign_starter_stats_materials_t *text,
    const dotr_campaign_starter_stats_t *frame, dotr_field_packet_buffer_t *ordered);


typedef struct {
    pvr_poly_hdr_t header;
    uint16_t width, height, text_width, text_height;
} dotr_campaign_speaker_label_t;

int dotr_campaign_speaker_append(const dotr_campaign_window_materials_t *windows,
    const dotr_campaign_speaker_label_t labels[2], const dotr_campaign_speaker_window_t speakers[2],
    dotr_field_packet_buffer_t *ordered);

#endif
