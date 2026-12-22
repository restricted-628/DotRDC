#include "campaign_stone_textures.h"
#include "ready_texture_read.h"
#ifdef DOTR_SCENE_BANKS
#include "scene_bank.h"
#endif

#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint16_t width, height; } stone_surface_plan_t;
typedef struct { dotr_model_extent_t extent; uint32_t upload_offset; uint8_t surface; } stone_read_plan_t;
typedef struct { uint8_t slot, texture, surface; } stone_binding_plan_t;

#include "campaign_stone_textures.inc"

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

typedef struct dotr_campaign_stone_textures_state {
#ifdef DOTR_SCENE_BANKS
    _Alignas(32) dotr_scene_writer_t writer;
#else
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
#endif
    dotr_model_verify_t verify;
    void *scratch;
    uint32_t medium, generation;
    uint32_t palette[256];
    pvr_txr_surface_t textures[SURFACE_COUNT];
    unsigned bank, read;
    int failure;
    bool closing, cancel_requested, acquired, palette_live;
} stone_state_t;

_Static_assert(SURFACE_COUNT == COUNT(surfaces), "opening surface plan count");
_Static_assert(sizeof(stone_state_t) % 32u == 0, "opening reader alignment");

static int device_error(void) { return errno ? -errno : -EIO; }

int dotr_campaign_stone_textures_begin(dotr_campaign_stone_textures_t *owner, uint32_t medium,
    unsigned bank, void *scratch, size_t capacity, dotr_model_verify_t verify) {
    if(!owner || !medium || bank >= 4 || !scratch || ((uintptr_t)scratch & 31u) ||
       capacity < DOTR_MODEL_READ_BYTES || !verify)
        return -EINVAL;
    if(owner->state)
        return -EBUSY;
    stone_state_t *state = aligned_alloc(32, sizeof(*state));
    if(!state)
        return -ENOMEM;
    memset(state, 0, sizeof(*state));
    state->medium = medium;
    state->scratch = scratch;
    state->bank = bank;
    state->verify = verify;
    owner->state = state;
    return 0;
}

#ifndef DOTR_SCENE_BANKS
static int staging_read(stone_state_t *state, const stone_read_plan_t *plan) {
    if(!state->generation) {
        const int status = dotr_model_begin(&state->reader, "DATA/CAMSTONE.AFS", package_bytes,
            &plan->extent, state->scratch, DOTR_MODEL_READ_BYTES, state->verify, &state->generation);
        if(status < 0)
            return status;
    }
    int status = dotr_model_poll(&state->reader, state->generation);
    if(status < 0)
        return status;
    const void *data;
    size_t bytes;
    status = dotr_model_acquire(&state->reader, state->generation, &data, &bytes);
    if(status < 0)
        return status;
    state->acquired = true;
    if(bytes != sizeof(state->palette))
        status = -EBADMSG;
    else
        memcpy(state->palette, data, bytes);
    const int release = dotr_model_release(&state->reader, state->generation);
    if(release < 0)
        return release;
    state->generation = 0;
    state->acquired = false;
    return status == -EAGAIN ? -EIO : status;
}

static int read_texture(stone_state_t *state, const stone_read_plan_t *plan) {
    if(plan->surface >= SURFACE_COUNT)
        return -EBADMSG;
    pvr_txr_surface_t *surface = &state->textures[plan->surface];
    if(!surface->vram) {
        if(plan->upload_offset)
            return -EBADMSG;
        const stone_surface_plan_t *layout = &surfaces[plan->surface];
        if(pvr_txr_surface_alloc(surface, layout->width, layout->height,
                PVR_TXR_SURFACE_PAL8BPP, PVR_TXR_SURFACE_TWIDDLED, false) < 0)
            return device_error();
    }
    /* Only overlap adjacent bands in this still-unpublished allocation.
     * The next surface (and the palette) has its own admission step. */
    const stone_read_plan_t *next = state->read + 1u < COUNT(reads) ? plan + 1 : NULL;
    return dotr_ready_texture_band(&state->direct, "/cd/DATA/CAMSTONE.AFS", package_bytes,
        &plan->extent, surface, plan->upload_offset,
        next && next->surface == plan->surface &&
        next->upload_offset == plan->upload_offset + plan->extent.stored_bytes
            ? &next->extent : NULL);
}

#endif

static int available(const stone_state_t *state, uint32_t medium) {
    if(!state || state->closing)
        return -ENOENT;
    if(state->medium != medium)
        return -ESTALE;
    if(state->failure)
        return state->failure;
    return state->read == COUNT(reads) ? 0 : -EAGAIN;
}

int dotr_campaign_stone_textures_poll(dotr_campaign_stone_textures_t *owner, uint32_t medium) {
    stone_state_t *state = owner ? owner->state : NULL;
    const int status = available(state, medium);
    if(status != -EAGAIN)
        return status;
#ifdef DOTR_SCENE_BANKS
    const int progress = dotr_scene_bank_step(&state->writer, &dotr_bank_stone,
        state->textures, SURFACE_COUNT, state->palette, sizeof(state->palette));
#else
    const stone_read_plan_t *plan = &reads[state->read];
    const int progress = plan->surface == UINT8_MAX ? staging_read(state, plan) : read_texture(state, plan);
#endif
    if(progress < 0) {
        if(progress != -EAGAIN)
            state->failure = progress;
        return progress;
    }
#ifdef DOTR_SCENE_BANKS
    state->read = COUNT(reads);
#else
    if(++state->read != COUNT(reads))
        return -EAGAIN;
#endif
    state->scratch = NULL;
    return 0;
}

int dotr_campaign_stone_textures_bind(const dotr_campaign_stone_textures_t *owner,
    uint32_t medium, unsigned slot, unsigned texture, pvr_chunk_texture_binding_t *out) {
    if(!out)
        return -EINVAL;
    const stone_state_t *state = owner ? owner->state : NULL;
    const int status = available(state, medium);
    if(status < 0)
        return status;
    for(unsigned i = 0; i < COUNT(bindings); ++i) {
        const stone_binding_plan_t *binding = &bindings[i];
        if(binding->slot == slot && binding->texture == texture) {
            *out = (pvr_chunk_texture_binding_t){texture, state->bank, &state->textures[binding->surface]};
            return 0;
        }
    }
    return -ENOENT;
}

int dotr_campaign_stone_textures_activate(const dotr_campaign_stone_textures_t *owner,
                                          uint32_t medium, bool retained) {
    stone_state_t *state = owner ? owner->state : NULL;
    const int status = available(state, medium);
    if(status < 0)
        return status;
    if(retained && state->palette_live)
        return 0;
    state->palette_live = false;
    pvr_set_pal_format(PVR_PAL_ARGB8888);
    if(pvr_set_pal_entries(state->bank * 256, state->palette, 256) < 0)
        return device_error();
    state->palette_live = true;
    return 0;
}

static int drain(stone_state_t *state) {
#ifdef DOTR_SCENE_BANKS
    return dotr_scene_bank_drain(&state->writer);
#else
    const int direct = dotr_ready_texture_drain(&state->direct);
    if(direct < 0)
        return direct;
    if(!state->generation)
        return 0;
    if(state->acquired)
        return dotr_model_release(&state->reader, state->generation);
    if(!state->cancel_requested) {
        const int status = dotr_model_cancel(&state->reader, state->generation);
        if(status < 0 && status != -EALREADY)
            return status;
        state->cancel_requested = true;
    }
    const int status = dotr_model_discard(&state->reader, state->generation);
    return status == -EBUSY ? -EAGAIN : status;
#endif
}

int dotr_campaign_stone_textures_close(dotr_campaign_stone_textures_t *owner) {
    if(!owner)
        return -EINVAL;
    stone_state_t *state = owner->state;
    if(!state)
        return 0;
    state->closing = true;
    int status = drain(state);
    if(status < 0)
        return status;
    for(unsigned i = 0; i < SURFACE_COUNT; ++i)
        pvr_txr_surface_release(&state->textures[i]);
    free(state);
    owner->state = NULL;
    return 0;
}
