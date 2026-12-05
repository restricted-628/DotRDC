#include "card_frame_io.h"
#include "dreamcast/file_disc.h"

#include <dc/sq.h>
#include <errno.h>

typedef uint32_t atlas_word_t __attribute__((may_alias));

/* The private disc manifest pins SHA-256. Check the texture again after
 * transfer, with aligned 32-bit loads from the allocator's VRAM aperture. */
static int atlas_check(const void *destination) {
    const volatile atlas_word_t *words = destination;
    uint32_t crc = UINT32_MAX;
    for(unsigned i = 0; i < DOTR_CARD_FRAME_BYTES / sizeof(*words); ++i) {
        crc ^= words[i];
        for(unsigned bit = 0; bit < 32; ++bit)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return (~crc == 0xd1b3876eu) ? 0 : -EBADMSG;
}

static int finish_transfer(const dotr_card_frame_transfer_t *transfer, uint32_t medium,
                            int status) {
    /* Graphics reserves these two errors for a writer that still owns VRAM. */
    if(status == -EAGAIN || status == -EINPROGRESS)
        status = -EBUSY;
    return dotr_card_frame_retired(transfer->owner, transfer, medium,
                                   status ? 0 : DOTR_CARD_FRAME_BYTES, status);
}

static int staged_upload(const dotr_card_frame_transfer_t *transfer, const void *data) {
    int status = atlas_check(data);
    if(status < 0)
        return status;
    /* Retain the recursive SQ lock across the SDK upload and its drain.
     * The SDK uploader can return before the final two bursts retire. */
    if(!sq_lock(transfer->destination))
        return errno ? -errno : -EIO;
    if(pvr_txr_surface_upload(&transfer->owner->frame.atlas, data,
            DOTR_CARD_FRAME_BYTES, PVR_TXR_TRANSFER_SQ) < 0)
        status = errno ? -errno : -EIO;
    sq_wait();
    sq_unlock();
    return status ? status : atlas_check(transfer->destination);
}

int dotr_card_frame_read(dotr_card_frame_io_t *io, dotr_card_text_scene_t *scene,
                         uint32_t medium) {
    if(!io)
        return -EINVAL;
    if(io->read.request || io->staging)
        return -EBUSY;
    int status = dotr_card_frame_reserve(scene, medium, &io->transfer);
    if(status < 0)
        return status;

    status = io->transfer.bytes == DOTR_CARD_FRAME_BYTES
        ? dotr_vram_read_begin(&io->read, "/cd/UI/CARDFRME.PVR",
                              io->transfer.destination, io->transfer.bytes,
                              scene->frame.atlas.capacity)
        : -EINVAL;
    return status < 0 ? finish_transfer(&io->transfer, medium, status) : 0;
}

static void stage_complete(void *context, uint32_t ticket, int result) {
    dotr_card_frame_io_t *io = context;
    if(ticket != io->stage_ticket)
        return;
    io->stage_result = result == DOTR_CARD_FRAME_BYTES ? 0 : result < 0 ? result : -EIO;
    io->stage_ticket = 0;
}

int dotr_card_frame_read_staged(dotr_card_frame_io_t *io, dotr_card_text_scene_t *scene,
                                 uint32_t medium, void *staging, size_t capacity) {
    if(!io || !staging || ((uintptr_t)staging & 31u) || capacity < DOTR_CARD_FRAME_BYTES)
        return -EINVAL;
    if(io->read.request || io->staging)
        return -EBUSY;
    int status = dotr_card_frame_reserve(scene, medium, &io->transfer);
    if(status < 0)
        return status;
    if(io->transfer.bytes != DOTR_CARD_FRAME_BYTES)
        return finish_transfer(&io->transfer, medium, -EINVAL);

    status = dotr_file_read_exact_sectors("UI/CARDFRME.PVR", DOTR_CARD_FRAME_BYTES, 0,
        staging, DOTR_CARD_FRAME_BYTES, stage_complete, io, &io->stage_ticket);
    if(status < 0)
        return finish_transfer(&io->transfer, medium, status);
    io->staging = staging;
    io->stage_cancelled = 0;
    return 0;
}

static int poll_staged(dotr_card_frame_io_t *io, uint32_t current_medium) {
    if(io->stage_ticket)
        return -EAGAIN;

    void *data = io->staging;
    io->staging = NULL;
    int status = io->stage_result;
    if(io->stage_cancelled)
        status = -ECANCELED;
    else if(current_medium != io->transfer.medium)
        status = -ESTALE;
    if(!status)
        status = staged_upload(&io->transfer, data);
    return finish_transfer(&io->transfer, current_medium, status);
}

int dotr_card_frame_poll(dotr_card_frame_io_t *io, uint32_t current_medium) {
    if(!io)
        return -EINVAL;
    if(io->staging)
        return poll_staged(io, current_medium);
    if(!io->read.request)
        return -EINVAL;
    dotr_vram_verify_t verify = current_medium == io->transfer.medium ? atlas_check : NULL;
    int status = dotr_vram_read_poll(&io->read, verify);
    if(status == -EAGAIN)
        return status;
    return finish_transfer(&io->transfer, current_medium, status);
}

void dotr_card_frame_cancel(dotr_card_frame_io_t *io) {
    if(!io)
        return;
    if(io->staging) {
        io->stage_cancelled = 1;
        if(io->stage_ticket)
            dotr_file_cancel_exact(io->stage_ticket);
        return;
    }
    dotr_vram_read_cancel(&io->read);
}

int dotr_card_frame_upload_staged(dotr_card_text_scene_t *scene,
                                  const void *data, size_t bytes) {
    if(!data || bytes != DOTR_CARD_FRAME_BYTES || (uintptr_t)data & 31u)
        return -EINVAL;
    dotr_card_frame_transfer_t transfer;
    int status = dotr_card_frame_reserve(scene, 0, &transfer);
    if(status < 0)
        return status;
    status = transfer.bytes == DOTR_CARD_FRAME_BYTES ? staged_upload(&transfer, data) : -EINVAL;
    return finish_transfer(&transfer, 0, status);
}
