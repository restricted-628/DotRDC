#include "duel_hand_media.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "duel_card_skin_ranges.inc"
#include "duel_card_back_ranges.inc"

enum { PALETTE_BYTES = 256 * sizeof(uint32_t),
       SCRATCH_BYTES = DOTR_SMALL_CARD_WORDS * sizeof(uint16_t) };

int dotr_duel_hand_media_open(dotr_duel_hand_media_t *owner, unsigned surfaces,
                              uint32_t medium, dotr_gallery_queue_t *pictures,
                              dotr_model_verify_t verify) {
    if(!owner || !medium || !pictures || !pictures->cache ||
       !pictures->cache->native_crc32 || !verify)
        return -EINVAL;
    const int status = dotr_duel_small_card_cache_open(&owner->cache, surfaces);
    if(status < 0)
        return status;
    owner->pictures = pictures;
    owner->verify = verify;
    owner->medium = medium;
    owner->closing = false;
    return 0;
}

int dotr_duel_hand_media_enable_campaign_backs(dotr_duel_hand_media_t *owner) {
    if(!owner || !owner->medium)
        return -EINVAL;
    if(owner->active || owner->closing || owner->cache.next_id || owner->campaign_backs)
        return -EBUSY;
    owner->campaign_backs = true;
    return 0;
}

int dotr_duel_hand_media_enable_field(dotr_duel_hand_media_t *owner, unsigned surfaces) {
    if(!owner || !owner->medium)
        return -EINVAL;
    if(owner->active || owner->closing)
        return -EBUSY;
    return dotr_duel_field_card_media_open(&owner->field, surfaces);
}

int dotr_duel_hand_media_begin(dotr_duel_hand_media_t *owner,
                               const dotr_duel_hand_draw_t *capture,
                               const uint16_t rows[DOTR_HAND_CARD_COUNT],
                               uint32_t back_generation, void *packets, size_t capacity, size_t used) {
    if(!owner || !capture || !rows || !packets || capture->count > DOTR_HAND_CARD_COUNT ||
       used > capacity || (((uintptr_t)packets | used) & 31u))
        return -EINVAL;
    if(!owner->medium || owner->closing || owner->active)
        return -EBUSY;
    owner->capture = *capture;
    memcpy(owner->picture_rows, rows, sizeof(owner->picture_rows));
    owner->back_generation = back_generation;
    owner->packets = packets;
    owner->capacity = capacity;
    owner->written = used;
    owner->active = true;
    return 0;
}

static int try_member(dotr_duel_hand_media_t *owner, bool back, const dotr_model_extent_t *extent,
                      const void **data) {
    if(!owner->transfer) {
        const char *path = back ? "UI/DUELBACK.PVR" : "UI/CARDSKIN.PVR";
        const unsigned file_bytes = back ? DUEL_CARD_BACK_FILE_BYTES : DUEL_CARD_SKIN_FILE_BYTES;
        const int status = dotr_model_begin(&owner->reader, path, file_bytes, extent,
                                   owner->scratch, DOTR_CARD_SKIN_BYTES, owner->verify, &owner->transfer);
        if(status < 0)
            return status;
    }
    const int status = dotr_model_poll(&owner->reader, owner->transfer);
    if(status < 0)
        return status;
    size_t bytes;
    return dotr_model_acquire(&owner->reader, owner->transfer, data, &bytes);
}

static int release_member(dotr_duel_hand_media_t *owner) {
    const int status = dotr_model_release(&owner->reader, owner->transfer);
    if(!status)
        owner->transfer = 0;
    return status;
}

static int prepare_palette(dotr_duel_hand_media_t *owner, bool back) {
    bool *ready = back ? &owner->back_palette_ready : &owner->palette_ready;
    if(*ready)
        return 0;
    const dotr_model_extent_t *extent = back ? &duel_card_back_ranges[0] : &duel_card_skin_palette;
    const void *data;
    const int status = try_member(owner, back, extent, &data);
    if(status < 0)
        return status;
    const uint8_t *pal = data;
    uint16_t *palette = back ? owner->back_palette : owner->palette;
    for(unsigned i = 0; i < PALETTE_BYTES; i += sizeof(uint32_t))
        palette[i/4] = (pal[i+3] & 128) << 8 | (pal[i+2] >> 3) << 10 |
                               (pal[i+1] >> 3) << 5 | (pal[i] >> 3);
    const int released = release_member(owner);
    if(!released)
        *ready = true;
    return released;
}

static int finish_picture(dotr_duel_hand_media_t *owner) {
    if(owner->reading_picture) {
        const int status = dotr_gallery_queue_status(owner->pictures);
        if(status == -EAGAIN)
            return status;
        owner->reading_picture = false;
        return status;
    }
    return 0;
}

static int acquire_picture(dotr_duel_hand_media_t *owner, uint16_t row,
                           dotr_gallery_row_t *picture) {
    const int finished = finish_picture(owner);
    if(finished < 0)
        return finished;
    const int status = dotr_gallery_acquire(owner->pictures->cache, row, picture);
    if(status != -EAGAIN)
        return status;
    const int requested = dotr_gallery_queue_request(owner->pictures, row);
    if(requested == 0)
        owner->reading_picture = true;
    return requested >= 0 || requested == -EBUSY ? -EAGAIN : requested;
}

static int release_picture(dotr_duel_hand_media_t *owner) {
    if(!owner->picture_ticket)
        return 0;
    const int status = dotr_gallery_release(owner->pictures->cache, owner->picture_ticket);
    if(!status)
        owner->picture_ticket = 0;
    return status;
}

static int prepare_field_card(dotr_duel_hand_media_t *owner, const dotr_duel_card_material_t *material,
                              uint16_t row, uint32_t source, dotr_duel_small_card_loan_t *loan) {
    const bool face = material->face == DOTR_CARD_FACE;
    if(!owner->field.open)
        return -ENOTSUP;
    if(face && (row >= DOTR_GALLERY_ROWS || (row != material->picture && row != material->alternate_picture)))
        return -EINVAL;
    const dotr_duel_small_card_key_t key = dotr_duel_card_make_key(material, source, row);
    int status = dotr_duel_field_card_find(&owner->field, &key, loan);
    if(status == -ENOENT) {
        status = dotr_duel_field_card_prepare(&owner->field, &key, material, owner->campaign_backs, owner->verify);
        if(status < 0)
            return status;
        dotr_duel_card_art_view_t art;
        if(face) {
            dotr_gallery_row_t picture;
            status = acquire_picture(owner, row, &picture);
            if(status < 0)
                return status;
            owner->picture_ticket = picture.ticket;
            art = (dotr_duel_card_art_view_t){picture.data, picture.row_bytes, row};
        }
        status = dotr_duel_field_card_publish(&owner->field, material, face ? &art : NULL, loan);
    }
    if(!status)
        ++owner->pending.count;
    const int released = release_picture(owner);
    return released < 0 ? released : status;
}

static int prepare_card(dotr_duel_hand_media_t *owner, const dotr_duel_card_material_t *m,
                        uint16_t row, const dotr_duel_card_skin_view_t backs[2],
                        dotr_duel_small_card_loan_t *loan) {
    const bool back = m->face == DOTR_CARD_BACK;
    const uint32_t source = back ? owner->back_generation : owner->medium;
    if(back && (!source || m->skin < 8 || m->skin >= 10))
        return -ENODATA;
    if(m->large)
        return prepare_field_card(owner, m, row, source, loan);
    int status = dotr_duel_small_card_cache_acquire(&owner->cache, m, source, row,
                                                    NULL, NULL, NULL, loan);
    if(status != -ENOENT) {
        if(!status)
            ++owner->pending.count;
        return status;
    }
    if(!owner->scratch) {
        owner->scratch = aligned_alloc(32, SCRATCH_BYTES);
        if(!owner->scratch)
            return -ENOMEM;
    }

    dotr_duel_card_skin_view_t skin;
    if(back && !owner->campaign_backs) {
        if(!backs)
            return -ENODATA;
        skin = backs[m->skin - 8];
    } else {
        status = prepare_palette(owner, back);
        if(status < 0)
            return status;
        if(!owner->skin_ready) {
            const void *data;
            const dotr_model_extent_t *extent = back ? &duel_card_back_ranges[1 + m->skin - 8] :
                                                   &duel_card_skin_ranges[duel_card_skin_roles[m->skin]];
            status = try_member(owner, back, extent, &data);
            if(status < 0)
                return status;
            /* The bytes stay private in owner scratch with a reader lease. */
            owner->skin_ready = true;
        }
        const uint16_t *palette = back ? owner->back_palette : owner->palette;
        skin = (dotr_duel_card_skin_view_t){owner->scratch, palette, m->face, m->skin};
    }

    dotr_gallery_row_t picture;
    dotr_duel_card_art_view_t art;
    const bool face = m->face == DOTR_CARD_FACE;
    if(face) {
        status = acquire_picture(owner, row, &picture);
        if(status < 0)
            return status;
        owner->picture_ticket = picture.ticket;
        art = (dotr_duel_card_art_view_t){picture.data, picture.row_bytes, row};
    }
    if(owner->skin_ready) {
        /* No other reader can use this private scratch. End the read loan
         * before expanding the padded index bytes into the same buffer. */
        status = release_member(owner);
        if(status < 0)
            return status;
        owner->skin_ready = false;
    }
    status = dotr_duel_small_card_cache_acquire(&owner->cache, m, source, row,
                        &skin, face ? &art : NULL, (uint16_t *)owner->scratch, loan);
    if(!status)
        ++owner->pending.count;
    const int released_picture = release_picture(owner);
    if(released_picture < 0)
        return released_picture;
    return status;
}

int dotr_duel_hand_media_poll(dotr_duel_hand_media_t *owner, uint32_t medium,
                              const dotr_duel_card_skin_view_t backs[2],
                              dotr_duel_hand_frame_t *out, size_t *written) {
    if(!owner || !out || !written)
        return -EINVAL;
    if(!owner->active || owner->closing || out->count)
        return -EBUSY;
    if(owner->failure)
        return owner->failure;
    if(medium != owner->medium)
        return owner->failure = -ESTALE;

    while(owner->pending.count < owner->capture.count) {
        const unsigned i = owner->pending.count;
        const dotr_duel_card_draw_t *card = &owner->capture.cards[i];
        dotr_duel_small_card_loan_t *loan = &owner->pending.cards[i];
        int status = prepare_card(owner, &card->material, owner->picture_rows[i], backs, loan);
        if(status < 0)
            return status == -EAGAIN ? status : (owner->failure = status);
        dotr_duel_card_binding_t binding;
        if(card->mode != DOTR_CARD_BOARD_DRAW) {
            status = dotr_duel_card_bind_effect(&binding, loan->surface, card->material.large, card->mode);
        } else if(card->material.large) {
            status = dotr_duel_card_bind_field(&binding, loan->surface, PVR_LIST_TR_POLY, true);
        } else {
            status = dotr_duel_card_bind(&binding, loan->surface, false, PVR_LIST_TR_POLY, true);
        }
        if(!status)
            status = dotr_duel_card_append(card, &binding, owner->packets, owner->capacity, &owner->written);
        if(status < 0)
            return owner->failure = status;
    }

    *out = owner->pending;
    *written = owner->written;
    owner->pending.count = 0;
    owner->packets = NULL;
    owner->active = false;
    return 0;
}

int dotr_duel_hand_media_release(dotr_duel_hand_media_t *owner,
                                 dotr_duel_hand_frame_t *bank) {
    if(!owner || !bank || bank->count > DOTR_HAND_CARD_COUNT)
        return -EINVAL;
    while(bank->count) {
        dotr_duel_small_card_loan_t *loan = &bank->cards[bank->count - 1];
        const int status = loan->surface && loan->surface->width == DOTR_FIELD_CARD_WIDTH
                           ? dotr_duel_field_card_release(&owner->field, loan)
                           : dotr_duel_small_card_cache_release(&owner->cache, loan);
        if(status < 0)
            return status;
        --bank->count;
    }
    return 0;
}

int dotr_duel_hand_media_discard(dotr_duel_hand_media_t *owner) {
    if(!owner)
        return -EINVAL;
    if(owner->reading_picture) {
        const int cancel = dotr_gallery_queue_cancel(owner->pictures);
        if(cancel < 0 && cancel != -EALREADY && cancel != -EINVAL &&
           cancel != -EBUSY && cancel != -EAGAIN)
            return cancel;
        if(finish_picture(owner) == -EAGAIN)
            return -EAGAIN;
    }
    const int picture = release_picture(owner);
    if(picture < 0)
        return picture;
    if(owner->transfer) {
        int status;
        if(owner->reader.leased) {
            status = release_member(owner);
        } else {
            status = dotr_model_cancel(&owner->reader, owner->transfer);
            if(status < 0 && status != -EBUSY && status != -EAGAIN && status != -EALREADY)
                return status;
            status = dotr_model_discard(&owner->reader, owner->transfer);
            if(status == -EBUSY)
                return -EAGAIN;
            if(!status)
                owner->transfer = 0;
        }
        if(status < 0)
            return status;
        owner->skin_ready = false;
    }
    int status = dotr_duel_field_card_discard(&owner->field);
    if(status < 0)
        return status;
    status = dotr_duel_hand_media_release(owner, &owner->pending);
    if(status < 0)
        return status;
    owner->packets = NULL;
    owner->active = false;
    owner->failure = 0;
    return 0;
}

int dotr_duel_hand_media_close(dotr_duel_hand_media_t *owner) {
    if(!owner)
        return -EINVAL;
    owner->closing = true;
    int status = dotr_duel_hand_media_discard(owner);
    if(status < 0)
        return status;
    status = dotr_duel_field_card_close(&owner->field);
    if(status < 0)
        return status;
    status = dotr_duel_small_card_cache_close(&owner->cache);
    if(status < 0)
        return status;
    free(owner->scratch);
    owner->scratch = NULL;
    owner->medium = 0;
    owner->palette_ready = false;
    owner->back_palette_ready = false;
    owner->campaign_backs = false;
    return 0;
}
