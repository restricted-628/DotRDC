#include "practice_actor_slot.h"
#include "practice_actor_mesh.h"
#include "dreamcast/practice_actor_game_bridge.h"
#include "actor_sheet.h"
#include "actor_motion_pack.h"
#include "ready_texture_read.h"
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
#include "../platform/bgm_checkpoint.h"
#endif

#include <errno.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

#include "practice_actor_plan.inc"
#ifdef DOTR_BOARD_VQ
#include "board_vq.inc"
static const dotr_locator_t *board_image(unsigned physical, unsigned index) {
    const unsigned key = physical*16 + index;
    size_t lo = 0, hi = sizeof(board_keys)/sizeof(*board_keys);
    while(lo < hi) {
        size_t mid = lo + (hi-lo)/2;
        if(board_keys[mid] == key) return board_images + mid;
        if(board_keys[mid] < key) lo = mid + 1;
        else hi = mid;
    }
    return NULL;
}
#endif
#ifdef DOTR_FIELD_LZ4
#include "actor_block.h"
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
#include "actor_decode.h"
#endif
#endif

const void *dotr_practice_summon_camera(void) {
#ifdef DOTR_FIELD_ACTOR_PAGES
    return summon_camera;
#else
    return NULL;
#endif
}

enum { LOADING, READY, FAILED, CLOSING };
enum { MOTION_START = DOTR_ACTOR_BODY_MEMBERS, SURFACE_START = MOTION_START + DOTR_ACTOR_MOTIONS };

typedef struct {
    pvr_chunk_texture_binding_t bindings[DOTR_ACTOR_SURFACES];
    dotr_texture_cursor_t cursors[DOTR_ACTOR_TEXTURE_CURSORS];
} actor_animation_t;

#ifdef DOTR_BOARD_VQ
enum { BOARD_TRANSFER_BYTES = 64*1024 };
typedef struct { pvr_ptr_t vram; unsigned offset, bytes, refs; } board_run_t;
#endif
typedef struct actor_texture {
#ifdef DOTR_BOARD_VQ
    board_run_t *run;
#endif
    pvr_txr_surface_t surface;
    pvr_ptr_t padded;
    const dotr_indexed_actor_t *indexed;
    const dotr_actor_pair_t *pair;
    const void *guard;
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

#ifdef DOTR_FIELD_ACTOR_PAGES
typedef struct {
    dotr_practice_actor_plan_t plan;
    const dotr_actor_page_ref_t *ref;
    _Alignas(32) uint8_t bytes[];
} field_actor_t;

static const dotr_actor_page_ref_t *field_ref(unsigned slot, unsigned kind,
                                              unsigned xax, unsigned physical) {
    if(!((kind == 4 && slot >= DOTR_ACTOR_FIRST_UNIT_SLOT && slot < DOTR_ACTOR_FIRST_LEADER_SLOT) ||
         (kind == 5 && slot >= DOTR_ACTOR_FIRST_LEADER_SLOT && slot < DOTR_ACTOR_SLOT_LIMIT) ||
         (kind == 6 && slot == DOTR_SUMMON_SLOT && xax == DOTR_SUMMON_XAX &&
          physical == DOTR_SUMMON_PHYSICAL)))
        return NULL;
    size_t lo = 0, hi = sizeof(field_pages)/sizeof(*field_pages);
    while(lo < hi) {
        const size_t mid = lo + (hi-lo)/2;
        const dotr_actor_page_ref_t *ref = field_pages + mid;
        if(ref->physical == physical)
            return ref->xax == xax ? ref : NULL;
        if(ref->physical < physical)
            lo = mid+1;
        else
            hi = mid;
    }
    return NULL;
}
#endif

typedef struct dotr_practice_actor_state {
#if defined(DOTR_FIELD_LZ4) && defined(DOTR_DC_SHARED_MEDIA_EXECUTOR)
    dotr_actor_decode_t decode;
#endif
#ifdef DOTR_FIELD_ACTOR_PAGES
    field_actor_t *field;
#endif
    const void *recipe;
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
    actor_texture_t *pending_texture;
#ifdef DOTR_BOARD_VQ
    unsigned board_progress;
#endif
    const dotr_practice_palette_t *palette;
    dotr_practice_actor_view_t view;
    dotr_practice_span_t resident[DOTR_ACTOR_MOTIONS];
    struct dotr_practice_actor_state *next_resident;
    unsigned resident_mask;
    dotr_practice_actor_mesh_t *mesh;
    actor_animation_t *animation;
    struct {
        dotr_sheet_state_t state;
        dotr_texture_cursor_t cursors[DOTR_SHEET_TRACKS];
    } *sheet;
    actor_texture_t *surfaces[DOTR_ACTOR_SURFACES];
    pvr_chunk_texture_binding_t bindings[DOTR_ACTOR_SURFACES];
    dotr_model_verify_t verify;
    void *staging;
    uint32_t medium, read_generation, leases[DOTR_ACTOR_FRAME_LEASES];
    unsigned member, phase;
    int failure;
    bool reader_leased, cancel_requested;
} actor_state_t;

/* Only the game thread touches this list. Each entry owns a complete
 * CPU allocation. Taking it removes it from the
 * eviction list before it can be borrowed. The recipe is a static plan or
 * page reference, never a pointer into a retiring actor or its page. */
enum { REUSE_BYTES = 1024 * 1024, REUSE_COUNT = 48, PAGE_MEMBER = SURFACE_START };
typedef struct {
    const void *recipe;
    uint32_t medium;
    unsigned member;
    dotr_practice_span_t span;
    size_t charge;
} retired_member_t;
static retired_member_t retired[REUSE_COUNT];
static unsigned retired_count;
static size_t retired_bytes;

static dotr_practice_span_t detach_member(unsigned i) {
    dotr_practice_span_t span = retired[i].span;
    retired_bytes -= retired[i].charge;
    --retired_count;
    memmove(retired + i, retired + i + 1, (retired_count - i) * sizeof(*retired));
    return span;
}

void dotr_practice_actor_cache_clear(void) {
    while(retired_count)
        free((void *)detach_member(retired_count - 1).data);
}

static void *actor_alloc(size_t alignment, size_t bytes) {
    void *p = aligned_alloc(alignment, bytes);
    if(!p && retired_count) {
        dotr_practice_actor_cache_clear();
        p = aligned_alloc(alignment, bytes);
    }
    return p;
}

static dotr_practice_span_t take_member(const actor_state_t *state, unsigned member) {
    if(state->recipe) {
        for(unsigned i = retired_count; i; --i) {
            const retired_member_t *r = &retired[i - 1];
            if(r->recipe == state->recipe && r->medium == state->medium && r->member == member)
                return detach_member(i - 1);
        }
    }
    return (dotr_practice_span_t){0};
}

static void retire_member(const actor_state_t *state, unsigned member, dotr_practice_span_t span) {
    if(!span.data) return;
    /* Charge the actual block, including any compressed tail left behind
     * when shrinking the allocation failed. */
    size_t charge = state->recipe && !state->failure ? malloc_usable_size((void *)span.data) : 0;
    if(!charge || charge > REUSE_BYTES) {
        free((void *)span.data);
        return;
    }
    /* Concurrent admissions can retire two copies of the same input. */
    free((void *)take_member(state, member).data);
    while(retired_count == REUSE_COUNT || retired_bytes + charge > REUSE_BYTES)
        free((void *)detach_member(0).data);
    retired[retired_count++] = (retired_member_t){state->recipe, state->medium, member, span, charge};
    retired_bytes += charge;
}

/* Game-thread only. A short list of slots with immutable, fully decoded
 * clips handles simultaneous borrowers before consulting the retired list.
 * Never share the reader, writer, pose clocks or blend state. */
static actor_state_t *motion_owners;

static void publish_clip(actor_state_t *state, unsigned i, dotr_practice_span_t span) {
    if(!state->resident_mask) {
        state->next_resident = motion_owners;
        motion_owners = state;
    }
    state->resident[i] = span;
    state->resident_mask |= 1u << i;
}

static bool borrow_clip(actor_state_t *state, unsigned i, const dotr_model_extent_t *range) {
    const dotr_practice_actor_plan_t *plan = state->view.plan;
    for(actor_state_t *p = motion_owners; p; p = p->next_resident) {
        if(p == state || !(p->resident_mask & (1u << i)) ||
           p->medium != state->medium || p->verify != state->verify ||
           p->phase == FAILED || p->phase == CLOSING)
            continue;
        const dotr_practice_actor_plan_t *peer = p->view.plan;
        if(peer->physical_id != plan->physical_id || peer->node_count != plan->node_count ||
           peer->motion[i].frames != plan->motion[i].frames ||
           peer->motion[i].channels != plan->motion[i].channels)
            continue;
        /* A physical ID maps to one recipe family. Never equate extents
         * from distinct sources solely because their numeric offsets match. */
        unsigned id = peer->motion[i].extent;
#ifdef DOTR_FIELD_ACTOR_PAGES
        if(!!state->field != !!p->field) continue;
        if(p->field) {
            const dotr_actor_page_t *page = (const void *)p->field->bytes;
            if(memcmp(range, &page->extent[id], sizeof(*range))) continue;
        } else
#endif
        if(memcmp(range, &dotr_actor_extents[id], sizeof(dotr_locator_t))) continue;
        publish_clip(state, i, p->resident[i]);
        return true;
    }
    return false;
}

static void drop_clip(actor_state_t *state, unsigned i) {
    dotr_practice_span_t clip = state->resident[i];
    if(!clip.data) return;
    state->resident[i] = (dotr_practice_span_t){0};
    state->resident_mask &= ~(1u << i);
    if(!state->resident_mask) {
        actor_state_t **link = &motion_owners;
        while(*link != state) link = &(*link)->next_resident;
        *link = state->next_resident;
        state->next_resident = NULL;
    }
    /* Aliasing is restricted to the same ordinal, including retiring slots. */
    for(actor_state_t *p = motion_owners; p; p = p->next_resident)
        if(p->resident[i].data == clip.data) return;
    retire_member(state, MOTION_START + i, clip);
}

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
    /* A deck leader can also be summoned as an ordinary combatant. Prefer
       an exact role, but both use the same MONSTER body and clips. Slot
       ownership belongs to the live view, not the recipe's original role. */
    const dotr_practice_actor_plan_t *shared = NULL;
    for(size_t i = 0; i < sizeof(dotr_actor_plans) / sizeof(*dotr_actor_plans); ++i) {
        const dotr_practice_actor_plan_t *candidate = &dotr_actor_plans[i];
        if(candidate->xax != xax || candidate->physical_id != physical_id)
            continue;
        if(candidate->kind == kind)
            return candidate;
        if((leader && candidate->kind == 4) || (ordinary && candidate->kind == 5))
            shared = candidate;
    }
    return shared;
}

static bool uses_static_extent(const dotr_practice_actor_plan_t *plan, unsigned extent) {
    for(unsigned i = 0; i < plan->surface_count; ++i) {
        if(plan->surface[i].extent == extent && (!plan->animation || i != plan->animation->surface) &&
           (!plan->secondary || i != plan->secondary->surface) &&
           (!plan->tertiary || i != plan->tertiary->surface))
            return true;
    }
    return false;
}

const dotr_practice_palette_t *dotr_practice_actor_select_palette(
        const dotr_practice_actor_slot_t *left, const dotr_practice_actor_slot_t *right,
        const dotr_practice_palette_t *profiles, size_t count) {
    if(!profiles || (left && !left->state) || (right && !right->state))
        return NULL;
    /* Omission during admission leaves only the other leader's surfaces.
     * The window still needs a valid palette even with no actor meshes. */
    const dotr_practice_actor_plan_t *plans[] = {
        left ? left->state->view.plan : NULL, right ? right->state->view.plan : NULL
    };
    const dotr_practice_palette_t *best = NULL;
    size_t best_bytes = 0;
    for(size_t i = 0; i < count; ++i) {
        const dotr_practice_palette_t *p = &profiles[i];
        if((!left || p->leaders[0] == plans[0]->physical_id) &&
           (!right || p->leaders[1] == plans[1]->physical_id))
            return p;
        /* Each indexed extent saves one byte per texel. Count shared bases
           once. Other static surfaces retain their original ARGB1555 data. */
        size_t bytes = 0;
        for(size_t j = 0; j < p->count; ++j) {
            unsigned extent = p->actors[j].extent;
            if((left && uses_static_extent(plans[0], extent)) || (right && uses_static_extent(plans[1], extent)))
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
    if(!owner || !medium)
        return -EINVAL;
    const dotr_practice_actor_plan_t *plan = actor_plan(slot, kind, xax, physical_id);
#ifdef DOTR_FIELD_ACTOR_PAGES
    const dotr_actor_page_ref_t *ref = plan ? NULL : field_ref(slot, kind, xax, physical_id);
    if(!plan && !ref)
        return -ENOENT;
    if(ref && owner->state && owner->state->field && owner->state->field->ref == ref)
        plan = &owner->state->field->plan;
#else
    if(!plan)
        return -ENOENT;
#endif
    if(owner->state) {
        const actor_state_t *state = owner->state;
        return state->phase == READY && state->medium == medium &&
               state->view.plan == plan && state->view.slot == slot ?
               DOTR_ACTOR_SLOT_WARM : -EBUSY;
    }

    actor_state_t *state = actor_alloc(_Alignof(actor_state_t), sizeof(*state));
    if(!state)
        return -ENOMEM;
    memset(state, 0, sizeof(*state));
    state->medium = medium;
    state->verify = verify;
    if(owner->board && !verify)
        state->recipe = plan;
    if(plan && plan->inline_bounds) {
        state->view.body[DOTR_ACTOR_BOUNDS] = (dotr_practice_span_t){
            plan->inline_bounds, sizeof(float) + sizeof(dotr_model_node_sphere_t) * plan->node_count
        };
    }
#ifdef DOTR_FIELD_ACTOR_PAGES
    if(ref) {
        if(owner->board && !verify)
            state->recipe = ref;
        state->field = (field_actor_t *)take_member(state, PAGE_MEMBER).data;
        if(!state->field) {
            state->field = actor_alloc(32, sizeof(field_actor_t) + ref->range.stored_bytes);
            if(!state->field) {
                free(state);
                return -ENOMEM;
            }
            state->field->ref = ref;
            state->field->plan = (dotr_practice_actor_plan_t){.xax = xax, .physical_id = physical_id};
        }
        plan = &state->field->plan;
    }
#endif
    state->view.plan = plan;
    state->view.slot = slot;
#ifdef DOTR_BOARD_IDLE_BOUNDS
    if(owner->board && slot >= 20 && slot <= 31)
        state->view.idle_reach = dotr_board_reach[physical_id];
#endif
    if(owner->board)
        state->view.resident = state->resident;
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
                                     const dotr_actor_atlas_t *atlas, unsigned book,
                                     const void *guard) {
    for(actor_texture_t *entry = resident_textures; entry; entry = entry->next) {
        if(entry->medium == state->medium && entry->verify == state->verify &&
           entry->extent == asset->extent && entry->indexed == indexed && entry->pair == pair &&
           entry->guard == guard &&
           entry->atlas == atlas && entry->surface.codebook_size == book*8u &&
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
#ifdef DOTR_FIELD_ACTOR_PAGES
    if(state->field) {
        const dotr_actor_page_t *page = (const void *)state->field->bytes;
        state->bindings[index].identifier = page->identifier[index];
    }
#endif
}

static void free_texture(actor_texture_t *entry) {
    if(!entry)
        return;
    dotr_ready_texture_release(&entry->surface, &entry->padded);
    if(entry->pair) {
        actor_pair_texture_t *pair = (actor_pair_texture_t *)entry;
        pvr_txr_surface_release(&pair->alternate);
#ifdef DOTR_BOARD_VQ
        if(!entry->run)
#endif
            if(pair->backing) pvr_mem_free(pair->backing);
    }
#ifdef DOTR_BOARD_VQ
    if(entry->run && !--entry->run->refs) {
        pvr_mem_free(entry->run->vram);
        free(entry->run);
    }
#endif
    free(entry);
}

#ifdef DOTR_BOARD_VQ
/* A run is eligible only when every subsequent surface is cold, present
 * and adjacent in both the model and BOARDVQ. File padding is part of VRAM.
 * A live preceding entry proves the run DMA retired before these binds. */
static void board_run(actor_state_t *state, actor_texture_t *entry, unsigned index,
                      const dotr_locator_t *first) {
    const dotr_practice_actor_plan_t *plan = state->view.plan;
    actor_texture_t *prev = index ? state->surfaces[index - 1] : NULL;
    const dotr_locator_t *prior = prev && prev->run ? prev->guard : NULL;
    if(prior && prior == board_image(plan->physical_id,index-1) &&
       prior->offset + prior->stored_bytes == first->offset &&
       first->offset + first->stored_bytes <= prev->run->offset + prev->run->bytes) {
        entry->run = prev->run;
        ++entry->run->refs;
        return;
    }
    size_t bytes = first->stored_bytes;
    for(unsigned j=index+1; j<plan->surface_count; ++j) {
        const dotr_locator_t *next = board_image(plan->physical_id,j);
        if(!next || next->offset != first->offset+bytes ||
           plan->surface[j].extent == DOTR_ACTOR_NO_EXTENT ||
           bytes+next->stored_bytes > BOARD_TRANSFER_BYTES)
            break;
        for(actor_texture_t *p=resident_textures; p; p=p->next)
            if(p->guard == next) return;
        bytes += next->stored_bytes;
    }
    if(bytes == first->stored_bytes) return;
    if(state->view.slot < DOTR_ACTOR_FIRST_LEADER_SLOT &&
       pvr_mem_available() < 65536u + bytes) return;
    board_run_t *run = calloc(1,sizeof(*run));
    if(!run) return;
    run->vram = pvr_mem_malloc(bytes);
    if(!run->vram) { free(run); return; } /* Fragmented: individual path. */
    run->bytes = bytes;
    run->refs = 1;
    run->offset = first->offset;
    entry->run = run;
}

static int board_read(actor_state_t *state, actor_texture_t *entry,
                      const dotr_model_extent_t *extent) {
    board_run_t *run = entry->run;
    size_t total = run ? run->bytes : extent->stored_bytes;
    if(run && run->offset != extent->offset)
        return dotr_ready_texture_verify(entry->surface.vram,extent->stored_bytes,extent);
    if(state->direct.request) {
        size_t done = state->direct.bytes;
        int rc = dotr_vram_read_poll(&state->direct);
        if(rc) return rc;
        state->board_progress += done;
        if(state->board_progress == total) {
            state->board_progress = 0;
            return dotr_ready_texture_verify(entry->surface.vram,extent->stored_bytes,extent);
        }
    }
    size_t off = state->board_progress;
    size_t bytes = total-off > BOARD_TRANSFER_BYTES ? BOARD_TRANSFER_BYTES : total-off;
    int rc = dotr_vram_read_range_begin(&state->direct, "/cd/DATA/BOARDVQ.BIN",
        BOARD_VQ_BYTES, extent->offset+off, (uint8_t *)entry->surface.vram+off, bytes, total-off);
    return !rc || rc == -EBUSY ? -EAGAIN : rc;
}
#endif

static int allocate_pair(actor_pair_texture_t *pair, const dotr_actor_surface_extent_t *asset,
                         const dotr_model_extent_t *images, unsigned book) {
    const size_t pixels = (size_t)asset->width * asset->height;
    const size_t bytes = book ? 8*book + pixels/4 : pixels*2;
    if(images->logical_bytes != 2*bytes || images->stored_bytes < images->logical_bytes ||
       (!book && images->stored_bytes != images->logical_bytes))
        return -EBADMSG;
#ifdef DOTR_BOARD_VQ
    if(pair->base.run)
        pair->backing = (uint8_t *)pair->base.run->vram + (images->offset - pair->base.run->offset);
    else
#endif
        pair->backing = pvr_mem_malloc(images->stored_bytes);
    if(!pair->backing)
        return -ENOMEM;
    if(book) {
        for(unsigned i = 0; i < 2; ++i) {
            pvr_txr_surface_t *view = i ? &pair->alternate : &pair->base.surface;
            if(pvr_txr_surface_bind_vq(view, (uint8_t *)pair->backing + i*bytes, bytes,
                 asset->width, asset->height, PVR_TXR_SURFACE_ARGB1555, book, false) < 0)
                return errno ? -errno : -EIO;
        }
        return 0;
    }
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
    const dotr_practice_actor_plan_t *plan = state->view.plan;
    const dotr_actor_texture_plan_t *motion = plan->animation;
    if(plan->secondary && index == plan->secondary->surface)
        motion = plan->secondary;
    if(plan->tertiary && index == plan->tertiary->surface)
        motion = plan->tertiary;
    const dotr_practice_palette_t *profile = state->palette;
    const dotr_indexed_actor_t *indexed = NULL;
    const dotr_actor_pair_t *pair = NULL;
    const dotr_actor_atlas_t *atlas = NULL;
    const dotr_model_extent_t *guard = NULL;
    const dotr_actor_cycle_t *cycle = motion ? motion->cycle : NULL;
    bool graded = false;
    for(unsigned i=0; plan->program && i<plan->program->image_count; ++i) {
        const dotr_sheet_image_t *image = plan->program->images+i;
        if(image->surface != index) continue;
        guard = extent = &image->image;
        layout.width = image->width;
        layout.height = image->height;
        graded = image->graded;
        break;
    }
    if(!guard && motion && (index == motion->surface || (cycle && cycle->second && index == cycle->second))) {
        if(!profile)
            return -ENODATA;
        atlas = motion->atlas;
#ifdef DOTR_FIELD_ACTOR_PAGES
        if(state->field && state->field->ref->blink) {
            const dotr_field_blink_t *moving = state->field->ref->blink;
            if(!cycle || cycle->second)
                pair = index == motion->surface ? &moving->pair : moving->second;
            else if(cycle->phases == 6)
                guard = &moving->pair.images;
        }
#endif
        for(size_t i = 0; !cycle && !atlas && !pair && i < profile->pair_count; ++i) {
            if(profile->pairs[i].extent == asset->extent) {
                pair = &profile->pairs[i];
                break;
            }
        }
        if(!pair && !atlas && (!cycle || cycle->second))
            return -ENODATA;
        if(atlas)
            layout.width = layout.height = atlas->side;
        if(atlas || pair || guard)
            extent = atlas ? &atlas->image : pair ? &pair->images : guard;
        if(!state->animation) {
            state->animation = calloc(1, sizeof(*state->animation));
            if(!state->animation)
                return -ENOMEM;
            /* Surface order need not match the clock order. Initialize
             * every lane once, even if the first texture was shared. */
            const dotr_actor_texture_plan_t *lanes[] = {plan->animation, plan->secondary, plan->tertiary};
            unsigned cursor = 0;
            for(unsigned i = 0; i < 3 && lanes[i]; ++i) {
                if(lanes[i]->track_count > DOTR_ACTOR_TEXTURE_TRACKS ||
                   cursor + lanes[i]->track_count > DOTR_ACTOR_TEXTURE_CURSORS)
                    return -EBADMSG;
                for(unsigned t = 0; t < lanes[i]->track_count; ++t)
                    state->animation->cursors[cursor++].direction = lanes[i]->tracks[t].kind == 3;
            }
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
    unsigned book = atlas && atlas->vq ? 256 : 0;
#ifdef DOTR_FIELD_ACTOR_PAGES
    if(state->field) {
        const dotr_actor_page_t *page = (const void *)state->field->bytes;
        book = 4u * page->book_quads[index];
    }
#endif
#ifdef DOTR_BOARD_VQ
    /* Campaign-only profiles have no indexed banks. Keep their original
     * media. A board override includes both frames of an animated pair. */
    const void *identity = guard;
    const dotr_locator_t *board = profile && profile->count ?
        board_image(plan->physical_id, index) : NULL;
    if(board) {
        if(graded || book) return -EBADMSG;
        identity = board;
        indexed = NULL;
        book = 256;
    }
    /* Keep the temporary expanded row in the enclosing block through bind. */
    extent = board ? DOTR_RANGE_PTR(*board) : extent;
#else
    const void *identity = guard;
#endif
    if(!state->pending_texture) {
        actor_texture_t *shared = find_texture(state, asset, indexed, pair, atlas, book, identity);
        if(shared) /* No extra VRAM for a shared view. */ {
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
        entry->guard = identity;
        entry->atlas = atlas;
#ifdef DOTR_BOARD_VQ
        if(board) board_run(state, entry, index, board);
        const bool allocated_run = entry->run && !pair;
#else
        const bool allocated_run = false;
#endif
        /* Charge a cold destination once, including DMA padding. Run slices
         * and shared textures already own their reservation. */
        if(!allocated_run && state->view.resident && state->view.slot < DOTR_ACTOR_FIRST_LEADER_SLOT &&
           pvr_mem_available() < 65536u + extent->stored_bytes)
            return -ENOSPC;
#ifdef DOTR_BOARD_VQ
        if(allocated_run) {
            void *view = (uint8_t *)entry->run->vram + (board->offset - entry->run->offset);
            if(pvr_txr_surface_bind_vq(&entry->surface, view, board->stored_bytes,
                asset->width, asset->height, PVR_TXR_SURFACE_ARGB1555, book, false)<0)
                return errno ? -errno : -EIO;
        } else
#endif
        if(pair) {
            const int status = allocate_pair((actor_pair_texture_t *)entry, asset, extent, book);
            if(status < 0)
                return status;
        } else if(extent->logical_bytes != extent->stored_bytes) {
            /* DMA writes whole sectors. Keep the padded allocation private
             * through transfer retirement and every shared sampling lease. */
            entry->padded = pvr_mem_malloc(extent->stored_bytes);
            if(!entry->padded)
                return -ENOMEM;
            int bound = book ?
                pvr_txr_surface_bind_vq(&entry->surface, entry->padded, extent->stored_bytes,
                    asset->width, asset->height, PVR_TXR_SURFACE_ARGB1555, book, false) :
                pvr_txr_surface_bind(&entry->surface, entry->padded, extent->stored_bytes,
                    asset->width, asset->height, PVR_TXR_SURFACE_ARGB1555, PVR_TXR_SURFACE_TWIDDLED, false);
            if(bound < 0)
                return errno ? -errno : -EIO;
        } else {
            int allocated = book ?
                pvr_txr_surface_alloc_vq(&entry->surface, asset->width, asset->height,
                                         PVR_TXR_SURFACE_ARGB1555, book, false) :
                pvr_txr_surface_alloc(&entry->surface, asset->width, asset->height,
                                     indexed ? PVR_TXR_SURFACE_PAL8BPP :
                                     graded ? PVR_TXR_SURFACE_ARGB4444 : PVR_TXR_SURFACE_ARGB1555,
                                     PVR_TXR_SURFACE_TWIDDLED, false);
            if(allocated < 0)
                return errno ? -errno : -EIO;
        }
        if(!pair && entry->surface.byte_size != extent->logical_bytes)
            return -EBADMSG;
    }
    actor_texture_t *entry = state->pending_texture;
    int status;
#ifdef DOTR_BOARD_VQ
    if(board) status = board_read(state, entry, extent);
    else
#endif
    if(!state->direct.request) {
        /* For pairs, DMA owns both views until the combined digest matches. */
        const bool packed = pair || indexed || atlas;
        const char *path = packed ? "/cd/" DOTR_PRACTICE_PALETTE_PATH : "/cd/DATA/MONSTER.AFS";
        size_t package = packed ? profile->pack_bytes : dotr_actor_asset_bytes;
#ifdef DOTR_FIELD_ACTOR_PAGES
        if(state->field && (pair || guard)) {
            path = "/cd/DATA/ACTORS.BIN";
            package = FIELD_PAGE_BYTES;
        }
#endif
        const int status = dotr_ready_texture_begin(&state->direct, path, package, extent,
            pair ? ((actor_pair_texture_t *)entry)->backing : entry->surface.vram,
            pair ? extent->stored_bytes : entry->surface.capacity);
        return !status || status == -EBUSY ? -EAGAIN : status;
    } else status = dotr_ready_texture_poll(&state->direct, extent);
    if(status < 0)
        return status;
    actor_texture_t *shared = find_texture(state, asset, indexed, pair, atlas, book, identity);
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

static int commit_member(actor_state_t *state, const void *data, size_t bytes,
                         const dotr_model_extent_t *range) {
    const dotr_practice_actor_plan_t *plan = state->view.plan;
    const unsigned member = state->member;
#ifdef DOTR_FIELD_LZ4
    if(range->stored_bytes & DOTR_ACTOR_LZ4_TAG) {
        /* Only packed CPU reads target the tail. Release the file lease
         * before overwriting that span; close owns staging on failure. */
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
        if(!state->decode.job.source) {
            bool lanes = (range->stored_bytes & DOTR_ACTOR_LANES_TAG) != 0;
            if(lanes && (member < MOTION_START || member >= SURFACE_START))
                return -EBADMSG;
            int started = actor_decode_begin(&state->decode, state->staging,
                range->logical_bytes, data, bytes, lanes);
            if(started < 0)
                return started;
        }
        int rc = actor_decode_step(&state->decode, false);
#else
        int rc;
        if(range->stored_bytes & DOTR_ACTOR_LANES_TAG) {
            if(member < MOTION_START || member >= SURFACE_START)
                return -EBADMSG;
            uint32_t *scratch = malloc(DOTR_ACTOR_SCRATCH_WORDS * sizeof(*scratch));
            if(!scratch)
                return -ENOMEM;
            rc = dotr_actor_motion_expand(state->staging, range->logical_bytes, data, bytes, scratch);
            free(scratch);
        } else {
            rc = dotr_actor_block_expand(state->staging, range->logical_bytes, data, bytes);
        }
#endif
        if(rc < 0)
            return rc;
        data = state->staging;
        bytes = range->logical_bytes;
    }
#endif
    if(bytes != range->logical_bytes || data != state->staging)
        return -EBADMSG;
    dotr_practice_span_t span = {data, bytes};
    if(member < MOTION_START) {
#ifdef DOTR_FIELD_LZ4
        /* The reader and decoder have both retired. Shed the compressed
         * tail for persistent data, not for the two temporary streams. */
        if(member > DOTR_ACTOR_POLYGON && (range->stored_bytes & DOTR_ACTOR_LZ4_TAG)) {
            void *smaller = realloc(state->staging, (bytes + 31u) & ~(size_t)31u);
            if(smaller) span.data = smaller;
        }
#endif
        state->view.body[member] = span;
    } else {
        const unsigned clip = member - MOTION_START;
        const dotr_actor_motion_extent_t *motion = &plan->motion[clip];
        if(state->view.resident) {
            size_t used;
            int rc = dotr_pack_actor_motion(state->staging, bytes, motion->channels, &used);
            if(rc < 0) return rc;
            /* The writer is retired. Give the tail back without allocating
             * another full-size clip. A failed shrink keeps its old owner. */
            if(used < bytes || bytes > DOTR_MODEL_SECTOR_BYTES) {
                void *smaller = realloc(state->staging, used);
                if(smaller) state->staging = smaller;
                span = (dotr_practice_span_t){state->staging, used};
            }
            publish_clip(state, clip, span);
        } else {
            state->view.motion[clip] = (dotr_practice_motion_asset_t){span, motion->channels, motion->frames};
        }
    }
    state->staging = NULL;
    ++state->member;
    return 0;
}

#ifdef DOTR_FIELD_ACTOR_PAGES
static int bind_page(actor_state_t *state) {
    field_actor_t *field = state->field;
    if(field->plan.program && field->plan.program->tracks_count) {
        state->sheet = calloc(1,sizeof(*state->sheet));
        if(!state->sheet) return failure(state,-ENOMEM);
        int rc = dotr_actor_sheet_init(&state->sheet->state,state->sheet->cursors,field->plan.program);
        if(rc < 0) return failure(state,rc);
        state->view.sheet = &state->sheet->state;
    }
    state->view.body[DOTR_ACTOR_BOUNDS] = (dotr_practice_span_t){
        field->plan.inline_bounds, sizeof(float) + field->plan.node_count * sizeof(dotr_model_node_sphere_t)
    };
    return 0;
}

static int poll_page(actor_state_t *state) {
    field_actor_t *field = state->field;
    if(!state->read_generation) {
        int rc = dotr_model_begin(&state->reader, field_page_path, FIELD_PAGE_BYTES,
            DOTR_RANGE_PTR(field->ref->range), field->bytes, field->ref->range.stored_bytes,
            state->verify, &state->read_generation);
        if(rc < 0)
            return failure(state, rc);
    }
    int rc = dotr_model_poll(&state->reader, state->read_generation);
    if(rc < 0)
        return rc == -EAGAIN ? rc : failure(state, rc);
    const void *data;
    size_t bytes;
    rc = dotr_model_acquire(&state->reader, state->read_generation, &data, &bytes);
    if(rc < 0)
        return failure(state, rc);
    state->reader_leased = true;
    rc = release_reader(state);
    if(rc < 0 || data != field->bytes)
        return failure(state, rc < 0 ? rc : -EBADMSG);
    rc = dotr_actor_page_open(&field->plan, field->ref, data, bytes);
    if(rc < 0)
        return failure(state, rc);
    return bind_page(state);
}
#endif

/* One transfer and optional worker decode. Initial admission can chain
 * another member on progress; motion changes recheck the requested mask. */
static int poll_member(actor_state_t *state) {
    const dotr_model_extent_t *range = NULL;
#ifdef DOTR_FIELD_ACTOR_PAGES
    if(state->field) {
        const dotr_actor_page_t *page = (const void *)state->field->bytes;
        unsigned local = state->member >= SURFACE_START ?
            DOTR_PAGE_IMAGES + state->member - SURFACE_START : member_extent(state);
        range = page->extent + local;
    }
#endif
    range = range ? range : DOTR_RANGE_PTR(dotr_actor_extents[member_extent(state)]);
    if(state->member >= SURFACE_START) {
        const unsigned index = state->member - SURFACE_START;
        const int status = load_texture(state, index, range);
        return status == -EAGAIN ? status : failure(state, status);
    }
#if defined(DOTR_FIELD_LZ4) && defined(DOTR_DC_SHARED_MEDIA_EXECUTOR)
    if(state->decode.job.source) {
        int rc = commit_member(state, NULL, 0, range);
        return rc && rc != -EAGAIN ? failure(state, rc) : -EAGAIN;
    }
#endif
    if(!state->read_generation) {
        if(state->view.resident && state->member >= MOTION_START &&
           borrow_clip(state, state->member - MOTION_START, range)) {
            ++state->member;
            return -EAGAIN;
        }
        dotr_practice_span_t cached = take_member(state, state->member);
        if(cached.data) {
            if(state->member < MOTION_START)
                state->view.body[state->member] = cached;
            else
                publish_clip(state, state->member - MOTION_START, cached);
            ++state->member;
            return -EAGAIN;
        }
        const dotr_model_extent_t *read_range = range;
        size_t offset = 0, allocation = (range->logical_bytes + 31u) & ~(size_t)31u;
#ifdef DOTR_FIELD_LZ4
        dotr_model_extent_t wire;
        if(range->stored_bytes & DOTR_ACTOR_LZ4_TAG) {
            int rc = dotr_actor_block_layout(range, &wire, &offset, &allocation);
            if(rc < 0)
                return failure(state, rc);
            read_range = &wire;
        }
#endif
        /* Keep the in-place LZ4 gap unchanged. Give the writer the last
         * sector at the high end, never at the expense of decode space. */
        if(offset || state->member <= DOTR_ACTOR_POLYGON ||
           (state->view.resident && state->member >= MOTION_START))
            allocation = offset + dotr_model_input_capacity(read_range, 1);
        state->staging = actor_alloc(32, allocation);
        if(!state->staging)
            return failure(state, -ENOMEM);
        const int started = dotr_model_begin(&state->reader, dotr_actor_asset_path, dotr_actor_asset_bytes,
            read_range, (uint8_t *)state->staging + offset, allocation - offset,
            state->verify, &state->read_generation);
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
    const int released = release_reader(state);
    if(released < 0)
        return failure(state, released);
    const int committed = commit_member(state, data, bytes, range);
    return committed && committed != -EAGAIN ? failure(state, committed) : -EAGAIN;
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
#ifdef DOTR_FIELD_ACTOR_PAGES
    if(state->field && !state->view.body[DOTR_ACTOR_BOUNDS].data) {
        /* Cached pages own their inline bounds. Recreate mutable sheet
         * cursors for this slot, just as for a newly opened page. */
        int rc = state->field->plan.inline_bounds ? bind_page(state) : poll_page(state);
        if(rc < 0) return rc;
    }
#endif

    const unsigned limit = SURFACE_START + state->view.plan->surface_count;
next_member:
    while(state->member < limit) {
        if(member_extent(state) != DOTR_ACTOR_NO_EXTENT) {
            if(!state->view.resident || state->member < MOTION_START || state->member >= SURFACE_START)
                break;
            /* Frame counts drive SzModel even when the clip is cold.
             * Admit only the initial pose; publish no temporary pointer. */
            unsigned i = state->member - MOTION_START;
            const dotr_actor_motion_extent_t *clip = &state->view.plan->motion[i];
            state->view.motion[i] = (dotr_practice_motion_asset_t){
                .channels = clip->channels, .frames = clip->frames
            };
            if(!i) break;
        }
        ++state->member;
    }
    if(state->member == limit) {
        const pvr_chunk_texture_table_t textures = {state->bindings, state->view.plan->surface_count};
        if(pvr_chunk_texture_table_open(&textures, &state->view.textures) < 0)
            return failure(state, -errno);
        const dotr_actor_texture_plan_t *motion = state->view.plan->animation;
        if(state->animation && !motion->atlas && (!motion->cycle || motion->cycle->second)) {
            actor_animation_t *animation = state->animation;
            memcpy(animation->bindings, state->bindings, sizeof(animation->bindings));
            for(unsigned i = 0; i < textures.binding_count; ++i) {
                if(state->surfaces[i]->pair) {
                    const actor_pair_texture_t *pair = (const actor_pair_texture_t *)state->surfaces[i];
                    animation->bindings[i].surface = &pair->alternate;
                }
            }
            const pvr_chunk_texture_table_t alternate = {animation->bindings, textures.binding_count};
            if(pvr_chunk_texture_table_open(&alternate, &state->view.animated_textures) < 0)
                return failure(state, -errno);
        }
        state->phase = READY;
        return 0;
    }

    /* A committed member is progress, not a pending device. Chain cache
     * hits and issue the next read now; never spin on an outstanding job. */
    const unsigned current = state->member;
    int rc = poll_member(state);
    if(rc == -EAGAIN && state->member != current)
        goto next_member;
    return rc;
}

/* Only between captures. Pose evaluation consumes the tracks immediately;
 * replays use copied TA packets and never resample a clip. Finish a pending
 * writer before changing its target, even if the requested mask changed. */
void dotr_practice_actor_slot_trim(dotr_practice_actor_slot_t *owner, unsigned mask) {
    actor_state_t *state = owner->state;
    if(!state || state->phase != READY || !state->view.resident) return;
    for(unsigned bits = state->resident_mask & ~mask; bits; bits &= bits - 1)
        drop_clip(state, __builtin_ctz(bits));
}

int dotr_practice_actor_slot_motion(dotr_practice_actor_slot_t *owner, uint32_t medium,
                                    unsigned mask) {
    actor_state_t *state = owner ? owner->state : NULL;
    if(!state || state->medium != medium || !state->view.resident)
        return -ESTALE;
    if(state->phase != READY)
        return state->phase == FAILED ? state->failure : -EBUSY;
    if(!mask || mask >= (1u << DOTR_ACTOR_MOTIONS))
        return -EINVAL;
    if(state->staging) {
        unsigned pending = state->member;
        int rc = poll_member(state);
        if(rc != -EAGAIN || pending == state->member) return rc;
    }
    if(mask == state->resident_mask)
        return 0;

    unsigned missing = mask & ~state->resident_mask;
    for(unsigned bits = missing; bits; bits &= bits - 1)
        if(!state->view.motion[__builtin_ctz(bits)].frames)
            return -ENODATA;
    dotr_practice_actor_slot_trim(owner, mask);
    /* A resident or retired hit requires no additional service tick. */
    for(; missing; missing &= missing - 1) {
        unsigned member = MOTION_START + __builtin_ctz(missing);
        state->member = member;
        int rc = poll_member(state);
        if(rc != -EAGAIN || state->member == member) return rc;
    }
    return 0;
}

/* Joint compaction rewrites both streams during mesh binding. Cache
 * pristine inputs, never the live compacted pair. If a later allocation
 * fails we can also restore both streams before retrying the whole bind. */
static int bind_mesh(actor_state_t *state, const pvr_poly_cxt_t *base) {
    if(!state->recipe)
        return dotr_practice_actor_mesh_open(&state->mesh, &state->view, base);

    dotr_practice_span_t *body = state->view.body;
    dotr_practice_span_t saved[2] = {0};
    for(unsigned i = 0; i < 2; ++i) {
        dotr_practice_span_t src = body[DOTR_ACTOR_SKELETON + i];
        if(!src.data || !src.bytes || src.bytes > REUSE_BYTES)
            break;
        void *copy = aligned_alloc(32, (src.bytes + 31u) & ~(size_t)31u);
        if(!copy) break;
        memcpy(copy, src.data, src.bytes);
        saved[i] = (dotr_practice_span_t){copy, src.bytes};
    }
    if(!saved[1].data) {
        free((void *)saved[0].data);
        dotr_practice_actor_cache_clear();
        return dotr_practice_actor_mesh_open(&state->mesh, &state->view, base);
    }
    int rc = dotr_practice_actor_mesh_open(&state->mesh, &state->view, base);
    for(unsigned i = 0; i < 2; ++i) {
        unsigned member = DOTR_ACTOR_SKELETON + i;
        if(!rc) {
            retire_member(state, member, saved[i]);
        } else {
            free((void *)body[member].data);
            body[member] = saved[i];
        }
    }
    if(rc != -ENOMEM) return rc;
    dotr_practice_actor_cache_clear();
    return dotr_practice_actor_mesh_open(&state->mesh, &state->view, base);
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
    /* Cold geometry binding can span several fields. Service due output
     * on both sides without advancing the cue or touching gameplay time. */
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    dotr_bgm_refill_loading(g_SDValue);
#endif
    const int result = bind_mesh(state, base);
#ifdef DOTR_DC_SHARED_MEDIA_EXECUTOR
    dotr_bgm_refill_loading(g_SDValue);
#endif
    if(result < 0)
        return failure(state, result);

    /* The bound cache owns its corners and source-index map. The raw
     * Compact streams were staging inputs, so retire them before any
     * frame can borrow the mesh, skin and texture addresses. */
    retire_member(state, DOTR_ACTOR_VERTEX, state->view.body[DOTR_ACTOR_VERTEX]);
    retire_member(state, DOTR_ACTOR_POLYGON, state->view.body[DOTR_ACTOR_POLYGON]);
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

static int texture_phase(const dotr_actor_texture_plan_t *track, dotr_texture_cursor_t *cursors,
                         unsigned animation, uint32_t frame, bool stopped) {
    const dotr_actor_cycle_t *cycle = track->cycle;
    dotr_texture_copy_t copies[DOTR_ACTOR_TEXTURE_TRACKS];
    int rc = dotr_texture_motion_load(track->tracks, track->track_count,
        cycle ? cycle->cells : &track->cell, cursors, animation, frame, stopped, copies,
        DOTR_ACTOR_TEXTURE_TRACKS);
    if(rc < 0) return -errno;
    if(!rc || !cycle) return rc != 0;
    if(cycle->second)
        return cursors[0].enabled | (cursors[1].enabled << 1);
    return cursors[0].cell;
}

int dotr_practice_actor_slot_texture_preview(const dotr_practice_actor_slot_t *owner,
        uint32_t lease, unsigned animation, uint32_t frame, bool paused_or_stoned) {
    if(!dotr_practice_actor_slot_mesh(owner, lease))
        return -ESTALE;
    const actor_state_t *state = owner->state;
    const dotr_practice_actor_plan_t *plan = state->view.plan;
    const dotr_actor_texture_plan_t *track = plan->animation;
    if(state->sheet) {
        dotr_texture_cursor_t temp[DOTR_SHEET_TRACKS];
        memcpy(temp,state->sheet->cursors,plan->program->tracks_count * sizeof(*temp));
        return dotr_actor_sheet_sample(&state->sheet->state,temp,animation,frame,paused_or_stoned);
    }
    if(!track)
        return 0;
    if(track->atlas || plan->secondary || plan->tertiary)
        return -ENOTSUP;
    if(!state->animation || track->track_count > DOTR_ACTOR_TEXTURE_TRACKS)
        return -EBADMSG;
    dotr_texture_cursor_t cursors[DOTR_ACTOR_TEXTURE_TRACKS];
    memcpy(cursors, state->animation->cursors, track->track_count * sizeof(*cursors));
    return texture_phase(track,cursors,animation,frame,paused_or_stoned);
}

int dotr_practice_actor_slot_texture_draw(dotr_practice_actor_slot_t *owner, uint32_t lease,
    unsigned animation, uint32_t frame, bool paused_or_stoned, bool *animated, uint8_t views[2]) {
    if(!animated || !dotr_practice_actor_slot_mesh(owner, lease))
        return -EINVAL;
    actor_state_t *state = owner->state;
    const dotr_actor_texture_plan_t *plan = state->view.plan->animation;
    if(state->sheet) {
        *animated = false;
        return dotr_actor_sheet_sample(&state->sheet->state,state->sheet->cursors,
                                       animation,frame,paused_or_stoned);
    }
    if(plan && plan->cycle) {
        if(!views || !state->animation) return -EINVAL;
        int phase = texture_phase(plan,state->animation->cursors,animation,frame,paused_or_stoned);
        if(phase < 0) return phase;
        views[0] = phase;
        *animated = phase != 0;
        return 0;
    }
    if(plan) {
        dotr_texture_copy_t copies[DOTR_ACTOR_TEXTURE_TRACKS];
        const dotr_actor_texture_plan_t *sheet = state->view.plan->secondary;
        const dotr_actor_texture_plan_t *other = state->view.plan->tertiary;
        const dotr_actor_atlas_t *atlas = plan->atlas;
        if((sheet && (atlas || !sheet->atlas || !views)) ||
           (other && (!sheet || !other->atlas)))
            return -EINVAL;
        if(atlas && !views)
            return -EINVAL;
        int selected = dotr_texture_motion_load(plan->tracks, plan->track_count,
            atlas ? atlas->cells : &plan->cell,
            state->animation->cursors, animation, frame, paused_or_stoned, copies, DOTR_ACTOR_TEXTURE_TRACKS);
        if(selected < 0)
            return -errno;
        *animated = !atlas && selected != 0;
        unsigned offset = plan->track_count;
        for(unsigned lane = 0; lane < 2; ++lane) {
            const dotr_actor_texture_plan_t *extra = lane ? other : sheet;
            if(extra) {
                atlas = extra->atlas;
                selected = dotr_texture_motion_load(extra->tracks, extra->track_count, atlas->cells,
                    state->animation->cursors + offset, animation, frame, paused_or_stoned,
                    copies, DOTR_ACTOR_TEXTURE_TRACKS);
                if(selected < 0)
                    return -errno;
                offset += extra->track_count;
            } else if(lane || !atlas)
                break;
            if(!lane)
                memcpy(views, atlas->base, sizeof(atlas->base));
            else
                views[1] = atlas->base[0];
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
                const bool second = c->dst_x != base->dx || c->dst_y != base->dy;
                if(extra && second)
                    return -EBADMSG;
                views[extra ? lane : second] = v;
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
#if defined(DOTR_FIELD_LZ4) && defined(DOTR_DC_SHARED_MEDIA_EXECUTOR)
    if(state->decode.job.source && actor_decode_step(&state->decode, true) < 0)
        return -EAGAIN;
#endif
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
    for(unsigned i = 0; i < DOTR_ACTOR_BODY_MEMBERS; ++i) {
        if(i == DOTR_ACTOR_BOUNDS && state->view.plan->inline_bounds) continue;
        if(i == DOTR_ACTOR_SKELETON || i == DOTR_ACTOR_SKIN)
            free((void *)state->view.body[i].data);
        else
            retire_member(state, i, state->view.body[i]);
    }
    for(unsigned i = 0; i < DOTR_ACTOR_MOTIONS; ++i) {
        if(state->view.resident) drop_clip(state, i);
        else free((void *)state->view.motion[i].span.data);
    }
    for(unsigned i = 0; i < state->view.plan->surface_count; ++i)
        drop_texture(state->surfaces[i]);
    free(state->animation);
    free(state->sheet);
#ifdef DOTR_FIELD_ACTOR_PAGES
    if(state->field && state->field->plan.inline_bounds)
        retire_member(state, PAGE_MEMBER, (dotr_practice_span_t){
            state->field, sizeof(field_actor_t) + state->field->ref->range.stored_bytes
        });
    else
        free(state->field);
#endif
    free(state);
    owner->state = NULL;
    return 0;
}
