#include "title_assets.h"

#include <errno.h>

enum { CLOSED, LOADING, READY, PINNED, SUBMITTED };
static const uint16_t sizes[DOTR_TITLE_SURFACES][2] = {
    {512,256}, {128,256}, {512,128}, {128,128}, {512,64}, {128,64}, {256,256}
};

static int device_error(void) {
    return errno ? -errno : -EIO;
}

int dotr_title_assets_begin(dotr_title_assets_t *owner, uint32_t medium,
                            unsigned first_bank, uint64_t *generation) {
    if(!owner || !generation || first_bank > 2) return -EINVAL;
    if(owner->state != CLOSED) return -EBUSY;
    if(owner->generation == UINT64_MAX) return -EOVERFLOW;
    owner->state = LOADING;
    owner->member = owner->offset = 0;
    owner->medium = medium;
    owner->first_bank = first_bank;
    *generation = ++owner->generation;
    return 0;
}

static int loading(const dotr_title_assets_t *owner, uint64_t generation, uint32_t medium) {
    if(!owner) return -EINVAL;
    if(!generation || generation != owner->generation || medium != owner->medium) return -ESTALE;
    return owner->state == LOADING ? 0 : -EBUSY;
}

static int check_slice(dotr_title_assets_t *owner, uint64_t generation, uint32_t medium,
                       unsigned member, size_t offset, size_t bytes, size_t *length) {
    const int status=loading(owner,generation,medium);
    if(status<0) return status;
    if(!bytes || (bytes&2047u) || member>DOTR_TITLE_SURFACES ||
       member!=owner->member || offset!=owner->offset)
        return -EINVAL;
    *length=member ? (size_t)sizes[member-1][0]*sizes[member-1][1] : sizeof(owner->palette);
    return offset>*length || bytes>*length-offset ? -ERANGE : 0;
}

static void receive(dotr_title_assets_t *owner,size_t bytes,size_t length) {
    owner->offset+=bytes;
    if(owner->offset==length) {
        ++owner->member;
        owner->offset=0;
    }
}

int dotr_title_assets_target(dotr_title_assets_t *owner,uint64_t generation,uint32_t medium,
                             unsigned member,size_t offset,size_t bytes,void **target,size_t *capacity) {
    size_t length;
    int status=check_slice(owner,generation,medium,member,offset,bytes,&length);
    if(status<0) return status;
    if(!target || !capacity) return -EINVAL;
    if(!member) {
        *target=owner->palette;
        *capacity=sizeof(owner->palette);
        return 0;
    }
    pvr_txr_surface_t *surface=&owner->surfaces[member-1];
    if(!surface->vram) {
        if(offset) return -ENODATA;
        if(pvr_txr_surface_alloc(surface,sizes[member-1][0],sizes[member-1][1],
           PVR_TXR_SURFACE_PAL8BPP,PVR_TXR_SURFACE_TWIDDLED,false)<0)
            return device_error();
    }
    if(surface->capacity<length) return -ENOSPC;
    *target=(uint8_t *)surface->vram+offset;
    *capacity=length-offset;
    return 0;
}

int dotr_title_assets_received(dotr_title_assets_t *owner,uint64_t generation,uint32_t medium,
                               unsigned member,size_t offset,size_t bytes) {
    size_t length;
    const int status=check_slice(owner,generation,medium,member,offset,bytes,&length);
    if(status<0) return status;
    if(member && !owner->surfaces[member-1].vram) return -EINVAL;
    receive(owner,bytes,length);
    return 0;
}

int dotr_title_assets_commit(dotr_title_assets_t *owner, uint64_t generation, uint32_t current_medium) {
    int status = loading(owner, generation, current_medium);
    if(status < 0) return status;
    if(owner->member != DOTR_TITLE_SURFACES + 1) return -EAGAIN;
    if(pvr_set_pal_entries(256 * owner->first_bank, owner->palette, 512) < 0) return device_error();
    pvr_set_pal_format(PVR_PAL_ARGB8888);
    owner->state = READY;
    return 0;
}

int dotr_title_assets_ready(const dotr_title_assets_t *owner, uint32_t medium) {
    if(!owner) return -EINVAL;
    if(owner->medium != medium) return -ESTALE;
    return owner->state == READY ? 0 : -EBUSY;
}

int dotr_title_assets_pin(dotr_title_assets_t *owner, uint32_t medium) {
    int status = dotr_title_assets_ready(owner, medium);
    if(status < 0) return status;
    owner->state = PINNED;
    return 0;
}

int dotr_title_assets_pinned(const dotr_title_assets_t *owner, uint64_t generation) {
    if(!owner || owner->generation != generation) return -ESTALE;
    return owner->state == PINNED ? 0 : -EBUSY;
}

int dotr_title_assets_submitted(dotr_title_assets_t *owner, const pvr_render_ticket_t *ticket) {
    if(!owner || !ticket || !ticket->id) return -EINVAL;
    if(owner->state != PINNED) return -EBUSY;
    owner->ticket = *ticket;
    owner->state = SUBMITTED;
    return 0;
}

int dotr_title_assets_retire(dotr_title_assets_t *owner) {
    if(!owner) return -EINVAL;
    if(owner->state == READY || owner->state == CLOSED) return 0;
    if(owner->state != SUBMITTED) return -EBUSY;
    pvr_render_stage_t stage;
    if(pvr_render_ticket_get_stage(&owner->ticket, &stage) < 0) return device_error();
    if(stage < PVR_RENDER_STAGE_COMPLETE) return -EAGAIN;
    owner->state = READY;
    return 0;
}

int dotr_title_assets_close(dotr_title_assets_t *owner, uint64_t generation) {
    if(!owner) return -EINVAL;
    if(!generation || generation != owner->generation) return -ESTALE;
    if(owner->state == SUBMITTED) {
        int status = dotr_title_assets_retire(owner);
        if(status < 0) return status;
    }
    if(owner->state == PINNED) return -EBUSY;
    for(unsigned i = 0; i < DOTR_TITLE_SURFACES; ++i)
        if(owner->surfaces[i].vram) pvr_txr_surface_release(&owner->surfaces[i]);
    owner->state = CLOSED;
    return 0;
}
