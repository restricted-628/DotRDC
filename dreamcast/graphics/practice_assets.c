#include "practice_assets.h"
#include "field_model_bounds.h"
#include "ready_texture_read.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { PRACTICE_CPU, PRACTICE_CACHE, PRACTICE_SURFACE };
enum { LOADING, READY, FAILED, CLOSING };
enum { MAX_SURFACES = 6, FRAME_LEASES = 3 };

typedef struct {
    dotr_model_extent_t extent;
    uint16_t width, height, codebook_entries;
    uint8_t kind;
} practice_member_plan_t;

typedef struct {
    uint16_t identifier;
    uint8_t member;
} practice_surface_plan_t;

typedef struct {
    uint8_t member, channels;
    uint16_t frames;
} practice_motion_plan_t;

typedef struct {
    uint8_t slot, nodes, cache, skin, material, skeleton, surface_count;
    float translation_factor;
    practice_surface_plan_t surfaces[MAX_SURFACES];
    practice_motion_plan_t motion[8];
} practice_model_plan_t;

#include "practice_assets_ranges.inc"

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

#ifdef DOTR_DATA_AFS
_Static_assert(COUNT(practice_stage_order) == PRACTICE_STAGE_MEMBER_COUNT, "stage read order");
#endif

#ifdef DOTR_AFS_DUEL_LEADERS
#include "duel_leaders.inc"
enum { LEADER_CLASSES = 21 };
_Static_assert(COUNT(duel_leader_images) == 2 * LEADER_CLASSES, "both leader sets");
#endif

typedef struct {
    void *memory;
    union {
        pvr_chunk_cache_draw_t geometry;
        pvr_txr_surface_t surface;
    };
} practice_member_t;

typedef struct {
    dotr_practice_model_asset_t view;
    pvr_chunk_texture_binding_t bindings[MAX_SURFACES];
} practice_model_t;

typedef struct dotr_practice_asset_state {
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
    practice_member_t members[COUNT(practice_members)];
    practice_model_t models[COUNT(practice_models)];
    pvr_chunk_cache_draw_t leader_geometry;
    void *leader_cache_memory;
    dotr_model_verify_t verify;
    void *staging;
    uint32_t medium, read_generation, leases[FRAME_LEASES];
    unsigned cursor, member_limit, model_limit, phase;
    uint8_t leaders[2];
    int failure;
    bool reader_leased, cancel_requested, with_leaders;
} practice_state_t;

static int fail(practice_state_t *state, int status) {
    state->phase = FAILED;
    state->failure = status;
    return status;
}

static void *allocate_input(size_t bytes) {
    return aligned_alloc(32, (bytes + 31u) & ~(size_t)31u);
}

static int begin_assets(dotr_practice_assets_t *owner, uint32_t medium,
                        dotr_model_verify_t verify, const int *leaders) {
    if(!owner || !medium)
        return -EINVAL;
    practice_state_t *state = owner->state;
    if(state) {
        const bool same = state->phase == READY && state->medium == medium &&
                          state->with_leaders == (leaders != NULL) &&
                          (!leaders || (state->leaders[0] == leaders[0] && state->leaders[1] == leaders[1]));
        return same ? 0 : -EBUSY;
    }
    state = allocate_input(sizeof(*state));
    if(!state)
        return -ENOMEM;
    memset(state, 0, sizeof(*state));
    state->verify = verify;
    state->medium = medium;
    state->with_leaders = leaders != NULL;
    if(leaders) {
        state->leaders[0] = leaders[0];
        state->leaders[1] = leaders[1];
    }
    state->member_limit = leaders ? COUNT(practice_members) : PRACTICE_STAGE_MEMBER_COUNT;
    state->model_limit = leaders ? COUNT(practice_models) : PRACTICE_STAGE_MODEL_COUNT;
    owner->state = state;
    return 0;
}

int dotr_practice_assets_begin(dotr_practice_assets_t *owner, uint32_t medium, dotr_model_verify_t verify) {
    return begin_assets(owner, medium, verify, NULL);
}

bool dotr_practice_assets_support_leaders(const int model_numbers[2]) {
    if(!model_numbers || COUNT(practice_models) != PRACTICE_STAGE_MODEL_COUNT + 2u)
        return false;
    if(model_numbers[0] == practice_leader_numbers[0] && model_numbers[1] == practice_leader_numbers[1])
        return true;
#ifdef DOTR_AFS_DUEL_LEADERS
    return (unsigned)model_numbers[0] < LEADER_CLASSES &&
           (unsigned)model_numbers[1] - 100u < LEADER_CLASSES;
#else
    return false;
#endif
}

int dotr_practice_assets_begin_selected(dotr_practice_assets_t *owner, uint32_t medium,
                                        dotr_model_verify_t verify, const int model_numbers[2]) {
    if(!model_numbers)
        return -EINVAL;
    if(!dotr_practice_assets_support_leaders(model_numbers))
        return -ENOENT;
    return begin_assets(owner, medium, verify, model_numbers);
}

static int read_surface(practice_state_t *state, unsigned member, const practice_member_plan_t *plan) {
    practice_member_t *asset = &state->members[member];
    pvr_txr_surface_t *surface = &asset->surface;
    if(!surface->vram) {
        int status;
        if(plan->extent.stored_bytes != plan->extent.logical_bytes) {
            /* A compact book may end part way through a sector. Reserve the
             * physical tail outside the sampled descriptor's logical data. */
            asset->memory = pvr_mem_malloc(plan->extent.stored_bytes);
            if(!asset->memory)
                return -ENOMEM;
            status = plan->codebook_entries ?
                pvr_txr_surface_bind_vq(surface, asset->memory, plan->extent.stored_bytes,
                    plan->width, plan->height, PVR_TXR_SURFACE_ARGB1555, plan->codebook_entries, false) :
                pvr_txr_surface_bind(surface, asset->memory, plan->extent.stored_bytes,
                    plan->width, plan->height, PVR_TXR_SURFACE_ARGB1555, PVR_TXR_SURFACE_TWIDDLED, false);
        } else {
            status = plan->codebook_entries ?
                pvr_txr_surface_alloc_vq(surface, plan->width, plan->height, PVR_TXR_SURFACE_ARGB1555,
                    plan->codebook_entries, false) :
                pvr_txr_surface_alloc(surface, plan->width, plan->height, PVR_TXR_SURFACE_ARGB1555,
                    PVR_TXR_SURFACE_TWIDDLED, false);
        }
        if(status < 0)
            return errno ? -errno : -EIO;
        if(surface->byte_size != plan->extent.logical_bytes)
            return -EBADMSG;
    }
    const dotr_model_extent_t *extent = &plan->extent;
#ifdef DOTR_AFS_DUEL_LEADERS
    /* The two leader images are private to slots 5 and 6. The generator
     * verified the same layout, mesh and bounds for every class. */
    if(member >= PRACTICE_STAGE_MEMBER_COUNT) {
        for(unsigned side = 0; side < 2; ++side) {
            const practice_model_plan_t *leader = &practice_models[PRACTICE_STAGE_MODEL_COUNT + side];
            if(member == leader->surfaces[0].member)
                extent = &duel_leader_images[side * LEADER_CLASSES + state->leaders[side] - 100u * side];
        }
    }
#endif
    return dotr_ready_texture_step(&state->direct, "/cd/DATA/MODEL.AFS",
        practice_package_bytes, extent, surface, 0);
}

static int load_cache(practice_member_t *asset, const void *data, size_t bytes) {
    pvr_chunk_cache_section_requirements_t work;
    if(pvr_chunk_cache_section_ordinary_query(data, bytes, &work) < 0)
        return -errno;
    asset->memory = aligned_alloc(work.alignment, work.bytes);
    if(!asset->memory)
        return -ENOMEM;
    if(pvr_chunk_cache_section_load_ordinary(data, bytes, asset->memory, work.bytes, &asset->geometry) < 0)
        return -errno;
    return 0;
}

static int release_reader(practice_state_t *state) {
    const int result = dotr_model_release(&state->reader, state->read_generation);
    if(!result) {
        state->read_generation = 0;
        state->reader_leased = false;
    }
    return result;
}

static unsigned member_at(unsigned cursor) {
#ifdef DOTR_DATA_AFS
    if(cursor < PRACTICE_STAGE_MEMBER_COUNT)
        return practice_stage_order[cursor];
#endif
    return cursor;
}

static int load_member(practice_state_t *state) {
    unsigned member = member_at(state->cursor);
    const practice_member_plan_t *plan = &practice_members[member];
    if(plan->kind == PRACTICE_SURFACE)
        return read_surface(state, member, plan);
    if(!state->read_generation) {
        /* The leader's raw geometry also retires on cache conversion. */
        size_t capacity = plan->kind == PRACTICE_CACHE ? plan->extent.stored_bytes
            : dotr_model_input_capacity(&plan->extent, member == PRACTICE_LEADER_VERTEX ||
                                                        member == PRACTICE_LEADER_POLYGON);
        state->staging = allocate_input(capacity);
        if(!state->staging)
            return -ENOMEM;
        const int result = dotr_model_begin(&state->reader, "DATA/MODEL.AFS", practice_package_bytes,
            &plan->extent, state->staging, capacity, state->verify, &state->read_generation);
        if(result < 0)
            return result == -EAGAIN ? -EIO : result;
    }
    /* The last CPU ticket has retired. Start the very next texture in its
     * final allocation while we verify these bytes. The next cursor owns
     * polling and publication; close drains the writer even on hash failure. */
    if(!state->direct.request && state->reader.committed == plan->extent.logical_bytes &&
       state->cursor + 1 < state->member_limit) {
        unsigned next = member_at(state->cursor + 1);
        if(practice_members[next].kind == PRACTICE_SURFACE) {
            int rc = read_surface(state, next, &practice_members[next]);
            if(rc < 0 && rc != -EAGAIN) return rc;
        }
    }
    const int status = dotr_model_poll(&state->reader, state->read_generation);
    if(status < 0)
        return status;

    const void *data;
    size_t bytes;
    int result = dotr_model_acquire(&state->reader, state->read_generation, &data, &bytes);
    if(result < 0)
        return result == -EAGAIN ? -EIO : result;
    state->reader_leased = true;
    practice_member_t *asset = &state->members[member];
    if(plan->kind == PRACTICE_CACHE)
        result = load_cache(asset, data, bytes);

    const int retired = release_reader(state);
    if(retired < 0)
        return retired == -EAGAIN ? -EIO : retired;
    if(result < 0)
        return result == -EAGAIN ? -EIO : result;
    if(plan->kind == PRACTICE_CPU)
        asset->memory = state->staging;
    else
        free(state->staging);
    state->staging = NULL;
    return 0;
}

static dotr_practice_span_t member_span(const practice_state_t *state, unsigned member) {
    return (dotr_practice_span_t){state->members[member].memory, practice_members[member].extent.logical_bytes};
}

int dotr_practice_build_geometry(pvr_chunk_cache_draw_t *draw, void **memory,
                                 dotr_practice_span_t vertex, dotr_practice_span_t polygon,
                                 const dotr_model_node_sphere_t *root) {
    if(!draw || !memory)
        return -EINVAL;
    if(!vertex.data || !polygon.data || !root || vertex.bytes % sizeof(uint32_t) ||
       polygon.bytes % sizeof(uint16_t))
        return -EBADMSG;
    const pvr_chunk_model_t raw = {
        .vertex_words = vertex.data, .vertex_word_count = vertex.bytes / sizeof(uint32_t),
        .polygon_words = polygon.data, .polygon_word_count = polygon.bytes / sizeof(uint16_t),
        .center = {root->center[0], root->center[1], root->center[2]}, .radius = root->radius,
    };
    pvr_chunk_model_view_t view;
    pvr_chunk_model_plan_requirements_t index_need;
    if(pvr_chunk_model_open(&raw, &view) < 0 || pvr_chunk_model_plan_query(&view, &index_need) < 0)
        return -errno;

    pvr_chunk_vertex_index_entry_t *index = malloc(index_need.vertex_index_bytes);
    if(!index)
        return -ENOMEM;
    pvr_chunk_model_plan_t plan;
    pvr_chunk_cache_requirements_t need;
    int status = 0;
    void *backing = NULL;
    if(pvr_chunk_model_plan_build(&view, index, index_need.vertex_index_entries, &plan) < 0 ||
       pvr_chunk_model_cache_query(&plan, &need) < 0) {
        status = -errno;
    } else {
        backing = aligned_alloc(need.alignment, need.bytes);
        if(!backing) {
            status = -ENOMEM;
        } else {
            pvr_chunk_model_cache_t cache;
            if(pvr_chunk_model_cache_build(&plan, backing, need.bytes, NULL, NULL, &cache) < 0 ||
               pvr_chunk_model_cache_draw_prepare(&cache, draw) < 0)
                status = -errno;
        }
    }
    free(index);
    if(status) {
        free(backing);
        return status;
    }
    *memory = backing;
    return 0;
}

static int build_leader_geometry(practice_state_t *state) {
    const int status = dotr_practice_build_geometry(&state->leader_geometry, &state->leader_cache_memory,
        member_span(state, PRACTICE_LEADER_VERTEX), member_span(state, PRACTICE_LEADER_POLYGON),
        dotr_practice_field_root(5));
    if(status)
        return status;
    /* The native cache keeps source indices and packets, with no raw
     * stream borrow. Both leader slots share this one materialization. */
    free(state->members[PRACTICE_LEADER_VERTEX].memory);
    free(state->members[PRACTICE_LEADER_POLYGON].memory);
    state->members[PRACTICE_LEADER_VERTEX].memory = NULL;
    state->members[PRACTICE_LEADER_POLYGON].memory = NULL;
    return 0;
}

static int bind_models(practice_state_t *state) {
    if(state->with_leaders) {
        const int status = build_leader_geometry(state);
        if(status < 0)
            return status;
    }
    for(unsigned i = 0; i < state->model_limit; ++i) {
        const practice_model_plan_t *plan = &practice_models[i];
        practice_model_t *model = &state->models[i];
        model->view.geometry = (plan->slot == 5 || plan->slot == 6) ?
                               &state->leader_geometry : &state->members[plan->cache].geometry;
        model->view.skin = member_span(state, plan->skin);
        model->view.materials = member_span(state, plan->material);
        model->view.skeleton = state->members[plan->skeleton].memory;
        model->view.root = dotr_practice_field_root(plan->slot);
        if(!model->view.root)
            return -EBADMSG;
        model->view.slot = plan->slot;
        model->view.node_count = plan->nodes;
        model->view.translation_factor = plan->translation_factor;
        for(unsigned clip = 0; clip < COUNT(plan->motion); ++clip) {
            const practice_motion_plan_t *motion = &plan->motion[clip];
            if(motion->frames)
                model->view.motion[clip] = (dotr_practice_motion_asset_t){
                    member_span(state, motion->member), motion->channels, motion->frames};
        }
        for(unsigned s = 0; s < plan->surface_count; ++s) {
            const practice_surface_plan_t *surface = &plan->surfaces[s];
            model->bindings[s] = (pvr_chunk_texture_binding_t){
                .identifier = surface->identifier, .surface = &state->members[surface->member].surface};
        }
        const pvr_chunk_texture_table_t table = {model->bindings, plan->surface_count};
        if(pvr_chunk_texture_table_open(&table, &model->view.textures) < 0)
            return -errno;
    }
    return 0;
}

int dotr_practice_assets_poll(dotr_practice_assets_t *owner, uint32_t medium) {
    if(!owner || !owner->state)
        return -ENOENT;
    practice_state_t *state = owner->state;
    if(state->phase == CLOSING)
        return -ENOENT;
    if(state->phase == FAILED)
        return state->failure;
    if(medium != state->medium)
        return fail(state, -ESTALE);
    if(state->phase == READY)
        return 0;

    /* Keep the single writer busy: issue the next member in the same
     * pass as retirement. An actual outstanding transfer still yields. */
    do {
        const int result = load_member(state);
        if(result < 0)
            return result == -EAGAIN ? result : fail(state, result);
    } while(++state->cursor < state->member_limit);
    const int binding = bind_models(state);
    if(binding < 0)
        return fail(state, binding);
    state->phase = READY;
    return 0;
}

int dotr_practice_assets_acquire(dotr_practice_assets_t *owner, uint32_t medium, uint32_t *lease) {
    if(!owner || !lease)
        return -EINVAL;
    practice_state_t *state = owner->state;
    if(!state || state->phase == CLOSING)
        return -ENOENT;
    if(state->phase == FAILED)
        return state->failure;
    if(medium != state->medium)
        return -ESTALE;
    if(state->phase != READY)
        return -EAGAIN;
    if(owner->last_lease == UINT32_MAX)
        return -EOVERFLOW;
    for(unsigned i = 0; i < FRAME_LEASES; ++i) {
        if(!state->leases[i]) {
            state->leases[i] = ++owner->last_lease;
            *lease = state->leases[i];
            return 0;
        }
    }
    return -ENOSPC;
}

static uint32_t *find_lease(practice_state_t *state, uint32_t lease) {
    if(state && lease) {
        for(unsigned i = 0; i < FRAME_LEASES; ++i) {
            if(state->leases[i] == lease)
                return &state->leases[i];
        }
    }
    return NULL;
}

const dotr_practice_model_asset_t *dotr_practice_assets_model(const dotr_practice_assets_t *owner,
                                                              uint32_t lease, unsigned slot) {
    if(!owner || !find_lease(owner->state, lease))
        return NULL;
    const practice_state_t *state = owner->state;
    for(unsigned i = 0; i < state->model_limit; ++i) {
        if(practice_models[i].slot == slot)
            return &state->models[i].view;
    }
    return NULL;
}

int dotr_practice_assets_release(dotr_practice_assets_t *owner, uint32_t lease) {
    uint32_t *entry = owner ? find_lease(owner->state, lease) : NULL;
    if(!entry)
        return -ESTALE;
    *entry = 0;
    return 0;
}

static int drain_reader(practice_state_t *state) {
    if(state->reader_leased)
        return release_reader(state);
    if(!state->read_generation)
        return 0;
    if(!state->cancel_requested) {
        const int cancel = dotr_model_cancel(&state->reader, state->read_generation);
        if(cancel < 0 && cancel != -EALREADY)
            return cancel;
        state->cancel_requested = true;
    }
    const int result = dotr_model_discard(&state->reader, state->read_generation);
    if(result == -EBUSY)
        return -EAGAIN;
    if(!result)
        state->read_generation = 0;
    return result;
}

int dotr_practice_assets_close(dotr_practice_assets_t *owner) {
    if(!owner)
        return -EINVAL;
    practice_state_t *state = owner->state;
    if(!state)
        return 0;
    state->phase = CLOSING;
    int result = dotr_ready_texture_drain(&state->direct);
    if(result == 0)
        result = drain_reader(state);
    if(result < 0)
        return result;
    for(unsigned i = 0; i < FRAME_LEASES; ++i) {
        if(state->leases[i])
            return -EAGAIN;
    }
    free(state->staging);
    free(state->leader_cache_memory);
    for(unsigned i = 0; i < state->member_limit; ++i) {
        if(practice_members[i].kind == PRACTICE_SURFACE) {
            pvr_txr_surface_release(&state->members[i].surface);
            if(state->members[i].memory)
                pvr_mem_free(state->members[i].memory);
        } else {
            free(state->members[i].memory);
        }
    }
    free(state);
    owner->state = NULL;
    return 0;
}

int dotr_practice_compile_material(pvr_material_t *out, const dotr_practice_model_asset_t *model,
                                  unsigned strip, const pvr_poly_cxt_t *base) {
    if(!out || !model || !base || strip >= model->geometry->cache.strip_count)
        return -EINVAL;
    const pvr_chunk_cached_strip_t *cached = &model->geometry->cache.strips[strip];
    pvr_poly_cxt_t context = *base;
    if(pvr_chunk_render_state_list(&cached->state, &context.list_type) < 0)
        return -errno;
    const pvr_chunk_strip_view_t source = {.type = cached->source_type, .flags = cached->source_flags};
    return pvr_chunk_material_resolve(out, &context, &model->textures, &cached->state, &source) < 0 ? -errno : 0;
}
