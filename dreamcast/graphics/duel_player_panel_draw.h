#ifndef DOTR_GRAPHICS_DUEL_PLAYER_PANEL_DRAW_H
#define DOTR_GRAPHICS_DUEL_PLAYER_PANEL_DRAW_H

#include "duel_window_icon.h"
#include "dreamcast/duel_player_panels.h"

typedef struct {
    dotr_duel_icon_materials_t icons;
    pvr_poly_hdr_t solid, digits, portraits;
    int16_t portrait_rows[2];
} dotr_duel_panel_materials_t;

/* Bind the three owned surfaces used by the panels. The frame owner keeps
 * both window PAL8 banks and the distinct digit PAL4 sub-bank reserved
 * through the last sampling ticket. Portrait slots follow portrait_rows. */
int dotr_duel_panel_bind(dotr_duel_panel_materials_t *out,
                          const dotr_duel_window_view_t *windows,
                          const pvr_txr_surface_t *digits, unsigned digit_bank,
                          const pvr_txr_surface_t *portraits, const int16_t portrait_rows[2]);

/* Append the pair to an ordered UI span, preserving its existing prefix.
 * The input is a capture for this bank, so replays do not advance the game. */
int dotr_duel_panel_append(const dotr_duel_panel_materials_t *materials,
                            const dotr_duel_player_panels_t *panels, void *packets,
                            size_t capacity, size_t *written);

#endif
