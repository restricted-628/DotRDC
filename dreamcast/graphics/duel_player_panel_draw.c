#include "duel_player_panel_draw.h"
#include "duel_banner_font_asset.h"

#include <errno.h>
#include <string.h>

typedef struct {
    float x, y, width, height;
    uint16_t uv[4];
    uint32_t top, bottom;
    unsigned slot;
} panel_quad_t;

typedef struct { uint8_t u, v, width, height, x, y; } guide_tile_t;
typedef struct {
    guide_tile_t button, label;
    uint8_t offset_x, offset_y;
} guide_row_t;
typedef struct {
    guide_tile_t tile;
    uint8_t center;
} field_label_t;
typedef struct { uint16_t offset, width; uint8_t count; } banner_font_line_t;

#include "duel_panel_layout.inc"
#include "duel_guide_layout.inc"
#include "duel_guide_assets.inc"
#include "duel_banner_font.inc"
#include "duel_banner_layout.inc"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

typedef struct {
    const panel_quad_t *outer, *border, *counter, *badges, *labels;
} panel_template_t;

static const panel_template_t templates[] = {
    {outer_0, portrait_border_0, counter_board_0, badges_0, labels_0},
    {outer_1, portrait_border_1, counter_board_1, badges_1, labels_1},
};

_Static_assert(COUNT(outer_0) == COUNT(outer_1) &&
               COUNT(portrait_border_0) == COUNT(portrait_border_1) &&
               COUNT(counter_board_0) == COUNT(counter_board_1) &&
               COUNT(badges_0) == 2 && COUNT(badges_1) == 2 &&
               COUNT(labels_0) == 5 && COUNT(labels_1) == 5 &&
               COUNT(small_figures) == 11, "authored panel layout cardinality");

typedef struct {
    const dotr_duel_panel_materials_t *materials;
    const pvr_poly_hdr_t *last;
    unsigned char *packets;
    size_t capacity, used;
    float slide, depth;
} panel_writer_t;

static void set_overlay_context(pvr_poly_cxt_t *context) {
    context->gen.culling = PVR_CULLING_NONE;
    context->gen.fog_type = PVR_FOG_DISABLE;
    context->depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context->depth.write = PVR_DEPTHWRITE_DISABLE;
}

int dotr_duel_panel_bind(dotr_duel_panel_materials_t *out,
                          const dotr_duel_window_view_t *windows,
                          const pvr_txr_surface_t *digits, unsigned digit_bank,
                          const pvr_txr_surface_t *portraits, const int16_t portrait_rows[2],
                          const pvr_txr_surface_t *guide, unsigned button_bank) {
    if(!out || !windows || !digits || !portraits || !portrait_rows || digit_bank > 63 ||
       windows->first_bank > 2 || digit_bank / 16 == windows->first_bank ||
       digit_bank / 16 == windows->first_bank + 1 || button_bank > 63 || button_bank == digit_bank ||
       button_bank / 16 == windows->first_bank || button_bank / 16 == windows->first_bank + 1 ||
       !guide || !guide->vram || guide->format != PVR_TXR_SURFACE_PAL4BPP ||
       guide->width != DUEL_GUIDE_WIDTH || guide->height != DUEL_GUIDE_HEIGHT ||
       !digits->vram || digits->format != PVR_TXR_SURFACE_PAL4BPP || digits->width != 128 ||
       digits->height != 64 || !portraits->vram || portraits->format != PVR_TXR_SURFACE_ARGB1555 ||
       portraits->width != 128 || portraits->height != 32)
        return -EINVAL;
    int status = dotr_duel_window_icon_bind(&out->icons, windows);
    if(status < 0)
        return status;

    pvr_poly_cxt_t context;
    pvr_poly_cxt_col(&context, PVR_LIST_TR_POLY);
    set_overlay_context(&context);
    context.blend.src = PVR_BLEND_ONE;
    context.blend.dst = PVR_BLEND_ZERO;
    pvr_poly_compile(&out->solid, &context);

    const unsigned digit_format = pvr_txr_surface_pvr_format(digits) | PVR_TXRFMT_4BPP_PAL(digit_bank);
    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY, digit_format, 128, 64, digits->vram, PVR_FILTER_NONE);
    set_overlay_context(&context);
    context.txr.env = PVR_TXRENV_REPLACE;
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(&out->digits, &context);

    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(portraits),
                     128, 32, portraits->vram, PVR_FILTER_NONE);
    set_overlay_context(&context);
    context.txr.env = PVR_TXRENV_MODULATEALPHA;
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(&out->portraits, &context);
    const unsigned guide_format = pvr_txr_surface_pvr_format(guide);
    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY, guide_format | PVR_TXRFMT_4BPP_PAL(digit_bank),
                     guide->width, guide->height, guide->vram, PVR_FILTER_NONE);
    set_overlay_context(&context);
    context.txr.env = PVR_TXRENV_REPLACE;
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(&out->guide_text, &context);
    context.txr.format = guide_format | PVR_TXRFMT_4BPP_PAL(button_bank);
    pvr_poly_compile(&out->guide_buttons, &context);
    memcpy(out->portrait_rows, portrait_rows, sizeof(out->portrait_rows));
    out->banner_font_bound = false;
    return 0;
}

_Static_assert((unsigned)DOTR_DUEL_BANNER_FONT_WIDTH == DUEL_FONT_WIDTH &&
               (unsigned)DOTR_DUEL_BANNER_FONT_HEIGHT == DUEL_FONT_HEIGHT &&
               (unsigned)DOTR_DUEL_BANNER_FONT_BYTES == DUEL_FONT_BYTES, "banner font asset dimensions");

int dotr_duel_banner_font_bind(dotr_duel_panel_materials_t *materials,
                              const pvr_txr_surface_t *font, unsigned digit_bank) {
    if(!materials || !font || !font->vram || digit_bank > 63 ||
       font->format != PVR_TXR_SURFACE_PAL4BPP || font->width != DUEL_FONT_WIDTH ||
       font->height != DUEL_FONT_HEIGHT)
        return -EINVAL;
    pvr_poly_cxt_t context;
    const uint32_t format = pvr_txr_surface_pvr_format(font) | PVR_TXRFMT_4BPP_PAL(digit_bank);
    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY, format, DUEL_FONT_WIDTH, DUEL_FONT_HEIGHT,
                     font->vram, PVR_FILTER_NONE);
    set_overlay_context(&context);
    context.txr.env = PVR_TXRENV_REPLACE;
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_poly_compile(&materials->banner_font, &context);
    materials->banner_font_bound = true;
    return 0;
}

static uint32_t clip_color(uint32_t from, uint32_t to, float t) {
    if(from == to || t == 0)
        return from;
    if(t == 1)
        return to;
    uint32_t color = 0;
    for(unsigned shift = 0; shift < 32; shift += 8) {
        int a = (from >> shift) & 255u, b = (to >> shift) & 255u;
        color |= (uint32_t)(a + (b - a) * t + 0.5f) << shift;
    }
    return color;
}

static int emit_quad(panel_writer_t *writer, panel_quad_t quad, const pvr_poly_hdr_t *header,
                     float inv_u, float inv_v) {
    quad.y -= writer->slide;
    const float end_x = quad.x + quad.width, end_y = quad.y + quad.height;
    const float left = quad.x < 0 ? 0 : quad.x, top = quad.y < 0 ? 0 : quad.y;
    const float right = end_x > 640 ? 640 : end_x, bottom = end_y > 448 ? 448 : end_y;
    if(left >= right || top >= bottom)
        return 0;

    const size_t prefix = writer->last == header ? 0 : sizeof(*header);
    pvr_vertex_t vertices[4];
    const size_t bytes = prefix + sizeof(vertices);
    if(bytes > writer->capacity - writer->used)
        return -ENOSPC;
    const float t0 = (top - quad.y) / quad.height, t1 = (bottom - quad.y) / quad.height;
    const float dv = (int)quad.uv[3] - quad.uv[1];
    const float du = ((int)quad.uv[2] - quad.uv[0]) / quad.width;
    const uint32_t colors[2] = {clip_color(quad.top, quad.bottom, t0), clip_color(quad.top, quad.bottom, t1)};
    for(unsigned i = 0; i < 4; ++i) {
        float x = i & 1 ? right : left;
        float y = i & 2 ? bottom : top;
        vertices[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = x, .y = y + 16, .z = writer->depth,
            .u = (quad.uv[0] + (x - quad.x) * du) * inv_u,
            .v = (quad.uv[1] + (i & 2 ? t1 : t0) * dv) * inv_v,
            .argb = colors[i >> 1],
        };
    }
    unsigned char *out = writer->packets + writer->used;
    if(prefix)
        memcpy(out, header, prefix);
    memcpy(out + prefix, vertices, sizeof(vertices));
    writer->last = header;
    writer->used += bytes;
    return 0;
}

static const banner_font_line_t *banner_line(int message) {
    if(message >= DUEL_FONT_CARD_BASE && message < DUEL_FONT_CARD_BASE + DUEL_FONT_CARD_COUNT)
        return &duel_font_names[message - DUEL_FONT_CARD_BASE];
    if(message >= 0 && (unsigned)message < COUNT(duel_font_labels) && duel_font_labels[message].count)
        return &duel_font_labels[message];
    return NULL;
}

static int emit_banner_glyph(panel_writer_t *writer, unsigned index, unsigned advance, float x, float y,
                             float width) {
    const unsigned columns = DUEL_FONT_WIDTH / DUEL_FONT_CELL;
    const unsigned u = (index % columns) * DUEL_FONT_CELL * 16;
    const unsigned v = (index / columns) * DUEL_FONT_CELL * 16;
    const panel_quad_t glyph = {x, y, width, DUEL_FONT_GLYPH_SIZE,
                                {u, v, u + advance * 16, v + DUEL_FONT_GLYPH_SIZE * 16},
                                0xffffffffu, 0xffffffffu, 0};
    return emit_quad(writer, glyph, &writer->materials->banner_font,
                     1.0f / (16 * DUEL_FONT_WIDTH), 1.0f / (16 * DUEL_FONT_HEIGHT));
}

static int emit_banner_line(panel_writer_t *writer, int message, float x, float y,
                            unsigned limit) {
    if(message == -1)
        return 0;
    const banner_font_line_t *line = banner_line(message);
    if(!line)
        return -ENOTSUP;
    if(!line->width)
        return 0;

    /* SzMsg_DrawRatioX truncates the whole scaled rectangle. Keep every
     * glyph on that rectangle so rounding does not accumulate per glyph. */
    float scale = 1;
    if(line->width > limit) {
        const float ratio = (float)limit / line->width;
        const unsigned width = (unsigned)(line->width * ratio);
        scale = (float)width / line->width;
    }
    unsigned offset = 0;
    for(unsigned i = 0; i < line->count; ++i) {
        const unsigned token = duel_font_tokens[line->offset + i];
        const unsigned advance = token & 128 ? 12 : DUEL_FONT_GLYPH_SIZE;
        const float left = x + offset * scale;
        offset += advance;
        const int status = emit_banner_glyph(writer, token & 127, advance, left, y, x + offset * scale - left);
        if(status < 0)
            return status;
    }
    return 0;
}

int dotr_duel_banner_text_append(const dotr_duel_panel_materials_t *materials,
                                 const dotr_duel_card_info_t *banner, void *packets,
                                 size_t capacity, size_t *written) {
    if(!materials || !banner || !packets || !written || *written > capacity ||
       (((uintptr_t)packets | *written) & 31u) || banner->kind > DOTR_DUEL_INFO_LEADER)
        return -EINVAL;
    if(banner->kind == DOTR_DUEL_INFO_EMPTY)
        return 0;
    if(!materials->banner_font_bound)
        return -ENOENT;
    panel_writer_t writer = {materials, NULL, packets, capacity, *written, 0,
                             (0xfffff8u + 1u) * 0x1p-24f};
    int status = emit_banner_line(&writer, banner->name_message, 114, banner->top + 6, 228);
    if(!status)
        status = emit_banner_line(&writer, banner->type_message, 141, banner->top + 35, 100);
    if(!status && banner->kind == DOTR_DUEL_INFO_LEADER)
        status = emit_banner_line(&writer, banner->rank_message, 378, banner->top + 6, 88);
    if(!status)
        *written = writer.used;
    return status;
}

static int emit_layout(panel_writer_t *writer, const panel_quad_t *quads, size_t count, bool dim) {
    for(size_t i = 0; i < count; ++i) {
        panel_quad_t quad = quads[i];
        if(dim)
            quad.top = quad.bottom = 0xff606060u;
        const pvr_poly_hdr_t *header = quad.slot ? &writer->materials->icons.images[quad.slot - 6]
                                                : &writer->materials->solid;
        const int status = emit_quad(writer, quad, header, 0x1p-12f, 0x1p-12f);
        if(status < 0)
            return status;
    }
    return 0;
}

static int emit_portrait(panel_writer_t *writer, unsigned side, int index, bool visible) {
    if(index < 0)
        return 0;
    const unsigned u0 = 1024 * index + 8;
    const uint32_t shade = visible ? 0xffffffffu : 0xff606060u;
    const panel_quad_t q = {side ? 444 : 148, 24, 48, 48,
                           {u0, 8, u0 + 640, 520}, shade, shade, 0};
    return emit_quad(writer, q, &writer->materials->portraits, 0x1p-11f, 0x1p-9f);
}

static int emit_large_number(panel_writer_t *writer, float x, float y, unsigned width, unsigned value) {
    for(unsigned i = 0; i < width; ++i) {
        const unsigned digit = value % 10, u0 = 384 * (digit % 5) + 8, v0 = 384 * (digit / 5) + 8;
        const panel_quad_t q = {x + (width - 1 - i) * 20, y, 22, 22,
                               {u0, v0, u0 + 352, v0 + 352}, 0xffffffffu, 0xffffffffu, 0};
        const int status = emit_quad(writer, q, &writer->materials->digits, 0x1p-11f, 0x1p-10f);
        if(status < 0)
            return status;
        value /= 10;
        if(!value)
            break;
    }
    return 0;
}

static int emit_count(panel_writer_t *writer, float x, float y, unsigned value, bool reveal) {
    for(unsigned i = 0; i < 2; ++i) {
        const unsigned digit = i ? value % 10 : value / 10;
        if(reveal && i == 0 && !digit)
            continue;
        panel_quad_t q = small_figures[reveal ? digit : 10];
        q.x += x + i * PANEL_SMALL_FIGURE_STEP;
        q.y += y;
        const int status = emit_layout(writer, &q, 1, false);
        if(status < 0)
            return status;
    }
    return 0;
}

static int emit_player(panel_writer_t *writer, const dotr_duel_player_panel_t *panel,
                        unsigned side, bool visible, int portrait_index) {
    const panel_template_t *layout = &templates[side];
    const float x = side ? 491 : 21;
    int status = emit_layout(writer, layout->outer, COUNT(outer_0), false);
    if(!status)
        status = emit_portrait(writer, side, portrait_index, visible);
    if(!status)
        status = emit_layout(writer, layout->border, COUNT(portrait_border_0), !visible);
    if(!status)
        status = emit_layout(writer, layout->counter, COUNT(counter_board_0), false);
    if(!status)
        status = emit_large_number(writer, x + 38, 31, 4, panel->life_points);
    if(!status)
        status = emit_layout(writer, &layout->badges[!panel->human], 1, !visible);
    if(!status)
        status = emit_layout(writer, layout->labels, 2, false);
    if(!status)
        status = emit_count(writer, x + 26, 60, panel->power, panel->reveal_counts);
    if(!status)
        status = emit_layout(writer, &layout->labels[2], 1, false);
    if(!status)
        status = emit_count(writer, x + 82, 60, panel->deck, true);
    if(!status)
        status = emit_layout(writer, &layout->labels[3], 1, false);
    if(!status)
        status = emit_count(writer, x + 26, 76, panel->monsters, panel->reveal_counts);
    if(!status)
        status = emit_layout(writer, &layout->labels[4], 1, false);
    if(!status)
        status = emit_count(writer, x + 82, 76, panel->spells, panel->reveal_counts);
    return status;
}

int dotr_duel_panel_append(const dotr_duel_panel_materials_t *materials,
                            const dotr_duel_player_panels_t *panels, void *packets,
                            size_t capacity, size_t *written) {
    if(!materials || !panels || !packets || !written || *written > capacity ||
       (((uintptr_t)packets | *written) & 31u) || panels->side >= 2 || panels->slide >= 128)
        return -EINVAL;
    panel_writer_t writer = {materials, NULL, packets, capacity, *written, panels->slide,
                             (0xfffff8u + 1u) * 0x1p-24f};
    int portraits[2] = {-1, -1};
    for(unsigned side = 0; side < 2; ++side) {
        const dotr_duel_player_panel_t *panel = &panels->panels[side];
        if(panel->life_points > 9999 || panel->deck > 99 || (panel->reveal_counts &&
           (panel->power > 99 || panel->monsters > 99 || panel->spells > 99)))
            return -ERANGE;
        if(panel->portrait_row < 0)
            continue;
        for(unsigned i = 0; i < 2; ++i)
            if(materials->portrait_rows[i] == panel->portrait_row)
                portraits[side] = i;
        if(portraits[side] < 0)
            return -ENOENT;
    }
    writer.slide = -(float)panels->slide;
    const int backdrop = emit_layout(&writer, &field_backdrop[panels->side], 1, false);
    if(backdrop < 0)
        return backdrop;
    writer.slide = panels->slide;
    for(unsigned side = 0; side < 2; ++side) {
        const int status = emit_player(&writer, &panels->panels[side], side,
                                        side == panels->side, portraits[side]);
        if(status < 0)
            return status;
    }
    *written = writer.used;
    return 0;
}

static int emit_guide_frame(panel_writer_t *writer, const panel_quad_t *quads, size_t count,
                            float x, float y) {
    for(size_t i = 0; i < count; ++i) {
        panel_quad_t moved = quads[i];
        moved.x += x;
        moved.y += y;
        const int status = emit_layout(writer, &moved, 1, false);
        if(status < 0)
            return status;
    }
    return 0;
}

typedef struct {
    const panel_quad_t *border, *highlight, *gradient[2];
} banner_template_t;

static const banner_template_t banner_templates[] = {
    {banner_frame_3, banner_highlight_3, {banner_gradient_3_0, banner_gradient_3_1}},
    {banner_frame_6, banner_highlight_6, {banner_gradient_6_0, banner_gradient_6_1}},
};

static const panel_quad_t *const banner_plates[] = {banner_plates_0, banner_plates_1};
static const panel_quad_t *const banner_upper_stat_plates[] = {banner_rank_plate_0, banner_rank_plate_1};
static const panel_quad_t *const banner_lower_stat_plates[] = {banner_defense_plate_0, banner_defense_plate_1};
static const panel_quad_t *const banner_bind_plates[] = {banner_bind_plate_0, banner_bind_plate_1};

enum {
    BANNER_ATTACK, BANNER_DEFENSE, BANNER_SUMMON, BANNER_BIND,
    BANNER_RANGE, BANNER_EFFECT, BANNER_LAND_BONUS, BANNER_LAND_PENALTY,
};

static int emit_banner_badge(panel_writer_t *writer, unsigned badge, float top) {
    return emit_guide_frame(writer, &banner_badges[badge], 1, 0, top);
}

static int emit_banner_icons(panel_writer_t *writer, const dotr_duel_card_info_t *banner) {
    const float top = banner->top;
    const panel_quad_t type = banner_types[banner->type_icon];
    const panel_quad_t attribute = banner_attributes[banner->attribute];
    const panel_quad_t black = {attribute.x, top + attribute.y, attribute.width, attribute.height,
                                {0}, 0xff000000u, 0xff000000u, 0};
    const bool concealed = banner->kind == DOTR_DUEL_INFO_HIDDEN;
    int status = emit_layout(writer, &black, 1, false);
    if(!status && concealed) {
        panel_quad_t blank = black;
        blank.x = type.x;
        blank.width = type.width;
        blank.height = type.height;
        status = emit_layout(writer, &blank, 1, false);
        if(!status)
            status = emit_guide_frame(writer, banner_empty_icon, 1, type.x, top);
    }
    if(!status && !concealed)
        status = emit_guide_frame(writer, &type, 1, 0, top);
    if(!status && !concealed)
        status = emit_guide_frame(writer, &attribute, 1, 0, top);
    if(!status)
        status = emit_guide_frame(writer, banner_empty_icon, 1, attribute.x, top);
    return status;
}

static int emit_banner_leader(panel_writer_t *writer, const dotr_duel_card_info_t *banner) {
    const float top = banner->top;
    int status = 0;
    if(banner->rank > 0) {
        const unsigned width = (banner->rank - 1) % 3 + 1;
        const panel_quad_t *emblem = &banner_emblems[(banner->rank - 1) / 3];
        status = emit_guide_frame(writer, emblem, 1, 348, top + 6);
        if(!status && (width & 1))
            status = emit_guide_frame(writer, banner_star, 1, 360, top + 6);
        if(!status && (width & 2)) {
            status = emit_guide_frame(writer, banner_star, 1, 348, top + 6);
            if(!status)
                status = emit_guide_frame(writer, banner_star, 1, 360, top + 18);
        }
    }
    if(!status && banner->summon_icon)
        status = emit_banner_badge(writer, BANNER_SUMMON, top);
    float x = 348;
    for(unsigned i = 0; !status && i < COUNT(banner_abilities); ++i) {
        if(banner->leader_abilities & (1u << i)) {
            status = emit_guide_frame(writer, &banner_abilities[i], 1, x, top);
            x += 25;
        }
    }
    return status;
}

static int emit_banner_monster(panel_writer_t *writer, const dotr_duel_card_info_t *banner) {
    const float top = banner->top;
    int status = 0;
    if(banner->monster_effect)
        status = emit_banner_badge(writer, BANNER_EFFECT, top);
    if(!status)
        status = emit_banner_badge(writer, BANNER_ATTACK, top);
    if(!status)
        status = emit_large_number(writer, 381, top + 6, 4, banner->attack);
    if(!status)
        status = emit_banner_badge(writer, BANNER_DEFENSE, top);
    if(!status)
        status = emit_large_number(writer, 381, top + 35, 4, banner->defense);
    if(!status && banner->land_effect)
        status = emit_banner_badge(writer, BANNER_LAND_BONUS + banner->land_effect - 1, top);
    return status;
}

static int emit_banner_bind(panel_writer_t *writer, const dotr_duel_card_info_t *banner) {
    const float top = banner->top;
    const int status = emit_banner_badge(writer, BANNER_BIND, top);
    if(status < 0)
        return status;
    if(banner->bind != DOTR_DUEL_BIND_INFINITE)
        return emit_large_number(writer, 503, top + 35, 1, banner->bind);

    return emit_banner_glyph(writer, DUEL_FONT_BIND_DASH, DUEL_FONT_GLYPH_SIZE, 503, top + 35,
                             DUEL_FONT_GLYPH_SIZE);
}

int dotr_duel_banner_frame_append(const dotr_duel_panel_materials_t *materials,
                                  const dotr_duel_card_info_t *banner, void *packets,
                                  size_t capacity, size_t *written) {
    if(!materials || !banner || !packets || !written || *written > capacity ||
       (((uintptr_t)packets | *written) & 31u) || banner->side > 1 ||
       (banner->frame_style != 3 && banner->frame_style != 6) || banner->kind > DOTR_DUEL_INFO_LEADER ||
       banner->type_icon >= COUNT(banner_types) || banner->attribute >= COUNT(banner_attributes) ||
       banner->rank > 3 * (int)COUNT(banner_emblems) || banner->land_effect > 2)
        return -EINVAL;
    if(banner->kind != DOTR_DUEL_INFO_EMPTY && !materials->banner_font_bound)
        return -ENOENT;
    panel_writer_t writer = {materials, NULL, packets, capacity, *written, 0,
                             (0xfffff8u + 1u) * 0x1p-24f};
    const banner_template_t *layout = &banner_templates[banner->frame_style == 6];
    const unsigned side = banner->side;
    const float top = banner->top;
    int status = emit_guide_frame(&writer, layout->gradient[side], COUNT(banner_gradient_3_0), 0, top);
    if(!status)
        status = emit_guide_frame(&writer, layout->border, COUNT(banner_frame_3), 0, top);
    if(!status && banner->highlight)
        status = emit_guide_frame(&writer, layout->highlight, 1, 0, top);
    if(!status && banner->kind != DOTR_DUEL_INFO_EMPTY) {
        status = emit_guide_frame(&writer, banner_plates[side], COUNT(banner_plates_0), 0, top);
        if(!status && (banner->kind == DOTR_DUEL_INFO_LEADER || banner->kind == DOTR_DUEL_INFO_MONSTER))
            status = emit_guide_frame(&writer, banner_upper_stat_plates[side], COUNT(banner_rank_plate_0), 0, top);
        if(!status && banner->kind == DOTR_DUEL_INFO_MONSTER)
            status = emit_guide_frame(&writer, banner_lower_stat_plates[side], COUNT(banner_defense_plate_0), 0, top);
        if(!status && banner->bind)
            status = emit_guide_frame(&writer, banner_bind_plates[side], COUNT(banner_bind_plate_0), 0, top);
        if(!status)
            status = dotr_duel_banner_text_append(materials, banner, packets, capacity, &writer.used);
        if(!status) {
            writer.last = NULL;
            status = emit_banner_icons(&writer, banner);
        }
        if(!status && banner->kind == DOTR_DUEL_INFO_MONSTER)
            status = emit_banner_monster(&writer, banner);
        if(!status && banner->kind == DOTR_DUEL_INFO_LEADER)
            status = emit_banner_leader(&writer, banner);
        if(!status && banner->extended_range)
            status = emit_banner_badge(&writer, BANNER_RANGE, top);
        if(!status && banner->bind)
            status = emit_banner_bind(&writer, banner);
    }
    if(!status)
        *written = writer.used;
    return status;
}

static int emit_guide_tile(panel_writer_t *writer, guide_tile_t tile, float x, float y,
                            const pvr_poly_hdr_t *header) {
    if(!tile.width)
        return 0;
    const unsigned u = tile.u * 16, v = tile.v * 16;
    const panel_quad_t q = {x + tile.x, y + tile.y, tile.width, tile.height,
                           {u, v, u + tile.width * 16, v + tile.height * 16},
                            0xffffffffu, 0xffffffffu, 0};
    return emit_quad(writer, q, header, 1.0f / (16 * DUEL_GUIDE_WIDTH),
                     1.0f / (16 * DUEL_GUIDE_HEIGHT));
}

int dotr_duel_guide_append(const dotr_duel_panel_materials_t *materials,
                          const dotr_duel_player_panels_t *panels, void *packets,
                          size_t capacity, size_t *written) {
    if(!materials || !panels || !packets || !written || *written > capacity ||
       (((uintptr_t)packets | *written) & 31u) || panels->side >= 2 || panels->slide >= 128 ||
       panels->guide_variant < -1 || panels->guide_variant >= (int)COUNT(guide_rows) ||
       panels->field_kind >= COUNT(field_labels))
        return -EINVAL;

    panel_writer_t writer = {materials, NULL, packets, capacity, *written, -(float)panels->slide,
                             (0xfffff8u + 1u) * 0x1p-24f};
    const float left = panels->side ? 538 : 6;
    const float top = 336;
    const panel_quad_t *frame = panels->side ? guide_right : guide_left;
    _Static_assert(COUNT(guide_right) == COUNT(guide_left), "paired guide frames");
    int status = emit_guide_frame(&writer, frame, COUNT(guide_left), left, top);
    if(status < 0)
        return status;
    if(panels->guide_variant >= 0) {
        const guide_row_t *rows = guide_rows[panels->guide_variant];
        for(unsigned i = 0; i < 4; ++i) {
            const float y = top + 4 + i * 22;
            status = emit_guide_tile(&writer, rows[i].button, left + 14 + rows[i].offset_x,
                                     y + rows[i].offset_y, &materials->guide_buttons);
            if(!status)
                status = emit_guide_tile(&writer, rows[i].label, left + 40, y, &materials->guide_text);
            if(status < 0)
                return status;
        }
    }
    const float field = panels->side ? 6 : 538;
    status = emit_guide_frame(&writer, field_frame, COUNT(field_frame), field, top);
    if(!status) {
        const field_label_t *label = &field_labels[panels->field_kind];
        status = emit_guide_tile(&writer, label->tile, field + 48 - label->center, top + 67,
                                 &materials->guide_text);
    }
    if(!status)
        *written = writer.used;
    return status;
}

int dotr_duel_hand_marks_append(const dotr_duel_panel_materials_t *materials,
                               const dotr_duel_player_panels_t *panels, void *packets,
                               size_t capacity, size_t *written) {
    if(!materials || !panels || !packets || !written || *written > capacity ||
       (((uintptr_t)packets | *written) & 31u) || panels->hand_mark_count > DOTR_DUEL_HAND_CAPACITY)
        return -EINVAL;

    panel_writer_t writer = {materials, NULL, packets, capacity, *written, 0,
                             (0xfffffcu + 1u) * 0x1p-24f};
    for(unsigned i = 0; i < panels->hand_mark_count; ++i) {
        const dotr_duel_hand_mark_t *mark = &panels->hand_marks[i];
        if(mark->pick_order > 15)
            return -EINVAL;
        int status = 0;
        if(mark->selected)
            status = emit_guide_frame(&writer, hand_selected_frame, COUNT(hand_selected_frame),
                                      mark->x, mark->y);
        if(!status && mark->pick_order) {
            status = emit_guide_frame(&writer, hand_order_plate, COUNT(hand_order_plate),
                                      mark->x, mark->y);
            if(!status) {
                panel_quad_t glyph = small_figures[mark->pick_order % 10];
                glyph.x += mark->x + 16 - (PANEL_SMALL_FIGURE_STEP >> 1);
                glyph.y += mark->y - 23;
                status = emit_layout(&writer, &glyph, 1, false);
            }
        }
        if(status < 0)
            return status;
    }
    *written = writer.used;
    return 0;
}
