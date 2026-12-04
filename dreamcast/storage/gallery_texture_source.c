#include "gallery_texture_source.h"

#include <errno.h>

_Static_assert((unsigned)DOTR_PICTURE_COUNT == DOTR_GALLERY_ROWS, "gallery row count");
_Static_assert((unsigned)DOTR_PICTURE_BYTES == DOTR_GALLERY_ROW_BYTES, "gallery row stride");

int dotr_gallery_bind(dotr_gallery_queue_t *queue, dotr_picture_frame_t *frame,
                      unsigned row, dotr_picture_binding_t *binding) {
    if(!queue || !queue->cache || !queue->cache->native_crc32)
        return -EINVAL;
    if(dotr_picture_acquire(frame, row, binding) == 0)
        return 0;
    if(errno != ENOENT)
        return -errno;
    dotr_gallery_row_t source;
    int status = dotr_gallery_queue_get_native(queue, row, &source);
    if(status < 0)
        return status;
    status = dotr_picture_upload(frame, row, source.data, source.row_bytes, binding) == 0
        ? 0 : -errno;
    int release = dotr_gallery_release(queue->cache, source.ticket);
    return status < 0 ? status : release;
}
