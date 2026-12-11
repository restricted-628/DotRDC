/* Copyright (C) 2026 Joseph Black */
#include "media_executor.h"

#include <arch/irq.h>
#include <errno.h>
#include <kos/fiber_service.h>
#include <stdlib.h>
#include <stdio.h>

enum phase { IDLE, BOUND, QUEUED, RUNNING, COMPLETE, RETIRE };

struct slot {
    fiber_service_t *fiber;
    dotr_media_slice_t slice;
    void *context;
    uint32_t generation;
    enum phase phase;
    int result;
};

struct dotr_media_executor {
    kthread_t *owner;
    fiber_service_executor_t *executor;
    struct slot slots[DOTR_MEDIA_SERVICES];
    bool closing;
};

static int fail(int error) {
    errno = error;
    return -1;
}

static bool owner(const struct dotr_media_executor *media) {
    if(!media) {
        errno = EINVAL;
        return false;
    }
    if(irq_inside_int() || thd_get_current() != media->owner) {
        errno = EPERM;
        return false;
    }
    return true;
}

static struct slot *get_slot(struct dotr_media_executor *media, enum dotr_media_service service) {
    if(!owner(media))
        return NULL;
    if((unsigned)service >= DOTR_MEDIA_SERVICES || media->closing) {
        errno = media->closing ? EBUSY : EINVAL;
        return NULL;
    }
    if(!media->slots[service].fiber) {
        errno = ENODEV;
        return NULL;
    }
    return &media->slots[service];
}

/* Only the worker publishes IDLE for a live generation. After the slice
 * returns, no code may access its context again unless the game rebinds it. */
static void retire(struct slot *slot) {
    slot->slice = NULL;
    slot->context = NULL;
    slot->result = 0;
    slot->phase = IDLE;
}

static void work(fiber_service_t *self, void *data) {
    struct slot *slot = data;
    while(!fiber_service_stop_requested(self)) {
        int irq = irq_disable();
        if(slot->phase == RETIRE)
            retire(slot);
        if(slot->phase != QUEUED) {
            irq_restore(irq);
            if(fiber_service_wait(self, 0) < 0)
                break;
            continue;
        }
        uint32_t generation = slot->generation;
        slot->phase = RUNNING;
        irq_restore(irq);

        /* Slice and context are immutable until this call returns and the
         * worker releases the generation. A cancel changes only the phase. */
        int result = slot->slice(self,slot->context);

        irq = irq_disable();
        if(slot->generation == generation) {
            if(slot->phase == RETIRE) {
                retire(slot);
            } else if(slot->phase == RUNNING) {
                slot->result = result;
                slot->phase = COMPLETE;
            }
        }
        irq_restore(irq);
        if(fiber_service_yield(self) < 0)
            break;
    }
}

struct dotr_media_executor *dotr_media_executor_create(
    const struct dotr_media_stack stacks[DOTR_MEDIA_SERVICES]) {
    if(!stacks || irq_inside_int()) {
        errno = EINVAL;
        return NULL;
    }
    struct dotr_media_executor *media = calloc(1, sizeof(*media));
    if(!media)
        return NULL;
    media->owner = thd_get_current();
    media->executor = fiber_service_executor_create();
    if(!media->executor)
        goto fail_create;
    for(unsigned i = 0; i < DOTR_MEDIA_SERVICES; ++i) {
        struct slot *slot = &media->slots[i];
        if(!stacks[i].memory && !stacks[i].bytes)
            continue;
        slot->fiber = fiber_service_add(media->executor, stacks[i].memory, stacks[i].bytes, work, slot);
        if(!slot->fiber)
            goto fail_create;
    }
    if(fiber_service_executor_start(media->executor, NULL) == 0)
        return media;

fail_create:;
    int error = errno;
    if(media->executor)
        fiber_service_executor_destroy(media->executor);
    free(media);
    errno = error;
    return NULL;
}

int dotr_media_executor_destroy(struct dotr_media_executor *media) {
    if(!owner(media))
        return -1;
    int irq = irq_disable();
    bool available = media->slots[DOTR_MEDIA_SFD].phase == IDLE &&
                     media->slots[DOTR_MEDIA_ADX].phase == IDLE;
    if(available)
        media->closing = true;
    irq_restore(irq);
    if(!available)
        return fail(EBUSY);
    if(fiber_service_executor_destroy(media->executor) < 0)
        return -1;
    free(media);
    return 0;
}

int dotr_media_bind(struct dotr_media_executor *media, enum dotr_media_service service,
                   dotr_media_slice_t slice, void *context, uint32_t *generation) {
    struct slot *slot = get_slot(media, service);
    if(!slot)
        return -1;
    if(!slice || !generation)
        return fail(EINVAL);
    irq_disable_scoped();
    if(slot->phase != IDLE)
        return fail(EBUSY);
    if(slot->generation == UINT32_MAX)
        return fail(EOVERFLOW);
    slot->slice = slice;
    slot->context = context;
    slot->phase = BOUND;
    *generation = ++slot->generation;
    return 0;
}

int dotr_media_request(struct dotr_media_executor *media, enum dotr_media_service service,
                       uint32_t generation) {
    struct slot *slot = get_slot(media, service);
    if(!slot)
        return -1;
    irq_disable_scoped();
    if(!generation || slot->generation != generation)
        return fail(ESTALE);
    if(slot->phase == IDLE || slot->phase == RETIRE)
        return fail(ECANCELED);
    if(slot->phase != BOUND)
        return fail(EBUSY);
    slot->phase = QUEUED;
    /* Wake is IRQ-safe. On failure the dispatcher cannot have claimed it. */
    if(fiber_service_wake(slot->fiber) < 0) {
        slot->phase = BOUND;
        return -1;
    }
    return 0;
}

int dotr_media_take(struct dotr_media_executor *media, enum dotr_media_service service,
                    uint32_t generation, int *result) {
    struct slot *slot = get_slot(media, service);
    if(!slot)
        return -1;
    if(!result)
        return fail(EINVAL);
    irq_disable_scoped();
    if(!generation || slot->generation != generation)
        return fail(ESTALE);
    if(slot->phase == IDLE || slot->phase == RETIRE)
        return fail(ECANCELED);
    if(slot->phase != COMPLETE)
        return fail(EAGAIN);
    *result = slot->result;
    slot->phase = BOUND;
    return 0;
}

int dotr_media_cancel(struct dotr_media_executor *media, enum dotr_media_service service,
                      uint32_t generation) {
    struct slot *slot = get_slot(media, service);
    if(!slot)
        return -1;
    irq_disable_scoped();
    if(!generation || slot->generation != generation)
        return fail(ESTALE);
    if(slot->phase == IDLE)
        return 0;
    slot->phase = RETIRE;
    return fiber_service_wake(slot->fiber);
}

int dotr_media_idle(struct dotr_media_executor *media, enum dotr_media_service service,
                    uint32_t generation) {
    struct slot *slot = get_slot(media, service);
    if(!slot)
        return -1;
    irq_disable_scoped();
    if(!generation || slot->generation != generation)
        return fail(ESTALE);
    return slot->phase == IDLE;
}

int dotr_media_finish_game(int startup_error, int (*shutdown_step)(void)) {
    if(startup_error < 0)
        printf("DotR: media startup error %d\n", -startup_error);
    for(;;) {
        int status = shutdown_step();
        if(status > 0)
            return startup_error < 0;
        if(status < 0) {
            printf("DotR: game shutdown held after error %ld\n", -(long)status);
            /* Keep leased device and renderer backing alive on a fatal exit. */
            for(;;)
                thd_sleep(1000);
        }
        thd_pass();
    }
}
