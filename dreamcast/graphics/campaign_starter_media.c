#include "campaign_starter_media.h"
#include "gallery_window.h"
#include "ready_texture_read.h"

#include <errno.h>
#include <string.h>

#include "campaign_starter_ranges.generated.h"

typedef struct {
    uint16_t row;
    dotr_model_extent_t extent;
    uint16_t width, height, text_width, text_height;
} starter_stats_asset_t;
#include "campaign_starter_stats.generated.h"

enum {
    STARTER_DIGITS, STARTER_GUIDANCE, STARTER_FIRST_NAME,
    ALLEGIANCE_TOP = STARTER_FIRST_NAME + DOTR_STARTER_CARDS, ALLEGIANCE_BOTTOM,
};


static const dotr_model_extent_t *portrait_extent(unsigned row) {
    for(size_t i = 0; i < sizeof(starter_portraits) / sizeof(*starter_portraits); ++i)
        if(starter_portraits[i].row == row)
            return &starter_portraits[i].extent;
    return NULL;
}

static int prepare_card(dotr_campaign_starter_media_t *owner, void *staging,
                        size_t capacity, dotr_model_verify_t verify) {
    const unsigned slot = owner->next;
    const unsigned row = owner->offer.rows[slot];
    const dotr_model_extent_t *extent = portrait_extent(row);
    dotr_duel_card_material_t material;
    int status = dotr_duel_capture_starter_material(row, &material);
    if(status < 0)
        return status;

    const dotr_duel_small_card_key_t key = dotr_duel_card_make_key(&material, owner->medium, row);
    status = dotr_duel_field_card_prepare(&owner->cards, &key, &material, false, verify);
    if(status < 0)
        return status;
    if(!owner->transfer) {
        status = dotr_model_begin(&owner->reader, "DATA/PICTURE.VQ", DOTR_GALLERY_FILE_BYTES,
                                  extent, staging, capacity, verify, &owner->transfer);
        if(status < 0)
            return status;
    }
    const void *art;
    size_t bytes;
    status = dotr_model_poll(&owner->reader, owner->transfer);
    if(status != 0)
        return status;
    status = dotr_model_acquire(&owner->reader, owner->transfer, &art, &bytes);
    if(status != 0)
        return status;
    const dotr_duel_card_art_view_t picture = {art, bytes, row};
    status = dotr_duel_field_card_publish(&owner->cards, &material, &picture, &owner->loans[slot]);
    const int retired = dotr_model_release(&owner->reader, owner->transfer);
    if(retired < 0)
        return retired;
    owner->transfer = 0;
    if(status < 0)
        return status;
    dotr_campaign_starter_binding_t *binding = &owner->bindings[slot];
    binding->row = row;
    return dotr_duel_card_bind_field(&binding->texture, owner->loans[slot].surface,
                                    PVR_LIST_TR_POLY, false);
}

static int prepare_label(dotr_campaign_starter_media_t *owner, unsigned palette) {
    const unsigned slot = owner->next_label;
    dotr_campaign_starter_tile_t *label = &owner->labels[slot];
    static const uint16_t messages[DOTR_STARTER_LABELS] = {
        [STARTER_GUIDANCE] = 0xff, [ALLEGIANCE_TOP] = 0x100, [ALLEGIANCE_BOTTOM] = 0x101,
    };
    const unsigned message = messages[slot];
    const starter_stats_asset_t *asset = NULL;
    if(!message) {
        const unsigned row = slot == STARTER_DIGITS ? UINT16_MAX : owner->offer.rows[slot - STARTER_FIRST_NAME];
        for(size_t i = 0; i < sizeof(starter_stats_assets) / sizeof(*starter_stats_assets); ++i) {
            if(starter_stats_assets[i].row == row) {
                asset = &starter_stats_assets[i];
                break;
            }
        }
        if(!asset)
            return -ENOENT;
        label->shape = (dotr_campaign_label_shape_t){asset->width, asset->height,
                                                   asset->text_width, asset->text_height};
    } else {
        const int status = dotr_campaign_label_shape(message, &label->shape);
        if(status < 0)
            return status;
    }
    pvr_txr_surface_t *surface = &owner->label_surfaces[slot];
    pvr_ptr_t *backing = &owner->label_backing[slot];
    int status;
    if(message) {
        status = dotr_campaign_label_read(&owner->direct, message, surface, backing);
    } else {
        if(!surface->vram) {
            status = dotr_ready_texture_alloc(surface, backing, label->shape.width, label->shape.height,
                                               PVR_TXR_SURFACE_PAL4BPP, &asset->extent);
            if(status < 0)
                return status;
        }
        status = dotr_ready_texture_step(&owner->direct, "/cd/UI/CAMSTAT.AFS", STARTER_STATS_FILE_BYTES,
                                          &asset->extent, surface, 0);
    }
    if(status == 0)
        dotr_campaign_label_bind(&label->header, surface, palette);
    return status;
}

int dotr_campaign_starter_stats_materials(const dotr_campaign_starter_media_t *owner,
    const dotr_campaign_choice_materials_t *choice, const dotr_campaign_starter_stats_t *frame,
    dotr_campaign_starter_stats_materials_t *out) {
    if(!owner || !choice || !frame || !out || frame->slot >= DOTR_STARTER_CARDS)
        return -EINVAL;
    if(owner->next_label != DOTR_STARTER_LABELS ||
       owner->offer.rows[frame->slot] != frame->row || owner->offer.decks[frame->slot] != frame->deck)
        return -ESTALE;
    *out = (dotr_campaign_starter_stats_materials_t){
        .caption = {
            [DOTR_STARTER_CONFIRM] = {choice->header[DOTR_CHOICE_CONFIRM], choice->shape[DOTR_CHOICE_CONFIRM]},
            [DOTR_STARTER_GUIDANCE] = owner->labels[STARTER_GUIDANCE],
        },
        .start = {choice->start, {32, 32, 19, 18}},
        .digits = owner->labels[STARTER_DIGITS],
        .leader = owner->labels[STARTER_FIRST_NAME + frame->slot],
        .leader_row = frame->row,
    };
    return 0;
}

/* Return from a completed side has no card offers. Only the two faction
 * captions are sampled. The normal carousel has already read them. */
int dotr_campaign_allegiance_prepare(dotr_campaign_starter_media_t *owner,
    uint32_t medium, unsigned palette) {
    if(!owner || !medium || palette >= 64) return -EINVAL;
    if(!owner->medium) {
        owner->medium = medium;
        owner->next_label = ALLEGIANCE_TOP;
    }
    if(owner->medium != medium) return -ESTALE;
    if(owner->failure) return owner->failure;
    if(owner->next_label < ALLEGIANCE_TOP) return -EBUSY;
    while(owner->next_label < DOTR_STARTER_LABELS) {
        int rc = prepare_label(owner, palette);
        if(rc) return rc == -EAGAIN ? rc : (owner->failure = rc);
        ++owner->next_label;
    }
    return 0;
}

int dotr_campaign_allegiance_materials(const dotr_campaign_starter_media_t *owner,
    const dotr_campaign_choice_materials_t *common, dotr_campaign_choice_materials_t *out) {
    if(!owner || !common || !out)
        return -EINVAL;
    if(owner->next_label != DOTR_STARTER_LABELS || common->event != 0x2742)
        return -ESTALE;
    *out = *common;
    out->event = 0x276a;
    out->header[DOTR_CHOICE_TOP] = owner->labels[ALLEGIANCE_TOP].header;
    out->shape[DOTR_CHOICE_TOP] = owner->labels[ALLEGIANCE_TOP].shape;
    out->header[DOTR_CHOICE_BOTTOM] = owner->labels[ALLEGIANCE_BOTTOM].header;
    out->shape[DOTR_CHOICE_BOTTOM] = owner->labels[ALLEGIANCE_BOTTOM].shape;
    return 0;
}

int dotr_campaign_starter_media_prepare(dotr_campaign_starter_media_t *owner,
    const dotr_campaign_starter_offer_t *offer, uint32_t medium,
    void *staging, size_t capacity, unsigned palette, dotr_model_verify_t verify) {
    if(!owner || !offer || !medium || !staging || ((uintptr_t)staging & 31u) ||
       capacity < DOTR_GALLERY_ROW_BYTES || palette >= 64 || !verify)
        return -EINVAL;
    if(!owner->medium) {
        for(unsigned i = 0; i < DOTR_STARTER_CARDS; ++i) {
            const dotr_model_extent_t *extent = portrait_extent(offer->rows[i]);
            if(!extent || extent->offset != offer->rows[i] * DOTR_GALLERY_ROW_BYTES ||
               extent->logical_bytes != DOTR_GALLERY_ROW_BYTES ||
               extent->stored_bytes != DOTR_GALLERY_ROW_BYTES)
                return -EBADMSG;
        }
        const int status = dotr_duel_field_card_media_open(&owner->cards, DOTR_STARTER_CARDS);
        if(status < 0)
            return status;
        owner->offer = *offer;
        owner->medium = medium;
    } else if(medium != owner->medium || memcmp(&owner->offer, offer, sizeof(*offer))) {
        return -ESTALE;
    }

    if(owner->failure)
        return owner->failure;
    while(owner->next < DOTR_STARTER_CARDS) {
        const int status = prepare_card(owner, staging, capacity, verify);
        if(status < 0)
            return status == -EAGAIN ? status : (owner->failure = status);
        ++owner->next;
    }
    while(owner->next_label < DOTR_STARTER_LABELS) {
        const int status = prepare_label(owner, palette);
        if(status < 0)
            return status == -EAGAIN ? status : (owner->failure = status);
        ++owner->next_label;
    }
    return 0;
}

int dotr_campaign_starter_media_close(dotr_campaign_starter_media_t *owner) {
    if(!owner)
        return -EINVAL;
    if(!owner->medium)
        return 0;
    const int drained = dotr_ready_texture_drain(&owner->direct);
    if(drained < 0)
        return drained;
    if(owner->transfer) {
        int status;
        if(owner->reader.leased) {
            status = dotr_model_release(&owner->reader, owner->transfer);
        } else {
            status = dotr_model_cancel(&owner->reader, owner->transfer);
            if(status < 0 && status != -EALREADY && status != -EBUSY)
                return status;
            status = dotr_model_discard(&owner->reader, owner->transfer);
        }
        if(status < 0)
            return status == -EBUSY ? -EAGAIN : status;
        owner->transfer = 0;
    }
    for(unsigned i = 0; i < DOTR_STARTER_CARDS; ++i) {
        if(owner->loans[i].session) {
            const int status = dotr_duel_field_card_release(&owner->cards, &owner->loans[i]);
            if(status < 0)
                return status;
        }
    }
    const int status = dotr_duel_field_card_close(&owner->cards);
    if(status == 0) {
        for(unsigned i = 0; i < DOTR_STARTER_LABELS; ++i)
            dotr_ready_texture_release(&owner->label_surfaces[i], &owner->label_backing[i]);
        memset(owner, 0, sizeof(*owner));
    }
    return status;
}
