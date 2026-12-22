#include "practice_c604_numeral.h"
#include "effect_packet_move.h"
#include "dreamcast/c604_card.h"
#include "dreamcast/c604_spark.h"
#include "duel_fx_ranges.h"
#include "duel_spark_ranges.h"
#include "duel_numeral_ranges.h"

#include <errno.h>
#include <math.h>
#include <string.h>

static dotr_practice_c604_numeral_t *active;

int dotr_practice_c604_numeral_bind(pvr_poly_hdr_t *out, const pvr_txr_surface_t *surface) {
    if(!out || !surface)
        return -EINVAL;
    if(!surface->vram || surface->width != DOTR_DUEL_NUMERAL_WIDTH ||
       surface->height != DOTR_DUEL_NUMERAL_HEIGHT || surface->format != PVR_TXR_SURFACE_PAL4BPP ||
       surface->layout != PVR_TXR_SURFACE_TWIDDLED || surface->mipmapped)
        return -EBADMSG;
    const uint32_t format = pvr_txr_surface_pvr_format(surface);
    if(format == UINT32_MAX)
        return -EBADMSG;
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, format | PVR_TXRFMT_4BPP_PAL(DOTR_DUEL_NUMERAL_PALETTE_BANK),
                    DOTR_DUEL_NUMERAL_WIDTH, DOTR_DUEL_NUMERAL_HEIGHT, surface->vram, PVR_FILTER_NONE);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_INVSRCALPHA;
    c.txr.env = PVR_TXRENV_MODULATEALPHA;
    c.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(out, &c);
    return 0;
}

int dotr_practice_c604_numeral_begin(dotr_practice_c604_numeral_t *capture,
                                     const pvr_poly_hdr_t *material, dotr_field_packet_buffer_t *span,
                                     float origin_x, float origin_y) {
    if(!capture || !material || !span || !span->packets || span->bytes > span->capacity ||
       (((uintptr_t)span->packets | span->bytes) & 31u) || !isfinite(origin_x) || !isfinite(origin_y))
        return -EINVAL;
    if(active)
        return -EBUSY;
    *capture = (dotr_practice_c604_numeral_t){
        .material = material, .span = span, .original_bytes = span->bytes,
        .origin_x = origin_x, .origin_y = origin_y, .run = DOTR_C604_QUAD_COUNT,
        .quad_end = (uint8_t *)span->packets + (span->capacity & ~(size_t)31),
    };
    capture->quad_next = capture->quad_end;
    active = capture;
    return 0;
}

void dotr_practice_c604_numeral(const dotr_c604_numeral_t *numeral) {
    dotr_practice_c604_numeral_t *capture = active;
    if(!capture || capture->error)
        return;
    if(!numeral || numeral->left >= numeral->right || numeral->top >= numeral->bottom ||
       numeral->row > 192 || numeral->gain > 128 ||
       capture->count == sizeof(capture->digits) / sizeof(capture->digits[0])) {
        capture->error = -ENOTSUP;
        return;
    }
    /* Source alpha test keeps the destination when the whole glyph fades out. */
    if(numeral->gain)
        capture->digits[capture->count++] = *numeral;
}

int dotr_practice_c604_capture_cards(dotr_practice_c604_numeral_t *capture,
                                     dotr_duel_effect_cards_t *cards) {
    if(!capture || capture != active || !cards)
        return -EINVAL;
    if(capture->cards || cards->count)
        return -EBUSY;
    cards->offset = capture->original_bytes;
    capture->cards = cards;
    return 0;
}

void dotr_practice_c604_card(const void *source, const void *node) {
    dotr_practice_c604_numeral_t *capture = active;
    if(!capture || capture->error)
        return;
    dotr_duel_effect_cards_t *cards = capture->cards;
    if(!cards || cards->count >= DOTR_CLASH_CARD_COUNT) {
        capture->error = -ENOTSUP;
        return;
    }
    dotr_duel_card_draw_t *draw = &cards->cards[cards->count];
    const int result = dotr_duel_capture_effect_card_draw(source, node, draw);
    if(result < 0) {
        capture->error = result;
    } else if(result > 0) {
        draw->mode = DOTR_CARD_EFFECT_DRAW;
        ++cards->count;
    }
}

/* Physical surface size and affine UV endpoints for the authored cells.
 * The ring's mode-2 assignment reverses the V edge within each pair. */
typedef struct {
    uint8_t width, height, count;
    bool point, flip_v;
    float u0, v0, u1, v1;
} glow_layout_t;

static const glow_layout_t layout[DOTR_C604_QUAD_COUNT] = {
    [DOTR_C604_QUAD_SPARK] = {32, 32, 60, true, false, 0.5f, 0.5f, 31.5f, 31.5f},
    [DOTR_C604_QUAD_ROTATED] = {64, 64, 64, true, false, 0.5f, 0.5f, 33.5f, 63.5f},
    [DOTR_C604_QUAD_RING] = {32, 64, 60, false, true, 0, 0, 32, 64},
    [DOTR_C604_QUAD_CREST] = {64, 32, 4, false, false, 0, 0, 59, 32},
    [DOTR_C604_QUAD_BOARD0] = {32, 32, 12, false, false, 0, 0, 32, 32},
    [DOTR_C604_QUAD_BOARD1] = {32, 32, 12, false, false, 0, 0, 32, 32},
    [DOTR_C604_QUAD_RADIAL0] = {32, 32, 4, false, false, 0, 0, 32, 32},
    [DOTR_C604_QUAD_RADIAL1] = {32, 32, 4, false, false, 0, 0, 32, 32},
    [DOTR_C604_QUAD_SLASH] = {64, 64, 1, true, false, 0.5f, 0.5f, 33.5f, 63.5f},
    [DOTR_C604_QUAD_ACTIVATION_RING] = {32, 64, 30, false, true, 0, 0, 32, 64},
};

static int bind_glow(pvr_poly_hdr_t *out, enum dotr_c604_glow_kind kind,
                     const pvr_txr_surface_t *surface, bool scene_depth) {
    if(!out || !surface || (unsigned)kind >= DOTR_C604_QUAD_COUNT)
        return -EINVAL;
    const glow_layout_t *view = &layout[kind];
    const bool board = kind == DOTR_C604_QUAD_BOARD0 || kind == DOTR_C604_QUAD_BOARD1;
    if(!surface->vram || surface->width != view->width || surface->height != view->height ||
       surface->format != (board ? PVR_TXR_SURFACE_ARGB1555 : PVR_TXR_SURFACE_PAL8BPP) ||
       surface->layout != PVR_TXR_SURFACE_TWIDDLED || surface->mipmapped ||
       surface->byte_size != view->width * view->height * (board ? 2u : 1u))
        return -EBADMSG;
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(surface) |
                    (board ? 0 : PVR_TXRFMT_8BPP_PAL(DOTR_DUEL_FX_PALETTE_BANK)),
                    view->width, view->height, surface->vram,
                    view->point ? PVR_FILTER_NONE : PVR_FILTER_BILINEAR);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.depth.comparison = (scene_depth || board) ? PVR_DEPTHCMP_GEQUAL : PVR_DEPTHCMP_ALWAYS;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_ONE;
    c.txr.env = PVR_TXRENV_MODULATEALPHA;
    c.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(out, &c);
    return 0;
}

int dotr_practice_c604_glow_bind(pvr_poly_hdr_t *out, enum dotr_c604_glow_kind kind,
                                 const pvr_txr_surface_t *surface) {
    return bind_glow(out, kind, surface, false);
}

int dotr_practice_glow_depth_spark_bind(pvr_poly_hdr_t *out, const pvr_txr_surface_t *surface) {
    return bind_glow(out, DOTR_C604_QUAD_SPARK, surface, true);
}

int dotr_practice_c604_spark_bind(pvr_poly_hdr_t *out, const pvr_txr_surface_t *surface) {
    return dotr_practice_c604_glow_bind(out, DOTR_C604_QUAD_SPARK, surface);
}

int dotr_practice_c604_attach_glow(dotr_practice_c604_numeral_t *capture,
                                  enum dotr_c604_glow_kind kind, const pvr_poly_hdr_t *material) {
    if(!capture || capture != active || !material || (unsigned)kind >= DOTR_C604_QUAD_COUNT)
        return -EINVAL;
    if(capture->glow[kind])
        return -EBUSY;
    capture->glow[kind] = material;
    return 0;
}

int dotr_practice_c604_capture_sparks(dotr_practice_c604_numeral_t *capture, const pvr_poly_hdr_t *material) {
    return dotr_practice_c604_attach_glow(capture, DOTR_C604_QUAD_SPARK, material);
}

static void prepend_glow_header(dotr_practice_c604_numeral_t *capture) {
    capture->quad_next -= sizeof(pvr_poly_hdr_t);
    memcpy(capture->quad_next, capture->glow[capture->run], sizeof(pvr_poly_hdr_t));
}

void dotr_practice_c604_glow(enum dotr_c604_glow_kind kind, const dotr_c604_spark_t *quad) {
    dotr_practice_c604_numeral_t *capture = active;
    if(!capture || capture->error)
        return;
    if((unsigned)kind >= DOTR_C604_QUAD_COUNT || !capture->glow[kind] ||
       !quad || quad->gain > 128) {
        capture->error = -ENOTSUP;
        return;
    }
    const glow_layout_t *view = &layout[kind];
    const unsigned slot = kind == DOTR_C604_QUAD_RADIAL1 ? DOTR_C604_QUAD_RADIAL0 : kind;
    if(capture->quads[slot] == view->count) {
        capture->error = -ENOTSUP;
        return;
    }
    if(!quad->gain)
        return;
    const size_t stride = 4 * sizeof(pvr_vertex_t);
    const bool change = capture->run != DOTR_C604_QUAD_COUNT && capture->run != kind;
    uint8_t *first = (uint8_t *)capture->span->packets + capture->original_bytes;
    if((size_t)(capture->quad_next - first) < stride + (1 + change) * sizeof(pvr_poly_hdr_t)) {
        capture->error = -ENOSPC;
        return;
    }
    if(change)
        prepend_glow_header(capture);
    capture->run = kind;
    capture->quad_next -= stride;
    ++capture->quads[slot];
    pvr_vertex_t *vertices = (void *)capture->quad_next;
    dotr_practice_glow_vertices(vertices, kind, quad, NULL, capture->origin_x, capture->origin_y);
}

void dotr_practice_glow_vertices(pvr_vertex_t vertices[4], enum dotr_c604_glow_kind kind,
                                  const dotr_c604_spark_t *quad, const float view_w[4],
                                  float origin_x, float origin_y) {
    const glow_layout_t *view = &layout[kind];
    const unsigned gain = (quad->gain * 255 + 64) >> 7;
    for(unsigned j = 0; j < 4; ++j) {
        const bool right = j & (view->flip_v ? 2 : 1);
        const bool bottom = view->flip_v ? !(j & 1) : !!(j & 2);
        vertices[j] = (pvr_vertex_t){
            .flags = j == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = quad->x[j] * 0x1p-4f - origin_x,
            .y = quad->y[j] * 0x1p-4f - origin_y,
            .z = view_w ? 1.0f / view_w[j] : 0xffffff * 0x1p-24f,
            .u = (right ? view->u1 : view->u0) / view->width,
            .v = (bottom ? view->v1 : view->v0) / view->height,
            .argb = gain << 24 | 0xffffff,
        };
    }
}

void dotr_practice_c604_spark(const dotr_c604_spark_t *spark) {
    dotr_practice_c604_glow(DOTR_C604_QUAD_SPARK, spark);
}

int dotr_practice_c604_attach_slash_palette(dotr_practice_c604_numeral_t *capture,
                                           dotr_duel_effect_palette_t *palette) {
    if(!capture || capture != active || !palette)
        return -EINVAL;
    if(capture->effect_palette || palette->slash)
        return -EBUSY;
    capture->effect_palette = palette;
    return 0;
}

void dotr_practice_c604_slash(const dotr_c604_spark_t *quad, uint8_t r, uint8_t g, uint8_t b) {
    dotr_practice_c604_numeral_t *capture = active;
    if(!capture || capture->error)
        return;
    if(!quad || !capture->effect_palette || capture->effect_palette->curse) {
        capture->error = -ENOTSUP;
        return;
    }
    dotr_practice_c604_glow(DOTR_C604_QUAD_SLASH, quad);
    if(!capture->error && quad->gain) {
        capture->effect_palette->slash = true;
        capture->effect_palette->rgb[0] = r;
        capture->effect_palette->rgb[1] = g;
        capture->effect_palette->rgb[2] = b;
    }
}

int dotr_practice_c604_numeral_finish(dotr_practice_c604_numeral_t *capture, int invocation) {
    if(!capture || capture != active)
        return -ESTALE;
    active = NULL;
    dotr_field_packet_buffer_t *span = capture->span;
    const size_t need = capture->count ? sizeof(pvr_poly_hdr_t) +
                                       capture->count * 4 * sizeof(pvr_vertex_t) : 0;
    const size_t glow = capture->run == DOTR_C604_QUAD_COUNT ? 0 :
                        sizeof(pvr_poly_hdr_t) + (size_t)(capture->quad_end - capture->quad_next);
    int status = invocation < 0 ? invocation : capture->error;
    if(!status && span->bytes != capture->original_bytes)
        status = -ESTALE;
    if(!status && need + glow > span->capacity - span->bytes)
        status = -ENOSPC;
    if(status < 0) {
        if(capture->cards)
            capture->cards->count = 0;
        if(capture->effect_palette)
            capture->effect_palette->slash = false;
        return status;
    }
    uint8_t *next = (uint8_t *)span->packets + span->bytes;
    if(glow) {
        /* Zero-key replay reverses the geometry runs and draws digits last. */
        prepend_glow_header(capture);
        dotr_packet_move(next, capture->quad_next, glow);
        next += glow;
        span->bytes += glow;
    }
    if(!need)
        return 0;
    memcpy(next, capture->material, sizeof(pvr_poly_hdr_t));
    pvr_vertex_t *vertices = (void *)(next + sizeof(pvr_poly_hdr_t));
    /* The source prepends each digit to OT key zero. PAL4 holds the
     * authored tint and silhouette. Vertex RGB supplies the live gain. */
    for(unsigned i = capture->count; i; --i) {
        const dotr_c604_numeral_t *digit = &capture->digits[i - 1];
        const unsigned gain = (digit->gain * 255 + 64) >> 7;
        for(unsigned j = 0; j < 4; ++j) {
            const bool right = j & 1, bottom = j & 2;
            vertices[j] = (pvr_vertex_t){
                .flags = j == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x = (right ? digit->right : digit->left) * 0x1p-4f - capture->origin_x,
                .y = (bottom ? digit->bottom : digit->top) * 0x1p-4f - capture->origin_y,
                .z = 0xffffff * 0x1p-24f,
                .u = (right ? 10 : 0) * (1.0f / DOTR_DUEL_NUMERAL_WIDTH),
                .v = (digit->row + (bottom ? 16 : 0)) * (1.0f / DOTR_DUEL_NUMERAL_HEIGHT),
                .argb = 0xff000000u | gain * 0x010101u,
            };
        }
        vertices += 4;
    }
    span->bytes += need;
    return 0;
}
