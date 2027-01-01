#include "duel_clash_card.h"
#include "duel_hand_media.h"
#include "ready_texture_read.h"
#include "dreamcast/file_disc.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "duel_card_skin_ranges.inc"
#include "duel_card_back_ranges.inc"
#include "hand_base_ranges.inc"
#include "hand_skin.inc"

enum { PALETTE_BYTES = 256 * sizeof(uint32_t) };

_Static_assert(sizeof(hand_base_ranges) / sizeof(hand_base_ranges[0]) == 5 &&
               HAND_BASE_FILE_BYTES == 5 * DOTR_SMALL_CARD_WORDS * sizeof(uint16_t),
               "one blank, two concealed and two campaign backs");

int dotr_duel_hand_media_open(dotr_duel_hand_media_t *owner, unsigned surfaces,
                              uint32_t medium, dotr_gallery_queue_t *pictures,
                              dotr_model_verify_t verify) {
    if(!owner || !medium || !pictures || !pictures->cache ||
       !pictures->cache->native_vq)
        return -EINVAL;
    const int status = dotr_duel_small_card_cache_open(&owner->cache, surfaces);
    if(status < 0)
        return status;
    owner->pictures = pictures;
    owner->verify = verify;
    owner->medium = medium;
    owner->closing = false;
    owner->warmed = false;
    owner->dealt_count = owner->next_dealt = 0;
    owner->warming_picture = false;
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
    int status = dotr_duel_field_card_media_open(&owner->field, surfaces);
    if(!status && !owner->verify) {
        /* No prefetch or bulk clear. A failed allocation just keeps the disc path. */
        struct dotr_duel_frames *frames = malloc(sizeof(*frames));
        if(frames) {
            frames->hand_valid = frames->field_valid = frames->clash_valid = 0;
            owner->field.frames = frames;
        }
    }
    return status;
}

int dotr_duel_hand_media_begin(dotr_duel_hand_media_t *owner,
                               const dotr_duel_card_draw_t *cards, unsigned count,
                               uint32_t back_generation, void *packets, size_t capacity, size_t used) {
    if(!owner || !cards || !packets || count > DOTR_HAND_CARD_COUNT ||
       used > capacity || (((uintptr_t)packets | used) & 31u))
        return -EINVAL;
    if(!owner->medium || owner->closing || owner->active)
        return -EBUSY;
    owner->count = count;
    owner->cards = cards;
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
        const char *path = back ? "UI/DUELBACK.PVR" : "UI/HANDSKIN.BIN";
        const unsigned file_bytes = back ? DUEL_CARD_BACK_FILE_BYTES : HAND_SKIN_BYTES;
        const int status = dotr_model_begin(&owner->reader, path, file_bytes, extent,
                                   owner->field.scratch, DOTR_CARD_SKIN_BYTES, owner->verify, &owner->transfer);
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

static int load_skin(dotr_duel_hand_media_t *owner, bool back, unsigned skin) {
    struct dotr_duel_frames *frames = back ? NULL : owner->field.frames;
    unsigned role = back ? 0 : duel_card_skin_roles[skin];
    const dotr_model_extent_t *extent = back ? &duel_card_back_ranges[1 + skin - 8] : &hand_skins[role];
    if(frames && !owner->transfer && (frames->hand_valid & (1u << role))) {
        memcpy(owner->field.scratch, frames->hand[role], extent->logical_bytes);
        return 0;
    }

    const void *data;
    int status = try_member(owner, back, extent, &data);
    if(status < 0)
        return status;
    /* The owner retains its private scratch while waiting for gallery art.
     * Release the reader before publishing or expanding the indexed bytes. */
    status = release_member(owner);
    if(!status && frames) {
        memcpy(frames->hand[role], owner->field.scratch, extent->logical_bytes);
        frames->hand_valid |= 1u << role;
    }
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
        /* A missed idle hint is not a failure of the next demand read.
         * The ordinary acquire below checks residency and the row CRC. */
        if(owner->warming_picture) {
            owner->warming_picture = false;
            return 0;
        }
        return status;
    }
    return 0;
}

/* After a successful capture, issue at most one missing picture. No new
 * buffer, texture loan, queue or wait. Discard drains this same ticket. */
void dotr_duel_hand_media_hint(dotr_duel_hand_media_t *owner, const uint16_t rows[5], unsigned count) {
    if(owner->active || owner->closing || count > 5) return;
    if(count != owner->dealt_count || memcmp(rows, owner->dealt, count * sizeof(*rows))) {
        memcpy(owner->dealt, rows, count * sizeof(*rows));
        owner->dealt_count = count;
        owner->next_dealt = 0;
    }
    if(finish_picture(owner) || owner->next_dealt == count || !dotr_file_exact_idle()) return;
    while(owner->next_dealt < count) {
        unsigned row = owner->dealt[owner->next_dealt];
        unsigned i = 0;
        for(; i < owner->cache.cache.slot_count; ++i)
            if(owner->cache.slots[i].state == PVR_TXR_RESIDENCY_READY &&
               owner->cache.keys[i].row == row)
                break;
        if(i == owner->cache.cache.slot_count) {
            int rc = dotr_gallery_queue_request(owner->pictures, row);
            if(rc == -EBUSY || rc == -EAGAIN) return;
            if(!rc) {
                owner->reading_picture = owner->warming_picture = true;
                ++owner->next_dealt;
                return;
            }
        }
        ++owner->next_dealt;
    }
}

static int acquire_picture(dotr_duel_hand_media_t *owner, uint16_t row,
                           dotr_gallery_row_t *picture) {
    const int finished = finish_picture(owner);
    if(finished < 0 && !(finished == -EAGAIN && owner->warming_picture))
        return finished;
    /* An idle read only owns its unpublished slot. Consume other verified
     * rows now; on a miss keep the single writer and retry after its callback. */
    const int status = dotr_gallery_acquire(owner->pictures->cache, row, picture);
    if(status != -EAGAIN || finished == -EAGAIN)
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
        const bool override = face && row != material->name - DOTR_FIELD_FIRST_NAME;
        if(override) {
            dotr_gallery_row_t picture;
            status = acquire_picture(owner, row, &picture);
            if(status < 0)
                return status;
            owner->picture_ticket = picture.ticket;
            art = (dotr_duel_card_art_view_t){picture.data, picture.row_bytes, row};
        }
        status = dotr_duel_field_card_publish(&owner->field, material, override ? &art : NULL, loan);
    }
    if(!status)
        ++owner->pending.count;
    const int released = release_picture(owner);
    return released < 0 ? released : status;
}

/* Only the immutable source combinations from capture_card_material.
 * Borrowed backs belong to a different source even with the same skin ID. */
static int direct_base(const dotr_duel_card_material_t *m, bool campaign_backs) {
    if(m->tint_mode > 3 || (m->tint_mode && m->tint[3]) || m->level > 12 ||
       m->attack > 9999 || m->defense > 9999)
        return -1;
    if(m->face == DOTR_CARD_BLANK && m->skin == 7)
        return 0;
    if(m->skin == 8 || m->skin == 9) {
        const int side = m->skin - 8;
        if(m->face == DOTR_CARD_CONCEALED)
            return 1 + side;
        if(m->face == DOTR_CARD_BACK && campaign_backs)
            return 3 + side;
    }
    return -1;
}

static int drop_base(dotr_duel_hand_media_t *owner) {
    if(!owner->reserved)
        return 0;
    int rc = dotr_ready_texture_drain(&owner->direct);
    if(rc < 0)
        return rc;
    if(pvr_txr_residency_abort(&owner->cache.cache, owner->reservation) < 0) {
        owner->cache.unknown = true;
        return -EIO;
    }
    owner->reserved = NULL;
    return 0;
}

/* The immutable capture and pending.count identify one card until the
 * transfer retires and both halves match their digests. */
static int prepare_base(dotr_duel_hand_media_t *owner, unsigned base,
                        const dotr_duel_card_material_t *m, uint32_t source,
                        dotr_duel_small_card_loan_t *loan) {
    dotr_duel_small_card_cache_t *cache = &owner->cache;
    if(!owner->reserved) {
        if(cache->next_id == UINT32_MAX)
            return -EOVERFLOW;
        pvr_txr_surface_t *surface;
        if(pvr_txr_residency_reserve(&cache->cache, cache->next_id + 1, &owner->reservation, &surface) < 0)
            return errno ? -errno : -EIO;
        ++cache->next_id;
        owner->reserved = surface;
        owner->band = 0;
    }
    while(owner->band < 2) {
        const dotr_model_extent_t *extent = &hand_base_ranges[base][owner->band];
        if(extent->stored_bytes != DOTR_CARD_SKIN_BYTES)
            return -EBADMSG;
#ifdef DOTR_SCENE_BANKS
        int rc = dotr_ready_texture_whole(&owner->direct, "/cd/UI/HANDBASE.PVR", HAND_BASE_FILE_BYTES,
            extent, owner->reserved, owner->band * DOTR_CARD_SKIN_BYTES);
#else
        int rc = dotr_ready_texture_band(&owner->direct, "/cd/UI/HANDBASE.PVR", HAND_BASE_FILE_BYTES,
            extent, owner->reserved, owner->band * DOTR_CARD_SKIN_BYTES,
            owner->band == 0 ? &hand_base_ranges[base][1] : NULL);
#endif
        if(rc < 0)
            return rc;
        ++owner->band;
#ifndef DOTR_SCENE_BANKS
        if(owner->direct.request)
            return -EAGAIN;
#endif
        /* Whole-surface DMA has retired both halves. Finish the remaining
         * software validation without deferring publication another turn. */
    }
    if(pvr_txr_residency_publish(&cache->cache, owner->reservation) < 0)
        return errno ? -errno : -EIO;
    cache->keys[owner->reservation.slot] = dotr_duel_card_make_key(m, source, UINT16_MAX);
    *loan = (dotr_duel_small_card_loan_t){
        .surface = owner->reserved, .handle = owner->reservation, .session = cache->session,
    };
    owner->reserved = NULL;
    ++owner->pending.count;
    return 0;
}

/* A clash has two visible faces. Keep the same gallery queue,
 * read the detailed frame and name, and upload into the spare hand slots. A large
 * face has a nonzero name key, so it cannot alias a hand thumbnail. */
static int prepare_clash(dotr_duel_hand_media_t *owner, const dotr_duel_card_material_t *m,
                         dotr_duel_small_card_loan_t *loan) {
    const uint16_t row = m->alternate_picture < DOTR_GALLERY_ROWS ? m->alternate_picture : m->picture;
    if(row >= DOTR_GALLERY_ROWS || (unsigned)(m->name - DOTR_FIELD_FIRST_NAME) >= DOTR_FIELD_NAMES)
        return -EINVAL;
    const dotr_duel_small_card_key_t key = dotr_duel_card_make_key(m, owner->medium, row);
    int status = dotr_hand_slot_find(&owner->cache, &key, loan);
    if(status == -ENOENT) {
        unsigned available = 0;
        for(unsigned i = 0; i < owner->cache.cache.slot_count; ++i)
            available += !owner->cache.slots[i].pin_count;
        if(!available)
            return prepare_field_card(owner, m, row, owner->medium, loan);
        status = dotr_clash_prepare(&owner->field, &key, m, owner->verify);
        if(status < 0)
            return status;
        dotr_gallery_row_t picture;
        status = acquire_picture(owner, row, &picture);
        if(status < 0)
            return status;
        owner->picture_ticket = picture.ticket;
        const dotr_duel_card_art_view_t art = {picture.data, picture.row_bytes, row};
        status = dotr_clash_compose(&owner->field, m, &art);
        const int released = release_picture(owner);
        if(released < 0)
            return released;
        if(status < 0)
            return status;
        status = dotr_hand_slot_publish(&owner->cache, &key, (uint16_t *)owner->field.scratch, loan);
    }
    if(!status)
        ++owner->pending.count;
    return status;
}

static int prepare_card(dotr_duel_hand_media_t *owner, const dotr_duel_card_material_t *m,
                        const dotr_duel_card_skin_view_t backs[2],
                        dotr_duel_small_card_loan_t *loan) {
    /* The save selects the art, not the PS2 preloaded picture list. A cold
     * alternate takes the same queue/retry path as any other gallery row. */
    const uint16_t row = m->face == DOTR_CARD_FACE && m->alternate_picture < DOTR_GALLERY_ROWS
                       ? m->alternate_picture : m->picture;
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
    const int base = direct_base(m, owner->campaign_backs);
    if(base >= 0)
        return prepare_base(owner, base, m, source, loan);
    status = dotr_duel_field_card_hand_canvas(&owner->field);
    if(status < 0)
        return status;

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
            status = load_skin(owner, back, m->skin);
            if(status < 0)
                return status;
            owner->skin_ready = true;
        }
        const uint16_t *palette = back ? owner->back_palette : owner->palette;
        skin = (dotr_duel_card_skin_view_t){owner->field.scratch, palette, m->face, m->skin,
            !back && hand_skins[duel_card_skin_roles[m->skin]].logical_bytes < DOTR_CARD_SKIN_BYTES};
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
    owner->skin_ready = false;
    status = dotr_duel_small_card_cache_acquire(&owner->cache, m, source, row,
                        &skin, face ? &art : NULL, (uint16_t *)owner->field.scratch, loan);
    if(!status)
        ++owner->pending.count;
    const int released_picture = release_picture(owner);
    if(released_picture < 0)
        return released_picture;
    return status;
}

static void end_batch(dotr_duel_hand_media_t *owner) {
    owner->cards = NULL;
    owner->count = 0;
    owner->packets = NULL;
    owner->active = false;
}

int dotr_duel_hand_media_warm(dotr_duel_hand_media_t *owner,
                              dotr_duel_hand_draw_t *scratch,
                              int (*collect)(dotr_duel_hand_draw_t *)) {
    if(!owner || !owner->medium || !collect || !scratch)
        return -EINVAL;
    if(owner->closing || owner->packets)
        return -EBUSY;
    if(owner->warmed)
        return 0;
    if(!owner->active) {
        int status = collect(scratch);
        if(status < 0)
            return status;
        if(scratch->count > DOTR_HAND_CARD_COUNT)
            return -ERANGE;
        owner->cards = scratch->cards;
        owner->count = scratch->count;
        owner->active = true;
    }
    /* Warm the exact same canvas used at the hand's first draw. */
    while(owner->pending.count < owner->count) {
        unsigned i = owner->pending.count;
        dotr_duel_card_material_t base;
        uint32_t offset;
        const dotr_duel_card_material_t *m = dotr_hand_texture(&owner->cards[i], &base, &offset);
        if(m->large || m->face != DOTR_CARD_FACE)
            return -EINVAL;
        int status = prepare_card(owner, m, NULL, &owner->pending.cards[i]);
        if(status < 0)
            return status;
    }
    int status = dotr_duel_hand_media_release(owner, &owner->pending);
    if(!status) {
        end_batch(owner);
        owner->warmed = true;
    }
    return status;
}

/* A clipped card is one header and one strip. Only spend unused cutout
 * space: moving cards, blended edges/tints and effects stay ordered. */
static bool board_cutout(const dotr_duel_card_draw_t *card, const pvr_txr_surface_t *surface,
                         const dotr_field_packet_buffer_t *pt) {
    if(!pt || !card->settled || card->mode != DOTR_CARD_BOARD_DRAW ||
       (card->material.tint_mode && card->material.tint[3]) ||
       surface->format != PVR_TXR_SURFACE_ARGB1555 ||
       card->count < 3 || card->count > DOTR_CARD_CORNERS ||
       pt->bytes > pt->capacity ||
       pt->capacity - pt->bytes < sizeof(pvr_poly_hdr_t) + card->count * sizeof(pvr_vertex_t))
        return false;
    for(unsigned i = 0; i < card->count; ++i)
        if(card->corners[i].argb >> 24 != 255)
            return false;
    return true;
}

int dotr_duel_hand_media_poll(dotr_duel_hand_media_t *owner, uint32_t medium,
                              const dotr_duel_card_skin_view_t backs[2],
                              dotr_duel_hand_frame_t *out, size_t *written,
                              dotr_field_packet_buffer_t *cutout) {
    if(!owner || !out || !written)
        return -EINVAL;
    if(!owner->active || !owner->packets || owner->closing || out->count)
        return -EBUSY;
    if(owner->failure)
        return owner->failure;
    if(medium != owner->medium)
        return owner->failure = -ESTALE;

    /* Reuse a compiled header only within a run of identical, pinned
     * surfaces. Each card still gets its own loan, even on a hit. */
    dotr_duel_card_binding_t binding;
    const pvr_txr_surface_t *bound = NULL;
    uint8_t mode = 0, large = 0;
    while(owner->pending.count < owner->count) {
        const unsigned i = owner->pending.count;
        const dotr_duel_card_draw_t *card = &owner->cards[i];
        dotr_duel_small_card_loan_t *loan = &owner->pending.cards[i];
        dotr_duel_card_material_t base;
        uint32_t offset;
        const dotr_duel_card_material_t *texture = dotr_hand_texture(card, &base, &offset);
        const bool clash = (card->mode & DOTR_CLASH_DETAIL) != 0;
        int status = clash && texture->large && texture->face == DOTR_CARD_FACE
            ? prepare_clash(owner, texture, loan) : prepare_card(owner, texture, backs, loan);
        if(status < 0)
            return status == -EAGAIN ? status : (owner->failure = status);
        const bool pt = board_cutout(card, loan->surface, cutout);
        const pvr_list_t list = pt ? PVR_LIST_PT_POLY : PVR_LIST_TR_POLY;
        if(!bound || bound != loan->surface || mode != card->mode || large != card->material.large ||
           binding.list != list) {
            if(card->mode != DOTR_CARD_BOARD_DRAW) {
                status = dotr_duel_card_bind_effect(&binding, loan->surface, card->material.large,
                                                    card->mode & ~DOTR_CLASH_DETAIL);
            } else if(card->material.large) {
                status = dotr_duel_card_bind_field(&binding, loan->surface, list, true);
            } else {
                status = dotr_duel_card_bind(&binding, loan->surface, false, list, true);
            }
            bound = loan->surface;
            mode = card->mode;
            large = card->material.large;
        }
        binding.offset_rgb = offset;
        if(!status && pt)
            status = dotr_duel_card_append(card, &binding, cutout->packets, cutout->capacity, &cutout->bytes);
        else if(!status)
            status = dotr_duel_card_append(card, &binding, owner->packets, owner->capacity, &owner->written);
        if(status < 0)
            return owner->failure = status;
    }

    *out = owner->pending;
    *written = owner->written;
    owner->pending.count = 0;
    end_batch(owner);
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
    if(owner->cache.unknown)
        return -EBUSY;
    const int dropped = drop_base(owner);
    if(dropped < 0)
        return dropped;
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
    }
    owner->skin_ready = false;
    int status = dotr_duel_field_card_discard(&owner->field);
    if(status < 0)
        return status;
    status = dotr_duel_hand_media_release(owner, &owner->pending);
    if(status < 0)
        return status;
    end_batch(owner);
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
    owner->medium = 0;
    owner->palette_ready = false;
    owner->back_palette_ready = false;
    owner->campaign_backs = false;
    return 0;
}
