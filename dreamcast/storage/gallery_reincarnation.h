#ifndef DOTR_GALLERY_REINCARNATION_H
#define DOTR_GALLERY_REINCARNATION_H

#include "../graphics/picture_draw.h"
#include "gallery_texture_source.h"

typedef struct {
    dotr_native_picture_t pictures[3];
    dotr_picture_binding_t bindings[3];
    unsigned ready;
} dotr_gallery_reincarnation_t;

/* Collect the real reward layer and prepare available rows before scene begin.
 * Returns -EAGAIN for pending visible cards. The caller can emit the ready
 * entries while the others load, or discard preparation with the Graphics
 * owner. A read/upload error also leaves successfully prepared entries valid. */
int dotr_gallery_prepare_reincarnation(dotr_gallery_queue_t *queue,
    dotr_picture_frame_t *frame, int left, int top, dotr_gallery_reincarnation_t *layer);

/* Emit only prepared entries, in the authored order, into the open UI list. */
int dotr_gallery_draw_reincarnation(const dotr_picture_frame_t *frame,
    const dotr_gallery_reincarnation_t *layer, bool depth_write);

#endif
