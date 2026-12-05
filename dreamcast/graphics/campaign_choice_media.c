#include "campaign_choice_media.h"

#include <errno.h>
#include <string.h>

static const dotr_model_extent_t start_range = { 0, 2048, 2048, { 0x1a, 0xed, 0xd7, 0xdd, 0x7e, 0xb4, 0x54, 0x88, 0x6b, 0x48, 0xa2, 0xa3, 0x3a, 0x78, 0x62, 0x97, 0x21, 0x16, 0x87, 0xd0, 0xfe, 0x12, 0x7b, 0xc6, 0x9c, 0xa3, 0xf8, 0x87, 0x04, 0xa9, 0xd8, 0x7d } };

int dotr_campaign_choice_media_begin(dotr_campaign_choice_media_t *owner, unsigned event,
                                      uint32_t medium, unsigned bank, unsigned start_bank, void *scratch, size_t capacity) {
    if (!owner || !medium || bank >= 64 || start_bank >= 64 || start_bank == bank || !scratch || ((uintptr_t)scratch & 31u) ||
        capacity < DOTR_CHOICE_SCRATCH_BYTES)
        return -EINVAL;
    if (owner->medium)
        return -EBUSY;
    const int status = dotr_campaign_choice_label_ids(event, owner->messages);
    if (status < 0)
        return status;
    owner->medium = medium;
    owner->event = event;
    owner->bank = bank;
    owner->start_bank = start_bank;
    owner->scratch = scratch;
    return 0;
}

static int finish_label(dotr_campaign_choice_media_t *owner, const void *data, size_t bytes) {
    dotr_campaign_label_shape_t shape;
    const unsigned label = owner->next;
    int status = dotr_campaign_label_shape(owner->messages[label], &shape);
    if (status < 0)
        return status;
    if (bytes != shape.width * shape.height / 2)
        return -EBADMSG;
    pvr_txr_surface_t *surface = &owner->surfaces[label];
    if (pvr_txr_surface_alloc(surface, shape.width, shape.height, PVR_TXR_SURFACE_PAL4BPP,
                              PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -ENOMEM;
    if (pvr_txr_surface_upload(surface, data, bytes, PVR_TXR_TRANSFER_CPU) < 0)
        return -EIO;
    return 0;
}

static int finish_start(dotr_campaign_choice_media_t *owner, const void *data, size_t bytes) {
    if (bytes != start_range.logical_bytes)
        return -EBADMSG;
    if (pvr_txr_surface_alloc(&owner->start, 32, 32, PVR_TXR_SURFACE_PAL4BPP,
                              PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -ENOMEM;
    memcpy(owner->start_palette, data, sizeof(owner->start_palette));
    if (pvr_txr_surface_upload(&owner->start, (const uint8_t *)data + sizeof(owner->start_palette),
                               512, PVR_TXR_TRANSFER_CPU) < 0)
        return -EIO;
    return 0;
}

static int load(dotr_campaign_choice_media_t *owner, dotr_model_verify_t verify) {
    int status;
    if (!owner->request) {
        if (owner->next < DOTR_CHOICE_LABELS) {
            status = dotr_campaign_label_begin(&owner->reader, owner->messages[owner->next],
                                                owner->scratch, DOTR_CHOICE_SCRATCH_BYTES,
                                                verify, &owner->request);
        } else {
            status = dotr_model_begin(&owner->reader, "UI/CAMSTART.PVR", start_range.stored_bytes,
                                      &start_range, owner->scratch, DOTR_CHOICE_SCRATCH_BYTES,
                                      verify, &owner->request);
        }
        if (status < 0)
            return status == -EBUSY ? -EAGAIN : status;
    }
    status = dotr_model_poll(&owner->reader, owner->request);
    if (status < 0)
        return status;
    const void *data;
    size_t bytes;
    status = dotr_model_acquire(&owner->reader, owner->request, &data, &bytes);
    if (status < 0)
        return status;
    owner->held = true;
    const int copied = owner->next < DOTR_CHOICE_LABELS ? finish_label(owner, data, bytes) :
                       finish_start(owner, data, bytes);
    status = dotr_model_release(&owner->reader, owner->request);
    if (status < 0)
        return -EIO;
    owner->held = false;
    owner->request = 0;
    if (copied < 0)
        return copied == -EAGAIN ? -EIO : copied;
    if (++owner->next != DOTR_CHOICE_LABELS + 1)
        return -EAGAIN;
    const pvr_txr_surface_t *const surfaces[] = {&owner->surfaces[0], &owner->surfaces[1], &owner->surfaces[2]};
    status = dotr_campaign_choice_bind(&owner->materials, owner->event, surfaces, owner->bank,
                                       &owner->start, owner->start_bank);
    if (status == 0)
        owner->ready = true;
    return status;
}

int dotr_campaign_choice_media_poll(dotr_campaign_choice_media_t *owner, uint32_t medium,
                                     dotr_model_verify_t verify) {
    if (!owner || !owner->medium || owner->closing || !verify)
        return -EINVAL;
    if (owner->failure)
        return owner->failure;
    const int status = owner->medium != medium ? -ESTALE : owner->ready ? 0 : load(owner, verify);
    if (status < 0 && status != -EAGAIN)
        owner->failure = status;
    return status;
}

static uint32_t *find_lease(dotr_campaign_choice_media_t *owner, uint32_t lease) {
    for (unsigned i = 0; i < 3; ++i)
        if (owner->leases[i] == lease)
            return &owner->leases[i];
    return NULL;
}

int dotr_campaign_choice_media_acquire(dotr_campaign_choice_media_t *owner, uint32_t medium,
                                        const dotr_campaign_choice_materials_t **materials, uint32_t *lease) {
    if (!owner || !owner->medium || !materials || !lease || owner->closing)
        return -EINVAL;
    if (owner->medium != medium)
        return -ESTALE;
    if (owner->failure)
        return owner->failure;
    if (!owner->ready)
        return -EAGAIN;
    uint32_t *entry = find_lease(owner, 0);
    if (!entry)
        return -EBUSY;
    if (owner->last_lease == UINT32_MAX)
        return -EOVERFLOW;
    *lease = *entry = ++owner->last_lease;
    *materials = &owner->materials;
    return 0;
}

int dotr_campaign_choice_media_activate(dotr_campaign_choice_media_t *owner, uint32_t lease) {
    if (!owner || !lease || !find_lease(owner, lease))
        return -ESTALE;
    if (!owner->start_active &&
        pvr_set_pal_entries(owner->start_bank * 16, owner->start_palette, 16) < 0)
        return -EIO;
    owner->start_active = true;
    return 0;
}

int dotr_campaign_choice_media_release(dotr_campaign_choice_media_t *owner, uint32_t lease) {
    if (!owner || !lease)
        return -EINVAL;
    uint32_t *entry = find_lease(owner, lease);
    if (!entry)
        return -ESTALE;
    *entry = 0;
    return 0;
}

int dotr_campaign_choice_media_close(dotr_campaign_choice_media_t *owner) {
    if (!owner)
        return -EINVAL;
    if (!owner->medium)
        return 0;
    owner->closing = true;
    if (owner->leases[0] || owner->leases[1] || owner->leases[2])
        return -EBUSY;
    if (owner->request) {
        int status;
        if (owner->held) {
            status = dotr_model_release(&owner->reader, owner->request);
        } else {
            if (!owner->cancelling) {
                status = dotr_model_cancel(&owner->reader, owner->request);
                if (status < 0 && status != -EALREADY)
                    return status;
                owner->cancelling = true;
            }
            status = dotr_model_discard(&owner->reader, owner->request);
        }
        if (status < 0)
            return status == -EBUSY ? -EAGAIN : status;
    }
    for (unsigned i = 0; i < DOTR_CHOICE_LABELS; ++i)
        pvr_txr_surface_release(&owner->surfaces[i]);
    pvr_txr_surface_release(&owner->start);
    const uint32_t previous_lease = owner->last_lease;
    memset(owner, 0, sizeof(*owner));
    owner->last_lease = previous_lease;
    return 0;
}
