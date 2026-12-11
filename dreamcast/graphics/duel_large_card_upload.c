#include "duel_large_card_upload.h"

#include <errno.h>

int dotr_duel_large_card_upload_begin(dotr_duel_large_card_upload_t *upload, pvr_txr_residency_t *cache,
                                       uint32_t identifier, const dotr_duel_card_material_t *material) {
    if(!upload || !cache || !material || !material->large || !cache->surfaces || !cache->slot_count)
        return -EINVAL;
    if(upload->cache)
        return -EBUSY;
    const pvr_txr_surface_t *prototype = &cache->surfaces[0];
    if(prototype->width != DOTR_LARGE_CARD_WIDTH || prototype->height != DOTR_LARGE_CARD_HEIGHT ||
       prototype->layout != PVR_TXR_SURFACE_TWIDDLED || prototype->format != PVR_TXR_SURFACE_ARGB1555 ||
       prototype->mipmapped || prototype->byte_size != DOTR_LARGE_CARD_WORDS * sizeof(uint16_t))
        return -ENOTSUP;

    if(pvr_txr_residency_reserve(cache, identifier, &upload->handle, &upload->surface) < 0)
        return -errno;
    upload->cache = cache;
    upload->material = *material;
    upload->next_band = 0;
    return 0;
}

int dotr_duel_large_card_upload_band(dotr_duel_large_card_upload_t *upload, unsigned band,
                                      uint16_t *tiles, size_t words, const uint8_t *indices,
                                      size_t bytes, const uint16_t palette[256],
                                      const dotr_duel_card_art_view_t *art,
                                      const dotr_duel_large_card_detail_t *detail) {
    if(!upload || !upload->cache || band != upload->next_band || ((uintptr_t)tiles & 31u))
        return -EINVAL;

    size_t offsets[2];
    int status = dotr_duel_large_card_band(tiles, words, band, indices, bytes, palette,
                                           &upload->material, art, detail, offsets);
    if(status < 0)
        return status;

    const uint8_t *data = (const uint8_t *)tiles;
    for(unsigned i = 0; i < 2; ++i) {
        if(pvr_txr_surface_upload_part(upload->surface, offsets[i], data + i * DOTR_LARGE_CARD_TILE_BYTES,
                                       DOTR_LARGE_CARD_TILE_BYTES, PVR_TXR_TRANSFER_DMA) < 0) {
            status = -errno;
            break;
        }
    }
    if(!status)
        ++upload->next_band;
    return status;
}

int dotr_duel_large_card_upload_publish(dotr_duel_large_card_upload_t *upload,
                                         pvr_txr_residency_handle_t *handle, const pvr_txr_surface_t **surface) {
    if(!upload || !upload->cache || !handle || !surface)
        return -EINVAL;
    if(upload->next_band != DOTR_LARGE_CARD_BANDS)
        return -EAGAIN;
    if(pvr_txr_residency_publish(upload->cache, upload->handle) < 0)
        return -errno;
    *handle = upload->handle;
    *surface = upload->surface;
    *upload = (dotr_duel_large_card_upload_t){0};
    return 0;
}

int dotr_duel_large_card_upload_abort(dotr_duel_large_card_upload_t *upload) {
    if(!upload)
        return -EINVAL;
    if(upload->cache && pvr_txr_residency_abort(upload->cache, upload->handle) < 0)
        return -errno;
    *upload = (dotr_duel_large_card_upload_t){0};
    return 0;
}
