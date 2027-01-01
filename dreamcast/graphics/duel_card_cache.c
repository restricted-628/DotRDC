#include "duel_clash_card.h"
#include "duel_card_cache.h"

#include <errno.h>
#include <string.h>

static int transfer_error(void) {
    return errno ? -errno : -EIO;
}

int dotr_duel_small_card_cache_open(dotr_duel_small_card_cache_t *owner, unsigned capacity) {
    if(!owner || !capacity || capacity > DOTR_CARD_BANK_MAX)
        return -EINVAL;
    if(owner->open || owner->unknown)
        return -EBUSY;
    if(owner->session == UINT64_MAX)
        return -EOVERFLOW;
    pvr_txr_surface_t prototype;
    if(pvr_txr_surface_init(&prototype, DOTR_SMALL_CARD_WIDTH, DOTR_SMALL_CARD_HEIGHT,
                            PVR_TXR_SURFACE_ARGB1555, PVR_TXR_SURFACE_TWIDDLED, false) < 0 ||
       pvr_txr_residency_init(&owner->cache, owner->slots, owner->surfaces, capacity, &prototype) < 0)
        return transfer_error();
    ++owner->session;
    owner->next_id = 0;
    owner->open = true;
    return 0;
}

dotr_duel_small_card_key_t dotr_duel_card_make_key(const dotr_duel_card_material_t *material,
                                          uint32_t sources, uint16_t row) {
    dotr_duel_small_card_key_t key = {
        .sources = sources, .row = UINT16_MAX,
        .face = material->face, .skin = material->skin,
    };
    if(material->face == DOTR_CARD_FACE) {
        key.row = row;
        key.level = material->level;
        if(material->large) {
            key.name = material->name;
            key.attribute = material->attribute;
        }
        key.stats = material->show_stats;
        if(key.stats) {
            key.attack = material->attack;
            key.defense = material->defense;
        }
    }
    if(material->tint_mode && material->tint[3]) {
        key.tint_mode = material->tint_mode;
        memcpy(key.tint, material->tint, sizeof(key.tint));
    }
    return key;
}

bool dotr_duel_card_same_key(const dotr_duel_small_card_key_t *a, const dotr_duel_small_card_key_t *b) {
    return a->sources == b->sources && a->row == b->row && a->attack == b->attack &&
           a->defense == b->defense && a->face == b->face && a->skin == b->skin &&
           a->level == b->level && a->stats == b->stats && a->tint_mode == b->tint_mode &&
           a->name == b->name && a->attribute == b->attribute &&
           memcmp(a->tint, b->tint, sizeof(a->tint)) == 0;
}

static int upload_canvas(pvr_txr_surface_t *surface, const uint16_t *scratch) {
    const int transfer = pvr_txr_surface_upload(surface, scratch,
                                               DOTR_SMALL_CARD_WORDS * sizeof(*scratch),
                                               PVR_TXR_TRANSFER_DMA);
    const int status = transfer < 0 ? transfer_error() : 0;
    return status;
}

int dotr_duel_small_card_cache_acquire(dotr_duel_small_card_cache_t *owner,
                                      const dotr_duel_card_material_t *material,
                                      uint32_t source_generation, uint16_t picture_row,
                                      const dotr_duel_card_skin_view_t *skin,
                                      const dotr_duel_card_art_view_t *art,
                                      uint16_t *scratch, dotr_duel_small_card_loan_t *out) {
    if(!owner || !out || !material || !source_generation || material->large ||
       material->face > DOTR_CARD_FACE || material->skin >= 10 ||
       (material->face == DOTR_CARD_FACE && (picture_row >= 871 ||
        (picture_row != material->picture && picture_row != material->alternate_picture))))
        return -EINVAL;
    const dotr_duel_small_card_key_t key = dotr_duel_card_make_key(material, source_generation, picture_row);
    const int hit = dotr_hand_slot_find(owner, &key, out);
    if(hit != -ENOENT)
        return hit;
    if(!scratch || !skin || (material->face == DOTR_CARD_FACE && !art))
        return -ENOENT;
    if(((uintptr_t)scratch & 31u) || (material->face == DOTR_CARD_FACE && art->row != picture_row))
        return -EINVAL;
    int status = dotr_duel_small_card_canvas(scratch, DOTR_SMALL_CARD_WORDS, material, skin, art);
    if(status < 0)
        return status;
    return dotr_hand_slot_publish(owner, &key, scratch, out);
}

int dotr_hand_slot_find(dotr_duel_small_card_cache_t *owner, const dotr_duel_small_card_key_t *key,
                        dotr_duel_small_card_loan_t *out) {
    if(!owner->open || owner->unknown)
        return -EBUSY;
    dotr_duel_small_card_loan_t next = {.session = owner->session};
    pvr_txr_surface_t *surface;
    for(unsigned i = 0; i < owner->cache.slot_count; ++i) {
        if(owner->slots[i].state == PVR_TXR_RESIDENCY_READY && dotr_duel_card_same_key(key, &owner->keys[i])) {
            if(pvr_txr_residency_acquire(&owner->cache, owner->slots[i].identifier,
                                         &next.handle, &surface) < 0)
                return transfer_error();
            next.surface = surface;
            *out = next;
            return 0;
        }
    }
    return -ENOENT;
}

int dotr_hand_slot_publish(dotr_duel_small_card_cache_t *owner, const dotr_duel_small_card_key_t *key,
                           const uint16_t *scratch, dotr_duel_small_card_loan_t *out) {
    if(owner->next_id == UINT32_MAX)
        return -EOVERFLOW;
    dotr_duel_small_card_loan_t next = {.session = owner->session};
    pvr_txr_surface_t *surface;
    int status;
    if(pvr_txr_residency_reserve(&owner->cache, ++owner->next_id, &next.handle, &surface) < 0)
        return transfer_error();
    status = upload_canvas(surface, scratch);
    if(!status && pvr_txr_residency_publish(&owner->cache, next.handle) < 0)
        status = transfer_error();
    if(status < 0) {
        if(pvr_txr_residency_abort(&owner->cache, next.handle) < 0)
            owner->unknown = true;
        return status;
    }
    owner->keys[next.handle.slot] = *key;
    next.surface = surface;
    *out = next;
    return 0;
}

int dotr_duel_small_card_cache_release(dotr_duel_small_card_cache_t *owner,
                                      dotr_duel_small_card_loan_t *loan) {
    if(!owner || !loan || !loan->surface || loan->session != owner->session)
        return -ESTALE;
    if(!owner->open || owner->unknown)
        return -EBUSY;
    if(pvr_txr_residency_unpin(&owner->cache, loan->handle) < 0)
        return transfer_error();
    *loan = (dotr_duel_small_card_loan_t){0};
    return 0;
}

int dotr_duel_small_card_cache_close(dotr_duel_small_card_cache_t *owner) {
    if(!owner)
        return -EINVAL;
    if(owner->unknown)
        return -EBUSY;
    if(!owner->open)
        return 0;
    if(pvr_txr_residency_destroy(&owner->cache) < 0)
        return errno == EBUSY ? -EAGAIN : transfer_error();
    owner->open = false;
    return 0;
}


int dotr_duel_small_hand_release(dotr_duel_small_card_cache_t *cache,
                                 dotr_duel_hand_frame_t *frame) {
    if(!cache || !frame || frame->count > DOTR_HAND_CARD_COUNT)
        return -EINVAL;
    while(frame->count) {
        const int status = dotr_duel_small_card_cache_release(cache, &frame->cards[frame->count - 1]);
        if(status < 0)
            return status;
        --frame->count;
    }
    return 0;
}

int dotr_duel_small_hand_append(dotr_duel_small_card_cache_t *cache,
                                const dotr_duel_hand_draw_t *draw,
                                const dotr_duel_hand_source_t *sources,
                                uint16_t *scratch, void *packets, size_t capacity,
                                size_t *written, dotr_duel_hand_frame_t *frame) {
    if(!cache || !draw || !sources || !packets || !written || !frame ||
       draw->count > DOTR_HAND_CARD_COUNT || *written > capacity ||
       (((uintptr_t)packets | *written) & 31u))
        return -EINVAL;
    if(frame->count)
        return -EBUSY;

    size_t used = *written;
    int status = 0;
    for(unsigned i = 0; i < draw->count; ++i) {
        const dotr_duel_card_draw_t *card = &draw->cards[i];
        const dotr_duel_hand_source_t *source = &sources[i];
        dotr_duel_small_card_loan_t *loan = &frame->cards[frame->count];
        status = dotr_duel_small_card_cache_acquire(cache, &card->material,
                      source->generation, source->row, source->skin, source->art, scratch, loan);
        if(status < 0)
            break;
        ++frame->count;
        dotr_duel_card_binding_t binding;
        status = dotr_duel_card_bind(&binding, loan->surface, false, PVR_LIST_TR_POLY, true);
        if(!status)
            status = dotr_duel_card_append(card, &binding, packets, capacity, &used);
        if(status < 0)
            break;
    }
    if(status < 0) {
        const int retired = dotr_duel_small_hand_release(cache, frame);
        return retired < 0 ? retired : status;
    }
    *written = used;
    return 0;
}
