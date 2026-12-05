#include "card_frame.h"
#include "save_vmu.generated.h"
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

int dotr_card_frame_load_vmu(dotr_card_frame_t *frame) {
    if(frame->vmu.vram) return 0;
    if(pvr_txr_surface_alloc(&frame->vmu, 32, 32, PVR_TXR_SURFACE_ARGB1555,
                             PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -EIO;
    int result = dotr_card_surface_upload(&frame->vmu, dotr_save_vmu_pixels,
                                          sizeof(dotr_save_vmu_pixels));
    if(result < 0) {
        pvr_txr_surface_release(&frame->vmu);
        return result;
    }
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, PVR_TXRFMT_ARGB1555, 32, 32,
                     frame->vmu.vram, PVR_FILTER_NONE);
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_INVSRCALPHA;
    c.txr.uv_clamp = PVR_UVCLAMP_UV;
    c.txr.env = PVR_TXRENV_MODULATEALPHA;
    compile_header(&frame->vmu_header, &c, false);
    return 0;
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
                           unsigned tick, dotr_card_commands_t *commands) {
    if(!frame->vmu.vram) return -ENOENT;
    /* Half of the turn is enough. The second half negates both components. */
    static const float basis[15][2] = {
        { +1.00000000f, +0.00000000f },
        { +0.97814760f, +0.20791169f },
        { +0.91354546f, +0.40673664f },
        { +0.80901699f, +0.58778525f },
        { +0.66913061f, +0.74314483f },
        { +0.50000000f, +0.86602540f },
        { +0.30901699f, +0.95105652f },
        { +0.10452846f, +0.99452190f },
        { -0.10452846f, +0.99452190f },
        { -0.30901699f, +0.95105652f },
        { -0.50000000f, +0.86602540f },
        { -0.66913061f, +0.74314483f },
        { -0.80901699f, +0.58778525f },
        { -0.91354546f, +0.40673664f },
        { -0.97814760f, +0.20791169f },
    };
    /* The intro stages use centered crops of the same spiral. */
    static const struct { unsigned x, y, size; } stages[] = {
        {42,30,6}, {0,32,8}, {32,30,10}, {32,16,14}, {48,0,16}
    };
    unsigned stage = tick < 12 ? tick / 3 : 4;
    unsigned pose = tick < 12 ? 0 : (tick - 12) % 30;
    float size = stages[stage].size;
    float u = stages[stage].x, v = stages[stage].y;
    float half = size * (pose < 15 ? 0.625f : -0.625f);
    float c = basis[pose % 15][0] * half, s = basis[pose % 15][1] * half;
    float center_x = window->center - 13;
    float center_y = window->top + window->height - 22 + 16;
    _Alignas(32) pvr_vertex_t vertices[4];
    for(unsigned i = 0; i < 4; ++i) {
        float x = i & 1 ? c : -c, y = i & 2 ? c : -c;
        float dx = i & 2 ? s : -s, dy = i & 1 ? s : -s;
        vertices[i] = (pvr_vertex_t) {
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = center_x + x + dx, .y = center_y + y - dy,
            .z = 0xffffff * 0x1p-24f,
            .u = (u + (i & 1 ? size : 0)) / 64, .v = (v + (i & 2 ? size : 0)) / 64,
            .argb = 0xffffffff
        };
    }
    int result = dotr_card_emit(commands, &frame->overlay, vertices);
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
