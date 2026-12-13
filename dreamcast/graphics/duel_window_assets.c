#include "duel_window_assets.h"

#include <errno.h>
#include <string.h>

enum { CLOSED, LOADING, READY, FAILED, CLOSING };
enum { HUD_SIDE = 256, HUD_CHUNK_BYTES = 32768, HUD_CHUNK_COUNT = 5 };

static int device_error(void) {
    return errno ? -errno : -EIO;
}

static int fail(dotr_duel_window_assets_t *owner, int status) {
    owner->phase = FAILED;
    owner->failure = status;
    return status;
}

int dotr_duel_windows_begin(dotr_duel_window_assets_t *owner, uint32_t medium,
                             unsigned first_bank, uint32_t *generation) {
    if(!owner || !medium || !generation || first_bank > 2)
        return -EINVAL;
    if(owner->phase != CLOSED)
        return -EBUSY;
    if(owner->generation == UINT32_MAX)
        return -EOVERFLOW;
    owner->phase = LOADING;
    owner->medium = medium;
    owner->bank = first_bank;
    owner->practice = NULL;
    owner->chunk = 0;
    *generation = ++owner->generation;
    return 0;
}

static int check_chunk(dotr_duel_window_assets_t *owner,uint32_t generation,
                       uint32_t medium,unsigned member,size_t offset,size_t bytes) {
    if(!owner)
        return -EINVAL;
    if(!generation || generation != owner->generation || medium != owner->medium)
        return -ESTALE;
    if(owner->phase != LOADING)
        return -EBUSY;

    if(!owner->chunk)
        return !member && !offset && bytes==sizeof(owner->palette) ? 0 : -EINVAL;
    const unsigned half=owner->chunk-1;
    const size_t low = HUD_CHUNK_BYTES + (owner->practice ? 2048u : 0u);
    return member==1+half/2 && offset==(half%2 ? low : 0) && bytes==(half%2 ? HUD_CHUNK_BYTES : low)
        ? 0 : -EINVAL;
}

static void receive_chunk(dotr_duel_window_assets_t *owner) {
    if(++owner->chunk == HUD_CHUNK_COUNT)
        owner->phase = READY;
}

int dotr_duel_windows_target(dotr_duel_window_assets_t *owner,uint32_t generation,
                              uint32_t medium,unsigned member,size_t offset,size_t bytes,
                              pvr_txr_surface_t **surface) {
    const int status=check_chunk(owner,generation,medium,member,offset,bytes);
    if(status<0) return status;
    if(!member || !surface) return -EINVAL;
    *surface=&owner->surfaces[member-1];
    if(!(*surface)->vram) {
        if(offset) return -ENODATA;
        const unsigned side = owner->practice ? 2 * HUD_SIDE : HUD_SIDE;
        if(pvr_txr_surface_alloc(*surface, side, side,
                owner->practice ? PVR_TXR_SURFACE_ARGB1555 : PVR_TXR_SURFACE_PAL8BPP,
                owner->practice ? PVR_TXR_SURFACE_VQ : PVR_TXR_SURFACE_TWIDDLED, false) < 0)
            return device_error();
    }
    return 0;
}

int dotr_duel_windows_received(dotr_duel_window_assets_t *owner,uint32_t generation,
                                uint32_t medium,unsigned member,size_t offset,size_t bytes) {
    const int status=check_chunk(owner,generation,medium,member,offset,bytes);
    if(status<0) return status;
    if(!member || !owner->surfaces[member-1].vram) return -EINVAL;
    receive_chunk(owner);
    return 0;
}

int dotr_duel_windows_write(dotr_duel_window_assets_t *owner, uint32_t generation,
                             uint32_t medium, unsigned member, size_t offset,
                             const void *data, size_t bytes) {
    if(!data || ((uintptr_t)data&31u)) return -EINVAL;
    int status=check_chunk(owner,generation,medium,member,offset,bytes);
    if(status<0) return status;
    if(!member) memcpy(owner->palette,data,bytes);
    else {
        pvr_txr_surface_t *surface;
        status=dotr_duel_windows_target(owner,generation,medium,member,offset,bytes,&surface);
        if(status<0) return fail(owner,status);
        if(pvr_txr_surface_upload_part(surface,offset,data,bytes,PVR_TXR_TRANSFER_DMA)<0)
            return fail(owner,device_error());
    }
    receive_chunk(owner);
    return 0;
}

int dotr_duel_windows_ready(const dotr_duel_window_assets_t *owner, uint32_t medium) {
    if(!owner)
        return -EINVAL;
    if(owner->phase == CLOSED || owner->phase == CLOSING)
        return -ENOENT;
    if(owner->phase == FAILED)
        return owner->failure;
    if(medium != owner->medium)
        return -ESTALE;
    return owner->phase == READY ? 0 : -EAGAIN;
}

int dotr_duel_windows_acquire(dotr_duel_window_assets_t *owner, uint32_t medium,
                               dotr_duel_window_view_t *view) {
    if(!view)
        return -EINVAL;
    const int status = dotr_duel_windows_ready(owner, medium);
    if(status < 0)
        return status;
    if(owner->last_frame == UINT32_MAX)
        return -EOVERFLOW;
    for(unsigned i = 0; i < DOTR_DUEL_WINDOWS_FRAMES; ++i) {
        if(!owner->frames[i]) {
            const uint32_t frame = ++owner->last_frame;
            owner->frames[i] = frame;
            *view = (dotr_duel_window_view_t){owner->surfaces, owner->bank, frame};
            return 0;
        }
    }
    return -ENOSPC;
}

static uint32_t *find_frame(dotr_duel_window_assets_t *owner, uint32_t frame) {
    if(owner && frame) {
        for(unsigned i = 0; i < DOTR_DUEL_WINDOWS_FRAMES; ++i) {
            if(owner->frames[i] == frame)
                return &owner->frames[i];
        }
    }
    return NULL;
}

int dotr_duel_windows_activate(dotr_duel_window_assets_t *owner, uint32_t frame_generation) {
    if(!find_frame(owner, frame_generation))
        return -ESTALE;
    if(owner->active)
        return 0;
    if(pvr_set_pal_entries(256 * owner->bank, owner->palette, 512) < 0)
        return device_error();
    pvr_set_pal_format(PVR_PAL_ARGB8888);
    owner->active = true;
    return 0;
}

int dotr_duel_windows_release(dotr_duel_window_assets_t *owner, uint32_t frame_generation) {
    uint32_t *frame = find_frame(owner, frame_generation);
    if(!frame)
        return -ESTALE;
    *frame = 0;
    return 0;
}

int dotr_duel_windows_close(dotr_duel_window_assets_t *owner) {
    if(!owner)
        return -EINVAL;
    owner->phase = CLOSING;
    for(unsigned i = 0; i < DOTR_DUEL_WINDOWS_FRAMES; ++i) {
        if(owner->frames[i])
            return -EAGAIN;
    }
    for(unsigned i = 0; i < DOTR_DUEL_WINDOWS_SURFACES; ++i)
        pvr_txr_surface_release(&owner->surfaces[i]);
    owner->active = false;
    owner->practice = NULL;
    owner->failure = 0;
    owner->phase = CLOSED;
    return 0;
}
