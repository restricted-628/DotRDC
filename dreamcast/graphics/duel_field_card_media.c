#include "duel_clash_card.h"
#include "duel_field_card_media.h"
#include "ready_texture_read.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "duel_field_card_ranges.inc"

enum {
    FIELD_CARD_BANKS = 3,
    FIELD_CARD_MAX = FIELD_CARD_BANKS * (DOTR_CARD_REQUEST_COUNT + 1),
};

/* A pair of faces spans three sectors. Only the chosen two-sector
 * window lives here, and only until the blocking upload returns. */
struct field_canvas {
    _Alignas(32) uint16_t base[DOTR_FIELD_CARD_WORDS];
    _Alignas(32) uint8_t window[DOTR_FIELD_READ];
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
    /* The host extends the untinted edge. Dynamic layers still finish in RAM. */
    return dotr_ready_texture_step(read, "/cd/UI/DUELFLD.PVR", DUEL_FIELD_FILE_BYTES,
                                   extent, surface, 0);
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
    struct dotr_duel_frames *frames = verify ? NULL : owner->frames;
    unsigned index = duel_field_roles[role];
    if(!owner->transfer) {
        if(frames && (frames->field_valid & (1u << index))) {
            memcpy(canvas->base, frames->field[index], sizeof(canvas->base));
            owner->base_ready = true;
            return 0;
        }
        const dotr_model_extent_t *extent = &duel_field_ranges[index];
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
    if(frames) {
        memcpy(frames->field[index], canvas->base, sizeof(canvas->base));
        frames->field_valid |= 1u << index;
    }
    owner->base_ready = true;
    return 0;
}

int dotr_duel_field_card_prepare(dotr_duel_field_card_media_t *owner, const dotr_duel_small_card_key_t *key,
                                 const dotr_duel_card_material_t *material, bool campaign_backs,
                                 dotr_model_verify_t verify) {
    if(!owner || !key || !owner->open || owner->unknown)
        return -EINVAL;
    const int role = dotr_duel_large_card_role(material, campaign_backs);
    if(role < 0 || material->tint_mode > 3)
        return role < 0 ? role : -EINVAL;
    const dotr_duel_small_card_key_t actual = dotr_duel_card_make_key(material, key->sources, key->row);
    if(!dotr_duel_card_same_key(key, &actual))
        return -ESTALE;
    const bool direct = key->face != DOTR_CARD_FACE && !key->tint_mode;
    if(!owner->loading) {
        if(key->face == DOTR_CARD_FACE && (unsigned)(key->name - DOTR_FIELD_FIRST_NAME) >= DOTR_FIELD_NAMES)
            return -EINVAL;
        if(!direct) {
            const int fit = fit_canvas(owner, sizeof(struct field_canvas));
            if(fit < 0)
                return fit;
        }
        owner->clash = false;
        owner->pending = *key;
        owner->loading = true;
    } else if(owner->clash || !dotr_duel_card_same_key(&owner->pending, key)) {
        return -EBUSY;
    }
    if(direct)
        return owner->base_ready ? 0 : load_direct(owner, role);
    if(!owner->base_ready) {
        const int status = load_base(owner, role, verify);
        if(status < 0)
            return status;
    }

    if(key->face == DOTR_CARD_FACE && !owner->face_ready) {
        struct field_canvas *canvas = (void *)owner->scratch;
        if(!owner->transfer) {
            int rc = dotr_duel_field_face_begin(&owner->reader, key->name, canvas->window,
                                                 verify, &owner->transfer);
            if(rc < 0)
                return rc;
        }
        size_t bytes;
        int rc = finish_read(owner, &bytes);
        if(rc < 0)
            return rc;
        if(bytes != DOTR_FIELD_READ)
            return -EIO;
        owner->face_ready = true;
    }
    return 0;
}

int dotr_duel_field_card_publish(dotr_duel_field_card_media_t *owner, const dotr_duel_card_material_t *material,
                                 const dotr_duel_card_art_view_t *art, dotr_duel_small_card_loan_t *loan) {
    if(!owner || !material || !loan || owner->clash || !owner->loading || !owner->base_ready ||
       (owner->pending.face == DOTR_CARD_FACE && !owner->face_ready) || owner->unknown)
        return -EINVAL;
    if(material->tint_mode > 3)
        return -EINVAL;
    const uint16_t row = art ? art->row : material->picture;
    const dotr_duel_small_card_key_t key = dotr_duel_card_make_key(material, owner->pending.sources, row);
    if(!dotr_duel_card_same_key(&key, &owner->pending))
        return -ESTALE;

    int status = 0;
    if(!owner->reserved) {
        status = reserve_slot(owner);
        if(status < 0)
            return status;
        struct field_canvas *canvas = (void *)owner->scratch;
        const unsigned offset = ((key.name - DOTR_FIELD_FIRST_NAME) * (unsigned)DOTR_FIELD_RECORD_BYTES)
                                & (DOTR_MODEL_SECTOR_BYTES - 1u);
        const dotr_field_face_t *face = key.face == DOTR_CARD_FACE ?
            (const void *)(canvas->window + offset) : NULL;
        status = dotr_duel_field_layers(canvas->base, material, face, art);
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
    owner->clash = owner->loading = owner->base_ready = owner->face_ready = false;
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
    owner->clash = owner->loading = owner->base_ready = owner->face_ready = false;
    return 0;
}

int dotr_duel_field_card_close(dotr_duel_field_card_media_t *owner) {
    const int status = dotr_duel_field_card_discard(owner);
    if(status < 0)
        return status;
    free(owner->frames);
    owner->frames = NULL;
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
    owner->keys = NULL;
    owner->open = false;
    return 0;
}

static int clash_read(dotr_duel_field_card_media_t *owner, unsigned offset, unsigned length,
                      unsigned dest, dotr_model_verify_t verify) {
    if(!owner->transfer) {
        const dotr_model_extent_t extent = {
            .offset = offset, .logical_bytes = length, .stored_bytes = length,
        };
        int rc = dotr_model_begin(&owner->reader, "UI/FLDFACE.BIN", DOTR_FACE_FILE_BYTES, &extent,
                                  owner->scratch + dest, length, verify, &owner->transfer);
        if(rc < 0)
            return rc;
    }
    size_t bytes;
    int rc = finish_read(owner, &bytes);
    if(rc < 0)
        return rc;
    return bytes == length ? 0 : -EIO;
}

int dotr_clash_prepare(dotr_duel_field_card_media_t *owner, const dotr_duel_small_card_key_t *key,
                       const dotr_duel_card_material_t *material, dotr_model_verify_t verify) {
    if(!owner->open || owner->unknown || material->face != DOTR_CARD_FACE ||
       !material->large || material->skin > 7 ||
       (unsigned)(material->name - DOTR_FIELD_FIRST_NAME) >= DOTR_FIELD_NAMES)
        return -EINVAL;
    if(!owner->loading) {
        int rc = dotr_duel_field_card_hand_canvas(owner);
        if(rc < 0)
            return rc;
        owner->pending = *key;
        owner->loading = owner->clash = true;
    } else if(!owner->clash || !dotr_duel_card_same_key(&owner->pending, key)) {
        return -EBUSY;
    }
    if(!owner->base_ready) {
        struct dotr_duel_frames *frames = verify ? NULL : owner->frames;
        unsigned skin = material->skin;
        if(frames && !owner->transfer && (frames->clash_valid & (1u << skin))) {
            memcpy(owner->scratch + DOTR_CLASH_OFFSET, frames->clash[skin], DOTR_CLASH_FRAME);
        } else {
            int rc = clash_read(owner, DOTR_CLASH_START + skin * DOTR_CLASH_FRAME,
                                DOTR_CLASH_FRAME, DOTR_CLASH_OFFSET, verify);
            if(rc < 0)
                return rc;
            if(frames) {
                memcpy(frames->clash[skin], owner->scratch + DOTR_CLASH_OFFSET, DOTR_CLASH_FRAME);
                frames->clash_valid |= 1u << skin;
            }
        }
        owner->base_ready = true;
    }
    if(!owner->face_ready) {
        unsigned index = material->name - DOTR_FIELD_FIRST_NAME;
        int rc = clash_read(owner, DOTR_CLASH_NAMES + index * DOTR_CLASH_NAME,
                            DOTR_CLASH_NAME, DOTR_CLASH_OFFSET + DOTR_CLASH_FRAME, verify);
        if(rc < 0)
            return rc;
        owner->face_ready = true;
    }
    return 0;
}

int dotr_clash_compose(dotr_duel_field_card_media_t *owner,
                       const dotr_duel_card_material_t *material,
                       const dotr_duel_card_art_view_t *art) {
    if(!owner->clash || !owner->loading || !owner->base_ready || !owner->face_ready || owner->reserved ||
       owner->transfer || owner->scratch_bytes < DOTR_SMALL_CARD_WORDS * sizeof(uint16_t))
        return -EINVAL;
    const dotr_duel_small_card_key_t key = dotr_duel_card_make_key(material, owner->pending.sources, art->row);
    if(!dotr_duel_card_same_key(&key, &owner->pending))
        return -ESTALE;
    const int rc = dotr_clash_canvas((uint16_t *)owner->scratch, material, art);
    owner->clash = owner->loading = owner->base_ready = owner->face_ready = false;
    return rc;
}
