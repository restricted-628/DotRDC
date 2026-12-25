#include "practice_actor_game.h"
#include "practice_actor_mesh.h"

#include <errno.h>
#include <stdlib.h>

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
    bool prepared;
} actor_admission_t;

static struct {
    actor_admission_t *active[DOTR_PRACTICE_ACTOR_COUNT], *retiring;
    actor_admission_t *hint[2];
    unsigned hinted;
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

/* The future owner stays at a stable address, even while a file ticket or
 * a decoder holds it. It is not in active/ready or visible to SzModel. */
static void drop_hint(unsigned side) {
    actor_admission_t *entry = board.hint[side];
    if(!entry) return;
    board.hint[side] = NULL;
    entry->next = board.retiring;
    board.retiring = entry;
}

void dotr_practice_actor_hint(unsigned side, int xax, int physical) {
    if(side > 1 || !dotr_practice_actor_game_palette() || (board.hinted & (1u << side)))
        return;
    board.hinted |= 1u << side;
    const int slot = 20 + 5 * side;
    actor_admission_t *entry = malloc(sizeof(*entry));
    if(!entry) return;
    *entry = (actor_admission_t){.assets.board = true, .xax = xax, .physical = physical,
                                .bit = 1u << dotr_practice_actor_index(slot)};
    if(dotr_practice_actor_slot_begin(&entry->assets, slot, 4, xax, physical,
                                      board.medium, board.verify) < 0) {
        free(entry);
        return;
    }
    board.hint[side] = entry;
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
        return board.failure = -ESTALE;
    const unsigned bit = 1u << i;
    if(board.active[i])
        return (board.ready & bit) ? DOTR_ACTOR_SLOT_WARM : 0;

    if(kind == 4 && (slot == 20 || slot == 25)) {
        const unsigned side = slot == 25;
        actor_admission_t *warm = board.hint[side];
        if(warm && warm->xax == xax && warm->physical == physical) {
            board.hint[side] = NULL;
            board.active[i] = warm;
            return 0; /* Publication still belongs to prepare_actor. */
        }
        drop_hint(side);
    }

    actor_admission_t *entry = malloc(sizeof(*entry));
    if(!entry)
        return board.failure = -ENOMEM;
    *entry = (actor_admission_t){.assets.board = !dotr_campaign_leader_active(), .bit = bit};
    const int result = dotr_practice_actor_slot_begin(&entry->assets, slot, kind, xax, physical,
                                                     board.medium, board.verify);
    if(result < 0) {
        free(entry);
        return board.failure = result == -ENOENT ? -ENODATA : result;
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
    if(!dotr_practice_actor_game_owns(slot))
        return -ENOENT;
    if(board.failure)
        return board.failure;
    return dotr_practice_actor_game_loading(slot) ? -EAGAIN :
           !board.closing && (board.ready & (1u << dotr_practice_actor_index(slot))) ? 0 : -EBUSY;
}

static int prepare_actor(unsigned i, uint32_t medium) {
    dotr_practice_actor_slot_t *actor = &board.active[i]->assets;
    const int prepared = board.active[i]->prepared ? 0 :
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
    const bool published = draw && dotr_szmodel_publish_practice_actor(dotr_practice_actor_slots[i],
                                      view->plan->xax, draw->asset->root, draw->asset->node_count,
                                      draw->source.center_offset, frame_counts);
    const int released = dotr_practice_actor_slot_release(actor, lease);
    return released < 0 ? released : published ? 0 : -EIO;
}

static int advance(uint32_t medium, unsigned first, unsigned end, bool required) {
    if(!board.medium || board.closing)
        return -ENOENT;
    if(board.failure)
        return board.failure;
    if(medium != board.medium)
        return board.failure = -ESTALE;

    /* A previous generation can still own a render lease. Block its
     * replacement, not unrelated slots already loading on this board. */
    unsigned blocked = 0;
    for(actor_admission_t *entry = board.retiring; entry; entry = entry->next)
        blocked |= entry->bit;
    /* Only one named request may be active. An unfinished read keeps its turn. */
    for(unsigned i = first; i < end; ++i) {
        const unsigned bit = 1u << i;
        if((board.ready | blocked) & bit)
            continue;
        if(!board.active[i]) {
            if(required)
                return -EAGAIN;
            continue;
        }
        const int result = prepare_actor(i, medium);
        if(result < 0)
            return result == -EAGAIN ? result : (board.failure = result);
        board.ready |= bit;
    }
    return blocked ? -EAGAIN : 0;
}

static int collect_retiring(void);

int dotr_practice_actor_game_poll(uint32_t medium) {
    if(dotr_campaign_leader_active()) {
        int rc = collect_retiring();
        return rc ? rc : advance(medium, 0, 1, true);
    }
    if(!board.palette && board.medium && !board.closing && !board.failure && medium == board.medium) {
        if(!board.active[0] || !board.active[1])
            return -EAGAIN;
        board.palette = dotr_practice_actor_select_palette(&board.active[0]->assets,
            &board.active[1]->assets, practice_profiles, sizeof(practice_profiles)/sizeof(*practice_profiles));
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
        free(entry);
    }
    return board.retiring ? -EAGAIN : 0;
}

int dotr_practice_actor_game_service(uint32_t medium) {
    const int result = collect_retiring();
    /* The new booking owns a small descriptor. Wait for old texture and
     * mesh loans before staging it so the replacement fits the same pool. */
    if(result < 0 && (result != -EAGAIN || dotr_campaign_leader_active()))
        return result;
    /* The rival is booked by the challenge window after map readiness.
     * It must not gate initial entry or be mistaken for a board unit. */
    if(dotr_campaign_leader_active())
        return advance(medium, 1, DOTR_PRACTICE_LEADER_COUNT, false);
    return advance(medium, DOTR_PRACTICE_LEADER_COUNT, DOTR_PRACTICE_ACTOR_COUNT, false);
}

/* Called after the frame's mandatory work and hand hints. Start at most
 * one cold member stream. Never turn speculative work into a draw wait. */
void dotr_practice_actor_warm(void) {
    if(board.retiring || board.closing || board.failure) return;
    if(!board.hint[0] && !board.hint[1]) return;
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i)
        if(board.active[i] && !(board.ready & (1u << i))) return;
    for(unsigned side = 0; side < 2; ++side) {
        actor_admission_t *entry = board.hint[side];
        if(!entry || entry->prepared) continue;
        int rc = dotr_practice_actor_slot_prepare_mesh(&entry->assets, board.medium,
                                                        &board.base, board.palette);
        if(!rc) entry->prepared = true;
        else if(rc != -EAGAIN) drop_hint(side);
        return;
    }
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
        if(!masks[i]) return board.failure = -ESTALE;
    }
    /* Avoid paying for the previous lineup's blends while the first
     * incoming member still needs its full decode allocation. */
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i)
        if(masks[i]) dotr_practice_actor_slot_trim(&board.active[i]->assets, masks[i]);
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i) {
        if(!masks[i]) continue;
        int rc = dotr_practice_actor_slot_motion(&board.active[i]->assets, medium, masks[i]);
        if(rc) return rc == -EAGAIN ? rc : (board.failure = rc);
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
    if(!dotr_practice_actor_game_owns(slot))
        return 0;

    const unsigned i = dotr_practice_actor_index(slot);
    const unsigned bit = 1u << i;
    if(board.ready & bit) {
        dotr_szmodel_retire_practice_actor(slot);
        board.ready &= ~bit;
    }
    actor_admission_t *entry = board.active[i];
    board.active[i] = NULL;

    /* SzDuel_AddUnit2 can book this slot immediately. Existing replay banks
     * still carry a stable pointer to the old assets and their own leases. */
    const int result = dotr_practice_actor_slot_close(&entry->assets);
    if(result == 0) {
        free(entry);
        return 0;
    }
    entry->next = board.retiring;
    board.retiring = entry;
    return result == -EAGAIN ? 0 : (board.failure = result);
}

int dotr_practice_actor_game_close(void) {
    board.closing = true;
    drop_hint(0);
    drop_hint(1);
    board.hinted = 0;
    for(unsigned i = 0; i < DOTR_PRACTICE_ACTOR_COUNT; ++i) {
        const int result = dotr_practice_actor_game_release(dotr_practice_actor_slots[i]);
        if(result < 0)
            return result;
    }
    const int drained = collect_retiring();
    if(drained < 0)
        return drained;
    board.medium = 0;
    board.palette = NULL;
    board.verify = NULL;
    board.failure = 0;
    board.closing = false;
    return 0;
}
