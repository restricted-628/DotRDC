#include "gallery_texture.h"
#include "../storage/gallery_window.h"

#include <errno.h>


enum picture_state { CLOSED, PREPARING, ISSUING, SUBMITTED, UNKNOWN, READING };

_Static_assert((unsigned)DOTR_PICTURE_COUNT == DOTR_GALLERY_ROWS &&
               (unsigned)DOTR_PICTURE_BYTES == DOTR_GALLERY_ROW_BYTES, "native picture extent");

static int fail(int error) {
    errno = error;
    return -1;
}

int dotr_picture_open(dotr_picture_frame_t *frame) {
    return dotr_picture_open_count(frame, DOTR_PICTURE_SLOTS);
}

int dotr_picture_open_count(dotr_picture_frame_t *frame, unsigned capacity) {
    pvr_txr_surface_t prototype;
    if(!frame || !capacity || capacity > DOTR_PICTURE_MAX_SLOTS) return fail(EINVAL);
    if(frame->state != CLOSED) return fail(EBUSY);
    if(frame->session == UINT64_MAX) return fail(EOVERFLOW);
    if(pvr_txr_surface_init(&prototype, 256, 256, PVR_TXR_SURFACE_ARGB1555,
                            PVR_TXR_SURFACE_VQ, false) < 0)
        return -1;
    if(pvr_txr_residency_init(&frame->cache, frame->slots, frame->surfaces,
                              capacity, &prototype) < 0)
        return -1;
    ++frame->session;
    frame->count = 0;
    frame->state = PREPARING;
    return 0;
}

int dotr_picture_acquire(dotr_picture_frame_t *frame, unsigned row,
                         dotr_picture_binding_t *binding) {
    pvr_txr_surface_t *surface;
    dotr_picture_binding_t next = { .row = row };
    if(!binding || !frame || row >= DOTR_PICTURE_COUNT)
        return fail(EINVAL);
    if(frame->state != PREPARING) return fail(EBUSY);
    for(unsigned i = 0; i < frame->count; ++i) {
        if(frame->held[i].row == row) {
            *binding = frame->held[i];
            return 0;
        }
    }
    if(frame->count == frame->cache.slot_count) return fail(EBUSY);
    if(pvr_txr_residency_acquire(&frame->cache, row, &next.handle, &surface) < 0)
        return -1;
    next.session = frame->session;
    frame->held[frame->count++] = next;
    *binding = next;
    return 0;
}

int dotr_picture_upload(dotr_picture_frame_t *frame, unsigned row,
                        const void *aligned_source, size_t bytes,
                        dotr_picture_binding_t *binding) {
    pvr_txr_surface_t *surface;
    dotr_picture_binding_t next = { .row = row };
    if(!aligned_source || ((uintptr_t)aligned_source & 31u) || bytes != DOTR_PICTURE_BYTES)
        return fail(EINVAL);
    if(dotr_picture_acquire(frame, row, binding) == 0) return 0;
    if(errno != ENOENT) return -1;
    if(pvr_txr_residency_reserve(&frame->cache, row, &next.handle, &surface) < 0)
        return -1;
    if(pvr_txr_surface_upload(surface, aligned_source, bytes, PVR_TXR_TRANSFER_DMA) < 0 ||
       pvr_txr_residency_publish(&frame->cache, next.handle) < 0) {
        int error = errno;
        if(pvr_txr_residency_abort(&frame->cache, next.handle) < 0)
            frame->state = UNKNOWN;
        return fail(error);
    }
    next.session = frame->session;
    frame->held[frame->count++] = next;
    *binding = next;
    return 0;
}

static int abort_read(dotr_picture_frame_t *frame, int error) {
    if(pvr_txr_residency_abort(&frame->cache, frame->pending.handle) < 0) {
        frame->state = UNKNOWN;
        return -EIO;
    }
    frame->state = PREPARING;
    return error;
}

int dotr_picture_read(dotr_picture_frame_t *frame, unsigned row,
                      const uint32_t *checksums, dotr_picture_binding_t *binding) {
#ifdef DOTR_TEST_ASSET_HASHES
    if(!checksums) return -EINVAL;
#endif
    if(!frame || !binding || row >= DOTR_PICTURE_COUNT)
        return -EINVAL;
    if(frame->state != READING) {
        if(!dotr_picture_acquire(frame, row, binding))
            return 0;
        if(errno != ENOENT)
            return -errno;
        pvr_txr_surface_t *surface;
        frame->pending = (dotr_picture_binding_t){.row = row, .session = frame->session};
        if(pvr_txr_residency_reserve(&frame->cache, row, &frame->pending.handle, &surface) < 0)
            return -errno;
        if(surface->byte_size != DOTR_PICTURE_BYTES)
            return abort_read(frame, -ERANGE);
        int rc = dotr_vram_read_range_begin(&frame->read, "/cd/DATA/PICTURE.VQ",
                                           DOTR_GALLERY_FILE_BYTES, row * DOTR_PICTURE_BYTES,
                                           surface->vram, DOTR_PICTURE_BYTES, surface->capacity);
        if(rc < 0)
            return abort_read(frame, rc == -EBUSY ? -EAGAIN : rc);
        frame->state = READING;
        return -EAGAIN;
    }
    if(frame->pending.row != row)
        return -EBUSY;
#ifdef DOTR_TEST_ASSET_HASHES
    const volatile uint32_t *pixels = frame->read.destination;
#endif
    int rc = dotr_vram_read_poll(&frame->read, NULL);
    if(rc == -EAGAIN)
        return rc;
    if(rc < 0)
        return abort_read(frame, rc);
#ifdef DOTR_TEST_ASSET_HASHES
    if(dotr_gallery_vram_crc32(pixels) != checksums[row])
        return abort_read(frame, -EBADMSG);
#endif
    if(pvr_txr_residency_publish(&frame->cache, frame->pending.handle) < 0)
        return abort_read(frame, -errno);
    frame->state = PREPARING;
    frame->held[frame->count++] = frame->pending;
    *binding = frame->pending;
    return 0;
}

int dotr_picture_cancel(dotr_picture_frame_t *frame) {
    if(!frame)
        return -EINVAL;
    if(frame->state != READING)
        return frame->state == UNKNOWN ? -EIO : 0;
    dotr_vram_read_cancel(&frame->read);
    if(dotr_vram_read_poll(&frame->read, NULL) == -EAGAIN)
        return -EAGAIN;
    return abort_read(frame, 0);
}

static int release_all(dotr_picture_frame_t *frame) {
    while(frame->count) {
        if(pvr_txr_residency_unpin(&frame->cache, frame->held[frame->count-1].handle) < 0) {
            frame->state = UNKNOWN;
            return -1;
        }
        --frame->count;
    }
    frame->state = PREPARING;
    return 0;
}

int dotr_picture_discard(dotr_picture_frame_t *frame) {
    if(!frame || frame->state != PREPARING) return fail(EBUSY);
    return release_all(frame);
}

int dotr_picture_begin(dotr_picture_frame_t *frame) {
    if(!frame || frame->state != PREPARING) return fail(EBUSY);
    frame->state = ISSUING;
    pvr_scene_begin();
    return 0;
}

static const pvr_txr_surface_t *held_surface(const dotr_picture_frame_t *frame,
                                              dotr_picture_binding_t binding, unsigned state) {
    if(frame && frame->state == state && frame->session == binding.session) {
        for(unsigned i = 0; i < frame->count; ++i) {
            const dotr_picture_binding_t *held = &frame->held[i];
            if(held->row == binding.row && held->handle.slot == binding.handle.slot &&
               held->handle.generation == binding.handle.generation)
                return &frame->surfaces[held->handle.slot];
        }
    }
    errno = ESTALE;
    return NULL;
}

const pvr_txr_surface_t *dotr_picture_surface(const dotr_picture_frame_t *frame,
                                              dotr_picture_binding_t binding) {
    return held_surface(frame,binding,ISSUING);
}

const pvr_txr_surface_t *dotr_picture_prepared(const dotr_picture_frame_t *frame,
                                               dotr_picture_binding_t binding) {
    return held_surface(frame,binding,PREPARING);
}

int dotr_picture_finish(dotr_picture_frame_t *frame, pvr_render_ticket_t *ticket) {
    if(!ticket) return fail(EINVAL);
    if(!frame || frame->state != ISSUING) return fail(EBUSY);
    if(pvr_scene_finish_tracked(&frame->ticket) < 0) {
        frame->state = UNKNOWN;
        return -1;
    }
    *ticket = frame->ticket;
    frame->state = SUBMITTED;
    return 0;
}

int dotr_picture_retire(dotr_picture_frame_t *frame) {
    pvr_render_stage_t stage;
    if(!frame || frame->state != SUBMITTED) return fail(EBUSY);
    if(pvr_render_ticket_get_stage(&frame->ticket, &stage) < 0) return -1;
    if(stage < PVR_RENDER_STAGE_COMPLETE) return fail(EAGAIN);
    return release_all(frame);
}

int dotr_picture_close(dotr_picture_frame_t *frame) {
    if(!frame || frame->state != PREPARING || frame->count) return fail(EBUSY);
    if(pvr_txr_residency_destroy(&frame->cache) < 0) return -1;
    frame->state = CLOSED;
    return 0;
}
