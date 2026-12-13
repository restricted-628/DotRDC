#ifndef DOTR_DECK_DRAW_H
#define DOTR_DECK_DRAW_H

#include "dreamcast/deck_frame.h"
#include "dreamcast/duel_setup.h"
#include "duel_window_icon.h"
#include "deck_content.h"
#include "retained_field.h"

typedef struct {
    pvr_poly_hdr_t solid, invert, add;
} dotr_deck_materials_t;

void dotr_deck_materials(dotr_deck_materials_t *out);

/* First bar origin in game coordinates (before the 16-line display inset).
 * Windows, field icons and cursor belong to the surrounding screen. */
int dotr_terrain_bars_append(const dotr_deck_materials_t *materials,
                             const dotr_terrain_grid_t *grid, int x, int y,
                             uint32_t depth, dotr_field_packet_buffer_t *ordered);

/* Offscreen row, before the flying card's single composite fade. */
int dotr_deck_ghost_row(const dotr_deck_materials_t *materials,
                         const dotr_duel_icon_materials_t *windows,
                         const dotr_deck_text_t *text, const dotr_deck_frame_t *frame,
                         unsigned index, unsigned tile, dotr_field_packet_buffer_t *ordered);

/* Publish a complete row or none of it. Both the frame and its animation
 * clocks remain unchanged on retries. */
int dotr_deck_row_append(const dotr_deck_materials_t *materials,
                         const dotr_duel_icon_materials_t *windows,
                         const dotr_deck_text_t *text, const dotr_deck_frame_t *frame,
                         unsigned side, unsigned row, dotr_field_packet_buffer_t *ordered);

/* Ordered, read-only operations on one capture. The caller retains the
 * window view through replay. Insert row text and icons between begin/end;
 * end darkens only an unavailable trunk row, including its contents. */
int dotr_deck_base_append(const dotr_deck_materials_t *materials,
                          const dotr_deck_frame_t *frame, dotr_field_packet_buffer_t *ordered);
int dotr_deck_row_begin(const dotr_deck_materials_t *materials,
                        const dotr_duel_icon_materials_t *windows,
                        const dotr_deck_frame_t *frame, unsigned side, unsigned row,
                        dotr_field_packet_buffer_t *ordered);
int dotr_deck_row_end(const dotr_deck_materials_t *materials,
                      const dotr_deck_frame_t *frame, unsigned side, unsigned row,
                      dotr_field_packet_buffer_t *ordered);
#endif
