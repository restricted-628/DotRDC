#include "practice_scene_owner.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { PRACTICE_FRAME_BANKS = 3 };

typedef struct dotr_practice_scene_bindings {
    dotr_practice_opaque_stage_t stage;
    dotr_practice_wall_binding_t walls;
    dotr_practice_mark_materials_t marks;
    dotr_practice_opaque_storage_t opaque;
    dotr_practice_stage_cache_t *stage_cache;
    uint32_t assets_lease, medium;
    uint32_t frame_generations[PRACTICE_FRAME_BANKS];
} practice_bindings_t;

_Static_assert(sizeof(practice_bindings_t) % 32u == 0, "scene header storage alignment");

int dotr_practice_scene_begin(dotr_practice_scene_owner_t *owner, uint32_t medium,
                              dotr_model_verify_t verify, const int leaders[2]) {
    if(!owner)
        return -EINVAL;
    if(owner->closing)
        return -EBUSY;
    if(owner->failure)
        return owner->failure;
    return dotr_practice_assets_begin_selected(&owner->assets, medium, verify, leaders);
}

static void configure_model_context(pvr_poly_cxt_t *out, pvr_list_t list) {
    pvr_poly_cxt_col(out, list);
    out->depth.comparison = PVR_DEPTHCMP_GEQUAL;
    out->gen.fog_type = PVR_FOG_VERTEX;
    out->gen.specular = true;
    out->txr.env = PVR_TXRENV_MODULATE;
}

static int bind_scene(dotr_practice_scene_owner_t *owner, uint32_t medium) {
    uint32_t lease;
    int status = dotr_practice_assets_acquire(&owner->assets, medium, &lease);
    if(status < 0)
        return status;

    size_t strips;
    status = dotr_practice_opaque_strip_count(&owner->assets, lease, &strips);
    if(status < 0)
        goto release;
    const size_t per_strip = sizeof(pvr_poly_hdr_t) + sizeof(const pvr_poly_hdr_t *);
    if(strips > (SIZE_MAX - sizeof(practice_bindings_t) - 31u) / per_strip) {
        status = -EOVERFLOW;
        goto release;
    }
    const size_t bytes = sizeof(practice_bindings_t) + strips * per_strip;
    practice_bindings_t *binding = aligned_alloc(32, (bytes + 31u) & ~(size_t)31u);
    if(!binding) {
        status = -ENOMEM;
        goto release;
    }
    memset(binding, 0, sizeof(*binding));
    binding->assets_lease = lease;
    binding->medium = medium;
    binding->opaque.headers = (pvr_poly_hdr_t *)(binding + 1);
    binding->opaque.material_slots = (const pvr_poly_hdr_t **)(binding->opaque.headers + strips);
    binding->opaque.strip_capacity = strips;

    pvr_poly_cxt_t base;
    configure_model_context(&base, PVR_LIST_OP_POLY);
    status = dotr_practice_opaque_stage_bind(&binding->stage, &owner->assets, lease,
                                             &base, &binding->opaque);
    if(status == 0) {
        configure_model_context(&base, PVR_LIST_TR_POLY);
        status = dotr_practice_stage_walls_bind(&binding->walls, &owner->assets, lease, &base);
    }
    if(status == 0) {
        dotr_practice_mark_materials(&binding->marks);
        status = dotr_practice_prepare_slots(&owner->assets, lease);
    }
    if(status == 0) {
        binding->stage_cache = dotr_practice_stage_cache_create();
        owner->bindings = binding;
        return 0;
    }
    free(binding);

release:
    dotr_practice_assets_release(&owner->assets, lease);
    return status;
}

int dotr_practice_scene_poll(dotr_practice_scene_owner_t *owner, uint32_t medium) {
    if(!owner)
        return -EINVAL;
    if(owner->closing || !owner->assets.state)
        return -ENOENT;
    if(owner->failure)
        return owner->failure;
    int status = dotr_practice_assets_poll(&owner->assets, medium);
    if(status == 0 && !owner->bindings)
        status = bind_scene(owner, medium);
    if(status < 0 && status != -EAGAIN)
        owner->failure = status;
    return status;
}

const dotr_practice_model_asset_t *dotr_practice_scene_model(const dotr_practice_scene_owner_t *owner,
                                                             unsigned slot) {
    if(!owner || owner->closing || owner->failure || !owner->bindings)
        return NULL;
    return dotr_practice_assets_model(&owner->assets, owner->bindings->assets_lease, slot);
}

int dotr_practice_scene_acquire(dotr_practice_scene_owner_t *owner, uint32_t medium,
                                dotr_practice_scene_frame_t *out) {
    if(!owner || !out)
        return -EINVAL;
    if(owner->closing || !owner->assets.state)
        return -ENOENT;
    if(owner->failure)
        return owner->failure;
    practice_bindings_t *binding = owner->bindings;
    if(!binding)
        return -EAGAIN;
    if(binding->medium != medium)
        return -ESTALE;
    if(owner->last_frame == UINT32_MAX)
        return -EOVERFLOW;
    for(unsigned i = 0; i < PRACTICE_FRAME_BANKS; ++i) {
        if(!binding->frame_generations[i]) {
            const uint32_t generation = ++owner->last_frame;
            binding->frame_generations[i] = generation;
            *out = (dotr_practice_scene_frame_t){&binding->stage, &binding->walls,
                                                &binding->marks, generation, binding->stage_cache};
            return 0;
        }
    }
    return -ENOSPC;
}

int dotr_practice_scene_release(dotr_practice_scene_owner_t *owner, uint32_t generation) {
    if(!owner || !owner->bindings || !generation)
        return -ESTALE;
    for(unsigned i = 0; i < PRACTICE_FRAME_BANKS; ++i) {
        if(owner->bindings->frame_generations[i] == generation) {
            owner->bindings->frame_generations[i] = 0;
            return 0;
        }
    }
    return -ESTALE;
}

int dotr_practice_scene_close(dotr_practice_scene_owner_t *owner) {
    if(!owner)
        return -EINVAL;
    practice_bindings_t *binding = owner->bindings;
    if(!owner->closing) {
        owner->closing = true;
        if(binding)
            dotr_practice_clear_slot_clocks(&owner->assets, binding->assets_lease);
    }
    if(binding) {
        for(unsigned i = 0; i < PRACTICE_FRAME_BANKS; ++i) {
            if(binding->frame_generations[i])
                return -EAGAIN;
        }
        const int status = dotr_practice_assets_release(&owner->assets, binding->assets_lease);
        if(status < 0)
            return status;
        dotr_practice_stage_cache_destroy(binding->stage_cache);
        free(binding);
        owner->bindings = NULL;
    }
    const int status = dotr_practice_assets_close(&owner->assets);
    if(status == 0) {
        owner->failure = 0;
        owner->closing = false;
    }
    return status;
}
