#include "duel_window_media.h"

#include <errno.h>
#include <stdlib.h>

int dotr_duel_window_media_begin(dotr_duel_window_media_t *owner, uint32_t medium, unsigned first_bank) {
    if(!owner || !medium || first_bank > 2)
        return -EINVAL;
    if(owner->generation || owner->closing)
        return -EBUSY;
    void *staging = aligned_alloc(32, DOTR_DUEL_HUD_STAGING_BYTES);
    if(!staging)
        return -ENOMEM;
    const int status = dotr_duel_windows_begin(&owner->assets, medium, first_bank, &owner->generation);
    if(status < 0) {
        free(staging);
        return status;
    }
    owner->staging = staging;
    owner->medium = medium;
    owner->chunk = 0;
    return 0;
}

static int release_chunk(dotr_duel_window_media_t *owner) {
    const int status = dotr_model_release(&owner->reader, owner->transfer);
    if(!status) {
        owner->transfer = 0;
        owner->reader_leased = false;
    }
    return status;
}

static int load_chunk(dotr_duel_window_media_t *owner, dotr_model_verify_t verify) {
    const dotr_duel_hud_chunk_t *chunk = dotr_duel_hud_chunk(owner->chunk);
    if(!chunk)
        return -EINVAL;
    int status;
    if(!owner->transfer) {
        status = dotr_duel_hud_begin(&owner->reader, owner->chunk, owner->staging,
                                     DOTR_DUEL_HUD_STAGING_BYTES, verify, &owner->transfer);
        if(status < 0)
            return status;
    }
    status = dotr_model_poll(&owner->reader, owner->transfer);
    if(status < 0)
        return status;

    const void *data;
    size_t bytes;
    status = dotr_model_acquire(&owner->reader, owner->transfer, &data, &bytes);
    if(status < 0)
        return status;
    owner->reader_leased = true;
    const int copied = dotr_duel_windows_write(&owner->assets, owner->generation, owner->medium,
                                               chunk->member, chunk->destination_offset, data, bytes);
    status = release_chunk(owner);
    if(copied < 0 || status < 0) {
        /* An upload or release refusal after acquiring is terminal. Only
         * the file request's pending result is retryable. */
        const int failure = copied < 0 ? copied : status;
        return failure == -EAGAIN ? -EBUSY : failure;
    }
    if(++owner->chunk < DOTR_DUEL_HUD_CHUNKS)
        return -EAGAIN;
    free(owner->staging);
    owner->staging = NULL;
    return dotr_duel_windows_ready(&owner->assets, owner->medium);
}

int dotr_duel_window_media_poll(dotr_duel_window_media_t *owner, uint32_t medium,
                                dotr_model_verify_t verify) {
    if(!owner || !verify)
        return -EINVAL;
    if(owner->closing || !owner->generation)
        return -ENOENT;
    if(owner->failure)
        return owner->failure;
    int status = -ESTALE;
    if(owner->medium == medium) {
        status = owner->chunk == DOTR_DUEL_HUD_CHUNKS ?
                 dotr_duel_windows_ready(&owner->assets, medium) : load_chunk(owner, verify);
    }
    if(status < 0 && status != -EAGAIN)
        owner->failure = status;
    return status;
}

int dotr_duel_window_media_acquire(dotr_duel_window_media_t *owner, uint32_t medium,
                                   dotr_duel_window_view_t *view) {
    if(!owner || !view)
        return -EINVAL;
    if(owner->closing || !owner->generation)
        return -ENOENT;
    if(owner->failure)
        return owner->failure;
    if(owner->chunk != DOTR_DUEL_HUD_CHUNKS)
        return -EAGAIN;
    return dotr_duel_windows_acquire(&owner->assets, medium, view);
}

int dotr_duel_window_media_close(dotr_duel_window_media_t *owner) {
    if(!owner)
        return -EINVAL;
    owner->closing = true;
    if(owner->reader_leased) {
        const int status = release_chunk(owner);
        if(status < 0)
            return status;
    } else if(owner->transfer) {
        if(!owner->cancel_requested) {
            const int status = dotr_model_cancel(&owner->reader, owner->transfer);
            if(status < 0 && status != -EALREADY)
                return status;
            owner->cancel_requested = true;
        }
        const int status = dotr_model_discard(&owner->reader, owner->transfer);
        if(status < 0)
            return status == -EBUSY ? -EAGAIN : status;
        owner->transfer = 0;
    }
    free(owner->staging);
    owner->staging = NULL;
    const int status = dotr_duel_windows_close(&owner->assets);
    if(status == 0) {
        owner->generation = 0;
        owner->failure = 0;
        owner->closing = owner->cancel_requested = false;
    }
    return status;
}
