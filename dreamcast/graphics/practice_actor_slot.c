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
    pvr_chunk_texture_binding_t bindings[DOTR_ACTOR_SURFACES];
    dotr_texture_cursor_t cursors[DOTR_ACTOR_TEXTURE_TRACKS];
} actor_animation_t;

typedef struct actor_texture {
    pvr_txr_surface_t surface;
    const dotr_indexed_actor_t *indexed;
    const dotr_actor_pair_t *pair;
    const dotr_actor_atlas_t *atlas;
    struct actor_texture *next;
    dotr_model_verify_t verify;
    uint32_t medium;
    unsigned extent, references;
} actor_texture_t;

typedef struct {
    actor_texture_t base;
    pvr_txr_surface_t alternate;
    pvr_ptr_t backing;
} actor_pair_texture_t;

/* Only immutable texels are shared. Track cursors stay with their actor. */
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

static const dotr_practice_actor_plan_t *actor_plan(unsigned slot, unsigned kind,
                                                   unsigned xax, unsigned physical_id) {
    const bool ordinary = kind == 4 && slot >= DOTR_ACTOR_FIRST_UNIT_SLOT && slot < DOTR_ACTOR_FIRST_LEADER_SLOT;
    const bool leader = kind == 5 && slot >= DOTR_ACTOR_FIRST_LEADER_SLOT && slot < DOTR_ACTOR_SLOT_LIMIT;
    if(!ordinary && !leader)
        return NULL;
    /* Both roles bind the same MONSTER model. Prefer the authored leader
       entry when present; the actual side belongs to the view, not the plan. */
    const dotr_practice_actor_plan_t *shared = NULL;
    for(size_t i = 0; i < sizeof(dotr_actor_plans) / sizeof(*dotr_actor_plans); ++i) {
        const dotr_practice_actor_plan_t *candidate = &dotr_actor_plans[i];
        if(candidate->xax != xax || candidate->physical_id != physical_id)
            continue;
        if(candidate->kind == kind)
            return candidate;
        if(leader && candidate->kind == 4)
            shared = candidate;
    }
    return shared;
}

static bool uses_static_extent(const dotr_practice_actor_plan_t *plan, unsigned extent) {
    for(unsigned i = 0; i < plan->surface_count; ++i) {
        if(plan->surface[i].extent == extent && (!plan->animation || i != plan->animation->surface) &&
           (!plan->secondary || i != plan->secondary->surface))
            return true;
    }
    return false;
}

const dotr_practice_palette_t *dotr_practice_actor_select_palette(
        const dotr_practice_actor_slot_t *left, const dotr_practice_actor_slot_t *right,
        const dotr_practice_palette_t *profiles, size_t count) {
    if(!left || !right || !left->state || !right->state || !profiles)
        return NULL;
    const dotr_practice_actor_plan_t *plans[] = {left->state->view.plan, right->state->view.plan};
    const dotr_practice_palette_t *best = NULL;
    size_t best_bytes = 0;
    for(size_t i = 0; i < count; ++i) {
        const dotr_practice_palette_t *p = &profiles[i];
        if(p->leaders[0] == plans[0]->physical_id && p->leaders[1] == plans[1]->physical_id)
            return p;
        /* Each indexed extent saves one byte per texel. Count shared bases
           once. Other static surfaces retain their original ARGB1555 data. */
        size_t bytes = 0;
        for(size_t j = 0; j < p->count; ++j) {
            unsigned extent = p->actors[j].extent;
            if(uses_static_extent(plans[0], extent) || uses_static_extent(plans[1], extent))
                bytes += p->actors[j].indices.logical_bytes;
        }
        if(!best || bytes > best_bytes) {
            best = p;
            best_bytes = bytes;
        }
    }
    return best;
}

int dotr_practice_actor_slot_begin(dotr_practice_actor_slot_t *owner, unsigned slot, unsigned kind,
                                   unsigned xax, unsigned physical_id, uint32_t medium,
                                   dotr_model_verify_t verify) {
    if(!owner || !medium || !verify)
        return -EINVAL;
    const dotr_practice_actor_plan_t *plan = actor_plan(slot, kind, xax, physical_id);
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

static actor_texture_t *find_texture(const actor_state_t *state, const dotr_actor_surface_extent_t *asset,
                                     const dotr_indexed_actor_t *indexed, const dotr_actor_pair_t *pair,
                                     const dotr_actor_atlas_t *atlas) {
    for(actor_texture_t *entry = resident_textures; entry; entry = entry->next) {
        if(entry->medium == state->medium && entry->verify == state->verify &&
           entry->extent == asset->extent && entry->indexed == indexed && entry->pair == pair &&
           entry->atlas == atlas && entry->surface.width == asset->width && entry->surface.height == asset->height)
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

static void free_texture(actor_texture_t *entry) {
    if(!entry)
        return;
    pvr_txr_surface_release(&entry->surface);
    if(entry->pair) {
        actor_pair_texture_t *pair = (actor_pair_texture_t *)entry;
        pvr_txr_surface_release(&pair->alternate);
        if(pair->backing)
            pvr_mem_free(pair->backing);
    }
    free(entry);
}

static int allocate_pair(actor_pair_texture_t *pair, const dotr_actor_surface_extent_t *asset) {
    const dotr_model_extent_t *images = &pair->base.pair->images;
    const size_t bytes = (size_t)asset->width * asset->height * 2;
    if(images->stored_bytes != 2 * bytes || images->logical_bytes != images->stored_bytes)
        return -EBADMSG;
    pair->backing = pvr_mem_malloc(images->stored_bytes);
    if(!pair->backing)
        return -ENOMEM;
    if(pvr_txr_surface_bind(&pair->base.surface, pair->backing, bytes, asset->width, asset->height,
                            PVR_TXR_SURFACE_ARGB1555, PVR_TXR_SURFACE_TWIDDLED, false) < 0 ||
       pvr_txr_surface_bind(&pair->alternate, (uint8_t *)pair->backing + bytes, bytes,
                            asset->width, asset->height, PVR_TXR_SURFACE_ARGB1555,
                            PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -EIO;
    return 0;
}

static int load_texture(actor_state_t *state, unsigned index, const dotr_model_extent_t *extent) {
    dotr_actor_surface_extent_t layout = state->view.plan->surface[index];
    const dotr_actor_surface_extent_t *asset = &layout;
    const dotr_actor_texture_plan_t *motion = state->view.plan->animation;
    const dotr_actor_texture_plan_t *sheet = state->view.plan->secondary;
    const bool vq = sheet && index == sheet->surface;
    if(vq)
        motion = sheet;
    const dotr_practice_palette_t *profile = state->palette;
    const dotr_indexed_actor_t *indexed = NULL;
    const dotr_actor_pair_t *pair = NULL;
    const dotr_actor_atlas_t *atlas = NULL;
    if(motion && index == motion->surface) {
        if(!profile)
            return -ENODATA;
        atlas = motion->atlas;
        for(size_t i = 0; !atlas && i < profile->pair_count; ++i) {
            if(profile->pairs[i].extent == asset->extent) {
                pair = &profile->pairs[i];
                break;
            }
        }
        if(!pair && !atlas)
            return -ENODATA;
        if(atlas)
            layout.width = layout.height = atlas->side;
        extent = atlas ? &atlas->image : &pair->images;
        if(!state->animation) {
            state->animation = calloc(1, sizeof(*state->animation));
            if(!state->animation)
                return -ENOMEM;
            if(atlas)
                for(unsigned t = 0; t < motion->track_count; ++t)
                    state->animation->cursors[t].direction = motion->tracks[t].kind == 3;
        }
    } else {
        for(size_t i = 0; profile && i < profile->count; ++i) {
            if(profile->actors[i].extent == asset->extent) {
                indexed = &profile->actors[i];
                extent = &indexed->indices;
                break;
            }
        }
    }
    if(!state->pending_texture) {
        actor_texture_t *shared = find_texture(state, asset, indexed, pair, atlas);
        if(shared) {
            bind_texture(state, index, shared);
            ++state->member;
            return -EAGAIN;
        }
        actor_texture_t *entry = calloc(1, pair ? sizeof(actor_pair_texture_t) : sizeof(*entry));
        if(!entry)
            return -ENOMEM;
        state->pending_texture = entry;
        entry->verify = state->verify;
        entry->medium = state->medium;
        entry->extent = asset->extent;
        entry->indexed = indexed;
        entry->pair = pair;
        entry->atlas = atlas;
        if(pair) {
            const int status = allocate_pair((actor_pair_texture_t *)entry, asset);
            if(status < 0)
                return status;
        } else {
            int allocated = vq ?
                pvr_txr_surface_alloc_vq(&entry->surface, asset->width, asset->height,
                                         PVR_TXR_SURFACE_ARGB1555, 256, false) :
                pvr_txr_surface_alloc(&entry->surface, asset->width, asset->height,
                                     indexed ? PVR_TXR_SURFACE_PAL8BPP : PVR_TXR_SURFACE_ARGB1555,
                                     PVR_TXR_SURFACE_TWIDDLED, false);
            if(allocated < 0)
                return errno ? -errno : -EIO;
            if(entry->surface.byte_size != extent->logical_bytes)
                return -EBADMSG;
        }
    }
    actor_texture_t *entry = state->pending_texture;
    if(!state->direct.request) {
        /* For pairs, DMA owns both views until the combined digest matches. */
        const bool packed = pair || indexed || atlas;
        const int status = dotr_ready_texture_begin(&state->direct,
            packed ? "/cd/" DOTR_PRACTICE_PALETTE_PATH : "/cd/DATA/MONSTER.AFS",
            packed ? profile->pack_bytes : dotr_actor_asset_bytes, extent,
            pair ? ((actor_pair_texture_t *)entry)->backing : entry->surface.vram,
            pair ? extent->stored_bytes : entry->surface.capacity);
        return !status || status == -EBUSY ? -EAGAIN : status;
    }
    const int status = dotr_ready_texture_poll(&state->direct, extent);
    if(status < 0)
        return status;
    actor_texture_t *shared = find_texture(state, asset, indexed, pair, atlas);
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

static int commit_member(actor_state_t *state, const void *data, size_t bytes) {
    const dotr_practice_actor_plan_t *plan = state->view.plan;
    const unsigned member = state->member;
    const int released = release_reader(state);
    if(released < 0)
        return released;

    dotr_practice_span_t span = {data, bytes};
    if(member < MOTION_START) {
        state->view.body[member] = span;
    } else {
        const unsigned clip = member - MOTION_START;
        const dotr_actor_motion_extent_t *motion = &plan->motion[clip];
        state->view.motion[clip] = (dotr_practice_motion_asset_t){span, motion->channels, motion->frames};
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
        if(state->animation && !state->view.plan->animation->atlas) {
            actor_animation_t *animation = state->animation;
            memcpy(animation->bindings, state->bindings, sizeof(animation->bindings));
            const unsigned index = state->view.plan->animation->surface;
            const actor_pair_texture_t *pair = (const actor_pair_texture_t *)state->surfaces[index];
            animation->bindings[index].surface = &pair->alternate;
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
        const int status = load_texture(state, index, range);
        return status == -EAGAIN ? status : failure(state, status);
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
    unsigned animation, uint32_t frame, bool paused_or_stoned, bool *animated, uint8_t views[2]) {
    if(!animated || !dotr_practice_actor_slot_mesh(owner, lease))
        return -EINVAL;
    actor_state_t *state = owner->state;
    const dotr_actor_texture_plan_t *plan = state->view.plan->animation;
    if(plan) {
        dotr_texture_copy_t copies[DOTR_ACTOR_TEXTURE_TRACKS];
        const dotr_actor_texture_plan_t *sheet = state->view.plan->secondary;
        const dotr_actor_atlas_t *atlas = plan->atlas;
        if(sheet && (atlas || !sheet->atlas || !views ||
           plan->track_count + sheet->track_count > DOTR_ACTOR_TEXTURE_TRACKS))
            return -EINVAL;
        if(atlas && !views)
            return -EINVAL;
        int selected = dotr_texture_motion_load(plan->tracks, plan->track_count,
            atlas ? atlas->cells : &plan->cell,
            state->animation->cursors, animation, frame, paused_or_stoned, copies, DOTR_ACTOR_TEXTURE_TRACKS);
        if(selected < 0)
            return -errno;
        *animated = !atlas && selected != 0;
        if(sheet) {
            /* No extra cursor allocation: the two clocks occupy separate
             * lanes in the same four-track state, one tick per draw. */
            atlas = sheet->atlas;
            selected = dotr_texture_motion_load(sheet->tracks, sheet->track_count, atlas->cells,
                state->animation->cursors + plan->track_count, animation, frame, paused_or_stoned,
                copies, DOTR_ACTOR_TEXTURE_TRACKS);
            if(selected < 0)
                return -errno;
        }
        if(atlas) {
            memcpy(views, atlas->base, sizeof(atlas->base));
            for(int i = 0; i < selected; ++i) {
                const dotr_texture_copy_t *c = copies+i;
                unsigned v = 0;
                for(; v < atlas->view_count; ++v) {
                    const dotr_actor_uv_view_t *cell = atlas->views+v;
                    if(cell->sx == c->src_x && cell->sy == c->src_y &&
                       cell->dx == c->dst_x && cell->dy == c->dst_y)
                        break;
                }
                if(v == atlas->view_count)
                    return -EBADMSG;
                const dotr_actor_uv_view_t *base = atlas->views + atlas->base[0];
                views[c->dst_x != base->dx || c->dst_y != base->dy] = v;
            }
        }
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
    free(state->animation);
    free(state);
    owner->state = NULL;
    return 0;
}
