#include "practice_world.h"
#include "practice_actor_game.h"

#include <errno.h>
#include <string.h>

static dotr_practice_world_t *installed;

static bool accepts(int mode) {
    return installed->armed && mode == 1;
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
        status = dotr_practice_world_frame_begin(frame, &owner->sources, &owner->buffers[bank]);
        if(frame->generation)
            owner->pending = frame;
        if(status < 0)
            return status;
    }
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
    owner->live |= 1u << bank;
    owner->pending = NULL;
    *out = frame;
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
    const int status = dotr_practice_world_frame_retire(&owner->frames[bank], false);
    if(status < 0)
        owner->failure = status == -EAGAIN ? -EBUSY : status;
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
    }
    owner->pending = NULL;
    int status;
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
    return 0;
}

int dotr_practice_world_install(dotr_practice_world_t *owner) {
    static const dotr_native_world_renderer_t renderer = {
        .accepts = accepts, .prepare = prepare, .capture = capture, .submit = submit, .release = release,
        .tile_major = true, .close = close_world,
    };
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

int dotr_practice_world_arm(dotr_practice_world_t *owner, const dotr_practice_frame_sources_t *sources,
                            const dotr_practice_frame_buffers_t buffers[DOTR_PRACTICE_WORLD_BANKS],
                            const dotr_duel_card_skin_view_t backs[2]) {
    if(!owner || owner != installed || !sources || !buffers || !sources->scene || !sources->windows ||
       !sources->cards || !sources->card_scratch || !sources->model_scratch || !sources->effects ||
       !sources->medium || sources->cards->medium != sources->medium ||
       sources->windows->medium != sources->medium || !sources->cards->field.open)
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
