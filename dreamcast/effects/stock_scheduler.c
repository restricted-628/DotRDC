#include "stock_scheduler.h"
#include "stock_effect_source.h"
#include "pilot_call.h"

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

static dotr_stock_effect_pool_t pool;
static struct instance {
    dotr_effect_owner_t owner;
    dotr_stock_effect_source_t source;
    dotr_effect_ticket_t ticket;
    void (*done)(int);
    void (*trim)(unsigned);
    unsigned card;
    int arg;
    unsigned owned : 1, closing : 1, notify : 1;
} instances[24];

const uintptr_t *dotr_effect_pilot_services(uint32_t card) {
    extern const uintptr_t dotr_services_c400[], dotr_services_c401[];
    switch (card) {
    case 400: return dotr_services_c400;
    case 401: return dotr_services_c401;
    default: return NULL;
    }
}

int dotr_pilot_has_member(unsigned group, unsigned card) {
    return group == 0 && dotr_effect_pilot_services(card) && dotr_overlay_afs_find(group, card);
}

int dotr_pilot_is_owned(unsigned slot) {
    return slot < 24 && instances[slot].owned;
}

int dotr_pilot_is_closing(unsigned slot) {
    return slot < 24 && instances[slot].closing;
}

int dotr_pilot_matches(unsigned slot, unsigned card) {
    if (!dotr_pilot_is_owned(slot) || dotr_pilot_is_closing(slot))
        return 0;
    const struct instance *i = &instances[slot];
    const dotr_stock_effect_slot_t *held = i->source.held_slot;
    const dotr_overlay_afs_member_t *row = dotr_overlay_afs_find(0, card);
    return i->card == card && i->source.card == card && row &&
           held && held->loans && held->admitted == row && i->source.view.entry &&
           i->ticket.image_generation == i->source.view.generation;
}

int dotr_pilot_begin(unsigned slot, unsigned card, void *work) {
    if (slot >= 24) return -EINVAL;
    if (!dotr_pilot_has_member(0, card)) return -ENOTSUP;
    struct instance *i = &instances[slot];
    if (i->owned) return -EBUSY;
    i->owned = 1;
    i->closing = 0;
    i->notify = 0;
    i->card = card;
    dotr_stock_effect_source_init(&i->source, &pool);
    int status = dotr_effect_owner_begin(&i->owner, &i->source.provider,
                                         card, work, &i->ticket);
    if (status) i->owned = 0;
    return status;
}

int dotr_pilot_invoke(unsigned slot, int32_t mode, int32_t *result) {
    if (!dotr_pilot_is_owned(slot) || dotr_pilot_is_closing(slot))
        return -ESTALE;
    return dotr_effect_owner_invoke(instances[slot].ticket, dotr_stock_effect_call,
                                    &mode, result);
}

static void finish(void *work, const dotr_effect_image_t *image, void *context) {
    (void)work;
    (void)image;
    struct instance *i = context;
    if (i->notify && i->done) i->done(i->arg);
    if (i->trim) i->trim(i->card);
}

int dotr_pilot_publish(unsigned slot, void (*done)(int),
                       int arg, void (*trim)(unsigned)) {
    if (!dotr_pilot_is_owned(slot) || dotr_pilot_is_closing(slot))
        return -ESTALE;
    struct instance *i = &instances[slot];
    i->done = done;
    i->arg = arg;
    i->trim = trim;
    return dotr_effect_owner_publish(i->ticket, finish, i);
}

int dotr_pilot_close(unsigned slot, int deliver_completion) {
    if (!dotr_pilot_is_owned(slot)) return 0;
    struct instance *i = &instances[slot];
    if (!i->closing) {
        i->closing = 1;
        i->notify = !!deliver_completion;
    }
    int status = dotr_effect_owner_close(i->ticket);
    if (!status) {
        i->closing = 0;
        i->owned = 0;
    }
    return status;
}

void dotr_pilot_service_closes(void) {
    for (unsigned slot = 0; slot < 24; ++slot)
        if (instances[slot].closing) dotr_pilot_close(slot, 0);
}

_Noreturn void dotr_pilot_fault(int group, int card, int status) {
    fprintf(stderr, "DotRDC stock overlay pilot: group %d card %d status %d\n",
            group, card, status);
    abort();
}
