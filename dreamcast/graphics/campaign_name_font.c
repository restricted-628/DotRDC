#include "campaign_name_font.h"

#include <errno.h>
#include <string.h>

enum { GLYPH_SIZE = 22, COLUMN_STRIDE = 32, ROW_STRIDE = 36, TILE_X = 80, TILE_Y = 148 };

typedef struct { uint16_t u, v; uint8_t w, h, dx, dy; } dotr_name_uv_t;
typedef struct { dotr_name_uv_t glyph; uint8_t advance; } dotr_name_run_t;
typedef struct {
    int16_t x, y;
    uint8_t count;
    dotr_name_run_t runs[5];
} dotr_name_footer_t;

#include "campaign_name_font.inc"

unsigned dotr_name_font_members(void) {
    return sizeof(font_ranges) / sizeof(*font_ranges);
}

size_t dotr_name_font_file_bytes(void) {
    return NAME_FONT_BYTES;
}

const dotr_model_extent_t *dotr_name_font_extent(unsigned member) {
    return member < dotr_name_font_members() ? font_ranges + member : NULL;
}

int dotr_name_font_begin(dotr_model_reader_t *reader, unsigned member, void *scratch,
                         size_t capacity, dotr_model_verify_t verify, uint32_t *generation) {
    const dotr_model_extent_t *range = dotr_name_font_extent(member);
    if (!range)
        return -EINVAL;
    return dotr_model_begin(reader, "UI/CAMNAME.PVR", NAME_FONT_BYTES, range,
                            scratch, capacity, verify, generation);
}

void dotr_name_font_dimensions(unsigned *width, unsigned *height) {
    *width = NAME_FONT_W;
    *height = NAME_FONT_H;
}

int dotr_name_font_bind(pvr_poly_hdr_t *header, const pvr_txr_surface_t *surface, unsigned pal4_bank) {
    if (!header || !surface || !surface->vram || pal4_bank >= 64 ||
        surface->width != NAME_FONT_W || surface->height != NAME_FONT_H ||
        surface->format != PVR_TXR_SURFACE_PAL4BPP)
        return -EINVAL;
    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY,
                    pvr_txr_surface_pvr_format(surface) | PVR_TXRFMT_4BPP_PAL(pal4_bank),
                    NAME_FONT_W, NAME_FONT_H, surface->vram, PVR_FILTER_NONE);
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.fog_type = PVR_FOG_DISABLE;
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    context.txr.env = PVR_TXRENV_MODULATEALPHA;
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(header, &context);
    return 0;
}

typedef struct {
    const pvr_poly_hdr_t *header;
    unsigned char *cursor;
    size_t remaining;
    bool begun;
} font_writer_t;

static int begin(font_writer_t *writer, const pvr_poly_hdr_t *header,
                 const dotr_field_packet_buffer_t *ordered) {
    if (!header || !ordered || !ordered->packets || ordered->bytes > ordered->capacity ||
        (((uintptr_t)ordered->packets | ordered->bytes) & 31u))
        return -EINVAL;
    *writer = (font_writer_t){header, (unsigned char *)ordered->packets + ordered->bytes,
                              ordered->capacity - ordered->bytes, false};
    return 0;
}

static void publish(const font_writer_t *writer, dotr_field_packet_buffer_t *ordered) {
    ordered->bytes = ordered->capacity - writer->remaining;
}

static int glyph(font_writer_t *writer, dotr_name_uv_t source, int x, int y, uint32_t argb) {
    if (!source.w)
        return 0;
    x += source.dx;
    y += source.dy;
    int right = x + source.w, bottom = y + source.h;
    if (right <= 0 || x >= 640 || bottom <= 0 || y >= 448)
        return 0;
    int left = x < 0 ? 0 : x, top = y < 0 ? 0 : y;
    if (right > 640)
        right = 640;
    if (bottom > 448)
        bottom = 448;

    const size_t header_bytes = writer->begun ? 0 : sizeof(pvr_poly_hdr_t);
    _Alignas(32) pvr_vertex_t vertices[4];
    const size_t bytes = header_bytes + sizeof(vertices);
    if (writer->remaining < bytes)
        return -ENOSPC;
    for (unsigned i = 0; i < 4; ++i) {
        const int vx = i & 1 ? right : left, vy = i & 2 ? bottom : top;
        vertices[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = vx, .y = vy + 16, .z = (0xfffff8u + 1u) * 0x1p-24f,
            .u = (source.u + vx - x) * (1.0f / NAME_FONT_W),
            .v = (source.v + vy - y) * (1.0f / NAME_FONT_H),
            .argb = argb,
        };
    }
    if (header_bytes)
        memcpy(writer->cursor, writer->header, header_bytes);
    memcpy(writer->cursor + header_bytes, vertices, sizeof(vertices));
    writer->cursor += bytes;
    writer->remaining -= bytes;
    writer->begun = true;
    return 0;
}

static int pair(font_writer_t *writer, dotr_name_uv_t texture, int x, int y, int shadow_y) {
    const int status = glyph(writer, texture, x + 2, shadow_y, 0xff000000);
    return status < 0 ? status : glyph(writer, texture, x, y, 0xffffffff);
}

static int left_slide(const dotr_campaign_name_frame_t *frame) {
    return 640 - frame->content_open * 640 / 100;
}

static bool in_domain(const dotr_campaign_name_frame_t *frame) {
    return frame && frame->content_open <= 100 && frame->table < DOTR_NAME_TABLES &&
           frame->length <= DOTR_NAME_LIMIT;
}

int dotr_name_font_append_legend(const pvr_poly_hdr_t *header, const dotr_campaign_name_frame_t *frame,
                                dotr_field_packet_buffer_t *ordered) {
    if (!in_domain(frame))
        return -EINVAL;
    if (!frame->visible)
        return 0;
    font_writer_t writer;
    int status = begin(&writer, header, ordered);
    if (status < 0)
        return status;
    const int left = left_slide(frame);
    for (unsigned i = 0; i < sizeof(footer) / sizeof(*footer); ++i) {
        const dotr_name_footer_t *label = &footer[i];
        int x = left + label->x;
        for (unsigned j = 0; j < label->count; ++j) {
            const dotr_name_run_t *run = &label->runs[j];
            status = glyph(&writer, run->glyph, x, label->y, 0xffffffff);
            if (status < 0)
                return status;
            x += run->advance;
        }
    }
    publish(&writer, ordered);
    return 0;
}

int dotr_name_font_append_grid(const pvr_poly_hdr_t *header, const dotr_campaign_name_frame_t *frame,
                               dotr_field_packet_buffer_t *ordered) {
    if (!in_domain(frame))
        return -EINVAL;
    if (!frame->visible)
        return 0;
    font_writer_t writer;
    int status = begin(&writer, header, ordered);
    if (status < 0)
        return status;

    const int left = left_slide(frame);
    const int scroll = frame->turning ? frame->table_slide * 640 / 100 : 0;
    for (unsigned page = 0; page < (frame->turning ? 3u : 1u); ++page) {
        static const int shifts[] = {0, -640, 640};
        const unsigned table = (frame->table + 3 - (page == 2 ? 2 : page)) % 3;
        const int offset = scroll + shifts[page] + TILE_X + 3;
        if (offset + left + 14 * COLUMN_STRIDE + GLYPH_SIZE + 2 <= 0 ||
            offset - left >= 640)
            continue;
        for (unsigned group = 0; group < 3; ++group) {
            for (unsigned row = 0; row < DOTR_NAME_ROWS; ++row) {
                int x = offset + (row & 1 ? left : -left) + 160 * (int)group;
                const int y = TILE_Y + 3 + (int)row * ROW_STRIDE;
                for (unsigned col = 0; col < 5; ++col, x += COLUMN_STRIDE) {
                    status = pair(&writer, grid_uv[table][group][row][col], x, y, y + 2);
                    if (status < 0)
                        return status;
                }
            }
        }
    }
    if (frame->typing) {
        const dotr_name_letter_t letter = frame->flying;
        if (letter.table >= DOTR_NAME_TABLES || letter.column >= DOTR_NAME_COLUMNS ||
            letter.row >= DOTR_NAME_ROWS || frame->flight > 100)
            return -EBADMSG;
        const int from_x = TILE_X + 3 + letter.column * COLUMN_STRIDE;
        const int x = from_x + (188 + frame->length * GLYPH_SIZE - from_x) * frame->flight / 100;
        const int from_y = TILE_Y + 3 + letter.row * ROW_STRIDE;
        const int y = from_y + (94 - from_y) * frame->flight / 100;
        status = pair(&writer, grid_uv[letter.table][letter.column / 5][letter.row][letter.column % 5],
                      x, y, y + 2);
        if (status < 0)
            return status;
    }
    publish(&writer, ordered);
    return 0;
}

int dotr_name_font_append_entered(const pvr_poly_hdr_t *header, const dotr_campaign_name_frame_t *frame,
                                  dotr_field_packet_buffer_t *ordered) {
    if (!in_domain(frame))
        return -EINVAL;
    if (!frame->visible)
        return 0;
    font_writer_t writer;
    int status = begin(&writer, header, ordered);
    if (status < 0)
        return status;
    int x = 188 - left_slide(frame);
    for (unsigned n = 0; n < DOTR_NAME_LIMIT; ++n, x += GLYPH_SIZE) {
        const dotr_name_letter_t letter = frame->letters[n];
        if (letter.table >= DOTR_NAME_TABLES || letter.column >= DOTR_NAME_COLUMNS ||
            letter.row >= DOTR_NAME_ROWS)
            return -EBADMSG;
        status = pair(&writer, grid_uv[letter.table][letter.column / 5][letter.row][letter.column % 5],
                      x, 97, 99);
        if (status < 0)
            return status;
    }
    publish(&writer, ordered);
    return 0;
}
