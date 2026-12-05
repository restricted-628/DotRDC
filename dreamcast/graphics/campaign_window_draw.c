#include "campaign_window_draw.h"
#include "dreamcast/campaign_name_chrome.h"
#include "campaign_name_font.h"
#include "campaign_name_tiles.h"

#include <errno.h>
#include <string.h>

int dotr_campaign_window_bind(dotr_campaign_window_materials_t *materials,
                              const dotr_duel_window_view_t *windows) {
    if (!materials)
        return -EINVAL;
    const int status = dotr_duel_window_icon_bind(&materials->icons, windows);
    if (status < 0)
        return status;
    pvr_poly_cxt_t context;
    pvr_poly_cxt_col(&context, PVR_LIST_TR_POLY);
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.fog_type = PVR_FOG_DISABLE;
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    pvr_poly_compile(&materials->solid, &context);
    return 0;
}

typedef struct {
    const dotr_campaign_window_materials_t *materials;
    dotr_field_packet_buffer_t buffer;
    unsigned last;
} window_writer_t;

static unsigned weight(unsigned value) {
    return (value * 255u + 64u) >> 7;
}

static int emit(void *user, const dotr_campaign_ui_quad_t *quad) {
    window_writer_t *writer = user;
    const dotr_campaign_ui_corner_t *corner = quad->corners;
    if (corner[3].x <= 0 || corner[0].x >= 640 || corner[3].y <= 0 || corner[0].y >= 448 ||
        corner[3].x <= corner[0].x || corner[3].y <= corner[0].y)
        return 0;
    const bool solid = quad->texture == DOTR_CAMPAIGN_UI_SOLID;
    const pvr_poly_hdr_t *header = solid ? &writer->materials->solid :
                                  &writer->materials->icons.images[1 - quad->texture];
    const size_t header_bytes = writer->last == quad->texture ? 0 : sizeof(*header);
    _Alignas(32) pvr_vertex_t vertices[4];
    const size_t bytes = header_bytes + sizeof(vertices);
    dotr_field_packet_buffer_t *buffer = &writer->buffer;
    if (bytes > buffer->capacity - buffer->bytes)
        return -ENOSPC;
    for (unsigned i = 0; i < 4; ++i) {
        const dotr_campaign_ui_corner_t c = corner[i];
        /* Authored window texture pieces use unity modulation. Solid RGB
         * is a direct GS color, with only alpha in the 0..128 range. */
        const uint32_t rgb = solid ? (uint32_t)c.r << 16 | (uint32_t)c.g << 8 | c.b :
                             0xffffffu;
        vertices[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = c.x, .y = c.y + 16, .z = (quad->depth + 1) * 0x1p-24f,
            .u = c.u * 0x1p-12f, .v = c.v * 0x1p-12f,
            .argb = weight(c.a) << 24 | rgb,
        };
    }
    unsigned char *destination = (unsigned char *)buffer->packets + buffer->bytes;
    if (header_bytes)
        memcpy(destination, header, header_bytes);
    memcpy(destination + header_bytes, vertices, sizeof(vertices));
    buffer->bytes += bytes;
    writer->last = quad->texture;
    return 0;
}

int dotr_campaign_window_append(const dotr_campaign_window_materials_t *materials,
                                const dotr_campaign_window_rect_t *rect, unsigned style,
                                int x, int y, unsigned alpha, dotr_field_packet_buffer_t *ordered) {
    if (!materials || !rect || !ordered || !ordered->packets || ordered->bytes > ordered->capacity ||
        (((uintptr_t)ordered->packets | ordered->bytes) & 31u))
        return -EINVAL;
    /* The selected window kinds have neutral textured borders. Other
     * styles may tint their textured pieces and require their own binding. */
    if (rect->kind == 3 || rect->kind == 4 || rect->kind == 5 || rect->kind == 7)
        return -ENOTSUP;
    window_writer_t writer = {materials, *ordered, UINT32_MAX};
    const dotr_campaign_ui_sink_t sink = {emit, &writer};
    const int status = dotr_campaign_window_emit(&sink, rect, style, x, y, alpha);
    if (status == 0)
        ordered->bytes = writer.buffer.bytes;
    return status;
}

static int chrome(const dotr_campaign_window_materials_t *materials, const dotr_campaign_name_frame_t *frame,
                  dotr_name_chrome_t phase, dotr_field_packet_buffer_t *ordered) {
    window_writer_t writer = {materials, *ordered, UINT32_MAX};
    const dotr_campaign_ui_sink_t sink = {emit, &writer};
    const int status = dotr_campaign_name_emit_chrome(&sink, frame, phase);
    if (status == 0)
        ordered->bytes = writer.buffer.bytes;
    return status;
}

int dotr_campaign_name_append(const dotr_campaign_window_materials_t *windows,
                              const pvr_poly_hdr_t *font, const pvr_poly_hdr_t *tiles,
                              const dotr_campaign_name_frame_t *frame, dotr_field_packet_buffer_t *ordered) {
    if (!windows || !font || !tiles || !frame || !ordered || !ordered->packets ||
        ordered->bytes > ordered->capacity || (((uintptr_t)ordered->packets | ordered->bytes) & 31u))
        return -EINVAL;
    if (!frame->visible)
        return 0;

    dotr_field_packet_buffer_t next = *ordered;
    int status = chrome(windows, frame, DOTR_NAME_CHROME_TITLE, &next);
    if (status == 0)
        status = chrome(windows, frame, DOTR_NAME_CHROME_ENTRY, &next);
    if (status == 0)
        status = chrome(windows, frame, DOTR_NAME_CHROME_LEGEND, &next);
    if (status == 0)
        status = dotr_name_font_append_legend(font, frame, &next);
    if (status == 0)
        status = dotr_name_tiles_append(tiles, frame, &next);
    if (status == 0)
        status = dotr_name_font_append_grid(font, frame, &next);
    if (status == 0)
        status = chrome(windows, frame, DOTR_NAME_CHROME_SELECTION, &next);
    if (status == 0)
        status = dotr_name_font_append_entered(font, frame, &next);
    if (status == 0)
        ordered->bytes = next.bytes;
    return status;
}
