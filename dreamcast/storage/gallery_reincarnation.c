#include "gallery_reincarnation.h"

#include <errno.h>

int dotr_gallery_prepare_reincarnation(dotr_gallery_queue_t *queue,
    dotr_picture_frame_t *frame, int left, int top, dotr_gallery_reincarnation_t *layer) {
    if(!queue || !frame || !layer)
        return -EINVAL;
    layer->ready = 0;
    if(dotr_native_reincarnation_pictures(left, top, layer->pictures) < 0)
        return -EINVAL;

    int result = 0;
    for(unsigned i = 0; i < 3; ++i) {
        const dotr_native_picture_t *picture = &layer->pictures[i];
        if(!picture->extent || picture->row >= DOTR_GALLERY_ROWS)
            continue;
        int status = dotr_gallery_bind(queue, frame, picture->row, &layer->bindings[i]);
        if(!status)
            layer->ready |= 1u << i;
        else if(!result || result == -EAGAIN)
            result = status;
    }
    return result;
}

int dotr_gallery_draw_reincarnation(const dotr_picture_frame_t *frame,
    const dotr_gallery_reincarnation_t *layer, bool depth_write) {
    if(!frame || !layer)
        return -EINVAL;
    for(unsigned i = 0; i < 3; ++i) {
        if((layer->ready & (1u << i)) &&
           dotr_picture_draw(frame, layer->bindings[i], &layer->pictures[i], depth_write) < 0)
            return -errno;
    }
    return 0;
}
