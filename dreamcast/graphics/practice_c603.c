#include "practice_c603.h"
#include "practice_effect_order.h"

#include <math.h>

static dotr_practice_c603_t *active;

int dotr_practice_c603_begin(dotr_practice_c603_t *capture, dotr_field_packet_buffer_t *span,
                              dotr_duel_effect_cards_t *cards, float x, float y) {
    if(!capture || !span || !span->packets || !cards || span->bytes > span->capacity)
        return -EINVAL;
    if(active || cards->count)
        return -EBUSY;
    *capture = (dotr_practice_c603_t){.span = span, .cards = cards, .start = span->bytes, .x = x, .y = y};
    active = capture;
    return 0;
}

void dotr_practice_c603_card(const void *source, const void *node, unsigned erase) {
    dotr_practice_c603_t *capture = active;
    if(!capture || capture->error)
        return;
    if(!node || capture->cards->count || erase > 1) {
        capture->error = -ENOTSUP;
        return;
    }
    dotr_duel_card_draw_t *draw = &capture->cards->cards[0];
    *draw = (dotr_duel_card_draw_t){.mode = erase ? DOTR_CARD_EFFECT_ERASE : DOTR_CARD_EFFECT_ADD};
    capture->error = dotr_duel_capture_card_material(source, node, &draw->material);
    if(!capture->error) {
        capture->cards->offset = capture->start;
        capture->cards->count = 1;
    }
}

void dotr_practice_c603_quad(const dotr_c603_quad_t *quad) {
    dotr_practice_c603_t *capture = active;
    if(!capture || capture->error)
        return;
    if(!quad || !capture->cards->count || quad->gain > 128 ||
       quad->u > 240 || quad->v > 352) {
        capture->error = -ENOTSUP;
        return;
    }
    /* Erase uses a zero destination factor. A zero-alpha source still
     * writes there, unlike the later additive phase. */
    const dotr_duel_card_draw_t *draw = &capture->cards->cards[0];
    if(!quad->gain && draw->mode == DOTR_CARD_EFFECT_ADD)
        return;
    const size_t bytes = sizeof(pvr_poly_hdr_t) + (capture->count + 1) * DOTR_EFFECT_QUAD_BYTES;
    if(capture->count == DOTR_C603_COLUMNS * DOTR_C603_ROWS || bytes > capture->span->capacity - capture->start) {
        capture->error = -ENOSPC;
        return;
    }
    for(unsigned i = 0; i < 4; ++i) {
        if(!(quad->view_w[i] > 0.0f) || !isfinite(quad->view_w[i])) {
            capture->error = -ERANGE;
            return;
        }
    }
    uint8_t *base = (uint8_t *)capture->span->packets + capture->start + sizeof(pvr_poly_hdr_t);
    pvr_vertex_t *corners = (void *)(base + capture->count * DOTR_EFFECT_QUAD_BYTES);
    capture->keys[capture->count++] = dotr_effect_ot_key(quad->order);
    const float u_scale = draw->material.large ? 1.0f / 256.0f : (120.0f / 128.0f) / 256.0f;
    const float v_scale = draw->material.large ? 1.0f / 512.0f : (180.0f / 256.0f) / 368.0f;
    const uint32_t alpha = (quad->gain * 255 + 64) >> 7;
    for(unsigned i = 0; i < 4; ++i) {
        corners[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = quad->x[i] * 0x1p-4f - capture->x,
            .y = quad->y[i] * 0x1p-4f - capture->y,
            .z = 1.0f / quad->view_w[i],
            .u = (quad->u + (i & 1 ? 15.5f : 0.5f)) * u_scale,
            .v = (quad->v + (i & 2 ? 15.5f : 0.5f)) * v_scale,
            .argb = alpha << 24 | 0xffffffu,
        };
    }
}

int dotr_practice_c603_finish(dotr_practice_c603_t *capture, int invocation) {
    if(!capture || capture != active)
        return -ESTALE;
    active = NULL;
    const int error = invocation < 0 ? invocation : capture->error;
    if(error || !capture->count) {
        capture->cards->count = 0;
        return error;
    }

    uint16_t order[DOTR_C603_COLUMNS * DOTR_C603_ROWS];
    uint8_t *header = (uint8_t *)capture->span->packets + capture->start;
    dotr_effect_order(capture->keys, capture->count, order);
    dotr_effect_permute_quads(header + sizeof(pvr_poly_hdr_t), order, capture->count);
    /* The private card bank installs the header after resolving the
     * exact canvas loan. The renderer never samples a placeholder. */
    memset(header, 0, sizeof(pvr_poly_hdr_t));
    capture->cards->fragments = true;
    capture->span->bytes = capture->start + sizeof(pvr_poly_hdr_t) + capture->count * DOTR_EFFECT_QUAD_BYTES;
    return 0;
}
