#include "practice_lesson.h"

#include <errno.h>
#include <string.h>

enum { PAGE_PALETTE = 50, FIRST_PAGE = 0x9dc };

typedef struct {
    const uint8_t *data;
    unsigned width, height, text_width, text_height;
} practice_page_t;

typedef struct {
    uint16_t slot, u0, v0, u1, v1;
} practice_border_t;

#include "practice_lesson_pages.inc"

int dotr_practice_lesson_open(dotr_practice_lesson_t *owner, const dotr_duel_window_view_t *windows) {
    int status = dotr_duel_window_icon_bind(&owner->windows, windows);
    if(status < 0)
        return status;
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

    for(unsigned i = 0; i < DOTR_LESSON_PAGES; ++i) {
        const practice_page_t *page = &lesson_pages[i];
        pvr_txr_surface_t *surface = &owner->surfaces[i];
        const size_t bytes = page->width * page->height / 2;
        if(pvr_txr_surface_alloc(surface, page->width, page->height, PVR_TXR_SURFACE_PAL4BPP,
                                  PVR_TXR_SURFACE_TWIDDLED, false) < 0)
            return -errno;
        if(pvr_txr_surface_upload(surface, page->data, bytes, PVR_TXR_TRANSFER_CPU) < 0)
            return -errno;
        pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY, PVR_TXRFMT_PAL4BPP | PVR_TXRFMT_4BPP_PAL(PAGE_PALETTE),
                        page->width, page->height, surface->vram, PVR_FILTER_NONE);
        context.gen.culling = PVR_CULLING_NONE;
        context.depth.comparison = PVR_DEPTHCMP_GEQUAL;
        context.depth.write = PVR_DEPTHWRITE_DISABLE;
        context.txr.env = PVR_TXRENV_MODULATEALPHA;
        context.txr.uv_clamp = PVR_UVCLAMP_UV;
        pvr_poly_compile(&owner->pages[i], &context);
    }
    return pvr_set_pal_entries(PAGE_PALETTE * 16, lesson_palette, 16) < 0 ? -errno : 0;
}

typedef struct { float x, y, width, height; } rect_t;

static int quad(dotr_field_packet_buffer_t *ui, const pvr_poly_hdr_t *header, rect_t rect,
                float u0, float v0, float u1, float v1, uint32_t top, uint32_t bottom) {
    const size_t bytes = sizeof(pvr_poly_hdr_t) + 4 * sizeof(pvr_vertex_t);
    if(ui->capacity - ui->bytes < bytes)
        return -ENOSPC;
    uint8_t *next = (uint8_t *)ui->packets + ui->bytes;
    memcpy(next, header, sizeof(*header));
    pvr_vertex_t *out = (void *)(next + sizeof(*header));
    for(unsigned i = 0; i < 4; ++i)
        out[i] = (pvr_vertex_t){
            .flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = rect.x + (i & 1 ? rect.width : 0), .y = rect.y + 16 + (i & 2 ? rect.height : 0),
            .z = 0xffffff * 0x1p-24f, .u = i & 1 ? u1 : u0, .v = i & 2 ? v1 : v0,
            .argb = i & 2 ? bottom : top,
        };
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

int dotr_practice_lesson_append(const dotr_practice_lesson_t *owner,
                                const dotr_practice_after_t *frame, dotr_field_packet_buffer_t *ui) {
    if(frame->message < FIRST_PAGE || frame->message >= FIRST_PAGE + DOTR_LESSON_PAGES)
        return -ENOTSUP;
    const unsigned index = frame->message - FIRST_PAGE;
    const practice_page_t *page = &lesson_pages[index];
    int title_width = 0;
    for(unsigned i = 0; i < sizeof(lesson_title) / sizeof(*lesson_title); ++i)
        title_width += lesson_title[i].u1 - lesson_title[i].u0;
    const int label_w = title_width + 24, label_h = LESSON_TITLE_HEIGHT + 12;
    const int width = (page->text_width > (unsigned)label_w ? (int)page->text_width : label_w) + 24;
    const int height = page->text_height + label_h + 36;
    const int x = frame->x + 320, y = frame->y + 224;
    const uint32_t shade = 0xff000000 | ((frame->brightness * 255 + 64) >> 7) * 0x010101;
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
    if(status == 0)
        status = quad(ui, &owner->pages[index],
                      (rect_t){x-(page->text_width>>1),y+label_h+24,page->text_width,page->text_height},
                      0,0,(float)page->text_width/page->width,(float)page->text_height/page->height,
                      0xffffffff,0xffffffff);
    return status;
}

void dotr_practice_lesson_close(dotr_practice_lesson_t *owner) {
    for(unsigned i = 0; i < DOTR_LESSON_PAGES; ++i)
        pvr_txr_surface_release(&owner->surfaces[i]);
}
