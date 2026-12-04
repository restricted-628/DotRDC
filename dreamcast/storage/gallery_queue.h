#ifndef DOTR_GALLERY_QUEUE_H
#define DOTR_GALLERY_QUEUE_H

#include "gallery_window.h"

typedef struct {
    dotr_gallery_cache_t *cache;
    uint32_t file_ticket;
    uint32_t window_ticket;
    int result;
} dotr_gallery_queue_t;

/* Storage/game-thread owner initializes the cache with
 * dotr_gallery_init_queued() and retains both objects through status.
 * The ordinary SzFile frame pump advances the request. */
int dotr_gallery_queue_request(dotr_gallery_queue_t *queue, unsigned row);
/* Try a native thumbnail lease. A miss queues one window and returns
 * -EAGAIN. A held window or a competing file request leaves the caller's
 * selection pending. The caller releases a successful CPU lease after the
 * synchronous texture upload, even when the upload returns an error. */
int dotr_gallery_queue_get_native(dotr_gallery_queue_t *queue, unsigned row,
                                  dotr_gallery_row_t *result);
int dotr_gallery_queue_cancel(dotr_gallery_queue_t *queue);
/* -EAGAIN while in flight, otherwise the final window-admission result.
 * Ready rows are leased through dotr_gallery_acquire(). */
int dotr_gallery_queue_status(const dotr_gallery_queue_t *queue);

#endif
