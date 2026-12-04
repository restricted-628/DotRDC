#ifndef DOTR_STORAGE_STARTER_PORTRAITS_H
#define DOTR_STORAGE_STARTER_PORTRAITS_H

#include "model_range.h"
#include "../graphics/gallery_texture.h"

enum { DOTR_STARTER_PORTRAITS = 3 };

typedef struct {
    unsigned row;
    dotr_model_extent_t extent;
} dotr_starter_portrait_t;

typedef struct {
    const dotr_starter_portrait_t *portraits;
    size_t count;
    void *staging;
    size_t staging_bytes;
    dotr_model_verify_t verify;
} dotr_starter_portrait_source_t;

typedef struct {
    dotr_model_reader_t reader;
    const dotr_picture_frame_t *frame;
    uint64_t frame_session;
    uint32_t medium;
    uint32_t generation;
    unsigned pending_row;
} dotr_starter_portrait_io_t;

/* Pass the three identities in the live carousel draw order. The order may
 * change while a read is pending. Keep the offer set, source and graphics
 * frame stable until it completes or is cancelled. The frame has capacity
 * for the three portraits. Success returns all three prepared bindings.
 * Use a zero-initialized I/O owner with a dedicated, freshly opened picture
 * frame on its first call. Pass the current mounted-medium generation.
 * On EAGAIN, pump SzFile before retrying. A media change drains the pending
 * read and returns ESTALE. Before reopening on the new medium, the Graphics
 * owner must discard prepared pins or retire the matching submitted scene,
 * then close the frame. Keep this I/O owner through that transition. */
int dotr_starter_portraits_prepare(dotr_starter_portrait_io_t *io,
    dotr_picture_frame_t *frame, uint32_t current_medium,
    const dotr_starter_portrait_source_t *source,
    const uint16_t order[DOTR_STARTER_PORTRAITS],
    dotr_picture_binding_t bindings[DOTR_STARTER_PORTRAITS]);

/* Call before abandoning the set or its staging. EAGAIN means the named file
 * still owns the destination. Prepared VRAM pins belong to Graphics. */
int dotr_starter_portraits_cancel(dotr_starter_portrait_io_t *io);

#endif
