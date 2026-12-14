#include "practice_lesson.h"
#include "duel_dialog.h"
#include "duel_window_media.h"
#include "dreamcast/maple_controls.h"

#include <errno.h>
#include <string.h>

enum { FIRST_PAGE = 0x9dc, LAST_PAGE = 0xbe8, FIRST_ALT = 3054, LAST_ALT = 3072,
       BASE_PAGES = LAST_PAGE - FIRST_PAGE + 1,
       TUTORIAL_PAGES = BASE_PAGES + LAST_ALT - FIRST_ALT + 1, HAND_ANGLE = 0x800 };

typedef struct {
    uint16_t message, offset, length, count, text_width, text_height;
} practice_page_t;

typedef struct {
    uint16_t slot, u0, v0, u1, v1;
} practice_border_t;

typedef struct {
    uint16_t message, x, y, key;
} practice_button_t;

/* Inline button cells use the current HUD generation, not the text palette. */
#include "practice_lesson_pages.inc"

static void prepare_hand(dotr_practice_lesson_t *owner) {
    extern void RhGeom_GetRotXYZMatrix(void *, void *);
    float matrix[16];
    int angles[4] = {0, 0, HAND_ANGLE << 8};
    RhGeom_GetRotXYZMatrix(matrix, angles);
    const int half_w = (lesson_hand[0].u1 - lesson_hand[0].u0) >> 1;
    const int half_h = (lesson_hand[0].v1 - lesson_hand[0].v0) >> 1;
    for(unsigned part = 0; part < 2; ++part) {
        const int w = part ? lesson_hand[1].u1 - lesson_hand[1].u0 : 2 * half_w;
        const int h = part ? lesson_hand[1].v1 - lesson_hand[1].v0 : 2 * half_h;
        for(unsigned corner = 0; corner < 4; ++corner) {
            const float x = (corner & 1 ? w : 0) - half_w;
            const float y = (corner & 2 ? h : 0) - half_h;
            owner->hand_subpixel[part * 4 + corner][0] = (int)(16 * (x * matrix[0] + y * matrix[4]));
            owner->hand_subpixel[part * 4 + corner][1] = (int)(16 * (x * matrix[1] + y * matrix[5]));
        }
    }
}

int dotr_practice_lesson_open(dotr_practice_lesson_t *owner, const dotr_duel_window_view_t *windows,
                              const pvr_txr_surface_t *glyphs) {
    if(!glyphs || !glyphs->vram || glyphs->capacity < LESSON_ATLAS_W * LESSON_ATLAS_H / 2)
        return -ENODATA;
    int status = dotr_duel_window_icon_bind(&owner->windows, windows);
    if(status < 0)
        return status;
    prepare_hand(owner);
    pvr_poly_cxt_t context;
    pvr_poly_cxt_col(&context, PVR_LIST_TR_POLY);
    context.gen.culling = PVR_CULLING_NONE;
    context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    pvr_poly_compile(&owner->solid, &context);
    context.blend.src = PVR_BLEND_INVDESTCOLOR;
    context.blend.dst = PVR_BLEND_ZERO;
    pvr_poly_compile(&owner->invert, &context);
    context.blend.src = PVR_BLEND_ONE;
    context.blend.dst = PVR_BLEND_ONE;
    pvr_poly_compile(&owner->add, &context);

    pvr_sprite_cxt_t font;
    pvr_sprite_cxt_txr(&font, PVR_LIST_TR_POLY, PVR_TXRFMT_PAL4BPP | PVR_TXRFMT_4BPP_PAL(DOTR_DUEL_LESSON_BANK),
                       LESSON_ATLAS_W, LESSON_ATLAS_H, glyphs->vram, PVR_FILTER_NONE);
    font.gen.culling = PVR_CULLING_NONE;
    font.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    font.depth.write = PVR_DEPTHWRITE_DISABLE;
    font.txr.env = PVR_TXRENV_MODULATEALPHA;
    font.txr.uv_clamp = PVR_UVCLAMP_UV;
    pvr_sprite_compile(&owner->text, &font);
    return 0;
}

int dotr_practice_lesson_activate(void) {
    if(pvr_set_pal_entries(DOTR_DUEL_LESSON_BANK * 16, lesson_palette, 16) < 0)
        return errno ? -errno : -EIO;
    return 0;
}

typedef struct { float x, y, width, height; } rect_t;

static void corners(pvr_vertex_t out[4], rect_t rect,
                    float u0, float v0, float u1, float v1, uint32_t top, uint32_t bottom) {
    for(unsigned i = 0; i < 4; ++i)
        out[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = rect.x + (i & 1 ? rect.width : 0), .y = rect.y + 16 + (i & 2 ? rect.height : 0),
            .z = 0xffffff * 0x1p-24f, .u = i & 1 ? u1 : u0, .v = i & 2 ? v1 : v0,
            .argb = i & 2 ? bottom : top,
        };
}

static int quad(dotr_field_packet_buffer_t *ui, const pvr_poly_hdr_t *header, rect_t rect,
                float u0, float v0, float u1, float v1, uint32_t top, uint32_t bottom) {
    const size_t bytes = sizeof(pvr_poly_hdr_t) + 4 * sizeof(pvr_vertex_t);
    if(ui->capacity - ui->bytes < bytes)
        return -ENOSPC;
    uint8_t *next = (uint8_t *)ui->packets + ui->bytes;
    memcpy(next, header, sizeof(*header));
    corners((void *)(next + sizeof(*header)), rect, u0, v0, u1, v1, top, bottom);
    ui->bytes += bytes;
    return 0;
}

static int text(dotr_field_packet_buffer_t *ui, const pvr_sprite_hdr_t *header,
                const practice_page_t *page, int x, int y) {
    if(!page->count)
        return 0;
    const size_t bytes = sizeof(*header) + sizeof(pvr_sprite_txr_t) * page->count;
    if(ui->capacity - ui->bytes < bytes)
        return -ENOSPC;
    uint8_t *next = (uint8_t *)ui->packets + ui->bytes;
    memcpy(next, header, sizeof(*header));
    pvr_sprite_txr_t *out = (void *)(next + sizeof(*header));
    const unsigned pitch = LESSON_ATLAS_W / LESSON_CELL;
    const float depth = 0xffffff * 0x1p-24f;
    /* One byte per cell. The cook counts visible sprites separately so
     * admission stays exact without storing a pair of coordinates per glyph. */
    unsigned row = 0, pen = 0;
    for(unsigned i = 0; i < page->length; ++i) {
        const unsigned token = lesson_tokens[page->offset + i];
        const unsigned index = token & 0x7f;
        if(index == LESSON_BREAK) {
            pen = 0;
            row += 22;
            continue;
        }
        const unsigned width = token & 0x80 ? 12 : 22;
        const int dx = pen;
        pen += width;
        if(index == LESSON_SPACE) continue;
        const unsigned u = LESSON_CELL * (index % pitch), v = LESSON_CELL * (index / pitch);
        const float u0 = (float)u / LESSON_ATLAS_W, v0 = (float)v / LESSON_ATLAS_H;
        const float u1 = (float)(u + width) / LESSON_ATLAS_W, v1 = (float)(v + 22) / LESSON_ATLAS_H;
        const float left = x + dx, top = y + (int)row + 16;
        const float right = left + width, bottom = top + 22;
        /* The TA derives D's texture coordinates and depth from A/B/C. */
        *out++ = (pvr_sprite_txr_t){
            .flags = PVR_CMD_VERTEX_EOL,
            .ax = left,  .ay = bottom, .az = depth, .auv = PVR_PACK_16BIT_UV(u0, v1),
            .bx = left,  .by = top,    .bz = depth, .buv = PVR_PACK_16BIT_UV(u0, v0),
            .cx = right, .cy = top,    .cz = depth, .cuv = PVR_PACK_16BIT_UV(u1, v0),
            .dx = right, .dy = bottom,
        };
    }
    ui->bytes += bytes;
    return 0;
}

static uint32_t color(const uint8_t rgba[4]) {
    const unsigned a = (rgba[3] * 255 + 64) >> 7;
    return a << 24 | (unsigned)rgba[2] << 16 | (unsigned)rgba[1] << 8 | rgba[0];
}

static int chrome(const dotr_practice_lesson_t *owner, dotr_field_packet_buffer_t *ui,
                  unsigned style, rect_t box, uint32_t shade) {
    const practice_border_t *parts = lesson_border[style];
    const uint8_t *margin = lesson_margins[style];
    rect_t fill = {box.x + margin[0], box.y + margin[2], box.width, (int)box.height >> 1};
    const uint32_t top = color(lesson_ink[style]), middle = color(lesson_ink[style] + 4);
    int status;
    if(style == 0) {
        /* Outer style 1 uses the GS reverse-subtract white gradient. */
        rect_t full = fill;
        full.height *= 2;
        const uint32_t scaled = 0xff000000 | (top >> 24) * 0x010101;
        status = quad(ui, &owner->invert, full, 0, 0, 0, 0, 0xffffffff, 0xffffffff);
        if(status == 0)
            status = quad(ui, &owner->add, full, 0, 0, 0, 0, scaled, scaled);
        if(status == 0)
            status = quad(ui, &owner->invert, full, 0, 0, 0, 0, 0xffffffff, 0xffffffff);
    } else {
        status = quad(ui, &owner->solid, fill, 0, 0, 0, 0, top, middle);
        fill.y += fill.height;
        if(status == 0)
            status = quad(ui, &owner->solid, fill, 0, 0, 0, 0, middle, top);
    }
    if(status < 0)
        return status;

    const float inner_width = box.width - (parts[0].u1 - parts[0].u0) -
        (parts[2].u1 - parts[2].u0) + margin[0] + margin[1];
    const float inner_height = box.height - (parts[0].v1 - parts[0].v0) -
        (parts[6].v1 - parts[6].v0) + margin[2] + margin[3];
    float y = box.y - 0.5f;
    for(unsigned row = 0; row < 3; ++row) {
        float x = box.x - 0.5f, height = 0;
        for(unsigned col = 0; col < 3; ++col) {
            const practice_border_t *part = &parts[3 * row + col];
            const float width = col == 1 ? inner_width : part->u1 - part->u0;
            height = row == 1 ? inner_height : part->v1 - part->v0;
            if((row != 1 || col != 1) && width > 0 && height > 0) {
                status = quad(ui, &owner->windows.images[part->slot - 6], (rect_t){x,y,width,height},
                    part->u0 / 256.0f, part->v0 / 256.0f, part->u1 / 256.0f, part->v1 / 256.0f,
                    shade, shade);
                if(status < 0)
                    return status;
            }
            x += width;
        }
        y += height;
    }
    return 0;
}

static int hand(const dotr_practice_lesson_t *owner, const dotr_practice_after_t *frame,
                dotr_field_packet_buffer_t *ui) {
    if(frame->hand_angle != HAND_ANGLE)
        return -ENOTSUP;
    const pvr_poly_hdr_t *header = &owner->windows.images[lesson_hand[0].slot - 6];
    const size_t bytes = sizeof(*header) + 8 * sizeof(pvr_vertex_t);
    if(ui->capacity - ui->bytes < bytes)
        return -ENOSPC;
    uint8_t *next = (uint8_t *)ui->packets + ui->bytes;
    memcpy(next, header, sizeof(*header));
    pvr_vertex_t *out = (void *)(next + sizeof(*header));
    for(unsigned part = 0; part < 2; ++part) {
        const practice_border_t *image = &lesson_hand[part];
        corners(out, (rect_t){0},
                (image->u0 + 0.5f)/256, (image->v0 + 0.5f)/256,
                (image->u1 - 0.5f)/256, (image->v1 - 0.5f)/256, 0xffffffff, 0xffffffff);
        for(unsigned corner = 0; corner < 4; ++corner) {
            const int16_t *offset = owner->hand_subpixel[part * 4 + corner];
            out[corner].x = frame->hand_x + 320 + offset[0] * 0x1p-4f;
            out[corner].y = frame->hand_y + 240 + offset[1] * 0x1p-4f;
        }
        out += 4;
    }
    ui->bytes += bytes;
    return 0;
}

int dotr_practice_lesson_append(const dotr_practice_lesson_t *owner,
                                const dotr_practice_after_t *frame, dotr_field_packet_buffer_t *ui,
                                const dotr_duel_panel_materials_t *materials) {
    if(frame->hand_visible) {
        const int status = hand(owner, frame, ui);
        if(status < 0)
            return status;
    }
    if(frame->dialog == DOTR_PRACTICE_NO_DIALOG)
        return 0;
    const practice_page_t *page = NULL;
    const bool tutorial = frame->dialog == DOTR_PRACTICE_TUTORIAL;
    if(tutorial && frame->message >= FIRST_PAGE && frame->message <= LAST_PAGE) {
        page = &lesson_pages[frame->message - FIRST_PAGE];
    } else if(tutorial && frame->message >= FIRST_ALT && frame->message <= LAST_ALT) {
        page = &lesson_pages[BASE_PAGES + frame->message - FIRST_ALT];
    } else if(frame->dialog == DOTR_PRACTICE_CARD_NAME) {
        for(unsigned i = TUTORIAL_PAGES; i < sizeof(lesson_pages) / sizeof(*lesson_pages); ++i) {
            if(lesson_pages[i].message == frame->message) {
                page = &lesson_pages[i];
                break;
            }
        }
    }
    if(!page)
        return tutorial ? -ENOTSUP : dotr_duel_notice_append(materials,frame,ui);
    const int x = frame->x + 320, y = frame->y + 224;
    const uint32_t shade = 0xff000000 | ((frame->brightness * 255 + 64) >> 7) * 0x010101;
    if(!tutorial) {
        const int width = page->text_width + 24, height = page->text_height + 24;
        int status = chrome(owner, ui, 0, (rect_t){x-(width>>1)-4, y, width, height}, shade);
        return status < 0 ? status : text(ui, &owner->text, page, x-(page->text_width>>1), y+16);
    }
    int title_width = 0;
    for(unsigned i = 0; i < sizeof(lesson_title) / sizeof(*lesson_title); ++i)
        title_width += lesson_title[i].u1 - lesson_title[i].u0;
    const int label_w = title_width + 24, label_h = LESSON_TITLE_HEIGHT + 12;
    const int width = (page->text_width > (unsigned)label_w ? (int)page->text_width : label_w) + 24;
    const int height = page->text_height + label_h + 36;
    int status = chrome(owner, ui, 0, (rect_t){x-(width>>1)-4, y, width, height}, shade);
    if(status == 0)
        status = chrome(owner, ui, 1, (rect_t){x-(label_w>>1), y+12, label_w, label_h}, shade);
    int cursor = x - (title_width >> 1);
    for(unsigned i = 0; status == 0 && i < sizeof(lesson_title) / sizeof(*lesson_title); ++i) {
        const practice_border_t *letter = &lesson_title[i];
        const unsigned w = letter->u1 - letter->u0, h = letter->v1 - letter->v0;
        status = quad(ui, &owner->windows.images[letter->slot - 6], (rect_t){cursor,y+20,w,h},
                      (letter->u0 + 0.5f)/256, (letter->v0 + 0.5f)/256,
                      (letter->u1 + 0.5f)/256, (letter->v1 + 0.5f)/256, 0xffffffff, 0xffffffff);
        cursor += w;
    }
    const int left = x-(page->text_width>>1), top = y+label_h+24;
    if(status == 0)
        status = text(ui, &owner->text, page, left, top);
    for(unsigned i=0; !status && i<sizeof(lesson_buttons)/sizeof(*lesson_buttons); ++i) {
        const practice_button_t *button = &lesson_buttons[i];
        if(button->message == page->message)
            status = dotr_maple_glyph_append(materials,button->key,left+button->x,top+button->y,
                                            ui->packets,ui->capacity,&ui->bytes);
    }
    return status;
}
