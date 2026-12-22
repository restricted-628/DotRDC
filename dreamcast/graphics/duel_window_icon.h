#ifndef DOTR_DUEL_WINDOW_ICON_H
#define DOTR_DUEL_WINDOW_ICON_H

#include "duel_window_assets.h"
#include "dreamcast/duel_window_icon.h"

typedef struct {
    pvr_poly_hdr_t images[DOTR_DUEL_WINDOWS_SURFACES];
} dotr_duel_icon_materials_t;

/* Retain the window asset view through the last frame replay. These
 * headers use the image's authored point sampling and source alpha. */
int dotr_duel_window_icon_bind(dotr_duel_icon_materials_t *out,
                               const dotr_duel_window_view_t *view);

/* Append one ordered image. A failed append leaves the published extent
 * unchanged. The caller resets last_texture to zero on any other packet
 * append. Repeated adjacent sprites in the same slot reuse the header. */
int dotr_duel_window_icon_append(const dotr_duel_icon_materials_t *materials,
                                 const dotr_duel_window_icon_t *icon, void *packets,
                                 size_t capacity, size_t *written, unsigned *last_texture);

/* Frame edges can stretch a single atlas cell beyond the 256px icon limit.
 * Same clipping, material and extent contract as icon_append. */
int dotr_duel_window_edge_append(const dotr_duel_icon_materials_t *materials,
                                 const dotr_duel_window_icon_t *edge, void *packets,
                                 size_t capacity, size_t *written, unsigned *last_texture);

#endif
