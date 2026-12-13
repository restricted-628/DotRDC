#ifndef DOTR_PRACTICE_LESSON_H
#define DOTR_PRACTICE_LESSON_H

#include "duel_window_icon.h"
#include "duel_player_panel_draw.h"
#include "retained_field.h"
#include "dreamcast/practice_entry.h"

typedef struct {
    pvr_sprite_hdr_t text;
    pvr_poly_hdr_t solid, invert, add;
    dotr_duel_icon_materials_t windows;
    int16_t hand_subpixel[8][2];
} dotr_practice_lesson_t;

int dotr_practice_lesson_activate(void);

/* The window media generation owns the atlas through the last panel frame. */
int dotr_practice_lesson_open(dotr_practice_lesson_t *owner, const dotr_duel_window_view_t *windows,
                              const pvr_txr_surface_t *glyphs);
int dotr_practice_lesson_append(const dotr_practice_lesson_t *owner,
                                const dotr_practice_after_t *frame, dotr_field_packet_buffer_t *ui,
                                const dotr_duel_panel_materials_t *materials);

#endif
