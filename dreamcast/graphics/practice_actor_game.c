#include "practice_actor_game.h"
#include "practice_actor_mesh.h"

#include <errno.h>

enum { FIRST_ACTOR = 30, ACTOR_COUNT = 2 };
static const unsigned selected_xax[ACTOR_COUNT] = {34, 0};
static const unsigned selected_physical[ACTOR_COUNT] = {60, 0};
static struct {
    dotr_practice_actor_slot_t actor[ACTOR_COUNT];
    pvr_poly_cxt_t base;
    dotr_model_verify_t verify;
    uint32_t medium;
    unsigned claimed, ready;
    int failure;
    bool closing;
} board;

static bool valid_slot(int slot) {
    return slot >= FIRST_ACTOR && slot < FIRST_ACTOR + ACTOR_COUNT;
}

int dotr_practice_actor_game_begin(uint32_t medium, dotr_model_verify_t verify, const pvr_poly_cxt_t *base) {
    if(!medium || !verify || !base)
        return -EINVAL;
    if(board.medium)
        return -EBUSY;
    board.medium = medium;
    board.verify = verify;
    board.base = *base;
    return 0;
}

int dotr_practice_actor_game_claim(int slot, int kind, int xax, int physical) {
    if(!board.medium || !valid_slot(slot) || kind != 5)
        return -ENOENT;
    const unsigned i = slot - FIRST_ACTOR;
    if(xax != (int)selected_xax[i] || physical != (int)selected_physical[i])
        return -ENOENT;
    if(board.failure)
        return board.failure;
    if(board.closing)
        return -EBUSY;
    const unsigned bit = 1u << i;
    if(board.claimed & bit)
        return (board.ready & bit) ? DOTR_ACTOR_SLOT_WARM : 0;

    board.claimed |= bit;
    const int result = dotr_practice_actor_slot_begin(&board.actor[i], slot, kind, xax, physical,
                                                        board.medium, board.verify);
    if(result < 0)
        return board.failure = result == -ENOENT ? -ENODATA : result;
    return 0;
}

bool dotr_practice_actor_game_owns(int slot) {
    return valid_slot(slot) && (board.claimed & (1u << (slot - FIRST_ACTOR)));
}

bool dotr_practice_actor_game_loading(int slot) {
    return !board.closing && !board.failure && dotr_practice_actor_game_owns(slot) &&
           !(board.ready & (1u << (slot - FIRST_ACTOR)));
}

int dotr_practice_actor_game_status(int slot) {
    if(!dotr_practice_actor_game_owns(slot))
        return -ENOENT;
    if(board.failure)
        return board.failure;
    return dotr_practice_actor_game_loading(slot) ? -EAGAIN :
           !board.closing && (board.ready & (1u << (slot - FIRST_ACTOR))) ? 0 : -EBUSY;
}

static int prepare_actor(unsigned i, uint32_t medium) {
    dotr_practice_actor_slot_t *actor = &board.actor[i];
    const int prepared = dotr_practice_actor_slot_prepare_mesh(actor, medium, &board.base);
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
    const bool published = draw && dotr_szmodel_publish_practice_actor(FIRST_ACTOR + i,
                                      view->plan->xax, draw->asset->root, frame_counts);
    const int released = dotr_practice_actor_slot_release(actor, lease);
    return released < 0 ? released : published ? 0 : -EIO;
}

int dotr_practice_actor_game_poll(uint32_t medium) {
    if(!board.medium || board.closing)
        return -ENOENT;
    if(board.failure)
        return board.failure;
    if(medium != board.medium)
        return board.failure = -ESTALE;

    /* Service selected slots in source order on the single named queue. */
    for(unsigned i = 0; i < ACTOR_COUNT; ++i) {
        const unsigned bit = 1u << i;
        if(board.ready & bit)
            continue;
        if(!(board.claimed & bit))
            return -EAGAIN;
        const int result = prepare_actor(i, medium);
        if(result < 0)
            return result == -EAGAIN ? result : (board.failure = result);
        board.ready |= bit;
    }
    return 0;
}

dotr_practice_actor_slot_t *dotr_practice_actor_game_draw_slot(int slot) {
    if(!valid_slot(slot) || board.closing || board.failure)
        return NULL;
    const unsigned i = slot - FIRST_ACTOR;
    return (board.ready & (1u << i)) ? &board.actor[i] : NULL;
}

int dotr_practice_actor_game_release(int slot) {
    if(!dotr_practice_actor_game_owns(slot))
        return 0;

    const unsigned i = slot - FIRST_ACTOR;
    const unsigned bit = 1u << i;
    if(board.ready & bit) {
        dotr_szmodel_retire_practice_actor(slot);
        board.ready &= ~bit;
    }
    const int result = dotr_practice_actor_slot_close(&board.actor[i]);
    if(result == 0)
        board.claimed &= ~bit;
    else if(result != -EAGAIN)
        board.failure = result;
    return result;
}

int dotr_practice_actor_game_close(void) {
    board.closing = true;
    for(unsigned i = 0; i < ACTOR_COUNT; ++i) {
        const int result = dotr_practice_actor_game_release(FIRST_ACTOR + i);
        if(result < 0)
            return result;
    }
    board.medium = 0;
    board.verify = NULL;
    board.failure = 0;
    board.closing = false;
    return 0;
}
