#include "campaign_choice_media.h"
#include "ready_texture_read.h"

#include <errno.h>
#include <string.h>

typedef struct {
    uint16_t offset, width, height, text_width, text_height;
} speaker_plan_t;
#include "campaign_labels.inc"

int dotr_campaign_choice_media_begin(dotr_campaign_choice_media_t *owner, unsigned event,
                                      uint32_t medium, unsigned bank, unsigned start_bank) {
    if (!owner || !medium || bank >= 64 || start_bank >= 64 || start_bank == bank)
        return -EINVAL;
    if (owner->medium)
        return -EBUSY;
    const int status = dotr_campaign_choice_label_ids(event, owner->messages);
    if (status < 0)
        return status;
    owner->medium = medium;
    owner->event = event;
    owner->font = (dotr_campaign_font_t){.colors = speaker_palette, .bank = bank};
    owner->start_bank = start_bank;
    return 0;
}

static int bind_labels(dotr_campaign_choice_media_t *owner) {
    /* Headers retain the texture addresses, not these temporary views. */
    pvr_txr_surface_t view;
    uint8_t *labels = owner->labels;
    for(unsigned i = 0; i < 2; ++i) {
        const speaker_plan_t *plan = &speaker_plan[i];
        if(pvr_txr_surface_bind(&view, labels + plan->offset, plan->width * plan->height / 2,
                                plan->width, plan->height, PVR_TXR_SURFACE_PAL4BPP,
                                PVR_TXR_SURFACE_TWIDDLED, false) < 0)
            return errno ? -errno : -EIO;
        dotr_campaign_speaker_label_t *label = &owner->speakers[i];
        label->width = plan->width;
        label->height = plan->height;
        label->text_width = plan->text_width;
        label->text_height = plan->text_height;
        dotr_campaign_label_bind(&label->header, &view, owner->font.bank);
    }
    if(pvr_txr_surface_bind(&view, labels + START_OFFSET, 512, 32, 32, PVR_TXR_SURFACE_PAL4BPP,
                            PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -EIO;
    const pvr_txr_surface_t *const surfaces[] = {&owner->surfaces[0], &owner->surfaces[1], &owner->surfaces[2]};
    int status = dotr_campaign_choice_bind(&owner->materials, owner->event, surfaces, owner->font.bank,
                                            &view, owner->start_bank);
    if(status < 0) return status;
    if(pvr_txr_surface_bind(&view, labels + MAPLE_STRIP_OFFSET, 4096, 64, 32,
                            PVR_TXR_SURFACE_ARGB4444, PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -EIO;
    dotr_campaign_label_bind(&owner->materials.buttons, &view, 0);
    return 0;
}

static int load(dotr_campaign_choice_media_t *owner) {
    const unsigned i = owner->next;
    if(i < DOTR_CHOICE_LABELS) {
        const int status = dotr_campaign_label_read(&owner->direct, owner->messages[i],
                                                    &owner->surfaces[i], &owner->backing[i]);
        if(status < 0)
            return status;
        ++owner->next;
        return -EAGAIN;
    }
    if(!owner->labels) {
        owner->labels = pvr_mem_malloc(label_range.stored_bytes);
        if(!owner->labels)
            return -ENOMEM;
    }
    if(!owner->direct.request) {
        const int status = dotr_ready_texture_begin(&owner->direct, "/cd/UI/CAMLABEL.PVR",
            label_range.stored_bytes, &label_range, owner->labels, label_range.stored_bytes);
        return !status || status == -EBUSY ? -EAGAIN : status;
    }
    int status = dotr_ready_texture_poll(&owner->direct, &label_range);
    if(status < 0)
        return status;
    status = bind_labels(owner);
    if(!status)
        owner->ready = true;
    return status == -EAGAIN ? -EIO : status;
}

int dotr_campaign_choice_media_poll(dotr_campaign_choice_media_t *owner, uint32_t medium) {
    if (!owner || !owner->medium || owner->closing)
        return -EINVAL;
    if (owner->failure)
        return owner->failure;
    const int status = owner->medium != medium ? -ESTALE : owner->ready ? 0 : load(owner);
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

int dotr_campaign_choice_media_activate(dotr_campaign_choice_media_t *owner, uint32_t lease, bool use_start) {
    if (!owner || !lease || !find_lease(owner, lease))
        return -ESTALE;
    if (use_start && !owner->start_active) {
        if (pvr_set_pal_entries(owner->start_bank * 16, start_palette, 16) < 0)
            return -EIO;
        owner->start_active = true;
    }
    return dotr_campaign_font_activate(&owner->font);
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
    const int drained = dotr_ready_texture_drain(&owner->direct);
    if(drained < 0)
        return drained;
    for (unsigned i = 0; i < DOTR_CHOICE_LABELS; ++i)
        dotr_ready_texture_release(&owner->surfaces[i], &owner->backing[i]);
    if(owner->labels)
        pvr_mem_free(owner->labels);
    const uint32_t previous_lease = owner->last_lease;
    memset(owner, 0, sizeof(*owner));
    owner->last_lease = previous_lease;
    return 0;
}
