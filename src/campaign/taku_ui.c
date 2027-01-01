/* Campaign map: objects, windows, text (Taku_*). */

#include "common.h"

#include "dreamcast/campaign_window.h"
#include <errno.h>
#define func_00217D70 Taku_Prim_Set_SP1
#define func_00218020 Taku_FT4_Set
#define func_00218C10(p,...) Taku_Prim_Set_G4((void *)(p),__VA_ARGS__)
typedef struct {
    s16 x0, y0, x1, y1;
    u8 pad08[8];
    u8 r, g, b, a;
    u8 pad14[12];
    u8 field20, field21;
    s16 field22;
    u16 index;
} Sprite_00217BD0;

typedef struct {
    s16 x, y, width, height;
    u8 pad08[8];
    u16 field10;
    u8 pad12[2];
} Entry_00217BD0;

s32 Taku_Prim_Set_SP1(s32, s16, s16, s16, s16, s16, s16, s16, s16,
                   u8, u8, u8, u8, u8, u16, u8, s16);
struct Sprite_00217CB0;
/* Complete the atlas record before declaring its array for GCC. */
struct Sprite_00217CB0 { s16 u,v,width,height; u8 pad08[8]; u16 texture; u8 pad12[2]; };
#define TAKU_RETURN_CURSOR return
extern struct Sprite_00217CB0 campaignSprites[]; /* original: tex_uv_data */


typedef struct {
    s16 x0, y0, x1, y1, x2, y2, x3, y3;
    u8 r, g, b, a;
    u8 pad14[12];
    u8 mode, flag;
    s16 depth;
    u16 texture;
} Sprite_00218020;

typedef struct {
    s16 u0, v0, u1, v1, u2, v2, u3, v3;
    u16 texture;
    u16 pad12;
} Texture_00218020;


#include "campaign.h"

typedef struct {
    s16 x0, y0, x1, y1, x2, y2, x3, y3;
    u8 data[17];
    u8 flag;
    s16 depth;
    u16 index;
} Prim_002195E0;

typedef struct {
    s16 x0, y0, x1, y1;
    s16 kind;
} Rect_002195E0;

typedef struct {
    s16 u, v, width, height;
    u8 pad08[8];
    u16 texture;
    u8 pad12[2];
} Tex_002195E0;

extern Tex_002195E0 campaignSprites_2[]; /* original: tex_uv_data */
extern u16 windowTextureTable[][0x100]; /* original: window_tex_no */

#define WINDOW_SINK_ARG(last) last, const dotr_campaign_ui_sink_t *sink
#define WINDOW_PART(p, fn, part, x, y) do { \
    (p) = fn(p, part, x, y, sink); \
    if (sink && (p) < 0) return (p); \
} while (0)

static int emit_window_sprite(const dotr_campaign_ui_sink_t *sink, const Prim_002195E0 *part,
                              const Tex_002195E0 *tex, s16 x, s16 y, s16 v) {
    if (tex->texture > 1 || tex->u < 0 || v < 0 ||
        tex->u + tex->width > 256 || v + tex->height > 256)
        return -ENOTSUP;
    /* The PVR samples at pixel centers. Give it cell edges, including
     * on the one-texel strips stretched along the portrait frame. */
    dotr_campaign_ui_quad_t quad = {.depth = 0xfffff8 + part->depth, .texture = tex->texture};
    for (unsigned i = 0; i < 4; ++i) {
        quad.corners[i] = (dotr_campaign_ui_corner_t){
            .x = x + (i & 1 ? part->x1 : part->x0), .y = y + (i & 2 ? part->y1 : part->y0),
            .u = (tex->u + (i & 1 ? tex->width : 0)) * 16,
            .v = (v + (i & 2 ? tex->height : 0)) * 16,
            .r = part->data[0], .g = part->data[1], .b = part->data[2], .a = part->data[3],
        };
    }
    return sink->emit(sink->user, &quad);
}

/* Draws one window piece. */
static inline s32 sprite_002195E0(s32 p, Prim_002195E0 *s, s16 dx, WINDOW_SINK_ARG(s16 dy)) {
    Tex_002195E0 *e = &campaignSprites_2[s->index];

    if (sink)
        return emit_window_sprite(sink, s, e, dx, dy, e->v);
    return -EINVAL;
}

/* Draws one window piece mirrored. */
static inline s32 flipped_002195E0(s32 p, Prim_002195E0 *s, s16 dx, WINDOW_SINK_ARG(s16 dy)) {
    Tex_002195E0 *e = &campaignSprites_2[s->index];

    if (sink)
        return emit_window_sprite(sink, s, e, dx, dy, e->v - 1);
    return -EINVAL;
}

/* Draws one window quad. */
static inline s32 quad_002195E0(s32 p, Prim_002195E0 *q, s16 x, WINDOW_SINK_ARG(s16 y)) {

    if (sink) {
        dotr_campaign_ui_quad_t quad = {.depth = 0xfffff8 + q->depth, .texture = DOTR_CAMPAIGN_UI_SOLID};
        const int16_t xs[] = {q->x0, q->x1, q->x2, q->x3};
        const int16_t ys[] = {q->y0, q->y1, q->y2, q->y3};
        for (unsigned i = 0; i < 4; ++i) {
            const u8 *color = q->data + 4 * i;
            quad.corners[i] = (dotr_campaign_ui_corner_t){
                .x = xs[i] + x, .y = ys[i] + y,
                .r = color[0], .g = color[1], .b = color[2], .a = color[3],
            };
        }
        return sink->emit(sink->user, &quad);
    }
    return -EINVAL;
}

/* Draws a campaign window frame for rectangle `rect_arg` in `style`, moved by (dx, dy), at `depth`, with `alpha`. */
static s32 campaign_window_set(s32 p, void *rect_arg, u16 style, u16 mode, u16 dx, u16 dy, u16 depth,
                               s32 unused, WINDOW_SINK_ARG(s16 alpha)) {
    Rect_002195E0 *rect = rect_arg;
    s32 k;
    s16 w;
    Tex_002195E0 *e;
    s16 c;
    s32 hr;

    u8 b;
    s16 x0;
    s16 x1;
    s32 hg;
    s16 y1;
    s32 hb;
    u8 r;
    Prim_002195E0 q;
    s32 t;
    u8 g;
    s16 y0;
    s32 i;

    if (style == 0) {
        r = 0x60;
        g = 0;
        b = 0;
    } else if (style == 1) {
        g = 0x60;
        r = 0;
        b = g;
    } else if (style == 2) {
        r = 0;
        g = 0;
        b = 0;
    } else if (style == 3) {
        r = 0x80;
        g = r;
        b = r;
    } else if (style == 4) {
        r = 0xFF;
        g = r;
        b = r;
    } else if (style == 5) {
        r = 0;
        g = 0;
        b = 0x60;
    } else if (style == 10) {
        t = (campaignWork.windowOpen * 0x60) >> 8;
        g = t;
        r = 0x60 - t;
        b = g;
    } else if (style == 11) {
        t = (campaignWork.windowOpen * 0x60) >> 8;
        g = 0x60 - t;
        r = t;
        b = g;
    }

    switch (rect->kind) {
    case 0:
    case 1:
    case 2:
    case 6:
    case 8:
    case 9:
    case 10:
        if (style == 2) {
            x0 = rect->x0 + 2;
            y0 = rect->y0 + 2;
            x1 = rect->x1 - 2;
            y1 = rect->y1 - 2;
            q.data[0] = q.data[4] = r;
            q.data[1] = q.data[5] = g;
            q.data[2] = q.data[6] = b;
            q.data[3] = q.data[7] = alpha;
            q.data[8] = q.data[12] = r;
            q.data[9] = q.data[13] = g;
            q.data[10] = q.data[14] = b;
            q.data[11] = q.data[15] = alpha;
            q.x0 = x0;
            q.y0 = y0;
            q.x1 = x1;
            q.y1 = y0;
            q.x2 = x0;
            q.y2 = y1;
            q.x3 = x1;
            q.y3 = y1;
            q.data[16] = mode;
            q.flag = 1;
            q.depth = depth;
            WINDOW_PART(p, quad_002195E0, &q, dx, dy);
        } else if (style != 3) {
            hr = r >> 1;
            hg = g >> 1;
            hb = b >> 1;
            for (k = 0; k < 2; k++) {
                if (k == 0) {
                    x0 = rect->x0 + 2;
                    y0 = rect->y0 + 2;
                    x1 = rect->x1 - 2;
                    y1 = (rect->y0 + rect->y1) >> 1;
                    q.data[0] = q.data[4] = hr;
                    q.data[1] = q.data[5] = hg;
                    q.data[2] = q.data[6] = hb;
                    q.data[3] = q.data[7] = alpha;
                    q.data[8] = q.data[12] = r;
                    q.data[9] = q.data[13] = g;
                    q.data[10] = q.data[14] = b;
                    q.data[11] = q.data[15] = alpha;
                } else {
                    x0 = rect->x0 + 2;
                    y0 = (rect->y0 + rect->y1) >> 1;
                    x1 = rect->x1 - 2;
                    y1 = rect->y1 - 2;
                    q.data[0] = q.data[4] = r;
                    q.data[1] = q.data[5] = g;
                    q.data[2] = q.data[6] = b;
                    q.data[3] = q.data[7] = alpha;
                    q.data[8] = q.data[12] = hr;
                    q.data[9] = q.data[13] = hg;
                    q.data[10] = q.data[14] = hb;
                    q.data[11] = q.data[15] = alpha;
                }
                q.x0 = x0;
                q.y0 = y0;
                q.x1 = x1;
                q.y1 = y0;
                q.x2 = x0;
                q.y2 = y1;
                q.x3 = x1;
                q.y3 = y1;
                q.data[16] = mode;
                q.flag = 1;
                q.depth = depth;
                WINDOW_PART(p, quad_002195E0, &q, dx, dy);
            }
        }
        for (i = 0; i < 8; i++) {
            q.index = windowTextureTable[rect->kind][i];
            q.data[0] = 0x80;
            q.data[1] = 0x80;
            q.data[2] = 0x80;
            q.data[3] = 0x80;
            q.data[16] = 1;
            q.flag = 1;
            q.depth = depth;
            if (i <= 3) {
                if (i == 0) {
                    x0 = rect->x0;
                    e = &campaignSprites_2[q.index];
                    y0 = rect->y0;
                    x1 = x0 + e->width;
                    y1 = y0 + e->height;
                } else if (i == 1) {
                    y0 = rect->y0;
                    x1 = rect->x1;
                    e = &campaignSprites_2[q.index];
                    x0 = x1 - e->width;
                    y1 = y0 + e->height;
                } else if (i == 2) {
                    x0 = rect->x0;
                    y1 = rect->y1;
                    e = &campaignSprites_2[q.index];
                    x1 = x0 + e->width;
                    y0 = y1 - e->height;
                } else {
                    x1 = rect->x1;
                    y1 = rect->y1;
                    e = &campaignSprites_2[q.index];
                    x0 = x1 - e->width;
                    y0 = y1 - e->height;
                }
            } else {
                c = windowTextureTable[rect->kind][0];
                if (i == 4) {
                    e = &campaignSprites_2[c];
                    w = e->width;
                    x0 = rect->x0 + w;
                    x1 = rect->x1 - w;
                    y0 = rect->y0;
                    y1 = y0 + e->height;
                } else if (i == 5) {
                    y1 = rect->y1;
                    e = &campaignSprites_2[c];
                    w = e->width;
                    x0 = rect->x0 + w;
                    x1 = rect->x1 - w;
                    y0 = y1 - e->height;
                } else if (i == 6) {
                    x0 = rect->x0;
                    e = &campaignSprites_2[c];
                    x1 = x0 + e->width;
                    y0 = rect->y0 + e->height;
                    y1 = rect->y1 - e->height;
                } else {
                    e = &campaignSprites_2[c];
                    x1 = rect->x1;
                    x0 = x1 - e->width;
                    y0 = rect->y0 + e->height;
                    y1 = rect->y1 - e->height;
                }
            }
            q.x0 = x0;
            q.y0 = y0;
            q.x1 = x1;
            q.y1 = y1;
            WINDOW_PART(p, sprite_002195E0, &q, dx, dy);
        }
        break;
    case 3:
        for (i = 0; i < 3; i++) {
            q.index = windowTextureTable[rect->kind][i];
            q.data[0] = r;
            q.data[1] = g;
            q.data[2] = b;
            q.data[3] = alpha;
            q.data[16] = mode;
            q.flag = 1;
            q.depth = depth;
            if (i <= 1) {
                if (i == 0) {
                    x0 = rect->x0;
                    y0 = rect->y0;
                    e = &campaignSprites_2[q.index];
                    x1 = x0 + e->width;
                    y1 = y0 + e->height;
                } else {
                    x1 = rect->x1;
                    y1 = rect->y1;
                    e = &campaignSprites_2[q.index];
                    x0 = x1 - e->width;
                    y0 = y1 - e->height;
                }
            } else {
                w = campaignSprites_2[(s16)windowTextureTable[rect->kind][0]].width;
                x0 = rect->x0 + w;
                y0 = rect->y0;
                x1 = rect->x1 - w;
                y1 = rect->y1;
            }
            q.x0 = x0;
            q.y0 = y0;
            q.x1 = x1;
            q.y1 = y1;
            WINDOW_PART(p, sprite_002195E0, &q, dx, dy);
        }
        break;
    case 4:
        hr = r >> 1;
        hg = g >> 1;
        hb = b >> 1;
        x0 = rect->x0 + 2;
        y0 = rect->y0 + 2;
        x1 = rect->x1 - 2;
        y1 = rect->y1;
        q.data[0] = q.data[4] = hr;
        q.data[1] = q.data[5] = hg;
        q.data[2] = q.data[6] = hb;
        q.data[3] = q.data[7] = alpha;
        q.data[8] = q.data[12] = hr;
        q.data[9] = q.data[13] = hg;
        q.data[10] = q.data[14] = hb;
        q.data[11] = q.data[15] = alpha;
        q.x0 = x0;
        q.y0 = y0;
        q.x1 = x1;
        q.y1 = y0;
        q.x2 = x0;
        q.y2 = y1;
        q.x3 = x1;
        q.y3 = y1;
        q.data[16] = 1;
        q.flag = 1;
        q.depth = depth;
        WINDOW_PART(p, quad_002195E0, &q, dx, dy);
        for (i = 0; i < 4; i++) {
            q.index = windowTextureTable[rect->kind][i];
            q.data[0] = 0x80;
            q.data[1] = 0x80;
            q.data[2] = 0x80;
            q.data[3] = 0x80;
            q.data[16] = 1;
            q.flag = 1;
            q.depth = depth;
            if (i <= 2) {
                if (i == 0) {
                    x0 = rect->x0;
                    y0 = rect->y0;
                    e = &campaignSprites_2[q.index];
                    x1 = x0 + e->width;
                    y1 = y0 + e->height;
                } else if (i == 1) {
                    x1 = rect->x1;
                    y1 = rect->y1;
                    e = &campaignSprites_2[q.index];
                    x0 = x1 - e->width;
                    y0 = y1 - e->height;
                } else {
                    w = campaignSprites_2[(s16)windowTextureTable[rect->kind][0]].width;
                    y0 = rect->y0;
                    x0 = rect->x0 + w;
                    x1 = rect->x1 - w;
                    y1 = rect->y1;
                }
                q.x0 = x0;
                q.y0 = y0;
                q.x1 = x1;
                q.y1 = y1;
                WINDOW_PART(p, sprite_002195E0, &q, dx, dy);
            } else {
                x0 = (rect->x0 + rect->x1) >> 1;
                y0 = (rect->y0 + rect->y1) >> 1;
                q.x0 = x0 - 0x10;
                q.y0 = y0 - 0xE;
                q.x1 = x0 + 0x10;
                q.y1 = y0 - 0xE;
                q.x2 = x0 - 0x10;
                q.y2 = y0 + 2;
                q.x3 = x0 + 0x10;
                q.y3 = y0 + 2;
                if (sink)
                    return dotr_campaign_ui_ft4(sink, &q, (s16)dx, (s16)dy, false);
            }
        }
        break;
    case 5:
        if (style == 2) {
            x0 = rect->x0 + 6;
            y0 = rect->y0 + 6;
            x1 = rect->x1 - 6;
            y1 = rect->y1;
            q.data[0] = q.data[4] = r;
            q.data[1] = q.data[5] = g;
            q.data[2] = q.data[6] = b;
            q.data[3] = q.data[7] = alpha;
            q.data[8] = q.data[12] = r;
            q.data[9] = q.data[13] = g;
            q.data[10] = q.data[14] = b;
            q.data[11] = q.data[15] = alpha;
            q.x0 = x0;
            q.y0 = y0;
            q.x1 = x1;
            q.y1 = y0;
            q.x2 = x0;
            q.y2 = y1;
            q.x3 = x1;
            q.y3 = y1;
            q.data[16] = mode;
            q.flag = 1;
            q.depth = depth;
            WINDOW_PART(p, quad_002195E0, &q, dx, dy);
        }
        for (i = 0; i < 16; i++) {
            q.data[i] = 0x80;
        }
        for (i = 0; i < 5; i++) {
            q.data[16] = 1;
            q.flag = 1;
            q.depth = depth;
            if (style == 0) {
                if (i <= 1) {
                    if (i == 0) {
                        q.index = windowTextureTable[rect->kind][2];
                        y0 = rect->y0;
                        x0 = rect->x0;
                        e = &campaignSprites_2[q.index];
                        x1 = x0 + e->width;
                        y1 = y0 + e->height;
                    } else {
                        q.index = windowTextureTable[rect->kind][3];
                        y0 = rect->y0;
                        x1 = rect->x1;
                        e = &campaignSprites_2[q.index];
                        x0 = x1 - e->width;
                        y1 = y0 + e->height;
                    }
                } else {
                    c = windowTextureTable[rect->kind][0];
                    if (i == 2) {
                        q.index = windowTextureTable[rect->kind][5];
                        y0 = rect->y0;
                        e = &campaignSprites_2[c];
                        w = e->width;
                        x0 = rect->x0 + w;
                        x1 = rect->x1 - w;
                        y1 = y0 + e->height;
                    } else if (i == 3) {
                        q.index = windowTextureTable[rect->kind][6];
                        x0 = rect->x0;
                        e = &campaignSprites_2[c];
                        x1 = x0 + e->width;
                        y0 = rect->y0 + e->height;
                        y1 = rect->y1;
                    } else {
                        q.index = windowTextureTable[rect->kind][7];
                        e = &campaignSprites_2[c];
                        x1 = rect->x1;
                        x0 = x1 - e->width;
                        y0 = rect->y0 + e->height;
                        y1 = rect->y1;
                    }
                }
                q.x0 = x0;
                q.y0 = y1;
                q.x1 = x1;
                q.y1 = y0;
                WINDOW_PART(p, flipped_002195E0, &q, dx, dy);
            } else {
                if (i <= 1) {
                    if (i == 0) {
                        q.index = windowTextureTable[rect->kind][0];
                        x0 = rect->x0;
                        y0 = rect->y0;
                        e = &campaignSprites_2[q.index];
                        x1 = x0 + e->width;
                        y1 = y0 + e->height;
                    } else {
                        q.index = windowTextureTable[rect->kind][1];
                        y0 = rect->y0;
                        x1 = rect->x1;
                        e = &campaignSprites_2[q.index];
                        x0 = x1 - e->width;
                        y1 = y0 + e->height;
                    }
                } else {
                    c = windowTextureTable[rect->kind][0];
                    if (i == 2) {
                        q.index = windowTextureTable[rect->kind][4];
                        e = &campaignSprites_2[c];
                        w = e->width;
                        x0 = rect->x0 + w;
                        x1 = rect->x1 - w;
                        y0 = rect->y0;
                        y1 = y0 + e->height;
                    } else if (i == 3) {
                        q.index = windowTextureTable[rect->kind][6];
                        x0 = rect->x0;
                        e = &campaignSprites_2[c];
                        x1 = x0 + e->width;
                        y0 = rect->y0 + e->height;
                        y1 = rect->y1;
                    } else {
                        q.index = windowTextureTable[rect->kind][7];
                        e = &campaignSprites_2[c];
                        x1 = rect->x1;
                        x0 = x1 - e->width;
                        y0 = rect->y0 + e->height;
                        y1 = rect->y1;
                    }
                }
                q.x0 = x0;
                q.y0 = y0;
                q.x1 = x1;
                q.y1 = y1;
                WINDOW_PART(p, sprite_002195E0, &q, dx, dy);
            }
        }
        break;
    case 7:
        if (style == 2) {
            x0 = rect->x0 + 6;
            y0 = rect->y0;
            x1 = rect->x1 - 6;
            y1 = rect->y1 - 6;
            q.data[0] = q.data[4] = r;
            q.data[1] = q.data[5] = g;
            q.data[2] = q.data[6] = b;
            q.data[3] = q.data[7] = alpha;
            q.data[8] = q.data[12] = r;
            q.data[9] = q.data[13] = g;
            q.data[10] = q.data[14] = b;
            q.data[11] = q.data[15] = alpha;
            q.x0 = x0;
            q.y0 = y0;
            q.x1 = x1;
            q.y1 = y0;
            q.x2 = x0;
            q.y2 = y1;
            q.x3 = x1;
            q.y3 = y1;
            q.data[16] = mode;
            q.flag = 1;
            q.depth = depth;
            WINDOW_PART(p, quad_002195E0, &q, dx, dy);
        }
        for (i = 0; i < 16; i++) {
            q.data[i] = 0x80;
        }
        for (i = 0; i < 5; i++) {
            q.data[16] = 1;
            q.flag = 1;
            q.depth = depth;
            if (style == 0) {
                if (i < 2) {
                    if (i == 0) {
                        q.index = windowTextureTable[rect->kind][0];
                        x0 = rect->x0;
                        y1 = rect->y1;
                        e = &campaignSprites_2[q.index];
                        x1 = x0 + e->width;
                        y0 = y1 - e->height;
                    } else if (i == 1) {
                        q.index = windowTextureTable[rect->kind][1];
                        x1 = rect->x1;
                        y1 = rect->y1;
                        e = &campaignSprites_2[q.index];
                        x0 = x1 - e->width;
                        y0 = y1 - e->height;
                    }
                } else {
                    c = windowTextureTable[rect->kind][0];
                    if (i == 2) {
                        q.index = windowTextureTable[rect->kind][4];
                        e = &campaignSprites_2[c];
                        w = e->width;
                        y1 = rect->y1;
                        x0 = rect->x0 + w;
                        x1 = rect->x1 - w;
                        y0 = y1 - e->height;
                    } else if (i == 3) {
                        q.index = windowTextureTable[rect->kind][6];
                        e = &campaignSprites_2[c];
                        x0 = rect->x0;
                        y0 = rect->y0;
                        x1 = x0 + e->width;
                        y1 = rect->y1 - e->height;
                    } else {
                        q.index = windowTextureTable[rect->kind][7];
                        e = &campaignSprites_2[c];
                        x1 = rect->x1;
                        y0 = rect->y0;
                        x0 = x1 - e->width;
                        y1 = rect->y1 - e->height;
                    }
                }
                q.x0 = x0;
                q.y0 = y1;
                q.x1 = x1;
                q.y1 = y0;
                WINDOW_PART(p, flipped_002195E0, &q, dx, dy);
            } else {
                if (i <= 1) {
                    if (i == 0) {
                        q.index = windowTextureTable[rect->kind][2];
                        x0 = rect->x0;
                        y1 = rect->y1;
                        e = &campaignSprites_2[q.index];
                        x1 = x0 + e->width;
                        y0 = y1 - e->height;
                    } else {
                        q.index = windowTextureTable[rect->kind][3];
                        x1 = rect->x1;
                        y1 = rect->y1;
                        e = &campaignSprites_2[q.index];
                        x0 = x1 - e->width;
                        y0 = y1 - e->height;
                    }
                } else {
                    c = windowTextureTable[rect->kind][0];
                    if (i == 2) {
                        q.index = windowTextureTable[rect->kind][5];
                        e = &campaignSprites_2[c];
                        w = e->width;
                        y1 = rect->y1;
                        x0 = rect->x0 + w;
                        x1 = rect->x1 - w;
                        y0 = y1 - e->height;
                    } else if (i == 3) {
                        q.index = windowTextureTable[rect->kind][6];
                        e = &campaignSprites_2[c];
                        x0 = rect->x0;
                        y0 = rect->y0;
                        x1 = x0 + e->width;
                        y1 = rect->y1 - e->height;
                    } else {
                        q.index = windowTextureTable[rect->kind][7];
                        e = &campaignSprites_2[c];
                        x1 = rect->x1;
                        y0 = rect->y0;
                        x0 = x1 - e->width;
                        y1 = rect->y1 - e->height;
                    }
                }
                q.x0 = x0;
                q.y0 = y0;
                q.x1 = x1;
                q.y1 = y1;
                WINDOW_PART(p, sprite_002195E0, &q, dx, dy);
            }
        }
        break;
    }
    return p;
}


int dotr_campaign_window_emit_depth(const dotr_campaign_ui_sink_t *sink,
    const dotr_campaign_window_rect_t *rect, unsigned style, int x, int y,
    unsigned alpha, unsigned depth) {
    if (!sink || !sink->emit || !rect || alpha > 128 || depth > 7 ||
        x < -2048 || x > 2048 || y < -2048 || y > 2048)
        return -EINVAL;
    if (rect->kind < 0 || rect->kind > 10 ||
        (style > 5 && style != 10 && style != 11))
        return -ENOTSUP;
    Rect_002195E0 source = {rect->x0, rect->y0, rect->x1, rect->y1, rect->kind};
    return campaign_window_set(0, &source, style, 0, x, y, depth, 128, alpha, sink);
}

int dotr_campaign_window_emit(const dotr_campaign_ui_sink_t *sink, const dotr_campaign_window_rect_t *rect,
                              unsigned style, int x, int y, unsigned alpha) {
    return dotr_campaign_window_emit_depth(sink, rect, style, x, y, alpha, 0);
}

int dotr_campaign_ui_object(const dotr_campaign_ui_sink_t *sink, const void *object, int dx, int dy) {
    Sprite_00217BD0 sprite = {0};
    __builtin_memcpy(&sprite, object, __builtin_offsetof(Sprite_00217BD0, index) + sizeof(sprite.index));
    if(sprite.index >= 256) return -ERANGE;
    const Entry_00217BD0 *texture = &((const Entry_00217BD0 *)campaignSprites)[sprite.index];
    if(texture->field10 > 1)
        return -ENOTSUP;
    /* Keep the rose on the same texel grid as its adjoining nameplate. */
    dotr_campaign_ui_quad_t quad = {.texture = texture->field10, .depth = 0xfffff8 + sprite.field22};
    for(unsigned i = 0; i < 4; ++i) {
        bool right = i & 1, bottom = i & 2;
        quad.corners[i] = (dotr_campaign_ui_corner_t){
            .x = (right ? sprite.x1 : sprite.x0) + dx,
            .y = (bottom ? sprite.y1 : sprite.y0) + dy,
            .u = 16 * (texture->x + (right ? texture->width : 0)),
            .v = 16 * (texture->y + (bottom ? texture->height : 0)),
            .r = sprite.r, .g = sprite.g, .b = sprite.b, .a = sprite.a,
        };
    }
    return sink->emit(sink->user, &quad);
}

int dotr_campaign_ui_ft4(const dotr_campaign_ui_sink_t *sink, const void *object,
                         int dx, int dy, bool flip_v) {
    Sprite_00218020 sprite = {0};
    __builtin_memcpy(&sprite, object, __builtin_offsetof(Sprite_00218020, texture) + sizeof(sprite.texture));
    if(sprite.texture >= 256) return -ERANGE;
    const Texture_00218020 *texture = &((const Texture_00218020 *)campaignSprites)[sprite.texture];
    if(texture->texture > 1)
        return -ENOTSUP;
    const s16 xy[] = {sprite.x0, sprite.y0, sprite.x1, sprite.y1,
                      sprite.x2, sprite.y2, sprite.x3, sprite.y3};
    const s16 uv[] = {texture->u0, texture->v0, texture->u1, texture->v1,
                      texture->u2, texture->v2, texture->u3, texture->v3};
    dotr_campaign_ui_quad_t quad = {
        .texture = texture->texture, .depth = 0xfffff8 + sprite.depth,
    };
    /* Opposite-vertical screen corners in the lower plaque are reflected
     * by its source geometry. Normalize row order for the window writer. */
    const unsigned row_swap = sprite.y2 < sprite.y0 ? 2 : 0;
    /* These 1:1 speaker ornaments specify the first texel, not the
     * first PVR edge. A second half-texel bias samples the neighbouring
     * gold column at the crest's right edge. Reversed runs start at
     * the far edge of their first texel instead. */
    const int u_edge = texture->u1 < texture->u0;
    const int v_edge = uv[2*(row_swap ^ 2)+1] < uv[2*row_swap+1];
    for(unsigned i = 0; i < 4; ++i) {
        const unsigned j = i ^ row_swap;
        quad.corners[i] = (dotr_campaign_ui_corner_t){
            .x = xy[2*j] + dx, .y = xy[2*j+1] + dy,
            .u = 16 * (uv[2*j] + u_edge),
            .v = 16 * (uv[2*j+1] - flip_v + v_edge),
            .r = sprite.r, .g = sprite.g, .b = sprite.b, .a = sprite.a,
        };
    }
    return sink->emit(sink->user, &quad);
}

#undef WINDOW_PART
#undef WINDOW_SINK_ARG


/* Sets a campaign coordinate record to scale 1, no rotation, no move. */
void Taku_Coord_Init(void *coord) {
    f32 *values = coord;

    values[3] = 1.0f;
    values[2] = 1.0f;
    values[1] = 1.0f;
    values[0] = 1.0f;
    values[7] = 0.0f;
    values[6] = 0.0f;
    values[5] = 0.0f;
    values[4] = 0.0f;
    values[11] = 0.0f;
    values[10] = 0.0f;
    values[9] = 0.0f;
    values[8] = 0.0f;
}

typedef struct {
    f32 m[4][4];
} Matrix_0021BB20;

/* Builds a campaign coordinate record's matrix: world-to-screen times its scale, rotation and position. */
void Taku_Coord_Set(u8 *coord) {
    Matrix_0021BB20 matrix;

    RhView_GetWorldScreenMatrix(coord + 0x30);
    RhGeom_GetScaleRotXYZTransMatrix(&matrix, coord, coord + 0x10, coord + 0x20);
    RhGeom_MulMatrix((coord + 0x30), &matrix);
}

/* Copies a 3-float vector. */
void Taku_Vector_Set(void *dst, void *src) {
    ((f32 *)dst)[0] = ((f32 *)src)[0];
    ((f32 *)dst)[1] = ((f32 *)src)[1];
    ((f32 *)dst)[2] = ((f32 *)src)[2];
}

/* The screen position of world point `point` on the campaign map into (outX, outY); -1 when off screen. */
void Taku_3D_2D_Set(s32 *outX, s32 *outY, s32 point) {
    u16 projected[6];
    f32 depth;

    if (Ex3d_RotTransPers((void *)point, D_00299F90, projected, &depth) != 0) {
        *outX = ((s32) projected[0] >> 4) - 0x6C0;
        *outY = ((s32) projected[1] >> 4) - 0x720;
    } else {
        *outX = -1;
        *outY = -1;
    }
}

/* Builds a smooth path through `count` points (a cubic spline), `spacing` apart, into outX / outY. */
void Taku_spline2(f32 *outX, f32 *outY, s16 *outCount, f32 *points,
                   f32 *intervals, s32 count, s16 mode, f32 spacing) {
    f32 lower[64];
    f32 diagonal[64];
    f32 upper[64];
    f32 slopes[2][64];
    f32 rhs[2][64];
    f32 cubic[2];
    f32 quadratic[2];
    f32 linear[2];
    f32 constant[2];
    s32 i;
    s32 dimension;
    s32 written;

    diagonal[0] = 2.0f * intervals[0];
    upper[0] = intervals[0];
    lower[count - 1] = intervals[count - 2];
    diagonal[count - 1] = 2.0f * intervals[count - 2];
    for (i = 1; i <= count - 2; i++) {
        lower[i] = intervals[i];
        diagonal[i] = 2.0f * (intervals[i - 1] + intervals[i]);
        upper[i] = intervals[i - 1];
    }

    {
        dimension = 0;
        while (1) {
            rhs[dimension][0] = 3.0f * (points[dimension + 2] - points[dimension]);
            rhs[dimension][count - 1] = 3.0f *
                ((points + dimension)[2 * count - 2] - (points + dimension)[2 * count - 4]);
            for (i = 1; i <= count - 2; i++) {
                rhs[dimension][i] = func_0021C320((points + dimension)[2 * i - 2],
                    (points + dimension)[2 * i], (points + dimension)[2 * i + 2],
                    intervals[i - 1], intervals[i]);
            }
            tri_diag(lower, diagonal, upper, rhs[dimension], slopes[dimension], count);
            dimension++;
            if (dimension > 1) {
                break;
            }
        }
    }

    {
    dimension = 0;
    written = 0;
    for (; dimension < count - 1; dimension++) {
        i = 0;
        while (1) {
            cubic[i] = (slopes[i][dimension] + slopes[i][dimension + 1]) /
                (intervals[0] * intervals[0]) +
                (2.0f * (points[i] - points[i + 2])) /
                func_001A6C48(intervals[0], 3.0f);
            quadratic[i] = (3.0f * (points[i + 2] - points[i])) /
                (intervals[0] * intervals[0]) -
                (2.0f * slopes[i][dimension] + slopes[i][dimension + 1]) / intervals[0];
            linear[i] = slopes[i][dimension];
            constant[i] = points[i];
            i++;
            if (i > 1) {
                break;
            }
        }
        if (mode == 1) {
            if (dimension < count - 2) {
                f32 t;
                for (t = 0.0f; t <= intervals[0] - 0.1f; t += 0.1f) {
                    outX[written] = constant[0] + t *
                        (linear[0] + t * (quadratic[0] + cubic[0] * t));
                    outY[written] = constant[1] + t *
                        (linear[1] + t * (quadratic[1] + cubic[1] * t));
                    written++;
                }
            } else {
                f32 t;
                for (t = 0.0f; t <= intervals[0]; t += 0.1f) {
                    outX[written] = constant[0] + t *
                        (linear[0] + t * (quadratic[0] + cubic[0] * t));
                    outY[written] = constant[1] + t *
                        (linear[1] + t * (quadratic[1] + cubic[1] * t));
                    written++;
                }
            }
        } else {
            s16 samples;
            f32 dx;
            f32 dySquared;

            dx = points[2] - points[0];
            dySquared = func_001A6C48(points[3] - points[1], 2.0f);
            dx = func_001A6C48(dx, 2.0f);
            samples = func_001A22C0(func_001A6C60(dx + dySquared) / spacing);
            if (dimension < count - 2) {
                f32 t;
                for (i = 0; i < samples;) {
                    t = ((f32)i * intervals[0]) / (f32)samples;
                    i++;
                    outX[written] = constant[0] + t *
                        (linear[0] + t * (quadratic[0] + cubic[0] * t));
                    outY[written] = constant[1] + t *
                        (linear[1] + t * (quadratic[1] + cubic[1] * t));
                    written++;
                }
            } else {
                f32 t;
                for (i = 0; i <= samples;) {
                    t = ((f32)i * intervals[0]) / (f32)samples;
                    i++;
                    outX[written] = constant[0] + t *
                        (linear[0] + t * (quadratic[0] + cubic[0] * t));
                    outY[written] = constant[1] + t *
                        (linear[1] + t * (quadratic[1] + cubic[1] * t));
                    written++;
                }
            }
        }
        *outCount = written - 1;
        points += 2;
        intervals++;
    }
    }
}

/* The slope term of a cubic spline at a point from its neighbours and intervals. */
f32 func_0021C320(f32 fparg0, f32 fparg1, f32 fparg2, f32 fparg3, f32 fparg4) {
    return 3.0f * (((fparg4 * (fparg1 - fparg0)) / fparg3) + ((fparg3 * (fparg2 - fparg1)) / fparg4));
}

/* Solves a tridiagonal system of n equations (for the spline). */
void tri_diag(f32 *a, f32 *b, f32 *c, f32 *r, f32 *u, s32 n) {
    f32 gamma[64];
    f32 denominator;
    s32 i;

    denominator = b[0];
    u[0] = r[0] / denominator;
    for (i = 1; i < n; i++) {
        gamma[i] = c[i - 1] / denominator;
        denominator = b[i] - a[i] * gamma[i];
        u[i] = (r[i] - a[i] * u[i - 1]) / denominator;
    }
    for (i = n - 2; i >= 0; i--) {
        u[i] -= gamma[i + 1] * u[i + 1];
    }
}
