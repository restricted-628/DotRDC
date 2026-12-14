#ifndef DOTR_CARD_FRAME_H
#define DOTR_CARD_FRAME_H

#include "card_commands.h"

typedef struct {
    pvr_txr_surface_t atlas, vmu, spiral;
    _Alignas(32) pvr_poly_hdr_t invert, add, corner, overlay, vmu_header, spiral_header;
} dotr_card_frame_t;

typedef struct {
    int center, top, width, height;
} dotr_card_window_t;

/* Internal to the card dialog scene, which owns upload and render retirement. */
int dotr_card_surface_upload(const pvr_txr_surface_t *surface, const void *data, size_t bytes);
void dotr_card_frame_compile(dotr_card_frame_t *frame);
/* Each scene owns its own surface through the last sampling ticket. */
int dotr_vmu_sprite_load(pvr_txr_surface_t *surface, pvr_poly_hdr_t *header);
int dotr_card_frame_load_vmu(dotr_card_frame_t *frame);
int dotr_card_frame_load_saving(dotr_card_frame_t *frame);
int dotr_card_frame_init(dotr_card_frame_t *frame, const void *source, size_t bytes);
int dotr_card_frame_before(const dotr_card_frame_t *frame, const dotr_card_window_t *window,
                           dotr_card_commands_t *commands);
int dotr_card_frame_saving(const dotr_card_frame_t *frame, const dotr_card_window_t *window,
                           unsigned elapsed_ms, dotr_card_commands_t *commands);
int dotr_card_frame_after(const dotr_card_frame_t *frame, const dotr_card_window_t *window,
                          unsigned kind, unsigned selection, dotr_card_commands_t *commands);

#endif
