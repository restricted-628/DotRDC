#ifndef DOTR_GALLERY_TEXTURE_SOURCE_H
#define DOTR_GALLERY_TEXTURE_SOURCE_H

#include "../graphics/gallery_texture.h"
#include "gallery_queue.h"

/* Call in frame preparation. A hit needs no CPU row. A miss queues the row
 * and returns -EAGAIN until available. A successful binding stays pinned
 * by Graphics until its render ticket completes or preparation is discarded.
 * Returns zero or a negative errno. */
int dotr_gallery_bind(dotr_gallery_queue_t *queue, dotr_picture_frame_t *frame,
                      unsigned row, dotr_picture_binding_t *binding);

#endif
