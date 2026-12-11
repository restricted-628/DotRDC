#ifndef DOTR_STORAGE_CARD_FRAME_IO_H
#define DOTR_STORAGE_CARD_FRAME_IO_H

#include "vram_read.h"
#include "../graphics/card_text.h"

enum { DOTR_CARD_FRAME_BYTES = 8192 };

typedef struct {
    dotr_vram_read_t read;
    dotr_card_frame_transfer_t transfer;
    void *staging;
    uint32_t stage_ticket;
    int stage_result;
    unsigned stage_cancelled;
} dotr_card_frame_io_t;

/* Zero-initialize the owner. Use the same scene thread for begin, poll and
 * cancellation. Supply the display owner's current media generation each time. */
int dotr_card_frame_read(dotr_card_frame_io_t *io, dotr_card_text_scene_t *scene,
                         uint32_t medium);
/* Load the same named atlas through SzFile into aligned main RAM.
 * Keep staging exclusive until poll returns a terminal result. The caller
 * may reuse it for text after that point. Pump SzFile between polls. */
int dotr_card_frame_read_staged(dotr_card_frame_io_t *io, dotr_card_text_scene_t *scene,
                                 uint32_t medium, void *staging, size_t capacity);

/* -EAGAIN retains the pending reservation and all source/destination storage.
 * Other results finish this operation. Cancel requests retirement, not reuse. */
int dotr_card_frame_poll(dotr_card_frame_io_t *io, uint32_t current_medium);
void dotr_card_frame_cancel(dotr_card_frame_io_t *io);

/* Blocking PVR DMA for a fully retired, aligned RAM read of the same file.
 * Only the scene owner can admit or release either texture path. */
int dotr_card_frame_upload_staged(dotr_card_text_scene_t *scene,
                                  const void *data, size_t bytes);

#endif
