#include "common.h"
#include "dreamcast/effect_quad.h"
#include "dreamcast/c603_draw.h"
#include "dreamcast/c605_card.h"

/* Native entries for the private EE jumps and handler addresses in this overlay. */
static s32 func_01E00920_c603(void *raw_o, void *raw_cam, void *raw_g);
#define c603_01E00920 func_01E00920_c603

/* shape b000:01E00100, 38 insns, 169 copies: one colour into the four vertices of a quad (q = 1.0) */

typedef struct Src_b000_01E00100 {
    u8 b, g, r, a;
} Src_b000_01E00100;

typedef struct Col_b000_01E00100 {
    u8 r, g, b, a;
    f32 q;
} Col_b000_01E00100;

typedef struct Vtx_b000_01E00100 {
    u8 pad[0x10];
    Col_b000_01E00100 c;
} Vtx_b000_01E00100;


/* static in its module (callers that include this file #define OVL_LOCAL static first) */

static void func_01E00080_c603(Vtx_b000_01E00100 *v, Src_b000_01E00100 *s) {
    v[0].c.r = s->r;
    v[0].c.g = s->g;
    v[0].c.b = s->b;
    v[0].c.a = s->a;
    v[0].c.q = 1.0f;
    v[1].c.r = s->r;
    v[1].c.g = s->g;
    v[1].c.b = s->b;
    v[1].c.a = s->a;
    v[1].c.q = 1.0f;
    v[2].c.r = s->r;
    v[2].c.g = s->g;
    v[2].c.b = s->b;
    v[2].c.a = s->a;
    v[2].c.q = 1.0f;
    v[3].c.r = s->r;
    v[3].c.g = s->g;
    v[3].c.b = s->b;
    v[3].c.a = s->a;
    v[3].c.q = 1.0f;
}

/* OVL_WARM: compile warm (its (u32) cast is jal fptoui, func_001A23B0) */

/* shape c602:01E01620, 510 insns: draws a 23 x 16 grid of textured tiles: each tile's alpha from a per-tile table,
   its texture cell (tw / 16 by th / 23) from (u0, v0), a square of half-size half around its point (z only under
   flag 0x1E, else additive blend when z > 0); the first tile also binds the object's texture (func_001DA7A0). */

typedef struct {
    u8 b, g, r, a;
} Src_c602_01E01620;

typedef struct {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    u32 pad;
} Uv_c602_01E01620;

typedef struct {
    u64 v;
} Q_c602_01E01620;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    Uv_c602_01E01620 uv;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Vtx_c602_01E01620;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    Vtx_c602_01E01620 v[4];
    u8 pad70[8];
    Q_c602_01E01620 t0, t1, t2;
} Pkt_c602_01E01620;

typedef struct {
    f32 x, y, z;
} Pt_c602_01E01620;

typedef struct {
    u8 pad0[4];
    s32 flags;
    f32 half;
    Src_c602_01E01620 col;
    s16 u, v;
    s16 tw, th;
    s16 u0, v0;
    u8 pad1C[4];
    Pt_c602_01E01620 pos[23][16];
    u8 pad1160[0x6C0];
    u8 alpha[23][16];
} Grid_c602_01E01620;

typedef struct {
    u8 pad0[0x60];
    Q_c602_01E01620 t0, t1, t2;
    u8 pad78[0x18];
    s32 f90;
} Obj_c602_01E01620;

typedef struct {
    u8 pad[0x30];
    f32 view[1];
} Cam_c602_01E01620;

static s32 func_01E00120_c603(Obj_c602_01E01620 *o, Cam_c602_01E01620 *cam, Grid_c602_01E01620 *g) {
    extern s32 func_001D9F00(void *, s32);

    if ((g->flags != 0x40000801 && g->flags != 0x40000001) ||
        g->u0 || g->v0 || g->tw != 256 || g->th != 368) {
        dotr_practice_c603_quad(NULL);
        return 0;
    }
    const s32 face = func_001D9F00(o, 1);
    dotr_practice_c603_card(face ? (const void *)(uintptr_t)o->f90 : NULL, o,
                            (g->flags >> 11) & 1);
    /* Project four tiles per XMTRX loan. The explicit point transform reads
     * XYZ and supplies W=1, including for this in-place 16-byte stride. */
    enum { BATCH = 4 };
    _Static_assert(DOTR_C603_COLUMNS % BATCH == 0, "whole batches");
    _Alignas(16) dotr_effect_quad_t points[BATCH];
    for (unsigned r = 0; r < DOTR_C603_ROWS; ++r) {
        for (unsigned base = 0; base < DOTR_C603_COLUMNS; base += BATCH) {
            for (unsigned tile = 0; tile < BATCH; ++tile) {
                const Pt_c602_01E01620 *center = &g->pos[r][base + tile];
                dotr_effect_square_points(points[tile], center->x, center->y, center->z, g->half);
            }
            dotr_geom_transform_points(points, cam->view, points, 4 * BATCH);
            for (unsigned tile = 0; tile < BATCH; ++tile) {
                const unsigned c = base + tile;
                g->u = c * 16;
                g->v = r * 16;
                g->col.a = g->alpha[r][c];
                /* A zero-gain erase still writes to the destination. */
                if (!g->col.a && !(g->flags & 0x800))
                    continue;
                dotr_c603_quad_t quad;
                quad.u = g->u;
                quad.v = g->v;
                quad.gain = g->col.a;
                if (dotr_effect_quad_xy(points[tile], quad.x, quad.y, quad.view_w)) {
                    const f32 *w = quad.view_w;
                    quad.order = func_001A23B0((w[0] + w[1] + w[2] + w[3]) / 4.0f);
                    dotr_practice_c603_quad(&quad);
                }
            }
        }
    }
    return 0;
}

/* shape c603:01E00920 (LkSortDividedCard2), 314 insns, 1 copy: LkSortDividedCard2: c602:01E01620's tiled card as an 8
   x 8 grid of sprites (one colour for all, each tile's alpha from the table at +0x1820, cell tw / 8 by th / 8), each
   a square of half-size half around its point, drawn at its depth; the first tile also binds the object's texture;
   the packet is aligned(8) and the spilled cam aligned(16) */

typedef struct {
    u8 b, g, r, a;
} Src_c603_01E00920;

typedef struct {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    u32 pad;
} Uv_c603_01E00920;

typedef struct {
    u64 v;
} Q_c603_01E00920;

typedef struct {
    Uv_c603_01E00920 uv;
    u64 xyz;
} Vtx_c603_01E00920;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Vtx_c603_01E00920 v[4];
    u8 pad58[8];
    Q_c603_01E00920 t0, t1, t2;
} Pkt_c603_01E00920;

typedef struct {
    f32 x, y, z;
} Pt_c603_01E00920;

typedef struct {
    u8 pad0[4];
    s32 flags;
    f32 half;
    Src_c603_01E00920 col;
    s16 u, v;
    s16 tw, th;
    s16 u0, v0;
    u8 pad1C[4];
    Pt_c603_01E00920 pos[32][16];
    u8 alpha[8][16];
} Grid_c603_01E00920;

typedef struct {
    u8 pad0[0x60];
    Q_c603_01E00920 t0, t1, t2;
    u8 pad78[0x18];
    s32 f90;
} Obj_c603_01E00920;

typedef struct {
    u8 pad[0x30];
    f32 view[1];
} Cam_c603_01E00920;

static s32 func_01E00920_c603(void *raw_o, void *raw_cam, void *raw_g) {
    Obj_c603_01E00920 *o = raw_o;
    Cam_c603_01E00920 *cam = raw_cam;
    Grid_c603_01E00920 *g = raw_g;
    if ((g->flags != 0x40000801 && g->flags != 0x40000001) ||
        g->u0 || g->v0 || g->tw != 256 || g->th != 368) {
        dotr_practice_c603_tile8(NULL, NULL);
        return 0;
    }
    const unsigned erase = (g->flags >> 11) & 1;
    /* Unlike the 16x23 effect, the original 8x8 packet latches its
     * color once before visiting the cells. Preserve the state writes. */
    const unsigned gain = g->col.a;
    const s32 face = func_001D9F00(o, 1);
    dotr_practice_c603_card(face ? (const void *)(uintptr_t)o->f90 : NULL, o, erase);
    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            g->col.a = g->alpha[r][c];
            g->u = c * 32;
            g->v = r * 46;
            if (gain || erase) {
                const Pt_c603_01E00920 *p = &g->pos[r][c];
                const dotr_c603_tile8_t tile = {p->x, p->y, p->z, g->half, g->u, g->v, gain};
                dotr_practice_c603_tile8(cam->view, &tile);
            }
        }
    }
    return 0;
}

/* shape c603:01E00E10 (c603), 365 insns, 1 copy: the c603 module main: on start copies the unit's object, sets up a
   23 x 16 (code 0) or 8 x 8 grid of card tiles (texture 3/2) in rows from y 17.6, timer 60; each tick picks the unit
   colour, draws the grid (LkSortDividedCard or LkSortDividedCard2), jitters every tile by t, fades each tile by 2,
   adds t << 9 to field 0x14; 8 when the last tile fades out or the timer ends, 2 at tick 53 */

typedef struct {
    f32 x __attribute__((aligned(16)));
    f32 y, z;
    u8 pad0C[0x75];
    s8 b0 : 5;
    s8 f5 : 1;
    s8 f6 : 1;
    s8 b7 : 1;
    u8 pad82[0x1E];
} Obj_c603_01E00E10;

typedef struct {
    u8 pad0[0x10];
    s32 f10;
    s32 f14;
    s32 f18;
    u8 pad1C[4];
    u8 pos[0x50];
    Grid_c602_01E01620 grid;
    u8 pad1A00[0x90];
    Obj_c603_01E00E10 obj;
    u8 col[4];
    s32 w1B34;
    s32 timer;
    s32 code;
    s32 t;
    f32 half[2];
    s32 rows[2];
    s32 cols[2];
    f32 step[2];
    u8 pad1B64[0xC];
} Scene_c603_01E00E10;

typedef struct {
    u8 pad0[0x10];
    s32 f10;
    s32 f14;
    s32 f18;
    u8 pad1C[0x27];
    s8 b43;
} Ent_c603_01E00E10;

static s32 func_01E00E10_c603(s32 arg0, s32 code) {
    Scene_c603_01E00E10 *g = (Scene_c603_01E00E10 *)arg0;
    extern s32 func_001F5380(void);


    s32 i;
    s32 j;
    s32 ch;
    Ent_c603_01E00E10 *e;
    s32 ot;

    ch = func_001F5380();
    e = (void *)func_001F5B30(ch);
    if (e == 0) {
        return 8;
    }
    if (code >= 0) {
        func_00195108(g, 0x1B70);
        func_00103890(g);
        g->obj = *(Obj_c603_01E00E10 *)e;
        func_001F5970(ch, 1);
        g->obj.f6 = 1;
        g->obj.f5 = 1;
        g->t = 1;
        g->w1B34 = 0;
        g->timer = 0x3C;
        g->code = code;
        e->b43 = 0;
        g->obj.x = g->obj.y = g->obj.z = 0;
        g->half[0] = 0.8f;
        g->half[1] = 1.6f;
        g->rows[0] = 0x17;
        g->rows[1] = 8;
        g->cols[0] = 0x10;
        g->cols[1] = 8;
        g->step[0] = -2.0f;
        g->step[1] = -2.875f;
        g->grid.flags = 0x40000801;
        g->grid.half = g->half[g->code];
        g->grid.u = 0;
        g->grid.v = 0;
        g->grid.u0 = 0;
        g->grid.v0 = 0;
        g->grid.tw = 0x100;
        g->grid.th = 0x170;
        g->grid.col.b = g->grid.col.g = g->grid.col.r = 0x80;
        for (i = 0; i < g->rows[g->code]; i++) {
            for (j = 0; j < g->cols[g->code]; j++) {
                g->grid.pos[i][j].x = -12.0f + 2.0f * g->grid.half * j;
                g->grid.pos[i][j].z = 0.0f;
                g->grid.pos[i][j].y = 17.6f + i * (g->step[g->code] * g->grid.half);
                g->grid.alpha[i][j] = 0x80;
            }
        }
        func_001F53B0(0, (void *)((s32)g->pos));
        g->f10 = e->f10;
        g->f14 = e->f14;
        g->f18 = e->f18;
        return 0;
    }
    func_001038D0(g);
    if (func_001F5EC0(ch) != 0) {
        func_001F6490(ch, g->col);
        func_00103470(&g->col[3], 0, 4);
        func_001F63E0(ch, g->col);
    }
    dotr_duel_effect_card_session();
    if (g->code == 0) {
        func_01E00120_c603((Obj_c602_01E01620 *)&g->obj, (Cam_c602_01E01620 *)g, &g->grid);
    } else {
        c603_01E00920(&g->obj, g, &g->grid);
    }
    for (i = 0; i < g->rows[g->code]; i++) {
        for (j = 0; j < g->cols[g->code]; j++) {
            g->grid.pos[i][j].z += 0.2f * (func_0019A5C8() % (g->t * 2) - g->t);
            g->grid.pos[i][j].x += 0.2f * (func_0019A5C8() % (g->t * 2) - g->t);
            g->grid.pos[i][j].y += 0.2f * (func_0019A5C8() % (g->t * 2) - g->t);
            if (i == 0 && j == 0) {
                g->f14 += g->t << 9;
            }
            if (func_00103470(&g->grid.alpha[i][j], 0, 2) == 0 && i == g->rows[g->code] - 1 &&
                j == g->cols[g->code] - 1) {
                return 8;
            }
            if (g->grid.alpha[g->rows[g->code] - 1][g->cols[g->code] - 1] <= 0x60) {
                g->grid.flags = 0x40000001;
            }
        }
    }
    g->t++;
    g->timer--;
    if (g->t == 0x35) {
        return 2;
    }
    if (g->timer <= 0) {
        return 8;
    }
    return 0;
}
