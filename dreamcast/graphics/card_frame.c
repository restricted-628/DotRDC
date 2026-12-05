#include "card_frame.h"
#include <sh4zam/shz_complex.h>
#include <sh4zam/shz_trig.h>
#include "save_vmu.generated.h"
#ifdef DOTR_SAVE_SPIRAL_ATLAS
#include "save_spiral.generated.h"
#endif
#include <errno.h>
#include <dc/sq.h>

static void compile_header(pvr_poly_hdr_t *header, pvr_poly_cxt_t *context, bool write) {
    context->gen.culling = PVR_CULLING_NONE;
    context->gen.fog_type = PVR_FOG_DISABLE;
    context->depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context->depth.write = write ? PVR_DEPTHWRITE_ENABLE : PVR_DEPTHWRITE_DISABLE;
    pvr_poly_compile(header, context);
}

/* The SDK's SQ copy can return with the last bursts pending. Keep the
 * recursive lock across submission and drain before exposing the texture. */
int dotr_card_surface_upload(const pvr_txr_surface_t *surface, const void *data, size_t bytes) {
    if(!sq_lock(surface->vram)) return errno ? -errno : -EIO;
    int result = pvr_txr_surface_upload(surface, data, bytes, PVR_TXR_TRANSFER_SQ);
    int status = result < 0 ? (errno ? -errno : -EIO) : 0;
    sq_wait();
    sq_unlock();
    return status;
}

int dotr_card_frame_init(dotr_card_frame_t *frame, const void *source, size_t bytes) {
    if(!source || bytes != 8192 || ((uintptr_t)source & 31)) return -EINVAL;
    if(pvr_txr_surface_alloc(&frame->atlas, 64, 64, PVR_TXR_SURFACE_ARGB1555,
                             PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -EIO;
    int error = dotr_card_surface_upload(&frame->atlas, source, bytes);
    if(error < 0) {
        pvr_txr_surface_release(&frame->atlas);
        return error;
    }
    dotr_card_frame_compile(frame);
    return 0;
}

void dotr_card_frame_compile(dotr_card_frame_t *frame) {
    pvr_poly_cxt_t c;
    pvr_poly_cxt_col(&c, PVR_LIST_TR_POLY);
    c.blend.src = PVR_BLEND_INVDESTCOLOR;
    c.blend.dst = PVR_BLEND_ZERO;
    compile_header(&frame->invert, &c, true);
    c.blend.src = PVR_BLEND_ONE;
    c.blend.dst = PVR_BLEND_ONE;
    compile_header(&frame->add, &c, true);

    pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, PVR_TXRFMT_ARGB1555, 64, 64,
                     frame->atlas.vram, PVR_FILTER_NONE);
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_INVSRCALPHA;
    c.txr.uv_clamp = PVR_UVCLAMP_UV;
    c.txr.env = PVR_TXRENV_MODULATEALPHA;
    compile_header(&frame->corner, &c, true);
    compile_header(&frame->overlay, &c, false);
}

static int load_saving_sprite(pvr_txr_surface_t *surface, pvr_poly_hdr_t *header,
                              unsigned width, unsigned height, pvr_txr_surface_format_t format,
                              pvr_filter_mode_t filter, const void *pixels, size_t bytes) {
    if(surface->vram) return 0;
    if(pvr_txr_surface_alloc(surface, width, height, format, PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -EIO;
    int result = dotr_card_surface_upload(surface, pixels, bytes);
    if(result < 0) {
        pvr_txr_surface_release(surface);
        return result;
    }
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(surface),
                     width, height, surface->vram, filter);
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_INVSRCALPHA;
    c.txr.uv_clamp = PVR_UVCLAMP_UV;
    c.txr.env = PVR_TXRENV_MODULATEALPHA;
    compile_header(header, &c, false);
    return 0;
}

int dotr_card_frame_load_vmu(dotr_card_frame_t *frame) {
    return load_saving_sprite(&frame->vmu, &frame->vmu_header, 32, 32,
                              PVR_TXR_SURFACE_ARGB1555, PVR_FILTER_NONE,
                              dotr_save_vmu_pixels, sizeof(dotr_save_vmu_pixels));
}

int dotr_card_frame_load_saving(dotr_card_frame_t *frame) {
    int status = dotr_card_frame_load_vmu(frame);
#ifdef DOTR_SAVE_SPIRAL_ATLAS
    if(status == 0) {
        status = load_saving_sprite(&frame->spiral, &frame->spiral_header,
                                    save_spiral_width, save_spiral_height,
                                    PVR_TXR_SURFACE_ARGB4444, PVR_FILTER_BILINEAR,
                                    save_spiral_pixels, sizeof(save_spiral_pixels));
    }
#endif
    return status;
}

typedef struct { int x, y, w, h; } rectangle_t;
typedef struct { float u, v, w, h; } region_t;

static int quad(dotr_card_commands_t *commands, const pvr_poly_hdr_t *header, rectangle_t dst, region_t src, uint32_t tint) {
    int left = dst.x < 0 ? 0 : dst.x, right = dst.x + dst.w;
    int top = dst.y < 0 ? 0 : dst.y, bottom = dst.y + dst.h;
    if(right > 640) right = 640;
    if(bottom > 448) bottom = 448;
    if(left >= right || top >= bottom) return 0;
    /* With no clipping, use the two prepared atlas boundaries verbatim. */
    float u0 = src.u, u1 = src.u + src.w, v0 = src.v, v1 = src.v + src.h;
    if(left != dst.x) u0 += src.w * (left - dst.x) / dst.w;
    if(right != dst.x + dst.w) u1 = src.u + src.w * (right - dst.x) / dst.w;
    if(top != dst.y) v0 += src.h * (top - dst.y) / dst.h;
    if(bottom != dst.y + dst.h) v1 = src.v + src.h * (bottom - dst.y) / dst.h;

    _Alignas(32) pvr_vertex_t vertices[4];
    for(unsigned i = 0; i < 4; ++i)
        vertices[i] = (pvr_vertex_t) {
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = i & 1 ? right : left, .y = (i & 2 ? bottom : top) + 16,
            .z = 0xffffff * 0x1p-24f, .u = (i & 1 ? u1 : u0) / 64,
            .v = (i & 2 ? v1 : v0) / 64, .argb = tint
        };
    return dotr_card_emit(commands, header, vertices);
}

int dotr_card_frame_before(const dotr_card_frame_t *frame, const dotr_card_window_t *window,
                           dotr_card_commands_t *commands) {
    int x = window->center - window->width/2 - 4, y = window->top;
    rectangle_t fill = {x+4, y+4, window->width, window->height};
    region_t solid = {0};
    /* Both original fill strips have identical endpoint colors. In the
     * ordered RGB list, invert/add/invert implements max(dst-192,0). */
    int result = quad(commands, &frame->invert, fill, solid, 0xffffffff);
    if(!result) result = quad(commands, &frame->add, fill, solid, 0xffc0c0c0);
    if(!result) result = quad(commands, &frame->invert, fill, solid, 0xffffffff);
    if(result < 0) return result;

    const int widths[] = {14,window->width-20,14};
    const int heights[] = {14,window->height-20,14};
    static const int uv[] = {0,14,18,32};
    for(unsigned row = 0; row < 3; ++row) {
        int left = x;
        for(unsigned col = 0; col < 3; ++col) {
            if(col != 1 || row != 1) {
                rectangle_t dst = {left, y, widths[col], heights[row]};
                region_t src = {uv[col], uv[row], uv[col+1]-uv[col], uv[row+1]-uv[row]};
                /* The cooker verifies that each of the four source columns
                 * (or rows) of a stretched edge has identical texels. */
                if(col == 1) { src.u += 0.5f; src.w = 0; }
                if(row == 1) { src.v += 0.5f; src.h = 0; }
                /* Outside the fill, every corner texel is opaque and every
                 * stretched edge texel is transparent in this retail atlas. */
                const pvr_poly_hdr_t *header = row != 1 && col != 1 ?
                                               &frame->corner : &frame->overlay;
                result = quad(commands, header, dst, src, 0xffffffff);
                if(result < 0) return result;
            }
            left += widths[col];
        }
        y += heights[row];
    }
    return 0;
}

int dotr_card_frame_saving(const dotr_card_frame_t *frame, const dotr_card_window_t *window,
                           unsigned elapsed_ms, dotr_card_commands_t *commands) {
    if(!frame->vmu.vram) return -ENOENT;
#ifdef DOTR_SAVE_SPIRAL_ATLAS
    if(!frame->spiral.vram) return -ENOENT;
    enum { step_ms = 16, growth_ms = save_spiral_intro_frames * step_ms };
    const unsigned stage = elapsed_ms < growth_ms ? elapsed_ms / step_ms : save_spiral_intro_frames;
    const float scale = 12.0f / 14.0f;
    const float width = save_spiral_stages[stage].width;
    const float height = save_spiral_stages[stage].height;
    const float left = (save_spiral_stages[stage].left - 16.0f) * scale;
    const float top = (save_spiral_stages[stage].top - 16.0f) * scale;
    const float u = save_spiral_stages[stage].x, v = save_spiral_stages[stage].y;
    const float tex_width = save_spiral_width, tex_height = save_spiral_height;
    const pvr_poly_hdr_t *header = &frame->spiral_header;
#else
    enum { step_ms = 70, growth_ms = 4 * step_ms };
    static const struct { unsigned x, y, size; } stages[] = {
        {42,30,6}, {0,32,8}, {32,30,10}, {32,16,14}, {48,0,16}
    };
    const unsigned stage = elapsed_ms < growth_ms ? elapsed_ms / step_ms : 4;
    const float scale = 1.25f;
    const float width = stages[stage].size, height = width;
    const float left = -width * scale * 0.5f, top = left;
    const float u = stages[stage].x, v = stages[stage].y;
    const float tex_width = 64, tex_height = 64;
    const pvr_poly_hdr_t *header = &frame->overlay;
#endif
    float x[4] = {left, left + width * scale, left, left + width * scale};
    float y[4] = {top, top, top + height * scale, top + height * scale};
    if(elapsed_ms >= growth_ms) {
        enum { rotation_ms = 900 };
        const unsigned spin_ms = (elapsed_ms - growth_ms) % rotation_ms;
        /* Positive turns are clockwise with screen Y increasing downwards. */
        const uint16_t angle = (uint16_t)((spin_ms * 65536u) / rotation_ms);
        const shz_sincos_t turn = shz_sincosu16(angle);
        const shz_complex_t corner = shz_cmulf(shz_cinitf(left, top),
                                              shz_cinitf(turn.cos, turn.sin));
        /* The completed cell is centered and square. */
        x[0] = corner.real;  y[0] = corner.imag;
        x[1] = -corner.imag; y[1] = corner.real;
        x[2] = corner.imag;  y[2] = -corner.real;
        x[3] = -corner.real; y[3] = -corner.imag;
    }
    const float center_x = window->center - 13;
    const float center_y = window->top + window->height - 22 + 16;
    _Alignas(32) pvr_vertex_t vertices[4];
    for(unsigned i = 0; i < 4; ++i) {
        vertices[i] = (pvr_vertex_t) {
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = center_x + x[i], .y = center_y + y[i],
            .z = 0xffffff * 0x1p-24f,
            .u = (u + (i & 1 ? width : 0)) / tex_width,
            .v = (v + (i & 2 ? height : 0)) / tex_height,
            .argb = 0xffffffff
        };
    }
    int result = dotr_card_emit(commands, header, vertices);
    if(result) return result;

    const rectangle_t dst = {window->center-4, window->top + window->height-38, 32, 32};
    const region_t uv = {0, 0, 64, 64};
    return quad(commands, &frame->vmu_header, dst, uv, 0xffffffff);
}

int dotr_card_frame_after(const dotr_card_frame_t *frame, const dotr_card_window_t *window,
                          unsigned kind, unsigned selection, dotr_card_commands_t *commands) {
    if(kind == 21) {
        const region_t maple_a = {32,0,16,16};
        const rectangle_t dst = {window->center-8, window->top+window->height-28, 16, 16};
        return quad(commands, &frame->overlay, dst, maple_a, 0xffffffff);
    }
    if(kind == 22) {
        static const region_t glyphs[] = {
            {0,40,15,24}, {48,16,13,24}, {15,40,11,24}, {26,40,17,24}, {43,40,14,24}
        };
        int x = 234 - 39/2;
        int y = window->top + window->height - 36;
        for(unsigned i = 0; i < 5; ++i) {
            if(i == 3) x = 406 - 31/2;
            rectangle_t dst = {x, y, (int)glyphs[i].w, 24};
            bool dim = (i < 3) == (selection == 0);
            int result = quad(commands, &frame->overlay, dst, glyphs[i], dim ? 0xff808080 : 0xffffffff);
            if(result < 0) return result;
            x += dst.w;
        }
    }
    return 0;
}
