#include "practice_world.h"
#include "replay_copy.h"
#include "practice_actor_game.h"
#ifdef DOTR_DREAMCAST_BATTLE_POOL
#include "battle_pool.h"
#include "dreamcast/campaign_effect_draw.h"
#endif
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
#include "battle_world.h"
static dotr_battle_room_t arena;
static unsigned wave_ticks;
#endif

#include <errno.h>
#include <stdlib.h>
#include <string.h>

static dotr_practice_world_t *installed;

static bool accepts(int mode) {
    return installed->armed && mode == 1;
}

/* Snapshot the one replayable frame before overwriting scratch with
 * its successor. Only submit spans use this backing; the base
 * cache, textures and offscreen tickets retain their own lifetimes. */
static int preserve_packets(dotr_practice_world_t *owner) {
    dotr_practice_world_frame_t *frame = owner->scratch_frame;
    if(!frame) return 0;
    const unsigned bank = frame - owner->frames;
    if(!(owner->live & (1u << bank)) || owner->published[bank])
        return -ESTALE;
    size_t bytes = 0;
    for(unsigned i = 0; i < DOTR_WORLD_LIST_COUNT; ++i) {
        const dotr_world_span_t *span = &frame->spans[i];
        if(span->bytes > SIZE_MAX - bytes) return -EOVERFLOW;
        if(span->bytes && (!span->packets || (((uintptr_t)span->packets | span->bytes) & 31u)))
            return -EINVAL;
        bytes += span->bytes;
    }
    unsigned char *storage = bytes ? aligned_alloc(32, bytes) : NULL;
    if(bytes && !storage) return -ENOMEM;
    owner->published[bank] = storage;
    for(unsigned i = 0; i < DOTR_WORLD_LIST_COUNT; ++i) {
        dotr_world_span_t *span = &frame->spans[i];
        if(!span->bytes) continue;
        dotr_replay_copy(storage, span->packets, span->bytes);
        span->packets = storage;
        storage += span->bytes;
    }
    owner->scratch_frame = NULL;
    return 0;
}

static int prepare(int mode) {
    dotr_practice_world_t *owner = installed;
    if(!accepts(mode))
        return -ENOTSUP;
    if(owner->failure)
        return owner->failure;
    pvr_render_ticket_t preceding;
    int status = dotr_native_world_preceding_ticket(&preceding);
    if(status < 0)
        return status;
    if(!owner->pending) {
        unsigned bank = 0;
        while(bank < DOTR_PRACTICE_WORLD_BANKS && (owner->live & (1u << bank)))
            ++bank;
        if(bank == DOTR_PRACTICE_WORLD_BANKS)
            return -EBUSY;
        dotr_practice_world_frame_t *frame = &owner->frames[bank];
#ifdef DOTR_DREAMCAST_BATTLE_POOL
        /* A cold read can yield. Do it before either owner ticks a body. */
        const unsigned needed = dotr_battle_pool_needed();
        status = dotr_battle_pool_service(owner->sources.medium, needed);
        if(status) return status;
#endif
        /* Hand the previous packet spans to the TA before reusing scratch.
         * Stay within one presentation owner. On retries the refreshed
         * preceding ticket still gates RTT and palette writes, and the
         * normal flip retains the texture leases until DISPLAYED. */
        if(owner->scratch_frame
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
           && ((!arena.active && !owner->scratch_frame->battle) ||
               (arena.active && !arena.leaving && owner->scratch_frame->battle &&
                owner->scratch_frame->battle->held.fields == &arena.fields))
#endif
        ) {
            status = dotr_native_world_submit_ahead(owner->scratch_frame);
            if(status < 0) return status;
            if(status) {
                owner->scratch_frame = NULL;
                status = dotr_native_world_preceding_ticket(&preceding);
                if(status < 0) return status;
            }
        }
        /* If submit-ahead couldn't consume the previous picture, reserve
         * its measured span bytes before optional meshes or motion clips.
         * A pending motion retry keeps this same snapshot and its leases. */
        dotr_trace_world_phase("board-replay", 0);
        status = preserve_packets(owner);
        if(status < 0) return status;
        /* New slots can become ready during service. Check their exact
         * animation masks before the first draw callback, even on retries. */
        dotr_trace_world_phase("actor-load", 0);
        status = dotr_practice_actor_game_service(owner->sources.medium);
        if(status < 0 && status != -EAGAIN) return status;
        bool trails = false;
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
        trails = arena.active;
#endif
        dotr_trace_world_phase("actor-motion", 0);
        status = dotr_practice_actor_game_motion(owner->sources.medium, trails);
        if(status) return status;
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
        if(arena.active) {
            if(!frame->battle) {
                frame->battle = aligned_alloc(32, (sizeof(*frame->battle)+31u)&~31u);
                if(!frame->battle) return -ENOMEM;
                *frame->battle = (dotr_battle_world_t){0};
            }
            dotr_trace_world_phase("arena", 0);
            status = dotr_battle_world_prepare(frame->battle, &arena, &owner->sources,
                &owner->buffers[bank], preceding.id ? &preceding : NULL, &wave_ticks);
            if(status) return status;
        }
#endif
        dotr_trace_world_phase("board-capture", 0);
        status = dotr_practice_world_frame_begin(frame, &owner->sources, &owner->buffers[bank]);
        if(frame->generation)
            owner->pending = frame;
        if(status < 0)
            return status;
    }
    dotr_trace_world_phase("board-media", 0);
#ifdef DOTR_DC_REPLAY_TRACE
    if(owner->sources.cards) {
        extern void dotr_trace_card_cache(unsigned hand_id, unsigned field_id, int pending);
        const dotr_duel_hand_media_t *cards=owner->sources.cards;
        dotr_trace_card_cache(cards->cache.next_id, cards->field.next_id, cards->reading_picture);
    }
#endif
    return dotr_practice_world_frame_prepare(owner->pending, owner->backs,
                                             preceding.id ? &preceding : NULL);
}

static int capture(int mode, const void **out) {
    dotr_practice_world_t *owner = installed;
    if(!accepts(mode) || !out)
        return -EINVAL;
    dotr_practice_world_frame_t *frame = owner->pending;
    if(!frame || !frame->ready)
        return -EBUSY;
    const unsigned bank = frame - owner->frames;
    if(owner->copy_packets)
        owner->scratch_frame = frame;
    owner->live |= 1u << bank;
    owner->pending = NULL;
    *out = frame;
    if(!frame->battle && owner->sources.cards) {
        uint16_t rows[5];
        unsigned count = dotr_duel_dealt_rows(rows);
        dotr_duel_hand_media_hint(owner->sources.cards, rows, count);
    }
    return 0;
}

static unsigned live_bank(const dotr_practice_world_t *owner, const void *frame) {
    for(unsigned bank = 0; bank < DOTR_PRACTICE_WORLD_BANKS; ++bank) {
        if(&owner->frames[bank] == frame && (owner->live & (1u << bank)))
            return bank;
    }
    return DOTR_PRACTICE_WORLD_BANKS;
}

static int submit(const void *frame, const dotr_fade_color_t *fades, size_t fade_count,
                  pvr_render_ticket_t *ticket) {
    const unsigned bank = live_bank(installed, frame);
    if(bank == DOTR_PRACTICE_WORLD_BANKS)
        return -ESTALE;
    return dotr_practice_world_frame_submit(&installed->frames[bank], fades, fade_count, ticket);
}

static void release(const void *frame) {
    dotr_practice_world_t *owner = installed;
    const unsigned bank = live_bank(owner, frame);
    if(bank == DOTR_PRACTICE_WORLD_BANKS) {
        owner->failure = -ESTALE;
        return;
    }
    owner->live &= ~(1u << bank);
    if(owner->scratch_frame == frame)
        owner->scratch_frame = NULL;
    const int status = dotr_practice_world_frame_retire(&owner->frames[bank], false);
    if(status < 0) {
        owner->failure = status == -EAGAIN ? -EBUSY : status;
        return;
    }
    free(owner->published[bank]);
    owner->published[bank] = NULL;
}

static int close_world(void) {
    dotr_practice_world_t *owner = installed;
    owner->armed = false;
    if(owner->live)
        return -EAGAIN;
    for(unsigned bank = 0; bank < DOTR_PRACTICE_WORLD_BANKS; ++bank) {
        const int status = dotr_practice_world_frame_retire(&owner->frames[bank], true);
        if(status < 0)
            return status;
        free(owner->published[bank]);
        owner->published[bank] = NULL;
    }
    owner->pending = NULL;
    int status;
#ifdef DOTR_DREAMCAST_BATTLE_WORLD
    /* Display shutdown has already dropped replay banks. Do not request
     * another drain from inside the renderer switch. */
    arena.active = false;
    status = dotr_battle_room_leave(&arena);
    if(status) return status;
#ifdef DOTR_DREAMCAST_BATTLE_POOL
    status = dotr_battle_pool_close();
    if(status) return status;
#endif
#endif
    if(owner->sources.scene) {
        status = dotr_practice_actor_game_close();
        if(status < 0)
            return status;
    }
    if(owner->sources.cards) {
        status = dotr_duel_hand_media_close(owner->sources.cards);
        if(status < 0)
            return status;
        owner->sources.cards = NULL;
    }
    if(owner->sources.windows) {
        status = dotr_duel_window_media_close(owner->sources.windows);
        if(status < 0)
            return status;
        owner->sources.windows = NULL;
    }
    if(owner->sources.scene) {
        status = dotr_practice_scene_close(owner->sources.scene);
        if(status < 0)
            return status;
    }
    owner->sources = (dotr_practice_frame_sources_t){0};
    owner->backs = NULL;
    owner->failure = 0;
    owner->copy_packets = false;
    owner->scratch_frame = NULL;
    return owner->finish_close ? owner->finish_close() : 0;
}

static void invalidate_palette(void) {
    if(installed && installed->sources.windows) {
        /* Actor coverage may need the first two banks before HUD submit. */
        installed->sources.windows->assets.active = false;
        installed->sources.windows->panel_palettes_active = false;
    }
}

static const dotr_native_world_renderer_t renderer = {
    .accepts = accepts, .prepare = prepare, .capture = capture, .submit = submit, .release = release,
    .tile_major = true, .retire_on_flip = true, .close = close_world,
    .invalidate_palette = invalidate_palette,
};

#ifdef DOTR_DREAMCAST_BATTLE_WORLD
int dotr_practice_world_battle_enter(unsigned stage, uint32_t medium, dotr_model_verify_t verify) {
    if(!installed || !installed->armed || installed->sources.medium != medium) return -ESTALE;
    if(installed->failure) return installed->failure;
    if(installed->pending) return -EBUSY;
    const int colors = dotr_battle_field_palettes(stage);
    if(colors < 0 || colors > 4) return -EINVAL;
    if(!arena.fields.state) wave_ticks = 0;
    int rc = dotr_battle_room_enter(&arena, &renderer, stage, colors ? 4-colors : 0,
                                    colors, medium, verify);
    return installed->failure ? installed->failure : rc;
}

int dotr_practice_world_battle_leave(void) {
    if(!installed || !installed->armed || installed->pending) return -EBUSY;
    if(installed->failure) return installed->failure;
    /* There may be another draw between case-7 polls. Do not mark the
     * arena as leaving until the last replay is safe to release. */
    if(arena.active) {
        pvr_render_ticket_t last;
        int rc = dotr_native_world_preceding_ticket(&last);
        if(rc) return rc;
        if(last.id && pvr_render_ticket_wait(&last, PVR_RENDER_STAGE_COMPLETE, 5000) < 0)
            return errno ? -errno : -EIO;
    }
    int rc = dotr_battle_room_leave(&arena);
#ifdef DOTR_DREAMCAST_BATTLE_POOL
    if(!rc && !installed->failure) rc = dotr_battle_pool_close();
#endif
    return installed->failure ? installed->failure : rc;
}
#endif

int dotr_practice_world_install(dotr_practice_world_t *owner) {
    if(!owner)
        return -EINVAL;
    if(installed && installed != owner && (installed->armed || installed->live ||
                                            installed->pending || installed->sources.scene))
        return -EBUSY;
    if(dotr_native_world_install(&renderer) < 0)
        return errno ? -errno : -EIO;
    installed = owner;
    return 0;
}

int dotr_practice_world_select(dotr_practice_world_t *owner, int (*finish_close)(void)) {
    if(!owner || (installed && installed != owner && (installed->armed || installed->live ||
                                                      installed->pending || installed->sources.scene)))
        return -EBUSY;
    const int status = dotr_native_world_switch(&renderer);
    if(status)
        return status;
    installed = owner;
    owner->finish_close = finish_close;
    return 0;
}

static bool ready_sources(const dotr_practice_world_t *owner, const dotr_practice_frame_sources_t *sources) {
    return owner && owner == installed && sources && sources->scene && sources->windows &&
           sources->cards && sources->card_scratch && sources->model_scratch && sources->effects &&
           sources->medium && sources->cards->medium == sources->medium &&
           sources->windows->medium == sources->medium && sources->cards->field.open;
}

int dotr_practice_world_arm(dotr_practice_world_t *owner, const dotr_practice_frame_sources_t *sources,
                            const dotr_practice_frame_buffers_t buffers[DOTR_PRACTICE_WORLD_BANKS],
                            const dotr_duel_card_skin_view_t backs[2]) {
    if(!ready_sources(owner, sources) || !buffers)
        return -EINVAL;
    if(owner->armed || owner->live || owner->pending || owner->sources.scene)
        return -EBUSY;

    /* Replayable TA spans belong to their own bank. The RTT packet scratch
     * may be shared across banks because prepare finishes before handoff. */
    for(unsigned i = 0; i < DOTR_PRACTICE_WORLD_BANKS; ++i) {
        for(unsigned j = 0; j < DOTR_WORLD_LIST_COUNT; ++j) {
            const dotr_practice_frame_buffer_t *range = &buffers[i].lists[j];
            const uintptr_t lo = (uintptr_t)range->packets;
            if(!lo || !range->capacity || range->capacity > UINTPTR_MAX - lo)
                return -EINVAL;
            for(unsigned k = 0; k < DOTR_PRACTICE_WORLD_BANKS; ++k) {
                if(k != i) {
                    const dotr_practice_frame_buffer_t compare[] = {
                        buffers[k].lists[0], buffers[k].lists[1], buffers[k].lists[2], buffers[k].lists[3],
                        buffers[k].lists[4], buffers[k].tint, buffers[k].preview_opaque, buffers[k].preview_cutout,
                        buffers[k].actor_coverage[0], buffers[k].actor_coverage[1],
                    };
                    for(unsigned n = 0; n < sizeof(compare) / sizeof(*compare); ++n) {
                        const uintptr_t other = (uintptr_t)compare[n].packets;
                        if(compare[n].capacity > UINTPTR_MAX - other ||
                           (lo < other + compare[n].capacity && other < lo + range->capacity))
                            return -EINVAL;
                    }
                }
            }
        }
    }

    owner->sources = *sources;
    memmove(owner->buffers, buffers, sizeof(owner->buffers));
    owner->backs = backs;
    owner->armed = true;
    return 0;
}

int dotr_practice_world_arm_shared(dotr_practice_world_t *owner,
                                   const dotr_practice_frame_sources_t *sources,
                                   const dotr_practice_frame_buffers_t *scratch) {
    if(!ready_sources(owner, sources) || !scratch)
        return -EINVAL;
    if(owner->armed || owner->live || owner->pending || owner->sources.scene)
        return -EBUSY;
    owner->sources = *sources;
    for(unsigned i = 0; i < DOTR_PRACTICE_WORLD_BANKS; ++i)
        owner->buffers[i] = *scratch;
    owner->copy_packets = owner->armed = true;
    return 0;
}
