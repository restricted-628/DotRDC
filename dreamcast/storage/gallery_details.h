#ifndef DOTR_GALLERY_DETAILS_H
#define DOTR_GALLERY_DETAILS_H

#include "../graphics/picture_draw.h"
#include "gallery_texture_source.h"

typedef struct {
    dotr_native_picture_t pictures[2];
    dotr_picture_binding_t bindings[2];
    unsigned requested, ready;
} dotr_gallery_details_t;

/* Collect before scene begin. The caller consumes ready entries or discards
 * preparation through the Graphics owner. The requested and ready masks use
 * the original pane sides. The pane compositor can emit its
 * existing loading feedback where a requested bit has no ready binding. */
int dotr_gallery_prepare_deck_details(dotr_gallery_queue_t *queue,
    dotr_picture_frame_t *frame, dotr_gallery_details_t *details);
int dotr_gallery_prepare_trade_details(dotr_gallery_queue_t *queue,
    dotr_picture_frame_t *frame, dotr_gallery_details_t *details);

/* Emit the ready picture at its pane's authored position in the frame. The
 * caller owns the rest of the pane and all scene/list work. */
int dotr_gallery_draw_detail(const dotr_picture_frame_t *frame,
    const dotr_gallery_details_t *details, unsigned side, bool depth_write);

#endif
