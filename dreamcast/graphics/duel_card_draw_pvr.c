#include "duel_card_draw_pvr.h"
#include "duel_large_card_canvas.h"

#include <errno.h>
#include <string.h>

static int bind_card(dotr_duel_card_binding_t *out, const pvr_txr_surface_t *canvas,
                     bool large, bool field, pvr_list_t list, bool depth_write, pvr_blend_mode_t effect_dst,
                     bool foreground) {
    if(!out || !canvas || !canvas->vram || (list != PVR_LIST_PT_POLY && list != PVR_LIST_TR_POLY))
        return -EINVAL;
    const unsigned width = field ? DOTR_FIELD_CARD_WIDTH : large ? 256 : 128;
    const unsigned height = field ? DOTR_FIELD_CARD_HEIGHT : large ? 512 : 256;
    if(canvas->width != width || canvas->height != height ||
       (canvas->format != PVR_TXR_SURFACE_ARGB1555 && canvas->format != PVR_TXR_SURFACE_ARGB4444))
        return -ENOTSUP;

    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context, list, pvr_txr_surface_pvr_format(canvas), width, height,
                     canvas->vram, PVR_FILTER_BILINEAR);
    if(effect_dst != PVR_BLEND_INVSRCALPHA) {
        context.blend.src = PVR_BLEND_SRCALPHA;
        context.blend.dst = effect_dst;
    }
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.fog_type = PVR_FOG_DISABLE;
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    context.txr.env = PVR_TXRENV_MODULATEALPHA;
    context.depth.comparison = foreground ? PVR_DEPTHCMP_ALWAYS : PVR_DEPTHCMP_GEQUAL;
    context.depth.write = depth_write ? PVR_DEPTHWRITE_ENABLE : PVR_DEPTHWRITE_DISABLE;
    const dotr_duel_card_binding_t next = {
        .inv_width = 1.0f / (large ? 256 : 128), .inv_height = 1.0f / (large ? 512 : 256),
        .content_width = large ? 256 : 120, .content_height = large ? 368 : 180,
        .list = list,
    };
    *out = next;
    pvr_poly_compile(&out->header, &context);
    return 0;
}

int dotr_duel_card_bind(dotr_duel_card_binding_t *out, const pvr_txr_surface_t *canvas,
                       bool large, pvr_list_t list, bool depth_write) {
    return bind_card(out, canvas, large, false, list, depth_write, PVR_BLEND_INVSRCALPHA, false);
}

int dotr_duel_card_bind_field(dotr_duel_card_binding_t *out, const pvr_txr_surface_t *canvas,
                             pvr_list_t list, bool depth_write) {
    return bind_card(out, canvas, true, true, list, depth_write, PVR_BLEND_INVSRCALPHA, false);
}

int dotr_duel_card_bind_reward(dotr_duel_card_binding_t *out, const pvr_txr_surface_t *canvas) {
    /* Last ordered UI layer: keep perspective W without depth-testing the
     * spinning card against the field, leader or prior UI. */
    return bind_card(out, canvas, true, true, PVR_LIST_TR_POLY, false, PVR_BLEND_INVSRCALPHA, true);
}

int dotr_duel_card_bind_effect(dotr_duel_card_binding_t *out, const pvr_txr_surface_t *canvas,
                              bool large, enum dotr_duel_card_draw_mode mode) {
    if(large && canvas && canvas->width == DOTR_SMALL_CARD_WIDTH &&
       (mode == DOTR_CARD_EFFECT_DRAW || mode == DOTR_CARD_HAND_FOREGROUND ||
        mode == DOTR_CARD_EFFECT_ERASE)) {
        /* A clash face uses a hand slot but keeps full-card coordinates,
         * including the partial strip used as the card burns away. */
        const pvr_blend_mode_t dst = mode == DOTR_CARD_EFFECT_ERASE ? PVR_BLEND_ZERO : PVR_BLEND_INVSRCALPHA;
        int rc = bind_card(out, canvas, false, false, PVR_LIST_TR_POLY, false, dst,
                           mode == DOTR_CARD_HAND_FOREGROUND);
        if(!rc) {
            out->content_width = DOTR_LARGE_CARD_WIDTH;
            out->content_height = DOTR_LARGE_CARD_ROWS;
            out->inv_width = 1.0f / DOTR_LARGE_CARD_WIDTH;
            out->inv_height = 1.0f / DOTR_LARGE_CARD_HEIGHT;
        }
        return rc;
    }
    const pvr_blend_mode_t destination = mode == DOTR_CARD_EFFECT_ERASE ? PVR_BLEND_ZERO : PVR_BLEND_ONE;
    if(mode == DOTR_CARD_EFFECT_DRAW || mode == DOTR_CARD_HAND_FOREGROUND)
        return bind_card(out, canvas, large, large, PVR_LIST_TR_POLY, false, PVR_BLEND_INVSRCALPHA,
                         mode == DOTR_CARD_HAND_FOREGROUND);
    if(mode != DOTR_CARD_EFFECT_ERASE && mode != DOTR_CARD_EFFECT_ADD)
        return -EINVAL;
    return bind_card(out, canvas, large, large, PVR_LIST_TR_POLY, false, destination, false);
}

static float clamp_card_uv(float input, float limit) {
    if(input < 0.0f)
        return 0.0f;
    return input > limit ? limit : input;
}

int dotr_duel_card_append(const dotr_duel_card_draw_t *card,
                          const dotr_duel_card_binding_t *binding,
                          void *packets, size_t capacity, size_t *written) {
    if(!card || !binding || !packets || !written || *written > capacity ||
       (((uintptr_t)packets | *written) & 31u) ||
       card->count > DOTR_CARD_CORNERS ||
       binding->content_width != (card->material.large ? 256 : 120))
        return -EINVAL;
    if(card->count < 3)
        return 0;
    const size_t used = sizeof(binding->header) + card->count * sizeof(pvr_vertex_t);
    if(used > capacity - *written)
        return -ENOSPC;

    _Alignas(32) pvr_vertex_t strip[DOTR_CARD_CORNERS];
    unsigned next_left = 0;
    unsigned next_right = card->count - 1;
    for(unsigned i = 0; i < card->count; ++i) {
        /* Convert the authored convex fan boundary to a single strip,
         * alternating between its two edges after the leading pair. */
        const unsigned index = (i && !(i & 1)) ? next_right-- : next_left++;
        const dotr_duel_card_corner_t *v = &card->corners[index];
        if(!(v->reciprocal_w > 0))
            return -ERANGE;
        if(binding->list == PVR_LIST_PT_POLY && (v->argb >> 24) != 255)
            return -ENOTSUP;
        strip[i] = (pvr_vertex_t){
            .flags = i + 1 == card->count ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = v->x, .y = v->y, .z = v->reciprocal_w,
            .u = clamp_card_uv(v->u, binding->content_width) * binding->inv_width,
            .v = clamp_card_uv(v->v, binding->content_height) * binding->inv_height,
            .argb = v->argb,
            .oargb = binding->offset_rgb,
        };
    }

    uint8_t *out = (uint8_t *)packets + *written;
    memcpy(out, &binding->header, sizeof(binding->header));
    if(binding->offset_rgb)
        ((pvr_poly_hdr_t *)out)->m0.oargb_en = true;
    memcpy(out + sizeof(binding->header), strip, card->count * sizeof(*strip));
    *written += used;
    return 0;
}
