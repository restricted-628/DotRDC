#include "campaign_window_draw.h"
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
#include "campaign_map_world.h"
#endif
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

static unsigned modulation(unsigned channel) {
    return channel >= 128 ? 255 : weight(channel);
}

static int emit_offset(void *user, const dotr_campaign_ui_quad_t *quad, float offset_x, bool map,
                       const pvr_poly_hdr_t *vmu) {
    window_writer_t *writer = user;
    const dotr_campaign_ui_corner_t *corner = quad->corners;
    if (corner[3].x + offset_x <= 0 || corner[0].x + offset_x >= 640 || corner[3].y <= 0 || corner[0].y >= 448 ||
        corner[3].x <= corner[0].x || corner[3].y <= corner[0].y)
        return 0;
    const bool solid = quad->texture == DOTR_CAMPAIGN_UI_SOLID;
    if(!solid && !vmu && quad->texture > 1)
        return -ENOTSUP;
    const pvr_poly_hdr_t *header = vmu ? vmu : solid ? &writer->materials->solid :
                                  &writer->materials->icons.images[1 - quad->texture];
    const float uv_scale = vmu ? 0x1p-9f : 0x1p-12f;
    const size_t header_bytes = writer->last == quad->texture ? 0 : sizeof(*header);
    _Alignas(32) pvr_vertex_t vertices[4];
    const size_t bytes = header_bytes + sizeof(vertices);
    dotr_field_packet_buffer_t *buffer = &writer->buffer;
    if (bytes > buffer->capacity - buffer->bytes)
        return -ENOSPC;
    for (unsigned i = 0; i < 4; ++i) {
        const dotr_campaign_ui_corner_t c = corner[i];
        /* Map sprites can carry a tint. Solid RGB is direct color, not
         * a modulation weight. Other bound window textures are neutral. */
        const uint32_t rgb = solid ? (uint32_t)c.r << 16 | (uint32_t)c.g << 8 | c.b :
            map ? modulation(c.r) << 16 | modulation(c.g) << 8 | modulation(c.b) : 0xffffffu;
        vertices[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = c.x + offset_x, .y = c.y + 16, .z = (int)(quad->depth + 1) * 0x1p-24f,
            .u = c.u * uv_scale, .v = c.v * uv_scale,
            .argb = modulation(c.a) << 24 | rgb,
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

static int emit(void *user, const dotr_campaign_ui_quad_t *quad) {
    return emit_offset(user, quad, 0.0f, false, NULL);
}

#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
int dotr_campaign_map_quad_append(dotr_map_quad_writer_t *writer, const dotr_campaign_ui_quad_t *quad) {
    if(!writer || !writer->materials || !writer->ordered || !quad) return -EINVAL;
    dotr_field_packet_buffer_t *span = writer->ordered;
    if(!span->packets || span->bytes > span->capacity || (((uintptr_t)span->packets | span->bytes)&31))
        return -EINVAL;
    const bool adjacent = span->bytes && span->bytes == writer->last_end;
    window_writer_t next = {writer->materials, *span, adjacent ? writer->last : UINT32_MAX};
    const pvr_poly_hdr_t *vmu = NULL;
    if(quad->texture == DOTR_CAMPAIGN_UI_VMU) {
        vmu = dotr_campaign_map_vmu_header();
        if(!vmu) return -ENODATA;
    }
    int rc = emit_offset(&next, quad, 0, true, vmu);
    if(!rc && next.buffer.bytes != span->bytes) {
        writer->last = next.last;
        writer->last_end = span->bytes = next.buffer.bytes;
    }
    return rc;
}
#endif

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

static int name_buttons(const dotr_campaign_window_materials_t *windows, unsigned open,
                        dotr_field_packet_buffer_t *ordered);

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
        status = name_buttons(windows, frame->content_open, &next);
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

void dotr_campaign_label_bind(pvr_poly_hdr_t *header, const pvr_txr_surface_t *surface, unsigned pal4_bank) {
    pvr_poly_cxt_t cxt;
    pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY,
                    pvr_txr_surface_pvr_format(surface) | PVR_TXRFMT_4BPP_PAL(pal4_bank),
                    surface->width, surface->height, surface->vram, PVR_FILTER_NONE);
    cxt.gen.culling = PVR_CULLING_NONE;
    cxt.gen.fog_type = PVR_FOG_DISABLE;
    cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
    cxt.txr.env = PVR_TXRENV_MODULATEALPHA;
    cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(header, &cxt);
}

int dotr_campaign_choice_bind(dotr_campaign_choice_materials_t *out, unsigned event,
                              const pvr_txr_surface_t *const captions[DOTR_CHOICE_LABELS], unsigned pal4_bank,
                              const pvr_txr_surface_t *start, unsigned start_bank) {
    uint16_t ids[DOTR_CHOICE_LABELS];
    if (!out || !captions || pal4_bank >= 64 || start_bank >= 64 || start_bank == pal4_bank ||
        !start || !start->vram || start->width != 32 || start->height != 32 ||
        start->format != PVR_TXR_SURFACE_PAL4BPP || dotr_campaign_choice_label_ids(event, ids) < 0)
        return -EINVAL;
    dotr_campaign_choice_materials_t next = {.event = event};
    for (unsigned i = 0; i < DOTR_CHOICE_LABELS; ++i) {
        const pvr_txr_surface_t *surface = captions[i];
        const int status = dotr_campaign_label_shape(ids[i], &next.shape[i]);
        if (status < 0)
            return status;
        if (!surface || !surface->vram || surface->width != next.shape[i].width ||
            surface->height != next.shape[i].height || surface->format != PVR_TXR_SURFACE_PAL4BPP)
            return -EBADMSG;
        dotr_campaign_label_bind(&next.header[i], surface, pal4_bank);
    }
    dotr_campaign_label_bind(&next.start, start, start_bank);
    *out = next;
    return 0;
}

typedef struct {
    window_writer_t window;
    const dotr_campaign_choice_materials_t *text;
} choice_writer_t;

static int choice_quad(void *user, const dotr_campaign_ui_quad_t *quad) {
    choice_writer_t *writer = user;
    return emit(&writer->window, quad);
}

static int window_tile(window_writer_t *writer, const pvr_poly_hdr_t *header,
                       const dotr_campaign_label_shape_t *shape, unsigned u, unsigned v,
                       int x, int y, unsigned dst_width, unsigned brightness) {
    if (!shape->text_width || !shape->text_height || u > shape->width || v > shape->height ||
        shape->text_width > shape->width - u || shape->text_height > shape->height - v)
        return -EBADMSG;
    const int right = x + (int)dst_width, bottom = y + (int)shape->text_height;
    if (x >= 640 || right <= 0 || y >= 448 || bottom <= 0)
        return 0;
    dotr_field_packet_buffer_t *ordered = &writer->buffer;
    _Alignas(32) pvr_vertex_t vertices[4];
    const size_t header_bytes = sizeof(pvr_poly_hdr_t);
    const size_t bytes = header_bytes + sizeof(vertices);
    if (bytes > ordered->capacity - ordered->bytes)
        return -ENOSPC;
    const uint32_t argb = 0xff000000u | weight(brightness) * 0x010101u;
    for (unsigned j = 0; j < 4; ++j) {
        const bool far_x = j & 1, far_y = j & 2;
        vertices[j] = (pvr_vertex_t){
            .flags = j == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = far_x ? right : x, .y = (far_y ? bottom : y) + 16,
            .z = 0xfffff9 * 0x1p-24f,
            .u = (float)(int)(u + (far_x ? shape->text_width : 0)) / (int)shape->width,
            .v = (float)(int)(v + (far_y ? shape->text_height : 0)) / (int)shape->height,
            .argb = argb,
        };
    }
    unsigned char *out = (unsigned char *)ordered->packets + ordered->bytes;
    memcpy(out, header, header_bytes);
    memcpy(out + header_bytes, vertices, sizeof(vertices));
    ordered->bytes += bytes;
    writer->last = UINT32_MAX;
    return 0;
}

static const dotr_campaign_label_shape_t maple = {64, 32, 20, 20};

int dotr_campaign_prompt_append(const dotr_campaign_choice_materials_t *materials,
                                const dotr_duel_window_icon_t *icon, dotr_field_packet_buffer_t *ordered) {
    if (!materials || !icon || !ordered || !ordered->packets || ordered->bytes > ordered->capacity ||
        (((uintptr_t)ordered->packets | ordered->bytes) & 31u))
        return -EINVAL;
    if (!icon->width)
        return 0;
    window_writer_t writer = {NULL, *ordered, UINT32_MAX};
    int status = window_tile(&writer, &materials->buttons, &maple, 0, 0, icon->x - 2, icon->y - 2, 20, 128);
    if (!status)
        ordered->bytes = writer.buffer.bytes;
    return status;
}

static int name_buttons(const dotr_campaign_window_materials_t *windows, unsigned open,
                        dotr_field_packet_buffer_t *ordered) {
    if (!windows->buttons || !windows->start || open > 100)
        return -EINVAL;
    window_writer_t writer = {windows, *ordered, UINT32_MAX};
    const int left = 640 - open * 640 / 100;
    const dotr_campaign_label_shape_t start = {32, 32, 19, 18};
    /* Enter: A or X. Delete: B. Finish: Start. */
    int status = window_tile(&writer, windows->buttons, &maple, 0, 0, left + 151, 390, 20, 128);
    if (!status)
        status = window_tile(&writer, windows->buttons, &maple, 40, 0, left + 176, 390, 20, 128);
    if (!status)
        status = window_tile(&writer, windows->buttons, &maple, 20, 0, left + 277, 391, 20, 128);
    if (!status)
        status = window_tile(&writer, windows->start, &start, 0, 0, left + 388, 391, 19, 128);
    if (!status)
        ordered->bytes = writer.buffer.bytes;
    return status;
}

static int choice_start(void *user, int x, int y) {
    choice_writer_t *writer = user;
    const dotr_campaign_label_shape_t shape = {32, 32, 19, 18};
    return window_tile(&writer->window, &writer->text->start, &shape, 0, 0, x, y, shape.text_width, 128);
}

static int choice_label(void *user, unsigned label, int x, int y, unsigned brightness) {
    choice_writer_t *writer = user;
    const dotr_campaign_label_shape_t *shape = &writer->text->shape[label];
    return window_tile(&writer->window, &writer->text->header[label], shape, 0, 0, x, y,
                       shape->text_width, brightness);
}

int dotr_campaign_choice_append(const dotr_campaign_window_materials_t *windows,
                                const dotr_campaign_choice_materials_t *captions,
                                const dotr_campaign_choice_frame_t *frame, dotr_field_packet_buffer_t *ordered) {
    if (!windows || !captions || !frame || captions->event != frame->event ||
        !ordered || !ordered->packets || ordered->bytes > ordered->capacity ||
        (((uintptr_t)ordered->packets | ordered->bytes) & 31u))
        return -EINVAL;
    choice_writer_t writer = {{windows, *ordered, UINT32_MAX}, captions};
    const dotr_campaign_choice_sink_t sink = {{choice_quad, &writer}, choice_start, choice_label};
    const int status = dotr_campaign_choice_emit(&sink, frame);
    if (status == 0)
        ordered->bytes = writer.window.buffer.bytes;
    return status;
}

typedef struct {
    window_writer_t window;
    const dotr_campaign_speaker_label_t *labels;
} speaker_writer_t;

static int speaker_quad(void *context, const dotr_campaign_ui_quad_t *quad) {
    speaker_writer_t *writer = context;
    return emit(&writer->window, quad);
}

static int speaker_name(void *context, unsigned message, int x, int y) {
    speaker_writer_t *writer = context;
    if(message < 196 || message > 197)
        return -ENOTSUP;
    const dotr_campaign_speaker_label_t *label = &writer->labels[message - 196];
    const dotr_campaign_label_shape_t shape = {
        label->width, label->height, label->text_width, label->text_height,
    };
    return window_tile(&writer->window, &label->header, &shape, 0, 0, x, y,
                       shape.text_width, 128);
}

int dotr_campaign_speaker_append(const dotr_campaign_window_materials_t *windows,
    const dotr_campaign_speaker_label_t labels[2], const dotr_campaign_speaker_window_t speakers[2],
    dotr_field_packet_buffer_t *ordered) {
    if(!windows || !labels || !speakers || !ordered || !ordered->packets ||
       ordered->bytes > ordered->capacity || ((uintptr_t)ordered->packets | ordered->bytes) & 31u)
        return -EINVAL;
    speaker_writer_t writer = {{windows, *ordered, UINT32_MAX}, labels};
    const dotr_campaign_speaker_sink_t sink = {{speaker_quad, &writer}, speaker_name};
    const int status = dotr_campaign_speaker_emit(&sink, speakers);
    if(status == 0)
        ordered->bytes = writer.window.buffer.bytes;
    return status;
}

typedef struct {
    window_writer_t window;
    const dotr_campaign_starter_stats_materials_t *materials;
} starter_writer_t;

static int starter_quad(void *user, const dotr_campaign_ui_quad_t *quad) {
    starter_writer_t *writer = user;
    return emit(&writer->window, quad);
}

static int starter_start(void *user, int x, int y) {
    starter_writer_t *writer = user;
    const dotr_campaign_starter_tile_t *tile = &writer->materials->start;
    return window_tile(&writer->window, &tile->header, &tile->shape, 0, 0,
                       x, y, tile->shape.text_width, 128);
}

#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
typedef struct {
    int16_t offset_x;
    uint16_t slot, left, top, right, bottom;
} starter_caption_glyph_t;
typedef struct {
    const starter_caption_glyph_t *glyphs;
    size_t count;
} starter_caption_t;
#include "campaign_starter_captions.generated.h"

static int starter_window_caption(starter_writer_t *writer, unsigned index, int x, int y) {
    const starter_caption_t *caption = &starter_captions[index];
    for(size_t i = 0; i < caption->count; ++i) {
        const starter_caption_glyph_t *glyph = &caption->glyphs[i];
        const int width = glyph->right - glyph->left, height = glyph->bottom - glyph->top;
        dotr_campaign_ui_quad_t quad = {.depth = 0xfffff8, .texture = 7 - glyph->slot};
        for(unsigned j = 0; j < 4; ++j) {
            const bool far_x = j & 1, far_y = j & 2;
            quad.corners[j] = (dotr_campaign_ui_corner_t){
                .x = x + (far_x ? width : 0), .y = y + (far_y ? height : 0),
                .u = (far_x ? glyph->right : glyph->left) * 16 + 8,
                .v = (far_y ? glyph->bottom : glyph->top) * 16 + 8,
                .r = 128, .g = 128, .b = 128, .a = 128,
            };
        }
        const int status = emit_offset(&writer->window, &quad, glyph->offset_x * 0x1p-4f, false, NULL);
        if(status < 0)
            return status;
    }
    return 0;
}
#endif

static int starter_text(void *user, dotr_campaign_starter_text_t role, unsigned row, int x, int y) {
    starter_writer_t *writer = user;
#ifdef DOTR_DREAMCAST_CAMPAIGN_STARTER
    if(role >= DOTR_STARTER_AVERAGE && role <= DOTR_STARTER_RACES)
        return starter_window_caption(writer, role - DOTR_STARTER_AVERAGE, x, y);
#endif
    const bool leader = role == DOTR_STARTER_LEADER;
    const dotr_campaign_starter_tile_t *tile = leader ? &writer->materials->leader
                                                     : &writer->materials->caption[role];
    if (leader && row != writer->materials->leader_row)
        return -ESTALE;
    const unsigned width = leader && tile->shape.text_width > 169 ? 170 : tile->shape.text_width;
    return window_tile(&writer->window, &tile->header, &tile->shape, 0, 0, x, y, width, 128);
}

static int starter_digit(void *user, unsigned column, unsigned row, int x, int y) {
    starter_writer_t *writer = user;
    const dotr_campaign_starter_tile_t *tile = &writer->materials->digits;
    const dotr_campaign_label_shape_t shape = {tile->shape.width, tile->shape.height, 22, 22};
    return window_tile(&writer->window, &tile->header, &shape, column * 22, row * 22, x, y, 22, 128);
}

int dotr_campaign_starter_stats_append(const dotr_campaign_window_materials_t *windows,
    const dotr_campaign_starter_stats_materials_t *text,
    const dotr_campaign_starter_stats_t *frame, dotr_field_packet_buffer_t *ordered) {
    if (!windows || !text || !frame || !ordered || !ordered->packets ||
        ordered->bytes > ordered->capacity || (((uintptr_t)ordered->packets | ordered->bytes) & 31u))
        return -EINVAL;
    if (frame->visible && text->leader_row != frame->row)
        return -ESTALE;
    starter_writer_t writer = {{windows, *ordered, UINT32_MAX}, text};
    const dotr_campaign_starter_stats_sink_t sink = {
        {starter_quad, &writer}, starter_start, starter_text, starter_digit
    };
    const int status = dotr_campaign_starter_stats_emit(&sink, frame);
    if (status == 0)
        ordered->bytes = writer.window.buffer.bytes;
    return status;
}
