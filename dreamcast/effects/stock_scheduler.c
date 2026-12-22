#include "stock_scheduler.h"
#ifdef DOTR_DCO_SHARED_WINDOW
#include "shared_effect_window.h"
#include "dreamcast/effect_dco_call.h"
#include <string.h>
#else
#include "stock_effect_source.h"
#include "pilot_call.h"
#endif

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef DOTR_DCO_SHARED_WINDOW
static dotr_stock_effect_pool_t pool;
#endif
static struct instance {
    dotr_effect_owner_t owner;
#ifndef DOTR_DCO_SHARED_WINDOW
    dotr_stock_effect_source_t source;
#endif
    dotr_effect_ticket_t ticket;
    void (*done)(int);
    void (*trim)(unsigned, unsigned);
    unsigned group, card;
    int arg;
    unsigned owned : 1, closing : 1, notify : 1, allocated : 1;
} instances[24];

#ifndef DOTR_DCO_SHARED_WINDOW
const uintptr_t *dotr_effect_pilot_services(uint32_t card) {
    extern const uintptr_t dotr_services_c400[], dotr_services_c401[];
    switch (card) {
    case 400: return dotr_services_c400;
    case 401: return dotr_services_c401;
    default: return NULL;
    }
}
#endif

int dotr_pilot_has_member(unsigned group, unsigned card) {
#ifdef DOTR_DCO_SHARED_WINDOW
    return dotr_shared_effect_has(group, card);
#else
    return group == 0 && dotr_effect_pilot_services(card) && dotr_overlay_afs_find(group, card);
#endif
}

int dotr_pilot_is_owned(unsigned slot) {
    return slot < 24 && instances[slot].owned;
}

int dotr_pilot_is_closing(unsigned slot) {
    return slot < 24 && instances[slot].closing;
}

#ifdef DOTR_DCO_SHARED_WINDOW
int dotr_shared_matches(unsigned slot, unsigned group, unsigned card) {
    if (!dotr_pilot_is_owned(slot) || dotr_pilot_is_closing(slot))
        return 0;
    const struct instance *i = &instances[slot];
    return i->group == group && i->card == card &&
           dotr_shared_effect_matches(&i->owner.image, group, card);
}
#endif

int dotr_pilot_matches(unsigned slot, unsigned card) {
#ifdef DOTR_DCO_SHARED_WINDOW
    return dotr_shared_matches(slot, 0, card);
#else
    if (!dotr_pilot_is_owned(slot) || dotr_pilot_is_closing(slot))
        return 0;
    const struct instance *i = &instances[slot];
    const dotr_stock_effect_slot_t *held = i->source.held_slot;
    const dotr_overlay_afs_member_t *row = dotr_overlay_afs_find(0, card);
    return i->card == card && i->source.card == card && row &&
           held && held->loans && held->admitted == row && i->source.view.entry &&
           i->ticket.image_generation == i->source.view.generation;
#endif
}

#ifdef DOTR_DCO_SHARED_WINDOW
int dotr_shared_begin(unsigned slot, unsigned group, unsigned card, void *work) {
#else
int dotr_pilot_begin(unsigned slot, unsigned card, void *work) {
    const unsigned group = 0;
#endif
    if (slot >= 24) return -EINVAL;
    if (!dotr_pilot_has_member(group, card)) return -ENOTSUP;
    struct instance *i = &instances[slot];
    if (i->owned) return -EBUSY;
#ifdef DOTR_DCO_SHARED_WINDOW
    i->allocated = !work;
    if (!work) {
        if (slot < DOTR_FIXED_EFFECT_SLOTS || group == 1) return -EINVAL;
        work = aligned_alloc(32, DOTR_EFFECT_DCO_WORK_BYTES);
        if (!work) return -ENOMEM;
        memset(work, 0, DOTR_EFFECT_DCO_WORK_BYTES);
    }
#endif
    i->owned = 1;
    i->closing = 0;
    i->notify = 0;
    i->group = group;
    i->card = card;
#ifdef DOTR_DCO_SHARED_WINDOW
    int status = dotr_effect_owner_begin(&i->owner, &dotr_shared_effect_provider,
                                         (group << 16) | card, work, &i->ticket);
#else
    dotr_stock_effect_source_init(&i->source, &pool);
    int status = dotr_effect_owner_begin(&i->owner, &i->source.provider,
                                         card, work, &i->ticket);
#endif
    if (status) {
        if (i->allocated) free(work);
        i->owned = 0;
    }
    return status;
}

int dotr_pilot_invoke(unsigned slot, int32_t mode, int32_t *result) {
    if (!dotr_pilot_is_owned(slot) || dotr_pilot_is_closing(slot))
        return -ESTALE;
#ifdef DOTR_DCO_SHARED_WINDOW
    return dotr_effect_owner_invoke(instances[slot].ticket, dotr_shared_effect_call,
                                    &mode, result);
#else
    return dotr_effect_owner_invoke(instances[slot].ticket, dotr_stock_effect_call,
                                    &mode, result);
#endif
}

static void finish(void *work, const dotr_effect_image_t *image, void *context) {
    (void)work;
    (void)image;
    struct instance *i = context;
    if (i->notify && i->done) i->done(i->arg);
    if (i->trim) i->trim(i->group, i->card);
}

int dotr_pilot_publish(unsigned slot, void (*done)(int),
                       int arg, void (*trim)(unsigned, unsigned)) {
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
    /* Completion can reenter and release can defer. Successful close
     * clears owner.work, so retain its value until that final return. */
    void *allocation = i->allocated ? i->owner.work : NULL;
    int status = dotr_effect_owner_close(i->ticket);
    if (!status) {
        if (allocation) free(allocation);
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
