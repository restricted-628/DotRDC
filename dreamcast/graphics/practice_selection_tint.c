#include "practice_selection_tint.h"
#include "practice_actor_frame.h"
#include "native_pvr.h"

#include <errno.h>
#include <string.h>

enum { TINT_IDLE, TINT_CAPTURED, TINT_UNKNOWN, TINT_IN_FLIGHT, TINT_READY };
enum { TINT_FRAME_WIDTH = 640, TINT_FRAME_TOP = 16, TINT_FRAME_BOTTOM = 464, TINT_WAIT_MS = 100 };

_Static_assert(sizeof(pvr_vertex_t) == sizeof(pvr_poly_hdr_t), "uniform TA packet size");

static int pvr_error(void) {
    return errno ? -errno : -EIO;
}

static unsigned target_dimension(unsigned extent) {
    unsigned dim = 8;
    while(dim < extent)
        dim *= 2;
    return dim;
}

static unsigned crop_begin(float a, unsigned lo, unsigned hi) {
    return a <= lo ? lo : a >= hi ? hi : (unsigned)a;
}

static unsigned crop_end(float a, unsigned lo, unsigned hi) {
    if(a <= lo)
        return lo;
    if(a >= hi - 1)
        return hi;
    return (unsigned)a + 1;
}

static bool is_vertex(uint32_t command) {
    return command == PVR_CMD_VERTEX || command == PVR_CMD_VERTEX_EOL;
}

static uint32_t additive_rgb(const uint8_t rgba[4]) {
    uint32_t rgb = 0;
    for(unsigned channel = 0; channel < 3; ++channel) {
        const unsigned c = (rgba[channel] * rgba[3]) >> 7;
        rgb = (rgb << 8) | (c > 255 ? 255 : c);
    }
    return rgb;
}

static float crop_scale(unsigned shift) {
    return shift == 0 ? 1.0f : shift == 1 ? 0.5f : 0.25f;
}

static int prepare_crop(dotr_practice_tint_t *tint, const void *source, size_t bytes,
                        const uint8_t rgba[4], const uint8_t fog[4],
                        void *color_packets, size_t capacity, bool compact) {
    if(!bytes)
        return 0;
    if(!source || !color_packets || (((uintptr_t)source | (uintptr_t)color_packets | bytes) & 31u))
        return -EINVAL;
    if(bytes > capacity)
        return -ENOSPC;
    const uintptr_t a = (uintptr_t)source, b = (uintptr_t)color_packets;
    if((a < b ? b - a : a - b) < bytes)
        return -EINVAL;

    float min_x = TINT_FRAME_WIDTH, min_y = TINT_FRAME_BOTTOM, max_x = 0, max_y = TINT_FRAME_TOP;
    const dotr_field_packet_t *packets = source;
    for(size_t i = 0; i < bytes / sizeof(*packets); ++i) {
        if(!is_vertex(packets[i].command))
            continue;
        const float px = packets[i].vertex.x, py = packets[i].vertex.y;
        if(px < min_x) min_x = px;
        if(py < min_y) min_y = py;
        if(px > max_x) max_x = px;
        if(py > max_y) max_y = py;
    }
    const unsigned x = crop_begin(min_x, 0, TINT_FRAME_WIDTH);
    const unsigned y = crop_begin(min_y, TINT_FRAME_TOP, TINT_FRAME_BOTTOM);
    const unsigned right = crop_end(max_x, 0, TINT_FRAME_WIDTH);
    const unsigned bottom = crop_end(max_y, TINT_FRAME_TOP, TINT_FRAME_BOTTOM);
    if(x >= right || y >= bottom)
        return 0;
    unsigned width = right - x, height = bottom - y;
    unsigned sx = 0, sy = 0;
#ifdef DOTR_BOARD_VQ
    /* Cap only the intermediate actor color. Keep the projected silhouette
     * and depth at full resolution, with matching UVs even for odd crops. */
    if(compact) {
        while(width > 256) { width = (width+1)/2; ++sx; }
        while(height > 256) { height = (height+1)/2; ++sy; }
    }
#else
    (void)compact;
#endif
    if(tint->target.width < width || tint->target.height < height) {
        pvr_txr_surface_t replacement;
        if(pvr_txr_surface_alloc(&replacement, target_dimension(width), target_dimension(height),
                                  PVR_TXR_SURFACE_RGB565, PVR_TXR_SURFACE_LINEAR, false) < 0)
            return pvr_error();
        pvr_txr_surface_release(&tint->target);
        tint->target = replacement;
    }

    tint->coverage = source;
    tint->color_packets = color_packets;
    tint->bytes = bytes;
    tint->x = x;
    tint->y = y;
    tint->width = width;
    tint->height = height;
    tint->shift_x = sx;
    tint->shift_y = sy;
    tint->additive_rgb = additive_rgb(rgba);
    memcpy(tint->fog, fog, sizeof(tint->fog));
    tint->phase = TINT_CAPTURED;
    return 1;
}

/* The display selects RGB565 for tracked renders. Preserve black actor
 * pixels by tracking opacity separately, only for alpha-composited shots.
 * Both renders borrow the same immutable packets and serial scratch. */
int dotr_practice_tint_mask(dotr_practice_tint_t *mask, const dotr_practice_tint_t *image) {
    if(!image || !mask || mask->phase != TINT_IDLE ||
       image->phase != TINT_CAPTURED || !image->snapshot || image->matte)
        return -EINVAL;
    pvr_txr_surface_t target = mask->target;
    if(target.width != image->target.width || target.height != image->target.height) {
        if(pvr_txr_surface_alloc(&target, image->target.width, image->target.height,
                                  PVR_TXR_SURFACE_RGB565, PVR_TXR_SURFACE_LINEAR, false) < 0)
            return pvr_error();
        pvr_txr_surface_release(&mask->target);
    }
    *mask = *image;
    mask->target = target;
    mask->ticket = (pvr_render_ticket_t){0};
    mask->matte = true;
    return 0;
}

int dotr_practice_tint_prepare_snapshot(dotr_practice_tint_t *tint,
    const dotr_field_packet_buffer_t *coverage, const uint8_t fog[4],
    void *color_packets, size_t capacity, bool compact) {
    static const uint8_t no_tint[4] = {0};
    if(!tint || !coverage || !fog || coverage->bytes > coverage->capacity)
        return -EINVAL;
    if(tint->phase != TINT_IDLE)
        return -EBUSY;
    const int status = prepare_crop(tint, coverage->packets, coverage->bytes, no_tint,
                                    fog, color_packets, capacity, compact);
    if(status > 0)
        tint->snapshot = true;
    return status;
}

int dotr_practice_tile_tint_append(const dotr_practice_selected_tile_t *tile,
                                   dotr_field_packet_buffer_t *field) {
    if(!tile || !field || !field->packets || field->bytes > field->capacity)
        return -EINVAL;
    const uint8_t *rgba = tile->source.rgba;
    if(!tile->source.active || !rgba[3])
        return 0;
    if(tile->cutout_bytes)
        return -ENOTSUP;
    const size_t bytes = tile->model_bytes;
    if(!bytes)
        return 0;
    if(!tile->model_packets ||
       (((uintptr_t)tile->model_packets | (uintptr_t)field->packets | field->bytes | bytes) & 31u))
        return -EINVAL;
    if(bytes > field->capacity - field->bytes)
        return -ENOSPC;
    uint8_t *dst = (uint8_t *)field->packets + field->bytes;
    const uintptr_t a = (uintptr_t)tile->model_packets, b = (uintptr_t)dst;
    if((a < b ? b - a : a - b) < bytes)
        return -EINVAL;

    /* The opaque prefix already contains this tile. Add only its visible
     * color in the ordered pass. Keep identical XYZ and strip edges: a
     * forced foreground depth here would mask later marks and the rose. */
    pvr_poly_cxt_t c;
    pvr_poly_cxt_col(&c, PVR_LIST_TR_POLY);
    c.depth.comparison = PVR_DEPTHCMP_EQUAL;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.blend.src = c.blend.dst = PVR_BLEND_ONE;
    pvr_poly_hdr_t header;
    pvr_poly_compile(&header, &c);
    const uint32_t color = 0xff000000u | additive_rgb(rgba);
    const dotr_field_packet_t *src = tile->model_packets;
    dotr_field_packet_t *out = (void *)dst;
    for(size_t i = 0; i < bytes / sizeof(*src); ++i) {
        if(is_vertex(src[i].command)) {
            const pvr_vertex_t *v = &src[i].vertex;
            out[i].vertex = (pvr_vertex_t){.flags = v->flags, .x = v->x, .y = v->y,
                .z = v->z, .u = v->u, .v = v->v, .argb = color, .oargb = 0};
        } else {
            header.m1.culling = src[i].header.m1.culling;
            out[i].header = header;
        }
    }
    field->bytes += bytes;
    return 0;
}

int dotr_campaign_tint_prepare_leader(dotr_practice_tint_t *tint,
                                     const dotr_practice_actor_layer_t *layer,
                                     void *color_packets, size_t capacity) {
    if(!tint || !layer)
        return -EINVAL;
    if(tint->phase != TINT_IDLE)
        return -EBUSY;
    const dotr_duel_unit_filter_t *filter = &layer->filter;
    const unsigned alpha = filter->composite_rgba[3];
    static const uint8_t neutral[] = {128, 128, 128};
    if(layer->depth != 0xfffff6u || (filter->overlay_mode && filter->overlay_raw_alpha) ||
       filter->composite_mode || memcmp(filter->composite_rgba, neutral, sizeof neutral) || alpha >= 128)
        return -ENOTSUP;
    if(!alpha)
        return 0;
    int rc = dotr_practice_tint_prepare_snapshot(tint, &layer->coverage, layer->fog_rgba,
                                                 color_packets, capacity, false);
    if(rc > 0)
        tint->fade_alpha = (alpha * 255u + 64u) >> 7;
    return rc;
}

int dotr_practice_tint_prepare_actor(dotr_practice_tint_t *tint,
                                     const dotr_practice_actor_layer_t *layer,
                                     void *color_packets, size_t capacity) {
    if(!tint || !layer)
        return -EINVAL;
    if(tint->phase != TINT_IDLE)
        return -EBUSY;
    if(!layer->coverage.bytes)
        return 0;
    static const uint8_t neutral[] = {128, 128, 128};
    const dotr_duel_unit_filter_t *filter = &layer->filter;
    const unsigned alpha = filter->composite_rgba[3];
    const bool selected = filter->overlay_mode && filter->overlay_raw_alpha;
    if(layer->depth != 0xfffff6u || (selected && filter->overlay_mode != 1) ||
       filter->composite_mode || memcmp(filter->composite_rgba, neutral, sizeof neutral) ||
       alpha > 128 || (alpha == 128 && !selected))
        return -ENOTSUP;
    if(!alpha)
        return 0;

    /* SzDuel ramps ctlRateM independently of the cursor highlight. Resolve
     * the board-sized crop first, then apply opacity once per covered pixel
     * using the same strict-depth replay as the campaign leader. */
    uint8_t overlay[4] = {0};
    if(selected) {
        memcpy(overlay, filter->overlay_rgb, 3);
        overlay[3] = filter->overlay_alpha;
    }
    int rc = prepare_crop(tint, layer->coverage.packets, layer->coverage.bytes, overlay,
                          layer->fog_rgba, color_packets, capacity, true);
    if(rc > 0 && alpha < 128)
        tint->fade_alpha = (alpha * 255u + 64u) >> 7;
    return rc;
}

static int submit_list(pvr_list_t list, const void *packets, size_t bytes) {
    if(pvr_list_begin(list) < 0)
        return pvr_error();
    const int status = pvr_prim(packets, bytes) < 0 ? pvr_error() : 0;
    if(pvr_list_finish() < 0 && !status)
        return pvr_error();
    return status;
}

static int submit_additive(const dotr_practice_tint_t *tint) {
    if(tint->snapshot && !tint->matte && tint->post_bytes)
        return submit_list(PVR_LIST_TR_POLY, tint->post, tint->post_bytes);
    if(!tint->additive_rgb)
        return 0;
    struct {
        pvr_poly_hdr_t header;
        pvr_vertex_t vertices[4];
    } packets;
    pvr_poly_cxt_t context;
    pvr_poly_cxt_col(&context, PVR_LIST_TR_POLY);
    context.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    context.gen.culling = PVR_CULLING_NONE;
    context.blend.src = PVR_BLEND_ONE;
    context.blend.dst = PVR_BLEND_ONE;
    pvr_poly_compile(&packets.header, &context);
    const uint32_t argb = 0xff000000u | tint->additive_rgb;
    for(unsigned i = 0; i < 4; ++i) {
        packets.vertices[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = i & 1 ? (int)tint->width : 0,
            .y = i & 2 ? (int)tint->height : 0,
            .z = 1.0f, .argb = argb,
        };
    }
    return submit_list(PVR_LIST_TR_POLY, &packets, sizeof(packets));
}

static int tint_poll(dotr_practice_tint_t *tint) {
    if(tint->phase == TINT_UNKNOWN || tint->phase == TINT_READY)
        return tint->failure;
    if(tint->phase == TINT_IN_FLIGHT) {
        pvr_render_stage_t stage;
        if(pvr_render_ticket_get_stage(&tint->ticket, &stage) < 0)
            return pvr_error();
        if(stage < PVR_RENDER_STAGE_COMPLETE)
            return -EAGAIN;
        tint->phase = TINT_READY;
    }
    return tint->failure;
}

int dotr_practice_tint_render(dotr_practice_tint_t *tint,
                              const pvr_render_ticket_t *preceding) {
    if(!tint)
        return -EINVAL;
    if(tint->phase != TINT_CAPTURED)
        return tint_poll(tint);
    if(preceding && pvr_render_ticket_wait(preceding, PVR_RENDER_STAGE_COMPLETE, TINT_WAIT_MS) < 0)
        return pvr_error();
    if(pvr_wait_ready() < 0)
        return pvr_error();
    if(pvr_txr_surface_begin_render(&tint->target, tint->width, tint->height) < 0)
        return pvr_error();
    tint->phase = TINT_UNKNOWN;
    tint->failure = -EIO;
    tint->ticket = (pvr_render_ticket_t){0};
    pvr_fog_vertex_color(tint->fog[0] / 255.0f, tint->fog[1] / 255.0f, tint->fog[2] / 255.0f);

    void *color_packets = tint->color_packets;
    pvr_poly_hdr_t white;
    if(tint->matte) {
        pvr_poly_cxt_t c;
        pvr_poly_cxt_col(&c, PVR_LIST_OP_POLY);
        c.gen.fog_type = PVR_FOG_DISABLE;
        pvr_poly_compile(&white, &c);
    }
    /* prepare_crop guarantees disjoint 32-byte spans. Translate as we
     * copy so the SH-4 never has to walk the destination a second time.
     * Keep coverage immutable for a later mask or silhouette composite. */
    const float sx = crop_scale(tint->shift_x), sy = crop_scale(tint->shift_y);
    const float x = (int)tint->x, y = (int)tint->y;
    dotr_field_packet_t *restrict packets = color_packets;
    const dotr_field_packet_t *restrict src = tint->coverage;
    const bool matte = tint->matte;
    for(size_t i = 0; i < tint->bytes / sizeof(*packets); ++i) {
        if(is_vertex(src[i].command)) {
            const pvr_vertex_t *in = &src[i].vertex;
            pvr_vertex_t *out = &packets[i].vertex;
            out->flags = in->flags;
            out->x = (in->x - x) * sx;
            out->y = (in->y - y) * sy;
            out->z = in->z;
            out->argb0 = in->argb0;
            out->argb1 = in->argb1;
            out->argb = matte ? 0xffffffffu : in->argb;
            out->oargb = matte ? 0 : in->oargb;
        } else if(matte) {
            white.m1.culling = src[i].header.m1.culling;
            packets[i].header = white;
        } else {
            packets[i].header = src[i].header;
        }
    }
    int status = 0;
    if(tint->snapshot) {
        /* An additive fan samples the entire crop, including holes in
         * the model. Black contributes nothing to the destination. */
        const pvr_background_plane_t bg = {
            .depth = 0x1p-26f,
            .vertices = {{0, 0, 0x1p-26f, 0}, {2*(int)tint->width, 0, 0x1p-26f, 0},
                         {0, 2*(int)tint->height, 0x1p-26f, 0}},
        };
        if(pvr_scene_set_background_plane(&bg) < 0)
            status = pvr_error();
    }
    if(!status)
        status = submit_list(PVR_LIST_OP_POLY, color_packets, tint->bytes);
    if(!status) {
        if(dotr_pvr_enter_ordered_pass() < 0)
            status = pvr_error();
        else
            status = submit_additive(tint);
    }
    if(pvr_scene_finish_tracked(&tint->ticket) < 0)
        return tint->failure = pvr_error();
    const pvr_render_ticket_t *ticket = &tint->ticket;
    if(!ticket->id || !ticket->to_texture || ticket->target != tint->target.vram ||
       ticket->width != tint->width || ticket->height != tint->height ||
       ticket->stride != tint->target.width)
        return tint->failure;
    tint->phase = TINT_IN_FLIGHT;
    tint->failure = status;
    return tint_poll(tint);
}

int dotr_practice_tint_append(const dotr_practice_tint_t *tint,
                              dotr_field_packet_buffer_t *ordered_field) {
    if(!tint || !ordered_field || !ordered_field->packets ||
       ordered_field->bytes > ordered_field->capacity ||
       (((uintptr_t)ordered_field->packets | ordered_field->bytes) & 31u))
        return -EINVAL;
    if(tint->phase == TINT_IDLE)
        return 0;
    if(tint->failure && tint->phase != TINT_IN_FLIGHT)
        return tint->failure;
    if(tint->phase != TINT_READY)
        return -EAGAIN;
    if(tint->bytes > ordered_field->capacity - ordered_field->bytes)
        return -ENOSPC;

    uint8_t *target = (uint8_t *)ordered_field->packets + ordered_field->bytes;
    const uintptr_t a = (uintptr_t)tint->coverage, b = (uintptr_t)target;
    if((a < b ? b - a : a - b) < tint->bytes)
        return -EINVAL;
    const float inv_w = crop_scale(tint->shift_x) / (int)tint->target.width;
    const float inv_h = crop_scale(tint->shift_y) / (int)tint->target.height;
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(&tint->target),
                      tint->target.width, tint->target.height, tint->target.vram, PVR_FILTER_NONE);
    c.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    c.depth.write = PVR_DEPTHWRITE_ENABLE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.txr.env = PVR_TXRENV_REPLACE;
    c.txr.uv_clamp = PVR_UVCLAMP_UV;
    c.blend.src = PVR_BLEND_ONE;
    c.blend.dst = PVR_BLEND_ZERO;
    uint32_t color = 0xffffffffu;
    if(tint->fade_alpha) {
        /* Replay the resolved crop once per covered pixel. Every strip
         * writes the same forced depth in the ordered pass; equal-depth
         * overlaps must not apply the fade a second time. */
        c.depth.comparison = PVR_DEPTHCMP_GREATER;
        c.txr.env = PVR_TXRENV_MODULATEALPHA;
        c.blend.src = PVR_BLEND_SRCALPHA;
        c.blend.dst = PVR_BLEND_INVSRCALPHA;
        color = ((uint32_t)tint->fade_alpha << 24) | 0xffffffu;
    }
    pvr_poly_hdr_t composite;
    pvr_poly_compile(&composite, &c);

    const float x = (int)tint->x, y = (int)tint->y;
    const dotr_field_packet_t *src = tint->coverage;
    dotr_field_packet_t *out = (void *)target;
    for(size_t i = 0; i < tint->bytes / sizeof(*src); ++i) {
        if(is_vertex(src[i].command)) {
            const pvr_vertex_t *v = &src[i].vertex;
            out[i].vertex = (pvr_vertex_t){
                .flags = v->flags, .x = v->x, .y = v->y,
                .z = (0xFFFFF6u + 1u) * 0x1p-24f,
                .u = (v->x - x) * inv_w, .v = (v->y - y) * inv_h,
                .argb = color, .oargb = 0,
            };
        } else {
            composite.m1.culling = src[i].header.m1.culling;
            out[i].header = composite;
        }
    }
    ordered_field->bytes += tint->bytes;
    return 0;
}

int dotr_practice_tint_retire(dotr_practice_tint_t *tint, bool close) {
    if(!tint)
        return -EINVAL;
    if(tint->phase == TINT_UNKNOWN)
        return tint->failure;
    if(tint->phase == TINT_IN_FLIGHT) {
        const int status = tint_poll(tint);
        if(tint->phase != TINT_READY)
            return status;
    }
    tint->phase = TINT_IDLE;
    tint->snapshot = tint->matte = false;
    tint->fade_alpha = 0;
    tint->failure = 0;
    tint->coverage = tint->post = NULL;
    tint->post_bytes = 0;
    tint->color_packets = NULL;
    tint->bytes = 0;
    if(close)
        pvr_txr_surface_release(&tint->target);
    return 0;
}
