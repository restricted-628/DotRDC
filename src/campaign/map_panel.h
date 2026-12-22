/* SH-4 only. The original panel routines carry this frame-local cursor
 * instead of a packet address. No global text slot or GPU state is changed. */
#ifndef DOTR_MAP_PANEL_H
#define DOTR_MAP_PANEL_H
#include "dreamcast/campaign_map_ui.h"
#include <errno.h>

typedef struct {
    const dotr_campaign_map_ui_t *ui;
    int error, message;
    struct { int pad[3], w; } info;
} MapPanel;
_Static_assert(sizeof(MapPanel *) == sizeof(s32), "SH-4 panel cursor");

static inline s32 panel_result(MapPanel *p, int result) {
    if(!p->error && result) p->error = result < 0 ? result : -EIO;
    return (s32)p;
}

static inline s32 panel_window(MapPanel *p, const void *data, u16 style, s16 x, s16 y,
                               u16 depth, s16 alpha) {
    dotr_campaign_window_rect_t rect;
    __builtin_memcpy(&rect, data, sizeof rect);
    return panel_result(p, p->error ? 0 : dotr_campaign_window_emit_depth(
        &p->ui->quads, &rect, style, x, y, alpha, depth));
}

static inline s32 panel_object(MapPanel *p, const void *data, s16 x, s16 y) {
    if(p->error) return (s32)p;
    if(data == campaignButtonIcons || data == camp_sys_icon_button) {
        const s16 *xy = data;
        return panel_result(p, p->ui->button(p->ui->quads.user,
            data == camp_sys_icon_button ? DOTR_KEY_A : DOTR_KEY_START, xy[0]+x, xy[1]+y));
    }
    return panel_result(p, dotr_campaign_ui_object(&p->ui->quads, data, x, y));
}

/* Only the Save item changes. Use the slide and hover-adjusted bounds
 * from SYS_ICON, leaving the authored selection rectangle untouched. */
static inline void panel_vmu(MapPanel *p, const s16 *bounds, int y) {
    if(p->error) return;
    dotr_campaign_ui_quad_t q = {.texture=DOTR_CAMPAIGN_UI_VMU, .depth=0xfffff8+bounds[17]};
    for(unsigned i=0; i<4; ++i) {
        const int right = i&1, bottom = i>>1;
        q.corners[i] = (dotr_campaign_ui_corner_t){
            .x=bounds[2*right], .y=bounds[2*bottom+1]+y,
            .u=right*32*16, .v=bottom*32*16, .r=128, .g=128, .b=128, .a=128};
    }
    panel_result(p, p->ui->quads.emit(p->ui->quads.user, &q));
}

static inline s32 panel_ft(MapPanel *p, const void *data, s16 x, s16 y, int flip) {
    return panel_result(p, p->error ? 0 : dotr_campaign_ui_ft4(&p->ui->quads, data, x, y, flip == 2));
}

static inline void panel_hand(MapPanel *p, const void *data, s16 x, s16 y) {
    extern s16 map_atlas[][10] __asm__("_campaignSprites");
    s16 row[19];
    __builtin_memcpy(row, data, sizeof row);
    if((u16)row[18] >= 256) {
        panel_result(p, -ERANGE);
        return;
    }
    row[0] = row[1] = 0;
    row[2] = map_atlas[row[18]][2];
    row[3] = map_atlas[row[18]][3];
    panel_object(p, row, x, y);
}

static inline s32 panel_gradient(MapPanel *p, const void *data, s16 x, s16 y, s16 dx, s16 dy) {
    if(p->error) return (s32)p;
    struct { s16 xy[8]; u8 rgba[4][4], mode, flags; s16 depth; } src;
    __builtin_memcpy(&src, data, sizeof src);
    dotr_campaign_ui_quad_t q = {.texture=DOTR_CAMPAIGN_UI_SOLID, .depth=0xfffff8+src.depth};
    for(unsigned i=0; i<4; ++i) {
        const u8 *c = src.rgba[i];
        q.corners[i] = (dotr_campaign_ui_corner_t){
            .x=src.xy[2*i]+x+((i&1) ? dx : 0), .y=src.xy[2*i+1]+y+((i&1) ? dy : 0),
            .r=c[0], .g=c[1], .b=c[2], .a=c[3]};
    }
    return panel_result(p, p->ui->quads.emit(p->ui->quads.user, &q));
}

static inline s32 panel_measure(MapPanel *p, int id) {
    p->message = id;
    int width = p->error ? 0 : p->ui->width(p->ui->quads.user, id);
    if(width <= 0 || width > 32751) {
        p->info.w = 1;
        return panel_result(p, width < 0 ? width : -ERANGE);
    }
    p->info.w = width;
    return (s32)p;
}

static inline s32 panel_text(MapPanel *p, dotr_map_text_kind_t kind, int x, int y, int font,
                             int flags, int count, int value, const void *label,
                             float sx, float sy, const void *color) {
    if(p->error) return (s32)p;
    dotr_map_text_t text = {.kind=kind, .x=x, .y=y, .font=font, .flags=flags,
        .count=count, .value=value, .scale_x=sx, .scale_y=sy, .color={128,128,128,128}};
    if(color) __builtin_memcpy(text.color, color, 4);
    if(kind == DOTR_MAP_LABEL) {
        if(!label || (unsigned)count > sizeof text.label) return panel_result(p, -EINVAL);
        __builtin_memcpy(text.label, label, count);
    }
    return panel_result(p, p->ui->text(p->ui->quads.user, &text));
}
#endif
