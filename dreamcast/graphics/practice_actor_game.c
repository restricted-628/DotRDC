#include "practice_actor_game.h"
#include "practice_actor_mesh.h"

#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <malloc.h>
#include <dc/pvr.h>

#include "practice_palette.inc"

/* No board HUD or shared PAL8 banks on the map. Use the original direct
 * surfaces and retain the common, authenticated animation pairs. */
static const dotr_practice_palette_t campaign_surfaces = {
    .pack_bytes = PRACTICE_PACK_BYTES,
    .pairs = actor_pairs,
    .pair_count = sizeof(actor_pairs) / sizeof(*actor_pairs),
};

const int dotr_practice_actor_slots[DOTR_PRACTICE_ACTOR_COUNT] = {
    30, 31, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, DOTR_SUMMON_SLOT,
};
typedef struct actor_admission {
    dotr_practice_actor_slot_t assets;
    struct actor_admission *next;
    unsigned bit;
    int xax, physical;
    bool started, logged;
} actor_admission_t;

static struct {
    actor_admission_t *active[DOTR_PRACTICE_ACTOR_COUNT], *retiring;
    unsigned omitted;
    actor_admission_t *loading;
    pvr_poly_cxt_t base;
    dotr_model_verify_t verify;
    const dotr_practice_palette_t *palette;
    int physical[DOTR_PRACTICE_LEADER_COUNT], leader_xax[DOTR_PRACTICE_LEADER_COUNT];
    uint32_t medium;
    unsigned ready;
    int failure;
    bool closing;
} board;

int dotr_practice_actor_game_begin(uint32_t medium, dotr_model_verify_t verify, const pvr_poly_cxt_t *base) {
    if(!medium || !base)
        return -EINVAL;
    if(board.medium)
        return -EBUSY;
    board.medium = medium;
    board.verify = verify;
    board.base = *base;
    return 0;
}

int dotr_campaign_leader_begin(uint32_t medium, dotr_model_verify_t verify, const pvr_poly_cxt_t *base) {
    int rc = dotr_practice_actor_game_begin(medium, verify, base);
    if(!rc)
        board.palette = &campaign_surfaces;
    return rc;
}

bool dotr_campaign_leader_active(void) {
    return board.palette == &campaign_surfaces;
}

/* Record the state at the transition. Console I/O is deferred until flip. */
static struct actor_event {
    const char *name;
    int slot, card, error;
    unsigned ready, heap, free_vram;
} events[4 * DOTR_PRACTICE_ACTOR_COUNT];
static unsigned event_count;

static void note(const char *name, int slot, int card, int error) {
    if (event_count == sizeof(events)/sizeof(*events)) return;
    unsigned count = 0;
    for(unsigned bits = board.ready; bits; bits &= bits-1) ++count;
    events[event_count++] = (struct actor_event) {
        name, slot, card, error, count, (unsigned)mallinfo().uordblks, (unsigned)pvr_mem_available()
    };
}

void dotr_practice_actor_report(void) {
    for(unsigned i = 0; i < event_count; ++i) {
        const struct actor_event *e = events+i;
        printf("DotR actor %s slot=%d card=%d rc=%d ready=%u heap_used=%u vram_free=%u\n",
               e->name, e->slot, e->card, e->error, e->ready, e->heap, e->free_vram);
    }
    event_count = 0;
}

void dotr_practice_actor_draw_error(unsigned slot, int error) {
    const unsigned i = dotr_practice_actor_index(slot);
    if(i >= DOTR_PRACTICE_ACTOR_COUNT) return;
    actor_admission_t *entry = board.active[i];
    if(entry && !entry->logged) {
        note("draw-skip", slot, entry->physical, error);
        entry->logged = true;
    }
}

void dotr_practice_actor_effect_missing(int slot, int card) {
    note("no-effect", slot, card, -ENOENT);
}

bool dotr_practice_actor_omitted(int slot) {
    unsigned i = dotr_practice_actor_index(slot);
    return i < DOTR_PRACTICE_ACTOR_COUNT && (board.omitted & (1u << i));
}

int dotr_practice_actor_omit(int slot, int physical, int error) {
    const unsigned i = dotr_practice_actor_index(slot);
    if(i >= DOTR_PRACTICE_ACTOR_COUNT || !board.medium || board.closing)
        return error;
    if(dotr_practice_actor_omitted(slot))
        return 0;
    /* The map has a separate entry contract, not a board card fallback. */
    if(dotr_campaign_leader_active())
        return board.failure = error;
    const int rc = dotr_practice_actor_game_release(slot);
    if(rc < 0) return rc;
    board.omitted |= 1u << i;
    note("omitted", slot, physical, error);
    return 0;
}

int dotr_practice_actor_game_claim(int slot, int kind, int xax, int physical) {
    const unsigned i = dotr_practice_actor_index(slot);
    if(!board.medium || i == DOTR_PRACTICE_ACTOR_COUNT)
        return -ENOENT;
    if(slot == DOTR_SUMMON_SLOT) {
        if(kind != 6 || xax != DOTR_SUMMON_XAX || physical != DOTR_SUMMON_PHYSICAL)
            return -ENOENT;
    } else if(kind != (i < DOTR_PRACTICE_LEADER_COUNT ? 5 : 4))
        return -ENOENT;
    if(dotr_campaign_leader_active() && i >= DOTR_PRACTICE_LEADER_COUNT)
        return -ENOENT;
    if(board.failure)
        return board.failure;
    if(board.closing)
        return -EBUSY;
    if(i < DOTR_PRACTICE_LEADER_COUNT && (board.active[i] || (board.palette && !dotr_campaign_leader_active())) &&
       (board.physical[i] != physical || board.leader_xax[i] != xax))
        return -ESTALE;
    const unsigned bit = 1u << i;
    if(board.active[i])
        return (board.ready & bit) ? DOTR_ACTOR_SLOT_WARM : 0;

    if(board.omitted & bit)
        return -ENODATA;
    actor_admission_t *entry = malloc(sizeof(*entry));
    if(!entry) {
        dotr_practice_actor_cache_clear();
        entry = malloc(sizeof(*entry));
        if(!entry) return -ENOMEM;
    }
    *entry = (actor_admission_t){.assets.board = !dotr_campaign_leader_active(), .bit = bit, .xax = xax, .physical = physical};
    const int result = dotr_practice_actor_slot_begin(&entry->assets, slot, kind, xax, physical,
                                                     board.medium, board.verify);
    if(result < 0) {
        free(entry);
        return result == -ENOENT ? -ENODATA : result;
    }
    board.active[i] = entry;
    if(i < DOTR_PRACTICE_LEADER_COUNT) {
        board.physical[i] = physical;
        board.leader_xax[i] = xax;
    }
    return 0;
}

bool dotr_practice_actor_game_owns(int slot) {
    const unsigned i = dotr_practice_actor_index(slot);
    return i < DOTR_PRACTICE_ACTOR_COUNT && board.active[i];
}

bool dotr_practice_actor_game_loading(int slot) {
    return !board.closing && !board.failure && dotr_practice_actor_game_owns(slot) &&
           !(board.ready & (1u << dotr_practice_actor_index(slot)));
}

int dotr_practice_actor_game_status(int slot) {
    if(dotr_practice_actor_omitted(slot))
        return -ENODATA;
    if(!dotr_practice_actor_game_owns(slot))
        return -ENOENT;
    if(board.failure)
        return board.failure;
    return dotr_practice_actor_game_loading(slot) ? -EAGAIN :
           !board.closing && (board.ready & (1u << dotr_practice_actor_index(slot))) ? 0 : -EBUSY;
}

static int prepare_actor(unsigned i, uint32_t medium) {
    dotr_practice_actor_slot_t *actor = &board.active[i]->assets;
    const int prepared =
        dotr_practice_actor_slot_prepare_mesh(actor, medium, &board.base, board.palette);
    if(prepared < 0)
        return prepared;
    const dotr_practice_actor_view_t *view;
    uint32_t lease;
    const int acquired = dotr_practice_actor_slot_acquire(actor, medium, &view, &lease);
    if(acquired < 0)
        return acquired;
    const dotr_practice_model_draw_t *draw = dotr_practice_actor_mesh_draw(dotr_practice_actor_slot_mesh(actor, lease));
    uint32_t frame_counts[DOTR_ACTOR_MOTIONS];
    for(unsigned clip = 0; clip < DOTR_ACTOR_MOTIONS; ++clip)
        frame_counts[clip] = view->motion[clip].frames;
    const int published = draw ? dotr_szmodel_publish_practice_actor(dotr_practice_actor_slots[i],
                                      view->plan->xax, draw->asset->root, draw->asset->node_count,
                                      draw->source.center_offset, frame_counts) : -ENODATA;
    const int released = dotr_practice_actor_slot_release(actor, lease);
    return released < 0 ? released : published;
}

static int advance(uint32_t medium, unsigned first, unsigned end, bool required) {
    if(!board.medium || board.closing)
        return -ENOENT;
    if(board.failure)
        return board.failure;
    if(medium != board.medium)
        return board.failure = -ESTALE;

    /* No incoming allocation while a replay bank still pins the old lineup.
     * An in-flight request keeps its turn even if the unit's priority changes. */
    if(board.retiring) return -EAGAIN;
    for(;;) {
        unsigned i = end;
        int best = 4;
        for(unsigned j = first; j < end; ++j) {
            if((board.ready | board.omitted) & (1u << j)) continue;
            if(!board.active[j]) {
                if(required) return -EAGAIN;
                continue;
            }
            if(board.active[j] == board.loading) { i = j; break; }
            const int rank = j < DOTR_PRACTICE_LEADER_COUNT ? 0 :
                             dotr_szmodel_actor_priority(dotr_practice_actor_slots[j]);
            if(rank < best) { best = rank; i = j; }
        }
        if(i == end) return 0;
        actor_admission_t *entry = board.active[i];
        const int slot = dotr_practice_actor_slots[i];
        if(!entry->started) {
            board.loading = entry;
            entry->started = true;
            note("loading", slot, entry->physical, 0);
        }
        const int rc = prepare_actor(i, medium);
        if(rc == -EAGAIN) return rc;
        board.loading = NULL;
        if(rc < 0) {
            const int retired = dotr_practice_actor_omit(slot, entry->physical, rc);
            if(retired < 0) return retired;
            if(board.retiring) return -EAGAIN;
            continue;
        }
        board.ready |= 1u << i;
        note("ready", slot, entry->physical, 0);
    }
}

static int collect_retiring(void);

int dotr_practice_actor_game_poll(uint32_t medium) {
    int rc = collect_retiring();
    if(rc) return rc;
    if(dotr_campaign_leader_active())
        return advance(medium, 0, 1, true);
    if(!board.palette && board.medium && !board.closing && !board.failure && medium == board.medium) {
        for(unsigned i = 0; i < DOTR_PRACTICE_LEADER_COUNT; ++i)
            if(!board.active[i] && !(board.omitted & (1u << i))) return -EAGAIN;
        board.palette = dotr_practice_actor_select_palette(
            board.active[0] ? &board.active[0]->assets : NULL,
            board.active[1] ? &board.active[1]->assets : NULL,
            practice_profiles, sizeof(practice_profiles)/sizeof(*practice_profiles));
        if(!board.palette)
            return board.failure = -ENODATA;
    }
    return advance(medium, 0, DOTR_PRACTICE_LEADER_COUNT, true);
}

const dotr_practice_palette_t *dotr_practice_actor_game_palette(void) {
    return board.closing || board.failure || dotr_campaign_leader_active() ? NULL : board.palette;
}

static int collect_retiring(void) {
    for(actor_admission_t **pending = &board.retiring; *pending;) {
        actor_admission_t *entry = *pending;
        const int result = dotr_practice_actor_slot_close(&entry->assets);
        if(result == -EAGAIN) {
            pending = &entry->next;
            continue;
        }
        if(result < 0)
            return board.failure = result;
        *pending = entry->next;
        note("retired", dotr_practice_actor_slots[__builtin_ctz(entry->bit)], entry->physical, 0);
        free(entry);
    }
    return board.retiring ? -EAGAIN : 0;
}

bool dotr_practice_actor_game_busy(void) {
    return board.loading || board.retiring;
}

int dotr_practice_actor_game_service(uint32_t medium) {
    const int result = collect_retiring();
    if(result < 0) return result;
    /* The rival is booked by the challenge window after map readiness.
     * It must not gate initial entry or be mistaken for a board unit. */
    if(dotr_campaign_leader_active())
        return advance(medium, 1, DOTR_PRACTICE_LEADER_COUNT, false);
    return advance(medium, DOTR_PRACTICE_LEADER_COUNT, DOTR_PRACTICE_ACTOR_COUNT, false);
}

int dotr_practice_actor_game_motion(uint32_t medium, bool trails) {
    if(board.failure) return board.failure;
    if(board.closing || !medium || board.medium != medium || dotr_campaign_leader_active())
        return -ESTALE;
    unsigned masks[DOTR_PRACTICE_ACTOR_COUNT] = {0};
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i) {
        if(!(board.ready & (1u << i))) continue;
        masks[i] = dotr_szmodel_actor_clips(dotr_practice_actor_slots[i], trails);
        if(masks[i] == DOTR_ACTOR_SKIP_SAMPLE) {
            masks[i] = 0;
            continue;
        }
        if(!masks[i]) {
            int rc = dotr_practice_actor_omit(dotr_practice_actor_slots[i], board.active[i]->physical, -ESTALE);
            if(rc < 0) return rc;
        }
    }
    /* Avoid paying for the previous lineup's blends while the first
     * incoming member still needs its full decode allocation. */
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i)
        if(masks[i]) dotr_practice_actor_slot_trim(&board.active[i]->assets, masks[i]);
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i) {
        if(!masks[i]) continue;
        int rc = dotr_practice_actor_slot_motion(&board.active[i]->assets, medium, masks[i]);
        if(rc == -EAGAIN) return rc;
        if(rc < 0) {
            rc = dotr_practice_actor_omit(dotr_practice_actor_slots[i], board.active[i]->physical, rc);
            if(rc < 0) return rc;
        }
    }
    return 0;
}

dotr_practice_actor_slot_t *dotr_practice_actor_game_draw_slot(int slot) {
    const unsigned i = dotr_practice_actor_index(slot);
    if(i == DOTR_PRACTICE_ACTOR_COUNT || board.closing || board.failure)
        return NULL;
    return (board.ready & (1u << i)) ? &board.active[i]->assets : NULL;
}

int dotr_practice_actor_game_release(int slot) {
    const unsigned i = dotr_practice_actor_index(slot);
    if(i >= DOTR_PRACTICE_ACTOR_COUNT) return 0;
    const unsigned bit = 1u << i;
    board.omitted &= ~bit;
    if(!board.active[i]) return 0;
    if(board.ready & bit) {
        dotr_szmodel_retire_practice_actor(slot);
        board.ready &= ~bit;
    }
    actor_admission_t *entry = board.active[i];
    board.active[i] = NULL;
    if(board.loading == entry) board.loading = NULL;

    /* SzDuel_AddUnit2 can book this slot immediately. Existing replay banks
     * still carry a stable pointer to the old assets and their own leases. */
    const int result = dotr_practice_actor_slot_close(&entry->assets);
    if(result == 0) {
        note("retired", slot, entry->physical, 0);
        free(entry);
        return 0;
    }
    entry->next = board.retiring;
    board.retiring = entry;
    return result == -EAGAIN ? 0 : (board.failure = result);
}

int dotr_practice_actor_game_close(void) {
    board.closing = true;
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i) {
        const int result = dotr_practice_actor_game_release(dotr_practice_actor_slots[i]);
        if(result < 0)
            return result;
    }
    const int drained = collect_retiring();
    if(drained < 0)
        return drained;
    dotr_practice_actor_cache_clear();
    board.medium = 0;
    board.palette = NULL;
    board.verify = NULL;
    board.failure = 0;
    board.closing = false;
    return 0;
}
