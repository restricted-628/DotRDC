#include "campaign_name_tiles.h"

#include <errno.h>
#include <string.h>

enum { SIDE = DOTR_NAME_TILE_SIDE, TILE = 28 };

int dotr_name_tiles_bind(pvr_poly_hdr_t *header, const pvr_txr_surface_t *surface, unsigned bank) {
    if (!header || !surface || !surface->vram || bank >= 4 || surface->width != SIDE ||
        surface->height != SIDE || surface->format != PVR_TXR_SURFACE_PAL8BPP)
        return -EINVAL;
    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY,
                    pvr_txr_surface_pvr_format(surface) | PVR_TXRFMT_8BPP_PAL(bank),
                    SIDE, SIDE, surface->vram, PVR_FILTER_NONE);
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.fog_type = PVR_FOG_DISABLE;
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    context.txr.env = PVR_TXRENV_MODULATEALPHA;
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(header, &context);
    return 0;
}

int dotr_name_tiles_append(const pvr_poly_hdr_t *header, const dotr_campaign_name_frame_t *frame,
                           dotr_field_packet_buffer_t *ordered) {
    if (!header || !frame || !ordered || !ordered->packets ||
        ordered->bytes > ordered->capacity || (((uintptr_t)ordered->packets | ordered->bytes) & 31u))
        return -EINVAL;
    if (!frame->visible)
        return 0;
    if (frame->table >= 3 || frame->content_open > 100 ||
        (frame->turning && (frame->table_slide < -100 || frame->table_slide > 100)))
        return -EBADMSG;
    /* The act path accepts a table turn only in a fully open window,
     * and the close action is disabled until the table finishes. */
    if (frame->turning && frame->content_open != 100)
        return -ENOTSUP;

    const int left = 640 - frame->content_open * 640 / 100;
    const int scroll = frame->turning ? frame->table_slide * 640 / 100 : 0;
    size_t bytes = ordered->bytes;
    for (unsigned page = 0; page < (frame->turning ? 3u : 1u); ++page) {
        static const int shift[] = {0, -640, 640};
        const int origin = scroll + shift[page] + 80;
        if (origin - left >= 640 || origin + left + 14 * 32 + TILE <= 0)
            continue;
        const unsigned table = (frame->table + 3 - page) % 3;
        for (unsigned section = 0; section < 3; ++section) {
            for (unsigned row = 0; row < DOTR_NAME_ROWS; ++row) {
                const unsigned shade = table * 3 + section + (row & 1);
                const unsigned u = shade % 4 * TILE, v = shade / 4 * TILE;
                const int y = 148 + (int)row * 36;
                int x = origin + (row & 1 ? left : -left) + (int)section * 160;
                for (unsigned column = 0; column < 5; ++column, x += 32) {
                    if (x >= 640 || x + TILE <= 0)
                        continue;
                    _Alignas(32) pvr_vertex_t vertex[4];
                    const size_t header_bytes = bytes == ordered->bytes ? sizeof(*header) : 0;
                    if (header_bytes + sizeof(vertex) > ordered->capacity - bytes)
                        return -ENOSPC;
                    for (unsigned i = 0; i < 4; ++i) {
                        const unsigned dx = i & 1 ? TILE : 0, dy = i & 2 ? TILE : 0;
                        vertex[i] = (pvr_vertex_t){
                            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                            .x = x + (int)dx, .y = y + (int)dy + 16,
                            .z = (0xfffff8u + 1u) * 0x1p-24f,
                            .u = (u + dx + 0.5f) / SIDE, .v = (v + dy + 0.5f) / SIDE,
                            .argb = 0xffffffff,
                        };
                    }
                    unsigned char *dst = (unsigned char *)ordered->packets + bytes;
                    if (header_bytes)
                        memcpy(dst, header, header_bytes);
                    memcpy(dst + header_bytes, vertex, sizeof(vertex));
                    bytes += header_bytes + sizeof(vertex);
                }
            }
        }
    }
    ordered->bytes = bytes;
    return 0;
}
