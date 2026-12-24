#include "gallery_queue.h"

#include <errno.h>
#include "dreamcast/file_disc.h"

static void window_complete(void *context, uint32_t file_ticket, int transferred) {
    dotr_gallery_queue_t *queue = context;
    if(file_ticket != queue->file_ticket)
        return;
    queue->result = dotr_gallery_finish(queue->cache, queue->window_ticket, transferred);
    queue->window_ticket = 0;
    queue->file_ticket = 0;
}

int dotr_gallery_queue_request(dotr_gallery_queue_t *queue, unsigned row) {
    if(!queue || !queue->cache)
        return -EINVAL;
    if(queue->file_ticket)
        return -EBUSY;

#ifdef DOTR_NATIVE_TEXTURES
    const char *path = "DATA/PICTURE.VQ";
#else
    const char *path = queue->cache->native_crc32 ? "DATA/PICTURE.VQ" : "DATA/PICTURE.MRG";
#endif
    dotr_gallery_fetch_t fetch;
    int status = dotr_gallery_prepare(queue->cache, row, &fetch);
    if(status != 0) {
        if(status > 0)
            queue->result = 0;
        return status;
    }

    status = dotr_file_read_exact_sectors(path, DOTR_GALLERY_FILE_BYTES,
        fetch.offset, fetch.destination, fetch.bytes, window_complete, queue,
        &queue->file_ticket);
    if(status < 0) {
        queue->result = dotr_gallery_finish(queue->cache, fetch.ticket, status);
        return queue->result;
    }
    queue->window_ticket = fetch.ticket;
    return 0;
}

int dotr_gallery_queue_get_native(dotr_gallery_queue_t *queue, unsigned row,
                                  dotr_gallery_row_t *result) {
    if(!queue || !queue->cache || !queue->cache->native_crc32)
        return -EINVAL;
    int status = dotr_gallery_acquire(queue->cache, row, result);
    if(status != -EAGAIN)
        return status;
    status = dotr_gallery_queue_request(queue, row);
    return status >= 0 || status == -EBUSY ? -EAGAIN : status;
}

int dotr_gallery_queue_cancel(dotr_gallery_queue_t *queue) {
    if(!queue || !queue->file_ticket)
        return -EINVAL;
    return dotr_file_cancel_exact(queue->file_ticket);
}

int dotr_gallery_queue_status(const dotr_gallery_queue_t *queue) {
    if(!queue || !queue->cache)
        return -EINVAL;
    return queue->file_ticket ? -EAGAIN : queue->result;
}
