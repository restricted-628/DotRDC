#ifndef DOTR_DECK_CONTENT_H
#define DOTR_DECK_CONTENT_H

#include "dreamcast/deck_frame.h"
#include "dreamcast/trade_frame.h"
#include "dreamcast/duel_setup.h"
#include "duel_window_icon.h"
#include "duel_player_panel_draw.h"
#include "picture_draw.h"

typedef struct {
    dotr_picture_frame_t *frame;
    dotr_picture_binding_t pins[4]; /* basic detail, then three rewards */
    unsigned ready;
} dotr_deck_art_t;

enum { DOTR_DECK_INKS = 3 };
typedef struct {
    pvr_poly_hdr_t headers[DOTR_DECK_INKS];
    uint32_t palettes[DOTR_DECK_INKS][16];
    unsigned first_bank;
    bool bound;
} dotr_deck_text_t;

/* One binding per player/deck. Null entries use the built-in panel atlas. */
int dotr_custom_append(const dotr_duel_panel_materials_t *materials,
                       const dotr_deck_text_t *text,const dotr_custom_frame_t *frame,
                       const dotr_duel_panel_materials_t *const faces[6],
                       void *packets,size_t capacity,size_t *used);

int dotr_terrain_bars_append(const pvr_poly_hdr_t *solid, const dotr_terrain_grid_t *grid,
                             int x, int y, uint32_t depth, void *packets,
                             size_t capacity, size_t *used);
/* Supply exactly one frozen view: the modal chooser or the editor sidebar. */
int dotr_setup_map_append(const dotr_duel_panel_materials_t *materials,
                          const dotr_deck_text_t *text, const dotr_custom_frame_t *custom,
                          const dotr_editor_frame_t *editor, void *packets,
                          size_t capacity, size_t *used);

enum { DOTR_DECK_LIBRARY, DOTR_DECK_DETAIL, DOTR_DECK_DIALOG };
int dotr_deck_layer_append(const dotr_duel_panel_materials_t *materials,
                           const dotr_deck_text_t *text, const dotr_deck_frame_t *frame,
                           const dotr_deck_art_t *art, unsigned layer,
                           void *packets, size_t capacity, size_t *used);

/* Borrow DUELFONT from the window owner. The caller reserves three adjacent
 * PAL4 banks, activates the returned palettes and retains the view and banks
 * through final sample/replay retirement. No allocation or device writes. */
int dotr_deck_text_bind(dotr_deck_text_t *out, const pvr_txr_surface_t *font,
                        unsigned first_bank);

/* Draw row contents between the outer frame and its availability mask. */
int dotr_deck_content_append(const dotr_duel_icon_materials_t *windows,
                             const dotr_deck_text_t *text, const dotr_deck_card_t *card,
                             unsigned deck, int x, int y, uint32_t depth,
                             void *packets, size_t capacity, size_t *written);

int dotr_deck_title_append(const dotr_duel_panel_materials_t *materials,
                           const dotr_deck_frame_t *frame, void *packets,
                           size_t capacity, size_t *used);
/* Emit the column header before its rows, then its footer. */
int dotr_deck_chrome_append(const dotr_duel_panel_materials_t *materials,
                            const dotr_deck_frame_t *frame, unsigned side, bool footer,
                            void *packets, size_t capacity, size_t *used);

/* The cursor precedes the button guide, using the same window lease.
 * No pad reads during packet generation or replay. */
int dotr_deck_cursor_append(const dotr_duel_panel_materials_t *materials,
                            const dotr_deck_frame_t *frame, void *packets,
                            size_t capacity, size_t *written);
int dotr_trade_prompts_append(const dotr_duel_panel_materials_t *materials,
                              const dotr_trade_prompts_t *frame, unsigned port,
                              void *packets, size_t capacity, size_t *written);
int dotr_deck_hints_append(const dotr_duel_panel_materials_t *materials,
                           const dotr_deck_frame_t *frame, void *packets,
                           size_t capacity, size_t *written);

#endif
