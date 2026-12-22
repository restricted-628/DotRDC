#include "resident_effect_owner.h"

#include <errno.h>
#include <limits.h>
#include <stdbool.h>

enum {
    FREE,
    ACQUIRING,
    STARTING,
    LIVE,
    CLOSING,
    COMPLETING,
    RELEASING,
    RELEASE_PENDING
};

static bool current(dotr_effect_ticket_t ticket)
{
    const dotr_effect_owner_t *owner = ticket.owner;
    return owner && owner->state >= STARTING && owner->epoch == ticket.epoch &&
           owner->image.generation == ticket.image_generation;
}

int dotr_effect_owner_begin(dotr_effect_owner_t *owner, const dotr_effect_provider_t *provider,
                            uint32_t member, void *work, dotr_effect_ticket_t *ticket)
{
    if (!owner || !provider || !provider->acquire || !provider->release || !work || !ticket)
        return -EINVAL;
    if (owner->state != FREE)
        return -EBUSY;
    if (owner->epoch == UINT64_MAX)
        return -EOVERFLOW;

    dotr_effect_image_t image = {0};
    owner->state = ACQUIRING;
    int status = provider->acquire(provider->context, member, &image);
    if (status < 0) {
        owner->state = FREE;
        return status;
    }

    *owner = (dotr_effect_owner_t){
        .image = image,
        .provider = provider,
        .work = work,
        .epoch = owner->epoch + 1,
        .state = STARTING
    };
    *ticket = (dotr_effect_ticket_t){owner, owner->epoch, image.generation};
    return 0;
}

int dotr_effect_owner_publish(dotr_effect_ticket_t ticket, dotr_effect_completion_t complete,
                              void *context)
{
    if (!current(ticket))
        return -ESTALE;
    dotr_effect_owner_t *owner = ticket.owner;
    if (owner->state != STARTING || owner->active_calls)
        return -EBUSY;
    owner->complete = complete;
    owner->completion_context = context;
    owner->state = LIVE;
    return 0;
}

int dotr_effect_owner_invoke(dotr_effect_ticket_t ticket, dotr_effect_call_t call,
                             void *context, int32_t *result)
{
    if (!call || !result)
        return -EINVAL;
    if (!current(ticket) || ticket.owner->state > LIVE)
        return -ESTALE;

    dotr_effect_owner_t *owner = ticket.owner;
    if (owner->active_calls == UINT_MAX)
        return -EOVERFLOW;
    ++owner->active_calls;
    int status = call(owner->work, &owner->image, context, result);
    --owner->active_calls;
    return status;
}

int dotr_effect_owner_close(dotr_effect_ticket_t ticket)
{
    if (!current(ticket))
        return -ESTALE;

    dotr_effect_owner_t *owner = ticket.owner;
    if (owner->state <= LIVE)
        owner->state = CLOSING;
    if (owner->active_calls || owner->state == COMPLETING || owner->state == RELEASING)
        return -EAGAIN;

    if (owner->state == CLOSING) {
        owner->state = COMPLETING;
        if (owner->complete)
            owner->complete(owner->work, &owner->image, owner->completion_context);
    }

    owner->state = RELEASING;
    int status = owner->provider->release(owner->provider->context, &owner->image);
    if (status < 0) {
        owner->state = RELEASE_PENDING;
        return status;
    }

    *owner = (dotr_effect_owner_t){.epoch = owner->epoch};
    return 0;
}
