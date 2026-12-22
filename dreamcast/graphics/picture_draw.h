#ifndef DOTR_GRAPHICS_PICTURE_DRAW_H
#define DOTR_GRAPHICS_PICTURE_DRAW_H

#include "dreamcast/native_picture.h"
#include "gallery_texture.h"

/* Ordered UI list, with the current scene's depth-write state. The caller
 * resolves ready rows before beginning the scene and inserts this picture
 * at its original position amongst other window primitives. */
int dotr_picture_draw(const dotr_picture_frame_t *frame, dotr_picture_binding_t binding,
                      const dotr_native_picture_t *picture, bool depth_write);
int dotr_picture_append(const dotr_picture_frame_t *frame, dotr_picture_binding_t binding,
                        const dotr_native_picture_t *picture, void *packets,
                        size_t capacity, size_t *used);

#endif
