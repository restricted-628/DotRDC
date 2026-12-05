#include "campaign_name_media.h"

#include <errno.h>
#include <string.h>

enum { NAME_SCRATCH = 16384, TILE_FILE_BYTES = 18432 };

static const dotr_model_extent_t tile_ranges[] = {
    { 0, 2048, 2048, { 0x5a, 0x43, 0xab, 0x7f, 0xf6, 0x41, 0xd4, 0xbd, 0x3c, 0x50, 0x54, 0x22, 0x27, 0xe8, 0x78, 0x70, 0x01, 0xfd, 0xdf, 0x64, 0xec, 0xd0, 0xce, 0xab, 0x3d, 0x8c, 0x0a, 0x65, 0xae, 0xd0, 0x32, 0x6d } },
    { 2048, 16384, 16384, { 0x6e, 0x3f, 0xd0, 0x1a, 0x1e, 0xf6, 0x4d, 0xad, 0x6d, 0x89, 0xae, 0xec, 0xaf, 0x93, 0xc5, 0x55, 0x23, 0x91, 0x96, 0x8a, 0x80, 0x0f, 0x88, 0x44, 0x72, 0x8c, 0x72, 0x36, 0xc3, 0x21, 0x89, 0x3c } },
};

int dotr_campaign_name_media_begin(dotr_campaign_name_media_t *owner, uint32_t medium,
                                   unsigned font_bank, unsigned tile_bank, void *scratch) {
    if (!owner || !medium || !scratch || (uintptr_t)scratch & 31u ||
        font_bank >= 64 || tile_bank >= 4 ||
        (font_bank / 16 == tile_bank && font_bank % 16 < 13))
        return -EINVAL;
    if (owner->medium)
        return -EBUSY;

    unsigned width, height;
    dotr_name_font_dimensions(&width, &height);
    if (pvr_txr_surface_alloc(&owner->font, width, height, PVR_TXR_SURFACE_PAL4BPP,
                              PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return -ENOMEM;
    if (pvr_txr_surface_alloc(&owner->tiles, DOTR_NAME_TILE_SIDE, DOTR_NAME_TILE_SIDE,
                              PVR_TXR_SURFACE_PAL8BPP, PVR_TXR_SURFACE_TWIDDLED, false) < 0) {
        pvr_txr_surface_release(&owner->font);
        return -ENOMEM;
    }
    owner->medium = medium;
    owner->font_bank = font_bank;
    owner->tile_bank = tile_bank;
    owner->scratch = scratch;
    return 0;
}

static int copy_chunk(dotr_campaign_name_media_t *owner, const void *data, size_t bytes,
                      unsigned font_count) {
    if (owner->step == 0 || owner->step == font_count) {
        const bool font = owner->step == 0;
        if (bytes != DOTR_MODEL_SECTOR_BYTES)
            return -EBADMSG;
        memcpy(font ? owner->font_palette : owner->tile_palette, data,
               font ? sizeof(owner->font_palette) : sizeof(owner->tile_palette));
        return 0;
    }

    const bool font = owner->step < font_count;
    const dotr_model_extent_t *range = font ? dotr_name_font_extent(owner->step) :
                                             &tile_ranges[owner->step - font_count];
    if (bytes != range->logical_bytes || range->offset < DOTR_MODEL_SECTOR_BYTES)
        return -EBADMSG;
    const int status = pvr_txr_surface_upload_part(font ? &owner->font : &owner->tiles,
                                  range->offset - DOTR_MODEL_SECTOR_BYTES, data, bytes, PVR_TXR_TRANSFER_CPU);
    return status < 0 ? -EIO : 0;
}

static int prepare(dotr_campaign_name_media_t *owner, dotr_model_verify_t verify) {
    const unsigned font_count = dotr_name_font_members();
    int status;
    if (!owner->request) {
        if (owner->step < font_count)
            status = dotr_name_font_begin(&owner->reader, owner->step, owner->scratch,
                                          NAME_SCRATCH, verify, &owner->request);
        else
            status = dotr_model_begin(&owner->reader, "UI/NAMETILE.PVR", TILE_FILE_BYTES,
                                      &tile_ranges[owner->step - font_count], owner->scratch,
                                      NAME_SCRATCH, verify, &owner->request);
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
    const int copied = copy_chunk(owner, data, bytes, font_count);
    status = dotr_model_release(&owner->reader, owner->request);
    if (status < 0)
        return -EIO;
    owner->request = 0;
    owner->held = false;
    if (copied < 0)
        return copied;
    if (++owner->step != font_count + 2)
        return -EAGAIN;

    status = dotr_name_font_bind(&owner->font_header, &owner->font, owner->font_bank);
    if (status == 0)
        status = dotr_name_tiles_bind(&owner->tile_header, &owner->tiles, owner->tile_bank);
    if (status < 0)
        return status;
    owner->ready = true;
    return 0;
}

int dotr_campaign_name_media_poll(dotr_campaign_name_media_t *owner, uint32_t medium,
                                   dotr_model_verify_t verify) {
    if (!owner || !verify)
        return -EINVAL;
    if (!owner->medium || owner->closing)
        return -ENOENT;
    if (owner->failure)
        return owner->failure;
    const int status = owner->medium != medium ? -ESTALE :
                       owner->ready ? 0 : prepare(owner, verify);
    if (status < 0 && status != -EAGAIN)
        owner->failure = status;
    return status;
}

static uint32_t *find_lease(dotr_campaign_name_media_t *owner, uint32_t lease) {
    for (unsigned i = 0; i < 3; ++i)
        if (owner->leases[i] == lease)
            return &owner->leases[i];
    return NULL;
}

int dotr_campaign_name_media_acquire(dotr_campaign_name_media_t *owner, uint32_t medium, uint32_t *lease) {
    if (!owner || !lease || !owner->medium || owner->closing)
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
    return 0;
}

int dotr_campaign_name_media_activate(dotr_campaign_name_media_t *owner, uint32_t lease) {
    if (!owner || !lease || !find_lease(owner, lease))
        return -EINVAL;
    if (owner->active)
        return 0;
    /* NAMETILE reads the digest-pinned 0..200 index set. Leave 208..255
     * free for the font, dialogue and Start when they share this bank. */
    const unsigned count = owner->font_bank / 16 == owner->tile_bank ? 208 : 256;
    if (pvr_set_pal_entries(owner->tile_bank * 256, owner->tile_palette, count) < 0 ||
        pvr_set_pal_entries(owner->font_bank * 16, owner->font_palette, 16) < 0)
        return -EIO;
    owner->active = true;
    return 0;
}

int dotr_campaign_name_media_release(dotr_campaign_name_media_t *owner, uint32_t lease) {
    if (!owner || !lease)
        return -EINVAL;
    uint32_t *entry = find_lease(owner, lease);
    if (!entry)
        return -ESTALE;
    *entry = 0;
    return 0;
}

int dotr_campaign_name_media_close(dotr_campaign_name_media_t *owner) {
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
            if (!owner->cancel_requested) {
                status = dotr_model_cancel(&owner->reader, owner->request);
                if (status < 0 && status != -EALREADY)
                    return status;
                owner->cancel_requested = true;
            }
            status = dotr_model_discard(&owner->reader, owner->request);
        }
        if (status < 0)
            return status == -EBUSY ? -EAGAIN : status;
    }
    pvr_txr_surface_release(&owner->tiles);
    pvr_txr_surface_release(&owner->font);
    const uint32_t last_lease = owner->last_lease;
    memset(owner, 0, sizeof(*owner));
    owner->last_lease = last_lease;
    return 0;
}
