#ifndef DOTR_LOADING_DRAW_H
#define DOTR_LOADING_DRAW_H
#include "loading_room.h"

typedef struct {
    pvr_sprite_hdr_t atlas;
    pvr_poly_hdr_t image;
    pvr_poly_hdr_t fade;
    pvr_sprite_txr_t batch[16];
    unsigned used;
} dotr_loading_draw_t;

void dotr_loading_draw_init(dotr_loading_draw_t *draw, pvr_ptr_t scanout, pvr_ptr_t atlas);
bool dotr_loading_has_feedback(const dotr_loading_frame_t *frame);
int dotr_loading_draw_base(dotr_loading_draw_t *draw, const dotr_loading_frame_t *frame, int top);
int dotr_loading_draw_feedback(dotr_loading_draw_t *draw, const dotr_loading_frame_t *frame);
#endif
