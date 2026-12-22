#include "duel_window_icon.h"

#include <errno.h>
#include <string.h>

static unsigned color_weight(unsigned gs) {
    return (gs * 255u + 64u) >> 7;
}

int dotr_duel_window_icon_bind(dotr_duel_icon_materials_t *out,
                               const dotr_duel_window_view_t *view) {
    if(!out || !view || !view->surfaces || !view->generation || view->first_bank > 2)
        return -EINVAL;
    /* Practice repeats each source texel across a private 2x2 VQ entry.
     * Normalized UVs stay logical; never request bilinear on this layout. */
    const bool vq = view->surfaces[0].layout == PVR_TXR_SURFACE_VQ;
    const unsigned side = vq ? 512 : 256;
    for(unsigned i = 0; i < DOTR_DUEL_WINDOWS_SURFACES; ++i) {
        const pvr_txr_surface_t *surface = &view->surfaces[i];
        if(!surface->vram || surface->mipmapped ||
           surface->layout != (vq ? PVR_TXR_SURFACE_VQ : PVR_TXR_SURFACE_TWIDDLED) ||
           surface->format != (vq ? PVR_TXR_SURFACE_ARGB1555 : PVR_TXR_SURFACE_PAL8BPP) ||
           (vq && surface->codebook_size != 2048) ||
           surface->width != side || surface->height != side)
            return -EBADMSG;
    }
    for(unsigned i = 0; i < DOTR_DUEL_WINDOWS_SURFACES; ++i) {
        const pvr_txr_surface_t *surface = &view->surfaces[i];
        pvr_poly_cxt_t context;
        unsigned format = pvr_txr_surface_pvr_format(surface);
        if(format == UINT32_MAX)
            return -EBADMSG;
        if(!vq)
            format |= PVR_TXRFMT_8BPP_PAL(view->first_bank + i);
        pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY, format, side, side, surface->vram, PVR_FILTER_NONE);
        context.gen.culling = PVR_CULLING_NONE;
        context.gen.fog_type = PVR_FOG_DISABLE;
        context.txr.uv_clamp = PVR_UVCLAMP_UV;
        context.txr.env = PVR_TXRENV_MODULATEALPHA;
        context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
        context.depth.write = PVR_DEPTHWRITE_DISABLE;
        pvr_poly_compile(&out->images[i], &context);
    }
    return 0;
}

int dotr_duel_window_icon_append(const dotr_duel_icon_materials_t *materials,
                                 const dotr_duel_window_icon_t *icon, void *packets,
                                 size_t capacity, size_t *written, unsigned *last_texture) {
    if(!icon || icon->width > 256)
        return -EINVAL;
    return dotr_duel_window_edge_append(materials, icon, packets, capacity, written, last_texture);
}

int dotr_duel_window_edge_append(const dotr_duel_icon_materials_t *materials,
                                 const dotr_duel_window_icon_t *icon, void *packets,
                                 size_t capacity, size_t *written, unsigned *last_texture) {
    if(!materials || !icon || !packets || !written || !last_texture || *written > capacity ||
       (((uintptr_t)packets | *written) & 31u) || icon->slot < 6 || icon->slot >= 8 ||
       icon->opacity > 128 || icon->intensity > 128 || icon->depth > 0xffffffu ||
       icon->width < 0 || icon->width > 640 || icon->height < 0 || icon->height > 256)
        return -EINVAL;
    if(!icon->opacity || !icon->width || !icon->height)
        return 0;

    if(icon->x >= 640 || icon->y >= 448 || icon->x <= -icon->width || icon->y <= -icon->height)
        return 0;
    const int end_x = icon->x + icon->width, end_y = icon->y + icon->height;
    const int left = icon->x < 0 ? 0 : icon->x, top = icon->y < 0 ? 0 : icon->y;
    const int right = end_x > 640 ? 640 : end_x, bottom = end_y > 448 ? 448 : end_y;

    _Alignas(32) pvr_vertex_t vertices[4];
    const bool new_header = *last_texture != icon->slot;
    const size_t header_bytes = new_header ? sizeof(pvr_poly_hdr_t) : 0;
    if(header_bytes + sizeof(vertices) > capacity - *written)
        return -ENOSPC;
    const uint32_t argb = color_weight(icon->opacity) << 24 |
                         color_weight(icon->intensity) * 0x010101u;
    const float du = ((int)icon->u1 - icon->u0) / (float)icon->width;
    const float dv = ((int)icon->v1 - icon->v0) / (float)icon->height;
    const float depth = (icon->depth + 1u) * 0x1p-24f;
    for(unsigned i = 0; i < 4; ++i) {
        const int x = i & 1 ? right : left;
        const int y = i & 2 ? bottom : top;
        vertices[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = x, .y = y + 16, .z = depth,
            .u = (icon->u0 + (x - icon->x) * du) * 0x1p-12f,
            .v = (icon->v0 + (y - icon->y) * dv) * 0x1p-12f,
            .argb = argb,
        };
    }
    unsigned char *dst = (unsigned char *)packets + *written;
    if(new_header)
        memcpy(dst, &materials->images[icon->slot - 6], header_bytes);
    memcpy(dst + header_bytes, vertices, sizeof(vertices));
    *written += header_bytes + sizeof(vertices);
    *last_texture = icon->slot;
    return 0;
}
