#include "practice_c605_flakes.h"
#include "effect_packet_move.h"
#include "dreamcast/c605_flake.h"
#include "dreamcast/c605_card.h"

#include <errno.h>
#include <math.h>
#include <string.h>

static dotr_practice_c605_flakes_t *active;

int dotr_practice_c605_flakes_bind(dotr_practice_c605_materials_t *out,
                                   const pvr_txr_surface_t *defeat) {
    if(!out || !defeat)
        return -EINVAL;
    if(!defeat->vram || defeat->width != 128 || defeat->height != 64 ||
       defeat->format != PVR_TXR_SURFACE_ARGB1555 || defeat->layout != PVR_TXR_SURFACE_TWIDDLED ||
       defeat->mipmapped || defeat->byte_size != 16384 || defeat->capacity < defeat->byte_size)
        return -EBADMSG;
    const uint32_t format = pvr_txr_surface_pvr_format(defeat);
    if(format == UINT32_MAX)
        return -EBADMSG;
    for(unsigned i = 0; i < 8; ++i) {
        /* Morton order stores each aligned 32x32 region contiguously. */
        const unsigned offset = ((i & 3u) * 2 + (i >> 2)) * 2048;
        pvr_sprite_cxt_t c;
        pvr_sprite_cxt_txr(&c, PVR_LIST_TR_POLY, format, 32, 32,
                          (uint8_t *)defeat->vram + offset, PVR_FILTER_BILINEAR);
        c.gen.culling = PVR_CULLING_NONE;
        c.gen.fog_type = PVR_FOG_DISABLE;
        c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
        c.depth.write = PVR_DEPTHWRITE_DISABLE;
        c.blend.src = PVR_BLEND_SRCALPHA;
        c.blend.dst = PVR_BLEND_ONE;
        c.txr.env = PVR_TXRENV_MODULATEALPHA;
        c.txr.uv_clamp = PVR_UVCLAMP_UV;
        pvr_sprite_compile(&out->cells[i], &c);
    }

    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, format, 128, 64, defeat->vram, PVR_FILTER_BILINEAR);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_ONE;
    c.txr.env = PVR_TXRENV_MODULATEALPHA;
    c.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(&out->flame, &c);
    return 0;
}

int dotr_practice_c605_flakes_begin(dotr_practice_c605_flakes_t *capture,
                                    const dotr_practice_c605_materials_t *materials,
                                    dotr_field_packet_buffer_t *span, float origin_x, float origin_y) {
    if(!capture || !materials || !span || !span->packets || span->bytes > span->capacity ||
       (((uintptr_t)span->packets | span->bytes) & 31u) || !isfinite(origin_x) || !isfinite(origin_y))
        return -EINVAL;
    if(active)
        return -EBUSY;
    const size_t end_offset = span->capacity & ~(size_t)31;
    uint8_t *end = (uint8_t *)span->packets + end_offset;
    *capture = (dotr_practice_c605_flakes_t){
        .materials = materials, .span = span, .next = end, .end = end,
        .remaining = end_offset - span->bytes, .original_bytes = span->bytes,
        .origin_x = origin_x, .origin_y = origin_y,
    };
    active = capture;
    return 0;
}

_Static_assert(sizeof(pvr_sprite_hdr_t) == sizeof(pvr_poly_hdr_t), "TA header size");

static uint32_t additive_white(unsigned gain) {
    return (((gain * 255 + 64) >> 7) << 24) | 0xffffff;
}

static void prepend_header(dotr_practice_c605_flakes_t *capture) {
    capture->next -= sizeof(pvr_sprite_hdr_t);
    if(capture->run == C605_FLAME_RUN) {
        memcpy(capture->next, &capture->materials->flame, sizeof(pvr_poly_hdr_t));
    } else {
        pvr_sprite_hdr_t *header = (void *)capture->next;
        *header = capture->materials->cells[capture->cell];
        header->argb = additive_white(capture->gain);
    }
    capture->remaining -= sizeof(pvr_sprite_hdr_t);
}

void dotr_practice_c605_flake(const dotr_c605_flake_t *flake) {
    dotr_practice_c605_flakes_t *capture = active;
    if(!capture || capture->error)
        return;
    if(!flake || flake->cell >= 8 || flake->gain > 128 || capture->count == 512) {
        capture->error = -ENOTSUP;
        return;
    }
    if(!flake->gain || flake->left == flake->right || flake->top == flake->bottom)
        return;
    if(flake->left > flake->right || flake->top > flake->bottom) {
        capture->error = -ENOTSUP;
        return;
    }

    /* Source primitives prepend to the zero OT key. Build backward to
     * retain order, sharing state only across adjacent equal sprites. */
    const bool change = capture->run == C605_FLAME_RUN ||
        (capture->run == C605_FLAKE_RUN &&
         (capture->cell != flake->cell || capture->gain != flake->gain));
    if(capture->remaining < sizeof(pvr_sprite_txr_t) + (1 + change) * sizeof(pvr_sprite_hdr_t)) {
        capture->error = -ENOSPC;
        return;
    }
    if(change)
        prepend_header(capture);
    capture->run = C605_FLAKE_RUN;
    capture->cell = flake->cell;
    capture->gain = flake->gain;
    capture->next -= sizeof(pvr_sprite_txr_t);
    capture->remaining -= sizeof(pvr_sprite_txr_t);
    ++capture->count;
    const float left = flake->left * 0x1p-4f - capture->origin_x;
    const float right = flake->right * 0x1p-4f - capture->origin_x;
    const float top = flake->top * 0x1p-4f - capture->origin_y;
    const float bottom = flake->bottom * 0x1p-4f - capture->origin_y;
    const float depth = 0xffffff * 0x1p-24f;
    pvr_sprite_txr_t *sprite = (void *)capture->next;
    *sprite = (pvr_sprite_txr_t){
        .flags = PVR_CMD_VERTEX_EOL,
        .ax = left, .ay = bottom, .az = depth,
        .bx = left, .by = top, .bz = depth,
        .cx = right, .cy = top, .cz = depth,
        .dx = right, .dy = bottom,
        .auv = PVR_PACK_16BIT_UV(0.0f, 1.0f), .buv = PVR_PACK_16BIT_UV(0.0f, 0.0f),
        .cuv = PVR_PACK_16BIT_UV(1.0f, 0.0f),
    };
}

void dotr_practice_c605_flame(const dotr_c605_flame_t *flame) {
    dotr_practice_c605_flakes_t *capture = active;
    if(!capture || capture->error)
        return;
    if(!flame || flame->u > 96 || flame->u % 24 ||
       (flame->v != 0 && flame->v != 32) || flame->gain > 128 || capture->flames == 32) {
        capture->error = -ENOTSUP;
        return;
    }
    if(!flame->gain)
        return;
    const bool change = capture->run == C605_FLAKE_RUN;
    if(capture->remaining < 4 * sizeof(pvr_vertex_t) + (1 + change) * sizeof(pvr_poly_hdr_t)) {
        capture->error = -ENOSPC;
        return;
    }
    if(change)
        prepend_header(capture);
    capture->run = C605_FLAME_RUN;
    capture->next -= 4 * sizeof(pvr_vertex_t);
    capture->remaining -= 4 * sizeof(pvr_vertex_t);
    ++capture->flames;
    pvr_vertex_t *vertices = (void *)capture->next;
    for(unsigned i = 0; i < 4; ++i) {
        vertices[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = flame->x[i] * 0x1p-4f - capture->origin_x,
            .y = flame->y[i] * 0x1p-4f - capture->origin_y,
            .z = 0xffffff * 0x1p-24f,
            .u = (flame->u + (i & 1 ? 23.5f : 0.5f)) / 128.0f,
            .v = (flame->v + (i & 2 ? 31.5f : 0.5f)) / 64.0f,
            .argb = additive_white(flame->gain),
        };
    }
}

int dotr_practice_c605_capture_cards(dotr_practice_c605_flakes_t *capture, dotr_duel_effect_cards_t *cards) {
    if(!capture || capture != active || !cards)
        return -EINVAL;
    if(capture->cards || cards->count)
        return -EBUSY;
    cards->offset = capture->original_bytes;
    capture->cards = cards;
    return 0;
}

void dotr_practice_c605_card(const void *source, const void *node, const dotr_c605_erase_t *erase) {
    dotr_practice_c605_flakes_t *capture = active;
    if(!capture || capture->error)
        return;
    if(!capture->cards || !node || capture->cards->count >= DOTR_CLASH_CARD_COUNT) {
        capture->error = -ENOTSUP;
        return;
    }
    dotr_duel_effect_cards_t *cards = capture->cards;
    dotr_duel_card_draw_t *draw = &cards->cards[cards->count];
    if(!erase) {
        const int result = dotr_duel_capture_effect_card_draw(source, node, draw);
        if(result < 0) {
            capture->error = result;
        } else if(result > 0) {
            draw->mode = DOTR_CARD_EFFECT_DRAW;
            ++cards->count;
        }
        return;
    }
    if(erase->rows > 368 || erase->gain > 128) {
        capture->error = -ENOTSUP;
        return;
    }
    const int result = dotr_duel_capture_card_material(source, node, &draw->material);
    if(result < 0 || !draw->material.large) {
        capture->error = result < 0 ? result : -ENOTSUP;
        return;
    }
    /* Source strip is TL/TR/BL/BR. Store its fan boundary for the card
     * writer, with the same inclusive sampler bounds and forced depth. */
    static const unsigned order[4] = {0, 1, 3, 2};
    /* Zero rows produces (-1 * 16) in the GS 14-bit UV field. The card
     * writer applies the original content clamp before sampling. */
    const float bottom_v = erase->rows ? erase->rows - 1.0f : 1023.0f;
    for(unsigned i = 0; i < 4; ++i) {
        const unsigned j = order[i];
        draw->corners[i] = (dotr_duel_card_corner_t){
            .x = erase->x[j] * 0x1p-4f - capture->origin_x,
            .y = erase->y[j] * 0x1p-4f - capture->origin_y,
            .reciprocal_w = 0xffffff * 0x1p-24f,
            .u = j & 1 ? 255.0f : 0.0f, .v = j & 2 ? bottom_v : 0.0f,
            .argb = additive_white(erase->gain),
        };
    }
    draw->count = 4;
    draw->mode = DOTR_CARD_EFFECT_ERASE;
    ++cards->count;
}

int dotr_practice_c605_flakes_finish(dotr_practice_c605_flakes_t *capture, int invocation) {
    if(!capture || capture != active)
        return -ESTALE;
    active = NULL;
    dotr_field_packet_buffer_t *span = capture->span;
    const int status = invocation < 0 ? invocation : capture->error ? capture->error :
                       span->bytes != capture->original_bytes ? -ESTALE : 0;
    if(status < 0) {
        if(capture->cards)
            capture->cards->count = 0;
        return status;
    }
    if(capture->run != C605_NO_RUN) {
        prepend_header(capture);
        const size_t bytes = capture->end - capture->next;
        dotr_packet_move((uint8_t *)span->packets + span->bytes, capture->next, bytes);
        span->bytes += bytes;
    }
    return 0;
}
