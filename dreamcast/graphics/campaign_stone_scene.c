#include "campaign_stone_scene.h"
#include "campaign_stone_textures.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { VERTEX, POLYGON, SKIN, MATERIAL, SKELETON, MOTION, ROLE_COUNT };
enum { FRAME_LEASES = 3, SLOT_TEXTURES = 3 };

typedef struct {
    uint8_t range[ROLE_COUNT];
    uint8_t nodes, surfaces, channels;
    uint16_t frames, strips;
    float translation_factor;
} stone_body_plan_t;

#include "campaign_stone_scene.inc"

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

typedef struct {
    pvr_chunk_cache_draw_t geometry;
    void *cache_memory;
    const pvr_poly_hdr_t **materials;
    pvr_poly_hdr_t *headers;
    pvr_chunk_texture_binding_t textures[SLOT_TEXTURES];
    dotr_practice_model_asset_t asset;
    dotr_practice_model_draw_t draw;
} stone_model_t;

typedef struct dotr_campaign_stone_scene_state {
    dotr_model_reader_t reader;
    dotr_model_verify_t verify;
    dotr_campaign_stone_textures_t textures;
    stone_model_t models[DOTR_CAMPAIGN_STONE_COUNT];
    const dotr_practice_model_draw_t *draws[DOTR_CAMPAIGN_STONE_COUNT];
    void *inputs[COUNT(body_ranges)];
    uint32_t medium, generation, leases[FRAME_LEASES];
    unsigned model, role;
    int failure;
    bool textures_ready, closing, cancel_requested, acquired;
} stone_state_t;

_Static_assert(COUNT(body_plans) == DOTR_CAMPAIGN_STONE_COUNT, "opening model count");
_Static_assert(sizeof(stone_state_t) % 32u == 0, "opening body reader alignment");

int dotr_campaign_stone_scene_begin(dotr_campaign_stone_scene_t *owner, uint32_t medium,
    unsigned palette, void *scratch, size_t capacity, dotr_model_verify_t verify) {
    if(!owner)
        return -EINVAL;
    if(owner->state)
        return -EBUSY;
    stone_state_t *state = aligned_alloc(32, sizeof(*state));
    if(!state)
        return -ENOMEM;
    memset(state, 0, sizeof(*state));
    const int status = dotr_campaign_stone_textures_begin(&state->textures, medium,
                                                           palette, scratch, capacity, verify);
    if(status < 0) {
        free(state);
        return status;
    }
    state->medium = medium;
    state->verify = verify;
    owner->state = state;
    return 0;
}

static int read_input(stone_state_t *state, unsigned id) {
    const dotr_model_extent_t *extent = &body_ranges[id];
    if(!state->generation) {
        if(state->inputs[id])
            return 0;
        size_t capacity = dotr_model_input_capacity(extent, state->role <= POLYGON);
        state->inputs[id] = aligned_alloc(32, capacity);
        if(!state->inputs[id])
            return -ENOMEM;
        const int status = dotr_model_begin(&state->reader, "DATA/MODEL.AFS", package_bytes,
            extent, state->inputs[id], capacity, state->verify, &state->generation);
        if(status < 0)
            return status == -EAGAIN ? -EIO : status;
    }
    int status = dotr_model_poll(&state->reader, state->generation);
    if(status < 0)
        return status;
    const void *data;
    size_t bytes;
    status = dotr_model_acquire(&state->reader, state->generation, &data, &bytes);
    if(status < 0)
        return status == -EAGAIN ? -EIO : status;
    state->acquired = true;
    status = dotr_model_release(&state->reader, state->generation);
    if(status < 0)
        return status == -EAGAIN ? -EIO : status;
    state->generation = 0;
    state->acquired = false;
    return 0;
}

static dotr_practice_span_t span(const stone_state_t *state, unsigned id) {
    return (dotr_practice_span_t){state->inputs[id], body_ranges[id].logical_bytes};
}

static void free_input(stone_state_t *state, unsigned id) {
    free(state->inputs[id]);
    state->inputs[id] = NULL;
}

static int bind_model(stone_state_t *state, const stone_body_plan_t *plan) {
    const unsigned slot = DOTR_CAMPAIGN_STONE_FIRST + state->model;
    stone_model_t *model = &state->models[state->model];
    size_t nodes;
    const dotr_model_node_sphere_t *spheres = dotr_campaign_opening_model_bounds(slot, &nodes);
    if(!spheres || nodes != plan->nodes || plan->surfaces > SLOT_TEXTURES)
        return -EBADMSG;
    const unsigned vertex = plan->range[VERTEX], polygon = plan->range[POLYGON];
    int status = dotr_practice_build_geometry(&model->geometry, &model->cache_memory,
                                               span(state, vertex), span(state, polygon), spheres);
    if(status < 0)
        return status;
    free_input(state, vertex);
    free_input(state, polygon);
    if(model->geometry.cache.strip_count != plan->strips)
        return -EBADMSG;
    model->asset = (dotr_practice_model_asset_t){
        .geometry = &model->geometry,
        .skin = span(state, plan->range[SKIN]),
        .materials = span(state, plan->range[MATERIAL]),
        .skeleton = state->inputs[plan->range[SKELETON]],
        .root = spheres, .slot = slot, .node_count = nodes,
        .translation_factor = plan->translation_factor,
    };
    if(plan->frames) {
        model->asset.motion[0] = (dotr_practice_motion_asset_t){
            span(state, plan->range[MOTION]), plan->channels, plan->frames};
    }
    for(unsigned i = 0; i < plan->surfaces; ++i) {
        status = dotr_campaign_stone_textures_bind(&state->textures, state->medium, slot, i,
                                                    &model->textures[i]);
        if(status < 0)
            return status;
    }
    const pvr_chunk_texture_table_t textures = {model->textures, plan->surfaces};
    if(pvr_chunk_texture_table_open(&textures, &model->asset.textures) < 0)
        return errno ? -errno : -EIO;

    /* The same rigid Compact layout as the map and arena. Bind the
     * immutable skin in place and share bit-identical PVR headers. */
    const unsigned capacity = plan->strips < 64 ? plan->strips : 64;
    model->headers = aligned_alloc(32, capacity * sizeof(*model->headers));
    model->materials = malloc(plan->strips * sizeof(*model->materials));
    if(!model->headers || !model->materials)
        return -ENOMEM;
    pvr_poly_cxt_t base;
    pvr_poly_cxt_col(&base, PVR_LIST_OP_POLY);
    base.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    base.gen.fog_type = PVR_FOG_VERTEX;
    base.gen.specular = true;
    base.txr.env = PVR_TXRENV_MODULATE;
    status = dotr_battle_field_bind(&model->draw, &model->asset, &base, model->headers,
                                    model->materials, plan->strips, capacity);
    if(status < 0)
        return status;
    if(model->draw.blend_packets)
        return -ENOTSUP;
    state->draws[state->model] = &model->draw;
    return 0;
}

static int available(const stone_state_t *state, uint32_t medium) {
    if(!state || state->closing)
        return -ENOENT;
    if(state->medium != medium)
        return -ESTALE;
    if(state->failure)
        return state->failure;
    return state->model == DOTR_CAMPAIGN_STONE_COUNT ? 0 : -EAGAIN;
}

static int progress(stone_state_t *state) {
    if(!state->textures_ready) {
        const int status = dotr_campaign_stone_textures_poll(&state->textures, state->medium);
        if(status < 0)
            return status;
        state->textures_ready = true;
    }
    const stone_body_plan_t *plan = &body_plans[state->model];
    while(state->role < ROLE_COUNT) {
        const unsigned id = plan->range[state->role];
        if(id != UINT8_MAX) {
            const int status = read_input(state, id);
            if(status < 0)
                return status;
        }
        ++state->role;
    }
    const int status = bind_model(state, plan);
    if(status < 0)
        return status == -EAGAIN ? -EIO : status;
    state->role = 0;
    return ++state->model == DOTR_CAMPAIGN_STONE_COUNT ? 0 : -EAGAIN;
}

int dotr_campaign_stone_scene_poll(dotr_campaign_stone_scene_t *owner, uint32_t medium) {
    stone_state_t *state = owner ? owner->state : NULL;
    const int status = available(state, medium);
    if(status != -EAGAIN)
        return status;
    /* Bind completion isn't a device wait. Start the next body's read
     * now, without polling an outstanding transfer twice. */
    const unsigned model = state->model;
    int result = progress(state);
    if(result == -EAGAIN && state->model != model)
        result = progress(state);
    if(result < 0 && result != -EAGAIN)
        state->failure = result;
    return result;
}

int dotr_campaign_stone_scene_acquire(dotr_campaign_stone_scene_t *owner, uint32_t medium,
                                      dotr_campaign_stone_scene_view_t *out) {
    if(!out)
        return -EINVAL;
    stone_state_t *state = owner ? owner->state : NULL;
    const int status = available(state, medium);
    if(status < 0)
        return status;
    if(owner->last_lease == UINT32_MAX)
        return -EOVERFLOW;
    for(unsigned i = 0; i < FRAME_LEASES; ++i) {
        if(!state->leases[i]) {
            state->leases[i] = ++owner->last_lease;
            *out = (dotr_campaign_stone_scene_view_t){state->draws, state->leases[i]};
            return 0;
        }
    }
    return -ENOSPC;
}

static uint32_t *find_lease(stone_state_t *state, uint32_t lease) {
    if(state && lease) {
        for(unsigned i = 0; i < FRAME_LEASES; ++i) {
            if(state->leases[i] == lease)
                return &state->leases[i];
        }
    }
    return NULL;
}

int dotr_campaign_stone_scene_activate(const dotr_campaign_stone_scene_t *owner,
                                       uint32_t lease, bool retained) {
    stone_state_t *state = owner ? owner->state : NULL;
    if(!find_lease(state, lease))
        return -ESTALE;
    return dotr_campaign_stone_textures_activate(&state->textures, state->medium, retained);
}

int dotr_campaign_stone_scene_release(dotr_campaign_stone_scene_t *owner, uint32_t lease) {
    uint32_t *entry = find_lease(owner ? owner->state : NULL, lease);
    if(!entry)
        return -ESTALE;
    *entry = 0;
    return 0;
}

static int drain(stone_state_t *state) {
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
}

int dotr_campaign_stone_scene_close(dotr_campaign_stone_scene_t *owner) {
    if(!owner)
        return -EINVAL;
    stone_state_t *state = owner->state;
    if(!state)
        return 0;
    state->closing = true;
    for(unsigned i = 0; i < FRAME_LEASES; ++i) {
        if(state->leases[i])
            return -EAGAIN;
    }
    int status = drain(state);
    if(status < 0)
        return status;
    state->generation = 0;
    status = dotr_campaign_stone_textures_close(&state->textures);
    if(status < 0)
        return status;
    for(unsigned i = 0; i < COUNT(state->models); ++i) {
        free(state->models[i].cache_memory);
        free(state->models[i].materials);
        free(state->models[i].headers);
    }
    for(unsigned i = 0; i < COUNT(state->inputs); ++i)
        free(state->inputs[i]);
    free(state);
    owner->state = NULL;
    return 0;
}
