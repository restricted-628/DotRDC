#include "practice_c603.h"
#include "practice_effect_order.h"
#include "dreamcast/geom_transform.h"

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

static void emit(const dotr_c603_quad_t *quad, unsigned width, unsigned height,
                 const float *projected_q) {
    const bool ordered = projected_q != NULL;
    dotr_practice_c603_t *capture = active;
    if(!capture || capture->error)
        return;
    if(!quad || !capture->cards->count || quad->gain > 128 ||
       quad->u > 256 - width || quad->v > 368 - height ||
       (capture->count && (capture->keys[0] == UINT16_MAX) != ordered)) {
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
    capture->keys[capture->count++] = ordered ? UINT16_MAX : dotr_effect_ot_key(quad->order);
    const float u_scale = draw->material.large ? 1.0f / 256.0f : (120.0f / 128.0f) / 256.0f;
    const float v_scale = draw->material.large ? 1.0f / 512.0f : (180.0f / 256.0f) / 368.0f;
    const uint32_t alpha = (quad->gain * 255 + 64) >> 7;
    for(unsigned i = 0; i < 4; ++i) {
        corners[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = quad->x[i] * 0x1p-4f - capture->x,
            .y = quad->y[i] * 0x1p-4f - capture->y,
            .z = ordered ? projected_q[i] : 1.0f / quad->view_w[i],
            .u = (quad->u + (i & 1 ? width - 0.5f : 0.5f)) * u_scale,
            .v = (quad->v + (i & 2 ? height - 0.5f : 0.5f)) * v_scale,
            .argb = alpha << 24 | 0xffffffu,
        };
    }
}

void dotr_practice_c603_quad(const dotr_c603_quad_t *quad) {
    emit(quad, 16, 16, NULL);
}

void dotr_practice_c603_tile8(const float *view, const dotr_c603_tile8_t *tile) {
    if(!active || active->error)
        return;
    if(!view || !tile || !active->cards->count || tile->u > 224 || tile->v > 322 ||
       tile->u % 32 || tile->v % 46 || tile->gain > 128) {
        active->error = -ENOTSUP;
        return;
    }
    float points[4][4];
    for(unsigned i = 0; i < 4; ++i) {
        points[i][0] = tile->x + (i & 1 ? tile->half : -tile->half);
        points[i][1] = tile->y + (i & 2 ? -tile->half : tile->half);
        points[i][2] = tile->z;
    }
    dotr_geom_transform_points(points, view, points, 4);
    float projected_q[4];
    dotr_c603_quad_t quad = {.u = tile->u, .v = tile->v, .gain = tile->gain};
    for(unsigned i = 0; i < 4; ++i) {
        float w = points[i][3];
        if(!(w > 0) || !isfinite(w)) return;
        float q = 1.0f / w;
        float x = points[i][0] * q, y = points[i][1] * q, z = points[i][2] * q;
        if(!(x >= 0 && x <= 4095 && y >= 0 && y <= 4095 && z >= 1 && z <= 16777215))
            return;
        quad.x[i] = (uint16_t)(int)(x * 16.0f);
        quad.y[i] = (uint16_t)(int)(y * 16.0f);
        quad.view_w[i] = w;
        projected_q[i] = q;
    }
    emit(&quad, 32, 46, projected_q);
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
    /* The 8x8 producer submitted with a null ordering table. Never
     * reverse equal keys or depth-sort its original row-major stream. */
    if(capture->keys[0] != UINT16_MAX) {
        dotr_effect_order(capture->keys, capture->count, order);
        dotr_effect_permute_quads(header + sizeof(pvr_poly_hdr_t), order, capture->count);
    }
    /* The private card bank installs the header after resolving the
     * exact canvas loan. The renderer never samples a placeholder. */
    memset(header, 0, sizeof(pvr_poly_hdr_t));
    capture->cards->fragments = true;
    capture->span->bytes = capture->start + sizeof(pvr_poly_hdr_t) + capture->count * DOTR_EFFECT_QUAD_BYTES;
    return 0;
}
