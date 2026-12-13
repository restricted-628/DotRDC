#include "practice_actor_slot.h"
#include "practice_actor_mesh.h"
#include "ready_texture_read.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "practice_actor_plan.inc"

enum { LOADING, READY, FAILED, CLOSING };
enum { MOTION_START = DOTR_ACTOR_BODY_MEMBERS, SURFACE_START = MOTION_START + DOTR_ACTOR_MOTIONS };

typedef struct {
    pvr_txr_surface_t surface;
    pvr_chunk_texture_binding_t bindings[DOTR_ACTOR_SURFACES];
    dotr_texture_cursor_t cursors[DOTR_ACTOR_TEXTURE_TRACKS];
} actor_animation_t;

typedef struct actor_texture {
    pvr_txr_surface_t surface;
    const dotr_indexed_actor_t *indexed;
    struct actor_texture *next;
    dotr_model_verify_t verify;
    uint32_t medium;
    unsigned extent, references;
} actor_texture_t;

/* Game-thread owners retain verified, immutable base textures. Materials
 * and animated alternates stay with their actor. */
static actor_texture_t *resident_textures;

typedef struct dotr_practice_actor_state {
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
    actor_texture_t *pending_texture;
    const dotr_practice_palette_t *palette;
    dotr_practice_actor_view_t view;
    dotr_practice_actor_mesh_t *mesh;
    actor_animation_t *animation;
    actor_texture_t *surfaces[DOTR_ACTOR_SURFACES];
    pvr_chunk_texture_binding_t bindings[DOTR_ACTOR_SURFACES];
    dotr_model_verify_t verify;
    void *staging;
    uint32_t medium, read_generation, leases[DOTR_ACTOR_FRAME_LEASES];
    unsigned member, phase;
    int failure;
    bool reader_leased, cancel_requested;
} actor_state_t;

static int failure(actor_state_t *state, int status) {
    state->failure = status == -EAGAIN ? -EIO : status;
    state->phase = FAILED;
    return state->failure;
}

int dotr_practice_actor_slot_begin(dotr_practice_actor_slot_t *owner, unsigned slot, unsigned kind,
                                   unsigned xax, unsigned physical_id, uint32_t medium,
                                   dotr_model_verify_t verify) {
    if(!owner || !medium || !verify)
        return -EINVAL;
    const bool ordinary = kind == 4 && slot >= DOTR_ACTOR_FIRST_UNIT_SLOT && slot < DOTR_ACTOR_FIRST_LEADER_SLOT;
    const dotr_practice_actor_plan_t *plan = NULL;
    for(size_t i = 0; i < sizeof(dotr_actor_plans) / sizeof(*dotr_actor_plans); ++i) {
        const dotr_practice_actor_plan_t *candidate = &dotr_actor_plans[i];
        if((ordinary || candidate->slot == slot) && candidate->kind == kind &&
           candidate->xax == xax && candidate->physical_id == physical_id) {
            plan = candidate;
            break;
        }
    }
    if(!plan)
        return -ENOENT;
    if(owner->state) {
        const actor_state_t *state = owner->state;
        return state->phase == READY && state->medium == medium &&
               state->view.plan == plan && state->view.slot == slot ?
               DOTR_ACTOR_SLOT_WARM : -EBUSY;
    }

    actor_state_t *state = aligned_alloc(_Alignof(actor_state_t), sizeof(*state));
    if(!state)
        return -ENOMEM;
    memset(state, 0, sizeof(*state));
    state->view.plan = plan;
    state->view.slot = slot;
    if(plan->inline_bounds) {
        state->view.body[DOTR_ACTOR_BOUNDS] = (dotr_practice_span_t){
            plan->inline_bounds, sizeof(float) + sizeof(dotr_model_node_sphere_t) * plan->node_count
        };
    }
    state->medium = medium;
    state->verify = verify;
    owner->state = state;
    return 0;
}

static unsigned member_extent(const actor_state_t *state) {
    const dotr_practice_actor_plan_t *plan = state->view.plan;
    const unsigned member = state->member;
    if(member < MOTION_START)
        return plan->body[member];
    if(member < SURFACE_START)
        return plan->motion[member - MOTION_START].extent;
    return plan->surface[member - SURFACE_START].extent;
}

static int release_reader(actor_state_t *state) {
    const int result = dotr_model_release(&state->reader, state->read_generation);
    if(!result) {
        state->reader_leased = false;
        state->read_generation = 0;
    }
    return result;
}

static int upload_surface(pvr_txr_surface_t *out, const dotr_actor_surface_extent_t *texture,
                          const void *data, size_t bytes) {
    if(pvr_txr_surface_alloc(out, texture->width, texture->height, PVR_TXR_SURFACE_ARGB1555,
                             PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return -errno;
    return pvr_txr_surface_upload(out, data, bytes, PVR_TXR_TRANSFER_DMA) < 0 ? -errno : 0;
}

static actor_texture_t *find_texture(const actor_state_t *state, const dotr_actor_surface_extent_t *asset,
                                     const dotr_indexed_actor_t *indexed) {
    for(actor_texture_t *entry = resident_textures; entry; entry = entry->next) {
        if(entry->medium == state->medium && entry->verify == state->verify &&
           entry->extent == asset->extent && entry->indexed == indexed &&
           entry->surface.width == asset->width && entry->surface.height == asset->height)
            return entry;
    }
    return NULL;
}

static void bind_texture(actor_state_t *state, unsigned index, actor_texture_t *entry) {
    ++entry->references;
    state->surfaces[index] = entry;
    state->bindings[index] = (pvr_chunk_texture_binding_t){
        .identifier = index, .surface = &entry->surface,
        .palette = entry->indexed ? entry->indexed->bank : 0,
    };
}

static int load_texture(actor_state_t *state, unsigned index, const void *data, size_t bytes) {
    const dotr_actor_surface_extent_t *asset = &state->view.plan->surface[index];
    actor_texture_t *entry = find_texture(state, asset, NULL);
    if(!entry) {
        entry = malloc(sizeof(*entry));
        if(!entry)
            return -ENOMEM;
        *entry = (actor_texture_t){
            .verify = state->verify, .medium = state->medium, .extent = asset->extent,
        };
        const int status = upload_surface(&entry->surface, asset, data, bytes);
        if(status < 0) {
            if(entry->surface.vram)
                pvr_txr_surface_release(&entry->surface);
            free(entry);
            return status;
        }
        entry->next = resident_textures;
        resident_textures = entry;
    }
    bind_texture(state, index, entry);
    return 0;
}

static void free_texture(actor_texture_t *entry) {
    if(entry) {
        if(entry->surface.vram)
            pvr_txr_surface_release(&entry->surface);
        free(entry);
    }
}

static int load_static_texture(actor_state_t *state, unsigned index,
                               const dotr_model_extent_t *extent) {
    const dotr_actor_surface_extent_t *asset = &state->view.plan->surface[index];
    const dotr_indexed_actor_t *indexed = NULL;
    const dotr_practice_palette_t *profile = state->palette;
    for(size_t i = 0; profile && i < profile->count; ++i) {
        if(profile->actors[i].extent == asset->extent) {
            indexed = &profile->actors[i];
            extent = &indexed->indices;
            break;
        }
    }
    if(!state->pending_texture) {
        actor_texture_t *shared = find_texture(state, asset, indexed);
        if(shared) {
            bind_texture(state, index, shared);
            ++state->member;
            return -EAGAIN;
        }
        actor_texture_t *entry = calloc(1, sizeof(*entry));
        if(!entry)
            return -ENOMEM;
        state->pending_texture = entry;
        entry->verify = state->verify;
        entry->medium = state->medium;
        entry->extent = asset->extent;
        entry->indexed = indexed;
        if(pvr_txr_surface_alloc(&entry->surface, asset->width, asset->height,
                                 indexed ? PVR_TXR_SURFACE_PAL8BPP : PVR_TXR_SURFACE_ARGB1555,
                                 PVR_TXR_SURFACE_TWIDDLED, false) < 0)
            return errno ? -errno : -EIO;
        if(entry->surface.byte_size != extent->logical_bytes)
            return -EBADMSG;
    }
    actor_texture_t *entry = state->pending_texture;
    const int status = dotr_ready_texture_step(&state->direct,
        indexed ? "/cd/" DOTR_PRACTICE_PALETTE_PATH : "/cd/DATA/MONSTER.AFS",
        indexed ? profile->pack_bytes : dotr_actor_asset_bytes, extent, &entry->surface, 0);
    if(status < 0)
        return status;
    actor_texture_t *shared = find_texture(state, asset, indexed);
    if(shared) {
        free_texture(entry);
        entry = shared;
    } else {
        entry->next = resident_textures;
        resident_textures = entry;
    }
    state->pending_texture = NULL;
    bind_texture(state, index, entry);
    ++state->member;
    return -EAGAIN;
}

static void drop_texture(actor_texture_t *entry) {
    if(!entry || --entry->references)
        return;
    actor_texture_t **link = &resident_textures;
    while(*link != entry)
        link = &(*link)->next;
    *link = entry->next;
    free_texture(entry);
}

static int prepare_animated_surface(actor_state_t *state, void *data, size_t bytes) {
    actor_animation_t *animation = aligned_alloc(32, (sizeof(*animation) + 31u) & ~(size_t)31u);
    if(!animation)
        return -ENOMEM;
    memset(animation, 0, sizeof(*animation));
    state->animation = animation;
    const dotr_practice_actor_plan_t *plan = state->view.plan;
    const dotr_actor_texture_plan_t *texture = plan->animation;
    uint8_t *pixels = data;
    if(texture->whole_upload) {
        /* The cooker proved source and destination sets do not overlap.
         * This staging allocation belongs solely to Graphics after release. */
        for(size_t i = 0; i < texture->count; ++i) {
            const dotr_actor_texture_run_t *run = &texture->runs[i];
            memcpy(pixels + run->destination, pixels + run->source, run->bytes);
        }
        return upload_surface(&animation->surface, &plan->surface[texture->surface], pixels, bytes);
    }
    const int uploaded = upload_surface(&animation->surface, &plan->surface[texture->surface], pixels, bytes);
    if(uploaded < 0)
        return uploaded;
    for(size_t i = 0; i < texture->count; ++i) {
        const dotr_actor_texture_run_t *run = &texture->runs[i];
        if(pvr_txr_surface_upload_part(&animation->surface, run->destination, pixels + run->source,
                                      run->bytes, PVR_TXR_TRANSFER_DMA) < 0)
            return -errno;
    }
    return 0;
}

static int commit_member(actor_state_t *state, const void *data, size_t bytes) {
    const dotr_practice_actor_plan_t *plan = state->view.plan;
    const unsigned member = state->member;
    const int released = release_reader(state);
    if(released < 0)
        return released;

    dotr_practice_span_t span = {data, bytes};
    if(member < MOTION_START) {
        state->view.body[member] = span;
    } else if(member < SURFACE_START) {
        const unsigned clip = member - MOTION_START;
        const dotr_actor_motion_extent_t *motion = &plan->motion[clip];
        state->view.motion[clip] = (dotr_practice_motion_asset_t){span, motion->channels, motion->frames};
    } else {
        const unsigned surface = member - SURFACE_START;
        const int uploaded = load_texture(state, surface, data, bytes);
        if(uploaded < 0)
            return uploaded;
        if(plan->animation && surface == plan->animation->surface) {
            const int alternate = prepare_animated_surface(state, state->staging, bytes);
            if(alternate < 0)
                return alternate;
        }
        free(state->staging);
    }
    state->staging = NULL;
    ++state->member;
    return 0;
}

int dotr_practice_actor_slot_poll(dotr_practice_actor_slot_t *owner, uint32_t medium) {
    if(!owner || !owner->state)
        return -ENOENT;
    actor_state_t *state = owner->state;
    if(state->phase == CLOSING)
        return -ENOENT;
    if(state->phase == FAILED)
        return state->failure;
    if(state->medium != medium)
        return failure(state, -ESTALE);
    if(state->phase == READY)
        return 0;

    const unsigned limit = SURFACE_START + state->view.plan->surface_count;
    while(state->member < limit && member_extent(state) == DOTR_ACTOR_NO_EXTENT)
        ++state->member;
    if(state->member == limit) {
        const pvr_chunk_texture_table_t textures = {state->bindings, state->view.plan->surface_count};
        if(pvr_chunk_texture_table_open(&textures, &state->view.textures) < 0)
            return failure(state, -errno);
        if(state->animation) {
            actor_animation_t *animation = state->animation;
            memcpy(animation->bindings, state->bindings, sizeof(animation->bindings));
            animation->bindings[state->view.plan->animation->surface].surface = &animation->surface;
            const pvr_chunk_texture_table_t alternate = {animation->bindings, textures.binding_count};
            if(pvr_chunk_texture_table_open(&alternate, &state->view.animated_textures) < 0)
                return failure(state, -errno);
        }
        state->phase = READY;
        return 0;
    }

    const dotr_model_extent_t *range = &dotr_actor_extents[member_extent(state)];
    if(state->member >= SURFACE_START) {
        const unsigned index = state->member - SURFACE_START;
        const dotr_actor_texture_plan_t *animation = state->view.plan->animation;
        /* The animated binding uses CPU texels for its private alternate. */
        if((!animation || index != animation->surface) && range->logical_bytes == range->stored_bytes) {
            const int status = load_static_texture(state, index, range);
            return status == -EAGAIN ? status : failure(state, status);
        }
    }
    if(!state->read_generation) {
        state->staging = aligned_alloc(32, (range->logical_bytes + 31u) & ~(size_t)31u);
        if(!state->staging)
            return failure(state, -ENOMEM);
        const int started = dotr_model_begin(&state->reader, dotr_actor_asset_path, dotr_actor_asset_bytes,
            range, state->staging, range->logical_bytes, state->verify, &state->read_generation);
        if(started < 0)
            return failure(state, started);
    }
    const int result = dotr_model_poll(&state->reader, state->read_generation);
    if(result < 0)
        return result == -EAGAIN ? result : failure(state, result);

    const void *data;
    size_t bytes;
    const int acquired = dotr_model_acquire(&state->reader, state->read_generation, &data, &bytes);
    if(acquired < 0)
        return failure(state, acquired);
    state->reader_leased = true;
    const int committed = commit_member(state, data, bytes);
    return committed < 0 ? failure(state, committed) : -EAGAIN;
}

int dotr_practice_actor_slot_prepare_mesh(dotr_practice_actor_slot_t *owner, uint32_t medium,
                                          const pvr_poly_cxt_t *base, const dotr_practice_palette_t *palette) {
    if(!base || !owner || !owner->state || !palette)
        return -EINVAL;
    if(owner->state->palette != palette) {
        if(owner->state->palette || owner->state->member >= SURFACE_START)
            return -ESTALE;
        owner->state->palette = palette;
    }
    const int ready = dotr_practice_actor_slot_poll(owner, medium);
    if(ready < 0)
        return ready;
    actor_state_t *state = owner->state;
    if(state->mesh)
        return 0;
    for(unsigned i = 0; i < DOTR_ACTOR_FRAME_LEASES; ++i) {
        if(state->leases[i])
            return -EBUSY;
    }
    const int result = dotr_practice_actor_mesh_open(&state->mesh, &state->view, base);
    if(result < 0)
        return failure(state, result);

    /* The bound cache owns its corners and source-index map. The raw
     * Compact streams were staging inputs, so retire them before any
     * frame can borrow the mesh, skin and texture addresses. */
    free((void *)state->view.body[DOTR_ACTOR_VERTEX].data);
    free((void *)state->view.body[DOTR_ACTOR_POLYGON].data);
    state->view.body[DOTR_ACTOR_VERTEX] = (dotr_practice_span_t){0};
    state->view.body[DOTR_ACTOR_POLYGON] = (dotr_practice_span_t){0};
    return 0;
}

const dotr_practice_actor_mesh_t *dotr_practice_actor_slot_mesh(const dotr_practice_actor_slot_t *owner,
                                                               uint32_t lease) {
    if(!owner || !owner->state || !lease)
        return NULL;
    const actor_state_t *state = owner->state;
    for(unsigned i = 0; i < DOTR_ACTOR_FRAME_LEASES; ++i) {
        if(state->leases[i] == lease)
            return state->mesh;
    }
    return NULL;
}

int dotr_practice_actor_slot_texture_draw(dotr_practice_actor_slot_t *owner, uint32_t lease,
    unsigned animation, uint32_t frame, bool paused_or_stoned, bool *animated) {
    if(!animated || !dotr_practice_actor_slot_mesh(owner, lease))
        return -EINVAL;
    actor_state_t *state = owner->state;
    const dotr_actor_texture_plan_t *plan = state->view.plan->animation;
    if(plan) {
        dotr_texture_copy_t copies[DOTR_ACTOR_TEXTURE_TRACKS];
        const int selected = dotr_texture_motion_load(plan->tracks, plan->track_count, &plan->cell,
            state->animation->cursors, animation, frame, paused_or_stoned, copies, DOTR_ACTOR_TEXTURE_TRACKS);
        if(selected < 0)
            return -errno;
        *animated = selected != 0;
    } else {
        *animated = false;
    }
    return 0;
}

int dotr_practice_actor_slot_acquire(dotr_practice_actor_slot_t *owner, uint32_t medium,
                                     const dotr_practice_actor_view_t **view, uint32_t *lease) {
    if(!owner || !view || !lease)
        return -EINVAL;
    if(!owner->state || owner->state->phase == CLOSING)
        return -ENOENT;
    actor_state_t *state = owner->state;
    if(state->phase == FAILED)
        return state->failure;
    if(state->medium != medium)
        return -ESTALE;
    if(state->phase != READY)
        return -EAGAIN;
    if(owner->sequence == UINT32_MAX)
        return -EOVERFLOW;
    for(unsigned i = 0; i < DOTR_ACTOR_FRAME_LEASES; ++i) {
        if(!state->leases[i]) {
            state->leases[i] = ++owner->sequence;
            *lease = state->leases[i];
            *view = &state->view;
            return 0;
        }
    }
    return -ENOSPC;
}

int dotr_practice_actor_slot_release(dotr_practice_actor_slot_t *owner, uint32_t lease) {
    if(!owner || !lease)
        return -EINVAL;
    if(owner->state) {
        for(unsigned i = 0; i < DOTR_ACTOR_FRAME_LEASES; ++i) {
            if(owner->state->leases[i] == lease) {
                owner->state->leases[i] = 0;
                return 0;
            }
        }
    }
    return -ESTALE;
}

static int drain_reader(actor_state_t *state) {
    if(state->reader_leased)
        return release_reader(state);
    if(!state->read_generation)
        return 0;
    if(!state->cancel_requested) {
        const int result = dotr_model_cancel(&state->reader, state->read_generation);
        if(result < 0 && result != -EALREADY)
            return result;
        state->cancel_requested = true;
    }
    const int result = dotr_model_discard(&state->reader, state->read_generation);
    if(result == -EBUSY)
        return -EAGAIN;
    if(!result)
        state->read_generation = 0;
    return result;
}

int dotr_practice_actor_slot_close(dotr_practice_actor_slot_t *owner) {
    if(!owner)
        return -EINVAL;
    if(!owner->state)
        return 0;
    actor_state_t *state = owner->state;
    state->phase = CLOSING;
    int result = dotr_ready_texture_drain(&state->direct);
    if(result == 0)
        result = drain_reader(state);
    if(result < 0)
        return result;
    for(unsigned i = 0; i < DOTR_ACTOR_FRAME_LEASES; ++i) {
        if(state->leases[i])
            return -EAGAIN;
    }

    free_texture(state->pending_texture);
    dotr_practice_actor_mesh_close(state->mesh);
    free(state->staging);
    for(unsigned i = 0; i < DOTR_ACTOR_BODY_MEMBERS; ++i)
        if(i != DOTR_ACTOR_BOUNDS || !state->view.plan->inline_bounds)
            free((void *)state->view.body[i].data);
    for(unsigned i = 0; i < DOTR_ACTOR_MOTIONS; ++i)
        free((void *)state->view.motion[i].span.data);
    for(unsigned i = 0; i < state->view.plan->surface_count; ++i)
        drop_texture(state->surfaces[i]);
    if(state->animation) {
        if(state->animation->surface.vram)
            pvr_txr_surface_release(&state->animation->surface);
        free(state->animation);
    }
    free(state);
    owner->state = NULL;
    return 0;
}
