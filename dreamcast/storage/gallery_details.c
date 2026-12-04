#include "gallery_details.h"

#include <errno.h>

#include "dreamcast/gallery_selection.h"

static int prepare_details(dotr_gallery_queue_t *queue, dotr_picture_frame_t *frame,
                           dotr_gallery_details_t *details) {
    details->ready = 0;
    int result = 0;
    for(unsigned side = 0; side < 2; ++side) {
        unsigned bit = 1u << side;
        if(!(details->requested & bit))
            continue;
        int status = dotr_gallery_bind(queue, frame, details->pictures[side].row,
                                      &details->bindings[side]);
        if(!status)
            details->ready |= bit;
        else if(!result || result == -EAGAIN)
            result = status;
    }
    return result;
}

int dotr_gallery_prepare_deck_details(dotr_gallery_queue_t *queue,
    dotr_picture_frame_t *frame, dotr_gallery_details_t *details) {
    if(!queue || !frame || !details)
        return -EINVAL;
    details->requested = dotr_native_deck_detail_pictures(details->pictures);
    return prepare_details(queue, frame, details);
}

int dotr_gallery_prepare_trade_details(dotr_gallery_queue_t *queue,
    dotr_picture_frame_t *frame, dotr_gallery_details_t *details) {
    if(!queue || !frame || !details)
        return -EINVAL;
    details->requested = dotr_native_trade_detail_pictures(details->pictures);
    return prepare_details(queue, frame, details);
}

int dotr_gallery_draw_detail(const dotr_picture_frame_t *frame,
    const dotr_gallery_details_t *details, unsigned side, bool depth_write) {
    if(!frame || !details || side > 1)
        return -EINVAL;
    if(!(details->ready & (1u << side)))
        return -EAGAIN;
    return dotr_picture_draw(frame, details->bindings[side], &details->pictures[side],
                             depth_write) == 0 ? 0 : -errno;
}
