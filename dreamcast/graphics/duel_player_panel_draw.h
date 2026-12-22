#ifndef DOTR_GRAPHICS_DUEL_PLAYER_PANEL_DRAW_H
#define DOTR_GRAPHICS_DUEL_PLAYER_PANEL_DRAW_H

#include "duel_window_icon.h"
#include "dreamcast/duel_player_panels.h"

typedef struct {
    dotr_duel_icon_materials_t icons;
    pvr_poly_hdr_t solid, add, invert, digits, portraits, guide_text, guide_buttons, banner_font, controller;
    int16_t portrait_rows[2];
    bool banner_font_bound;
} dotr_duel_panel_materials_t;

/* Draw one inline Maple glyph in a 22-pixel message cell. The caller
 * retains the same panel generation and palette as the command guide. */
int dotr_maple_glyph_append(const dotr_duel_panel_materials_t *materials, unsigned key,
                            int x, int y, void *packets, size_t capacity, size_t *written);

/* Bind the three owned surfaces used by the panels. The frame owner keeps
 * both window PAL8 banks and the two distinct PAL4 sub-banks reserved
 * through the last sampling ticket. Portrait slots follow portrait_rows. */
int dotr_duel_panel_bind(dotr_duel_panel_materials_t *out,
                          const dotr_duel_window_view_t *windows,
                          const pvr_txr_surface_t *digits, unsigned digit_bank,
                          const pvr_txr_surface_t *portraits, const int16_t portrait_rows[2],
                          const pvr_txr_surface_t *guide, unsigned button_bank);

int dotr_duel_banner_font_bind(dotr_duel_panel_materials_t *materials,
                              const pvr_txr_surface_t *font, unsigned digit_bank, const pvr_txr_surface_t *controller);

/* Append one banner's text at its authored positions after the frame and
 * backing plates. The input contains only the caller's visible values. */
int dotr_duel_banner_text_append(const dotr_duel_panel_materials_t *materials,
                                 const dotr_duel_card_info_t *banner, void *packets,
                                 size_t capacity, size_t *written);

int dotr_duel_banners_append(const dotr_duel_panel_materials_t *materials,
                             const dotr_duel_window_detail_t *detail, void *packets,
                             size_t capacity, size_t *written);

/* Append the timer, rotating pad orientation and hand-cost help after
 * the field/command guide. This uses the same captured window state. */
int dotr_duel_help_append(const dotr_duel_panel_materials_t *materials,
                          const dotr_duel_player_panels_t *panels, void *packets,
                          size_t capacity, size_t *written);

/* Append the pair to an ordered UI span, preserving its existing prefix.
 * The input is a capture for this bank, so replays do not advance the game. */
int dotr_duel_panel_append(const dotr_duel_panel_materials_t *materials,
                            const dotr_duel_player_panels_t *panels, void *packets,
                            size_t capacity, size_t *written);

/* Append the guide and terrain labels at their source order after card info. */
int dotr_duel_guide_append(const dotr_duel_panel_materials_t *materials,
                          const dotr_duel_player_panels_t *panels, void *packets,
                          size_t capacity, size_t *written);

/* Append the hand's selection border and pick-order marks at the end of
 * the window layer. These derive from the same game window capture. */
int dotr_duel_hand_marks_append(const dotr_duel_panel_materials_t *materials,
                               const dotr_duel_player_panels_t *panels, void *packets,
                               size_t capacity, size_t *written);

#endif
