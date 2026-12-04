#include "starter_portraits.h"

#include <errno.h>
#include <string.h>

static const dotr_starter_portrait_t *find_portrait(
    const dotr_starter_portrait_source_t *source, unsigned row) {
    for(size_t index = 0; index < source->count; ++index)
        if(source->portraits[index].row == row)
            return &source->portraits[index];
    return NULL;
}

int dotr_starter_portraits_cancel(dotr_starter_portrait_io_t *io) {
    if(!io)
        return -EINVAL;
    if(!io->reader.destination)
        return 0;
    int status = dotr_model_cancel(&io->reader, io->generation);
    if(status < 0 && status != -EALREADY)
        return status;
    status = dotr_model_discard(&io->reader, io->generation);
    return status == -EBUSY ? -EAGAIN : status;
}

static int check_scene(dotr_starter_portrait_io_t *io, const dotr_picture_frame_t *frame,
                        uint32_t current_medium) {
    if(!frame->session)
        return -EINVAL;
    if(io->frame == frame && io->frame_session == frame->session) {
        if(io->medium == current_medium)
            return 0;
    } else if(!io->reader.destination) {
        io->frame = frame;
        io->frame_session = frame->session;
        io->medium = current_medium;
        return 0;
    }

    int status = dotr_starter_portraits_cancel(io);
    return status < 0 ? status : -ESTALE;
}

static int upload_retired(dotr_starter_portrait_io_t *io, dotr_picture_frame_t *frame) {
    int status = dotr_model_poll(&io->reader, io->generation);
    if(status == -EAGAIN)
        return status;

    const void *pixels;
    size_t bytes;
    if(!status)
        status = dotr_model_acquire(&io->reader, io->generation, &pixels, &bytes);
    if(status < 0) {
        int discarded = dotr_model_discard(&io->reader, io->generation);
        return discarded < 0 ? discarded : status;
    }

    dotr_picture_binding_t binding;
    if(dotr_picture_upload(frame, io->pending_row, pixels, bytes, &binding) < 0)
        status = errno ? -errno : -EIO;
    int released = dotr_model_release(&io->reader, io->generation);
    return status < 0 ? status : released;
}

int dotr_starter_portraits_prepare(dotr_starter_portrait_io_t *io,
    dotr_picture_frame_t *frame, uint32_t current_medium,
    const dotr_starter_portrait_source_t *source,
    const uint16_t order[DOTR_STARTER_PORTRAITS],
    dotr_picture_binding_t bindings[DOTR_STARTER_PORTRAITS]) {
    if(!io || !frame || !source || !source->portraits || !source->verify ||
       !order || !bindings || !source->staging || ((uintptr_t)source->staging & 31u) ||
       source->staging_bytes < DOTR_PICTURE_BYTES ||
       order[0] == order[1] || order[0] == order[2] || order[1] == order[2])
        return -EINVAL;

    int status = check_scene(io, frame, current_medium);
    if(status < 0)
        return status;

    const dotr_starter_portrait_t *portraits[DOTR_STARTER_PORTRAITS];
    int pending = 0;
    for(unsigned index = 0; index < DOTR_STARTER_PORTRAITS; ++index) {
        unsigned row = order[index];
        if(row >= DOTR_PICTURE_COUNT)
            return -ENOENT;
        portraits[index] = find_portrait(source, row);
        if(!portraits[index])
            return -ENOENT;
        const dotr_model_extent_t *extent = &portraits[index]->extent;
        if(extent->offset != row * DOTR_PICTURE_BYTES ||
           extent->logical_bytes != DOTR_PICTURE_BYTES ||
           extent->stored_bytes != DOTR_PICTURE_BYTES)
            return -EINVAL;
        pending |= row == io->pending_row;
    }
    if(io->reader.destination) {
        if(!pending)
            return -ESTALE;
        status = upload_retired(io, frame);
        if(status < 0)
            return status;
    }

    dotr_picture_binding_t prepared[DOTR_STARTER_PORTRAITS];
    for(unsigned index = 0; index < DOTR_STARTER_PORTRAITS; ++index) {
        unsigned row = order[index];
        if(dotr_picture_acquire(frame, row, &prepared[index]) == 0)
            continue;
        if(errno != ENOENT)
            return errno ? -errno : -EIO;

        status = dotr_model_begin(&io->reader, "DATA/PICTURE.VQ",
            DOTR_PICTURE_COUNT * DOTR_PICTURE_BYTES, &portraits[index]->extent,
            source->staging, source->staging_bytes, source->verify, &io->generation);
        if(status < 0)
            return status;
        io->pending_row = row;
        return upload_retired(io, frame);
    }
    memcpy(bindings, prepared, sizeof(prepared));
    return 0;
}
