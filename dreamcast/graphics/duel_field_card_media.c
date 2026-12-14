#include "duel_field_card_media.h"
#include "ready_texture_read.h"

#include <errno.h>
#include <stdlib.h>

#include "duel_field_card_ranges.inc"

enum {
    FIELD_CARD_BANKS = 3,
    FIELD_CARD_MAX = FIELD_CARD_BANKS * (DOTR_CARD_REQUEST_COUNT + 1),
    FIELD_NAME_BYTES = 22 * 192 / 2,
};

struct dotr_duel_field_card_buffers {
    _Alignas(32) uint16_t badges[DOTR_LARGE_CARD_BADGE_WORDS];
    _Alignas(32) uint8_t digits[DOTR_LARGE_CARD_DIGIT_BYTES];
};

/* Base and name die at the blocking texture upload; badges and digits
 * remain cached even after a hand skin overwrites the entire canvas. */
struct field_canvas {
    _Alignas(32) uint16_t base[DOTR_FIELD_CARD_WORDS];
    _Alignas(32) uint8_t name[FIELD_NAME_BYTES];
    uint16_t name_width, name_bytes;
};

static int fit_canvas(dotr_duel_field_card_media_t *owner, size_t bytes) {
    if(owner->scratch_bytes >= bytes)
        return 0;
    free(owner->scratch);
    owner->scratch = aligned_alloc(32, bytes);
    owner->scratch_bytes = owner->scratch ? bytes : 0;
    return owner->scratch ? 0 : -ENOMEM;
}

int dotr_duel_field_card_hand_canvas(dotr_duel_field_card_media_t *owner) {
    if(!owner)
        return -EINVAL;
    if(owner->loading || owner->transfer || owner->reserved || owner->unknown)
        return -EBUSY;
    return fit_canvas(owner, DOTR_SMALL_CARD_WORDS * sizeof(uint16_t));
}

static int transfer_error(void) {
    return errno ? -errno : -EIO;
}

int dotr_duel_field_card_media_open(dotr_duel_field_card_media_t *owner, unsigned capacity) {
    if(!owner || !capacity || capacity > FIELD_CARD_MAX)
        return -EINVAL;
    if(owner->open || owner->unknown)
        return -EBUSY;
    if(owner->session == UINT64_MAX)
        return -EOVERFLOW;

    pvr_txr_residency_slot_t *slots = calloc(capacity, sizeof(*slots));
    pvr_txr_surface_t *surfaces = calloc(capacity, sizeof(*surfaces));
    dotr_duel_small_card_key_t *keys = calloc(capacity, sizeof(*keys));
    int status = -ENOMEM;
    pvr_txr_surface_t prototype;
    if(slots && surfaces && keys) {
        if(pvr_txr_surface_init(&prototype, DOTR_FIELD_CARD_WIDTH, DOTR_FIELD_CARD_HEIGHT,
                                PVR_TXR_SURFACE_ARGB1555, PVR_TXR_SURFACE_TWIDDLED, false) < 0 ||
           pvr_txr_residency_init(&owner->cache, slots, surfaces, capacity, &prototype) < 0) {
            status = transfer_error();
        } else {
            ++owner->session;
            owner->keys = keys;
            owner->next_id = 0;
            owner->open = true;
            return 0;
        }
    }
    free(keys);
    free(surfaces);
    free(slots);
    return status;
}

int dotr_duel_field_card_find(dotr_duel_field_card_media_t *owner, const dotr_duel_small_card_key_t *key,
                              dotr_duel_small_card_loan_t *loan) {
    if(!owner || !key || !loan)
        return -EINVAL;
    if(!owner->open || owner->unknown)
        return -EBUSY;
    for(unsigned i = 0; i < owner->cache.slot_count; ++i) {
        const pvr_txr_residency_slot_t *slot = &owner->cache.slots[i];
        if(slot->state == PVR_TXR_RESIDENCY_READY && dotr_duel_card_same_key(key, &owner->keys[i])) {
            dotr_duel_small_card_loan_t next = {.session = owner->session};
            pvr_txr_surface_t *surface;
            if(pvr_txr_residency_acquire(&owner->cache, slot->identifier, &next.handle, &surface) < 0)
                return transfer_error();
            next.surface = surface;
            *loan = next;
            return 0;
        }
    }
    return -ENOENT;
}

static int finish_read(dotr_duel_field_card_media_t *owner, size_t *bytes) {
    int status = dotr_model_poll(&owner->reader, owner->transfer);
    if(status < 0)
        return status;
    const void *view;
    status = dotr_model_acquire(&owner->reader, owner->transfer, &view, bytes);
    if(status < 0)
        return status;
    status = dotr_model_release(&owner->reader, owner->transfer);
    if(!status)
        owner->transfer = 0;
    return status;
}

static int reserve_slot(dotr_duel_field_card_media_t *owner) {
    if(owner->reserved)
        return 0;
    if(owner->next_id == UINT32_MAX)
        return -EOVERFLOW;
    pvr_txr_surface_t *surface;
    if(pvr_txr_residency_reserve(&owner->cache, owner->next_id + 1, &owner->reservation, &surface) < 0)
        return transfer_error();
    ++owner->next_id;
    owner->reserved = surface;
    return 0;
}

static int abort_slot(dotr_duel_field_card_media_t *owner) {
    if(owner->reserved && pvr_txr_residency_abort(&owner->cache, owner->reservation) < 0) {
        owner->unknown = true;
        return transfer_error();
    }
    owner->reserved = NULL;
    owner->base_ready = false;
    return 0;
}

int dotr_duel_field_base_step(dotr_vram_read_t *read, pvr_txr_surface_t *surface, unsigned role) {
    if(!read || !surface || role >= sizeof duel_field_roles / sizeof *duel_field_roles ||
       surface->width != DOTR_FIELD_CARD_WIDTH || surface->height != DOTR_FIELD_CARD_HEIGHT ||
       surface->format != PVR_TXR_SURFACE_ARGB1555)
        return -EINVAL;
    const dotr_model_extent_t *extent = &duel_field_ranges[duel_field_roles[role]];
    if(extent->logical_bytes != DOTR_FIELD_CARD_WORDS * sizeof(uint16_t))
        return -EBADMSG;
    int status = dotr_ready_texture_step(read, "/cd/UI/DUELFLD.PVR", DUEL_FIELD_FILE_BYTES,
                                         extent, surface, 0);
    if(!status) dotr_duel_field_card_extend_vram(surface->vram);
    return status;
}

static int load_direct(dotr_duel_field_card_media_t *owner, unsigned role) {
    int status = reserve_slot(owner);
    if(status < 0)
        return status;
    status = dotr_duel_field_base_step(&owner->direct, owner->reserved, role);
    if(status == -EAGAIN)
        return status;
    if(status < 0) {
        abort_slot(owner);
        return status;
    }
    owner->base_ready = true;
    return 0;
}

static int load_base(dotr_duel_field_card_media_t *owner, unsigned role, dotr_model_verify_t verify) {
    struct field_canvas *canvas = (void *)owner->scratch;
    if(!owner->transfer) {
        const dotr_model_extent_t *extent = &duel_field_ranges[duel_field_roles[role]];
        const int status = dotr_model_begin(&owner->reader, "UI/DUELFLD.PVR", DUEL_FIELD_FILE_BYTES, extent,
                                          canvas->base, sizeof(canvas->base),
                                          verify, &owner->transfer);
        if(status < 0)
            return status;
    }
    size_t bytes;
    const int status = finish_read(owner, &bytes);
    if(status < 0)
        return status;
    if(bytes != sizeof(canvas->base))
        return -EIO;
    owner->base_ready = true;
    return 0;
}

static int load_detail(dotr_duel_field_card_media_t *owner, void *target, size_t capacity,
                        dotr_model_verify_t verify, size_t *bytes) {
    if(!owner->transfer) {
        const int status = dotr_duel_large_card_begin(&owner->reader, &owner->plan, owner->next_read,
                                    target, capacity, verify, &owner->transfer);
        if(status < 0)
            return status;
    }
    return finish_read(owner, bytes);
}

int dotr_duel_field_card_prepare(dotr_duel_field_card_media_t *owner, const dotr_duel_small_card_key_t *key,
                                 const dotr_duel_card_material_t *material, bool campaign_backs,
                                 dotr_model_verify_t verify) {
    if(!owner || !key || !verify || !owner->open || owner->unknown)
        return -EINVAL;
    const int role = dotr_duel_large_card_role(material, campaign_backs);
    if(role < 0 || material->tint_mode > 3)
        return role < 0 ? role : -EINVAL;
    const dotr_duel_small_card_key_t actual = dotr_duel_card_make_key(material, key->sources, key->row);
    if(!dotr_duel_card_same_key(key, &actual))
        return -ESTALE;
    const bool direct = key->face != DOTR_CARD_FACE && !key->tint_mode;
    if(!owner->loading) {
        const int status = dotr_duel_large_card_plan(material, campaign_backs, &owner->plan);
        if(status < 0)
            return status;
        if(!direct) {
            const int fit = fit_canvas(owner, sizeof(struct field_canvas));
            if(fit < 0)
                return fit;
        }
        if(key->face == DOTR_CARD_FACE && !owner->buffers) {
            owner->buffers = aligned_alloc(32, sizeof(*owner->buffers));
            if(!owner->buffers)
                return -ENOMEM;
        }
        owner->pending = *key;
        owner->next_read = 4; /* Host-cooked base replaces palette and three source rows. */
        owner->loading = true;
    } else if(!dotr_duel_card_same_key(&owner->pending, key)) {
        return -EBUSY;
    }
    if(direct)
        return owner->base_ready ? 0 : load_direct(owner, role);
    if(!owner->base_ready) {
        const int status = load_base(owner, role, verify);
        if(status < 0)
            return status;
    }

    struct dotr_duel_field_card_buffers *buffers = owner->buffers;
    while(owner->next_read < owner->plan.count) {
        const dotr_duel_large_card_read_t *read = &owner->plan.reads[owner->next_read];
        size_t bytes;
        int status = 0;
        switch(read->kind) {
            case DOTR_LARGE_CARD_BADGES:
                if(!owner->badges_ready) {
                    status = load_detail(owner, buffers->badges, sizeof(buffers->badges), verify, &bytes);
                    if(!status && bytes != sizeof(buffers->badges))
                        status = -EIO;
                    owner->badges_ready = !status;
                }
                break;
            case DOTR_LARGE_CARD_DIGITS:
                if(!owner->digits_ready) {
                    status = load_detail(owner, buffers->digits, sizeof(buffers->digits), verify, &bytes);
                    if(!status && bytes != sizeof(buffers->digits))
                        status = -EIO;
                    owner->digits_ready = !status;
                }
                break;
            case DOTR_LARGE_CARD_NAME: {
                struct field_canvas *canvas = (void *)owner->scratch;
                status = load_detail(owner, canvas->name, sizeof(canvas->name), verify, &bytes);
                if(!status) {
                    canvas->name_bytes = bytes;
                    canvas->name_width = read->name_width;
                }
                break;
            }
            default:
                return -EINVAL;
        }
        if(status < 0)
            return status;
        ++owner->next_read;
    }
    return 0;
}

int dotr_duel_field_card_publish(dotr_duel_field_card_media_t *owner, const dotr_duel_card_material_t *material,
                                 const dotr_duel_card_art_view_t *art, dotr_duel_small_card_loan_t *loan) {
    if(!owner || !material || !loan || !owner->loading || !owner->base_ready ||
       owner->next_read != owner->plan.count || owner->unknown)
        return -EINVAL;
    if(material->tint_mode > 3)
        return -EINVAL;
    const uint16_t row = art ? art->row : UINT16_MAX;
    const dotr_duel_small_card_key_t key = dotr_duel_card_make_key(material, owner->pending.sources, row);
    if(!dotr_duel_card_same_key(&key, &owner->pending))
        return -ESTALE;

    int status = 0;
    if(!owner->reserved) {
        status = reserve_slot(owner);
        if(status < 0)
            return status;
        struct field_canvas *canvas = (void *)owner->scratch;
        dotr_duel_large_card_detail_t detail = {0};
        if(material->face == DOTR_CARD_FACE) {
            detail = (dotr_duel_large_card_detail_t){
                .badge_words = owner->buffers->badges, .digit_masks = owner->buffers->digits,
                .name_mask = canvas->name, .name_bytes = canvas->name_bytes,
                .name_message = material->name, .name_width = canvas->name_width,
            };
        }
        status = dotr_duel_field_card_finish(canvas->base, DOTR_FIELD_CARD_WORDS, material, art, &detail);
        if(!status && pvr_txr_surface_upload(owner->reserved, canvas->base, sizeof(canvas->base),
                                             PVR_TXR_TRANSFER_DMA) < 0)
            status = transfer_error();
    }
    if(!status && pvr_txr_residency_publish(&owner->cache, owner->reservation) < 0)
        status = transfer_error();
    if(status < 0) {
        abort_slot(owner);
        return status;
    }
    owner->keys[owner->reservation.slot] = key;
    owner->loading = owner->base_ready = false;
    *loan = (dotr_duel_small_card_loan_t){
        .session = owner->session, .handle = owner->reservation, .surface = owner->reserved,
    };
    owner->reserved = NULL;
    return 0;
}

int dotr_duel_field_card_release(dotr_duel_field_card_media_t *owner, dotr_duel_small_card_loan_t *loan) {
    if(!owner || !loan || !loan->surface || loan->session != owner->session)
        return -ESTALE;
    if(!owner->open || owner->unknown)
        return -EBUSY;
    if(loan->handle.slot >= owner->cache.slot_count || loan->surface != &owner->cache.surfaces[loan->handle.slot])
        return -ESTALE;
    if(pvr_txr_residency_unpin(&owner->cache, loan->handle) < 0)
        return transfer_error();
    *loan = (dotr_duel_small_card_loan_t){0};
    return 0;
}

int dotr_duel_field_card_discard(dotr_duel_field_card_media_t *owner) {
    if(!owner)
        return -EINVAL;
    if(owner->unknown)
        return -EBUSY;
    int drained = dotr_ready_texture_drain(&owner->direct);
    if(drained < 0)
        return drained;
    drained = abort_slot(owner);
    if(drained < 0)
        return drained;
    if(owner->transfer) {
        int status;
        if(owner->reader.leased) {
            status = dotr_model_release(&owner->reader, owner->transfer);
        } else {
            status = dotr_model_cancel(&owner->reader, owner->transfer);
            if(status < 0 && status != -EBUSY && status != -EAGAIN && status != -EALREADY)
                return status;
            status = dotr_model_discard(&owner->reader, owner->transfer);
        }
        if(status < 0)
            return status == -EBUSY ? -EAGAIN : status;
        owner->transfer = 0;
    }
    owner->loading = owner->base_ready = false;
    return 0;
}

int dotr_duel_field_card_close(dotr_duel_field_card_media_t *owner) {
    const int status = dotr_duel_field_card_discard(owner);
    if(status < 0)
        return status;
    free(owner->scratch);
    owner->scratch = NULL;
    owner->scratch_bytes = 0;
    if(!owner->open)
        return 0;
    pvr_txr_residency_slot_t *slots = owner->cache.slots;
    pvr_txr_surface_t *surfaces = owner->cache.surfaces;
    if(pvr_txr_residency_destroy(&owner->cache) < 0)
        return errno == EBUSY ? -EAGAIN : transfer_error();
    free(slots);
    free(surfaces);
    free(owner->keys);
    free(owner->buffers);
    owner->keys = NULL;
    owner->buffers = NULL;
    owner->badges_ready = owner->digits_ready = owner->open = false;
    return 0;
}
