#include "vmu_picker_draw.h"
#include <errno.h>
#include <string.h>

typedef struct { uint8_t x, y, w, h, dy, advance; } picker_glyph_t;
#include "vmu_picker_font.inc"

static int letters(dotr_vmu_picker_draw_t *draw, const dotr_picker_label_t *label) {
    int left = label->x;
    for(unsigned i = 0; i < sizeof(label->text) && label->text[i]; ++i) {
        const char *c = strchr(picker_chars, label->text[i]);
        if(!c) return -EINVAL;
        const picker_glyph_t *g = &picker_glyphs[c - picker_chars];
        if(g->w) {
            int top = label->y + g->dy;
            int right = left + g->w, bottom = top + g->h;
            if(draw->glyph_count >= DOTR_VMU_PICKER_GLYPHS) return -ENOSPC;
            if(left < 0 || top < 0 || right > 640 || bottom > 480) return -ERANGE;
            float u0 = g->x / (float)picker_font_width, v0 = g->y / (float)picker_font_height;
            float u1 = (g->x+g->w) / (float)picker_font_width;
            float v1 = (g->y+g->h) / (float)picker_font_height;
            draw->glyphs[draw->glyph_count++] = (pvr_sprite_txr_t){
                .flags=PVR_CMD_VERTEX_EOL,
                .ax=left,.ay=bottom,.az=1,.bx=left,.by=top,.bz=1,
                .cx=right,.cy=top,.cz=1,.dx=right,.dy=bottom,
                .auv=PVR_PACK_16BIT_UV(u0,v1),.buv=PVR_PACK_16BIT_UV(u0,v0),
                .cuv=PVR_PACK_16BIT_UV(u1,v0),
            };
        }
        left += g->advance;
    }
    return 0;
}

static void sprite_material(pvr_sprite_hdr_t *material, unsigned format,
                            unsigned width, unsigned height, pvr_ptr_t surface) {
    pvr_sprite_cxt_t context;
    pvr_sprite_cxt_txr(&context, PVR_LIST_TR_POLY, format, width, height, surface, PVR_FILTER_NONE);
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    context.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.fog_type = PVR_FOG_DISABLE;
    context.blend.src = PVR_BLEND_SRCALPHA;
    context.blend.dst = PVR_BLEND_INVSRCALPHA;
    context.txr.env = PVR_TXRENV_REPLACE;
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_sprite_compile(material, &context);
}

static int retain_frame(dotr_vmu_picker_draw_t *draw, const dotr_card_frame_t *frame,
                         const dotr_picker_rect_t *rect) {
    if(rect->x < 4 || rect->y < 16 || rect->w < 20 || rect->h < 20 ||
       rect->w > 636 - rect->x || rect->h > 476 - rect->y)
        return -ERANGE;
    dotr_card_commands_t commands = {.bytes=0};
    _Alignas(32) pvr_vertex_t panel[4];
    for(unsigned j = 0; j < 4; ++j)
        panel[j] = (pvr_vertex_t){
            .flags=j==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x=rect->x + (j&1 ? rect->w : 0), .y=rect->y+4 + (j&2 ? rect->h : 0),
            .z=1, .argb=rect->argb,
        };
    int status = dotr_card_emit(&commands, &draw->solid, panel);
    if(status) return status;
    dotr_card_window_t window = {
        .center = rect->x + rect->w/2, .top = rect->y - 16, .width = rect->w, .height = rect->h
    };
    status = dotr_card_frame_before(frame, &window, &commands);
    if(status) return status;
    if(commands.bytes > sizeof(draw->frame_commands)-draw->frame_bytes)
        return -ENOSPC;
    memcpy(draw->frame_commands+draw->frame_bytes, commands.data, commands.bytes);
    draw->frame_bytes += commands.bytes;
    return 0;
}

int dotr_vmu_picker_prepare(dotr_vmu_picker_draw_t *draw,
                             const dotr_vmu_picker_layout_t *layout,
                             pvr_ptr_t texture, unsigned bank, pvr_ptr_t vmu, const dotr_card_frame_t *frame) {
    if(!draw || !layout || !texture || bank >= 64 || !frame || !frame->atlas.vram ||
       !layout->frame_count || layout->frame_count > DOTR_VMU_PICKER_FRAMES ||
       layout->icon_count > DOTR_VMU_PICKER_MAX_ROWS || (layout->icon_count && !vmu) ||
       layout->rect_count > DOTR_VMU_PICKER_RECTS || layout->label_count > DOTR_VMU_PICKER_LABELS)
        return -EINVAL;
    draw->frame_bytes = draw->panel_count = draw->glyph_count = draw->icon_count = 0;
    for(unsigned i = 0; i < layout->label_count; ++i) {
        int result = letters(draw, &layout->labels[i]);
        if(result < 0) {
            draw->glyph_count = 0;
            return result;
        }
    }
    for(unsigned i = 0; i < layout->rect_count; ++i) {
        const dotr_picker_rect_t *r = &layout->rects[i];
        for(unsigned j = 0; j < 4; ++j)
            draw->panels[draw->panel_count++] = (pvr_vertex_t){
                .flags=j==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x=r->x + (j&1 ? r->w : 0), .y=r->y + (j&2 ? r->h : 0),
                .z=1, .argb=r->argb,
            };
    }

    pvr_poly_cxt_t panel;
    pvr_poly_cxt_col(&panel,PVR_LIST_TR_POLY);
    panel.depth.write = PVR_DEPTHWRITE_DISABLE;
    panel.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    panel.gen.culling = PVR_CULLING_NONE;
    panel.gen.fog_type = PVR_FOG_DISABLE;
    pvr_poly_compile(&draw->solid, &panel);
    for(unsigned i = 0; i < layout->frame_count; ++i) {
        int status = retain_frame(draw, frame, &layout->frames[i]);
        if(status < 0) {
            draw->frame_bytes = 0;
            return status;
        }
    }

    sprite_material(&draw->font, PVR_TXRFMT_PAL4BPP | PVR_TXRFMT_4BPP_PAL(bank),
                    picker_font_width, picker_font_height, texture);
    if(layout->icon_count)
        sprite_material(&draw->vmu, PVR_TXRFMT_ARGB1555, 32, 32, vmu);
    for(unsigned i = 0; i < layout->icon_count; ++i) {
        int x = layout->icons[i].x, y = layout->icons[i].y;
        int right = x + DOTR_VMU_PICKER_ICON_SIZE;
        int bottom = y + DOTR_VMU_PICKER_ICON_SIZE;
        draw->icons[draw->icon_count++] = (pvr_sprite_txr_t){
            .flags=PVR_CMD_VERTEX_EOL,
            .ax=x,.ay=bottom,.az=1,.bx=x,.by=y,.bz=1,
            .cx=right,.cy=y,.cz=1,.dx=right,.dy=bottom,
            .auv=PVR_PACK_16BIT_UV(0,1),.buv=PVR_PACK_16BIT_UV(0,0),
            .cuv=PVR_PACK_16BIT_UV(1,0),
        };
    }
    return 0;
}

int dotr_vmu_picker_submit(const dotr_vmu_picker_draw_t *draw) {
    if(!draw || !draw->frame_bytes) return -EINVAL;
    if(pvr_prim(draw->frame_commands, draw->frame_bytes) < 0 ||
       (draw->panel_count && (pvr_prim(&draw->solid, sizeof(draw->solid)) < 0 ||
        pvr_prim(draw->panels, draw->panel_count*sizeof(draw->panels[0])) < 0)) ||
       (draw->glyph_count && (pvr_prim(&draw->font, sizeof(draw->font)) < 0 ||
        pvr_prim(draw->glyphs, draw->glyph_count*sizeof(draw->glyphs[0])) < 0)) ||
       (draw->icon_count && (pvr_prim(&draw->vmu, sizeof(draw->vmu)) < 0 ||
        pvr_prim(draw->icons, draw->icon_count*sizeof(draw->icons[0])) < 0)))
        return errno ? -errno : -EIO;
    return 0;
}
