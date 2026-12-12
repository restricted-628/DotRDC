#include "practice_afterimage.h"
#include "dreamcast/afterimage_draw.h"
#include "dreamcast/native_scene.h"
#include <errno.h>

/* The fixed member runs synchronously between the manager's before/after calls. */
static dotr_practice_afterimage_t *active;

int dotr_practice_afterimage_begin(dotr_practice_afterimage_t *scope, dotr_duel_effect_cards_t *cards,
                                   size_t offset) {
    if(!scope || !cards || (offset & 31u) || offset != (uint32_t)offset)
        return -EINVAL;
    if(active || cards->count || cards->fragments)
        return -EBUSY;
    *scope = (dotr_practice_afterimage_t){ .cards = cards };
    cards->offset = offset;
    active = scope;
    return 0;
}

void dotr_practice_afterimage_bind(const void *source, const void *pose) {
    if(!active || active->error)
        return;
    active->error = dotr_duel_capture_card_material(source, pose, &active->material);
    active->bound = !active->error;
}

void dotr_practice_afterimage_card(const void *pose, unsigned depth) {
    if(!active || active->error)
        return;
    dotr_duel_effect_cards_t *cards = active->cards;
    if(!active->bound || cards->count >= DOTR_EFFECT_CARD_COUNT || (depth != 0xfffffe && depth != 0xffffff)) {
        active->error = -ERANGE;
        return;
    }
    dotr_duel_card_draw_t *draw = &cards->cards[cards->count];
    int status = dotr_duel_capture_bound_card_draw(&active->material, pose, draw);
    if(status < 0)
        active->error = status;
    if(status <= 0)
        return;
    draw->mode = DOTR_CARD_EFFECT_DRAW;
    for(unsigned i = 0; i < draw->count; ++i)
        draw->corners[i].reciprocal_w = depth * 0x1p-24f;
    ++cards->count;
}

static int in_session(void) {
    if(!active)
        dotr_native_unsupported("card draw outside effect capture");
    if(!active->session && !active->error)
        active->error = -EINVAL;
    return !active->error;
}

void dotr_overlay_card_start(void) {
    if(!active)
        dotr_native_unsupported("card session outside effect capture");
    if(active->session && !active->error)
        active->error = -EBUSY;
    if(active->error)
        return;
    active->session = true;
    active->bound = false;
    dotr_duel_effect_card_session();
}

void dotr_overlay_card_setup(const void *source, const void *pose) {
    if(in_session())
        dotr_practice_afterimage_bind(source, pose);
}

void dotr_overlay_card_draw(const void *pose, unsigned depth) {
    if(in_session())
        dotr_practice_afterimage_card(pose, depth);
}

void dotr_overlay_card_finish(void) {
    if(in_session()) {
        active->session = false;
        active->bound = false;
    }
}

int dotr_practice_afterimage_finish(dotr_practice_afterimage_t *scope, int status) {
    if(!scope || scope != active)
        return -ESTALE;
    if(!status)
        status = scope->error;
    if(!status && scope->session)
        status = -EINVAL;
    if(status)
        scope->cards->count = 0;
    scope->cards = NULL;
    active = NULL;
    return status;
}
