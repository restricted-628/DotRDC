#include "common.h"
#include "dreamcast/battle_orbit.h"

/* Store and compare the same native callback that receives the shared scene/slot records. */
static s32 func_01E02CE0_b549(void *, s32, s32);
static s32 func_01E01AE0_b549(void *, void *);
static s32 func_01E01F10_b549(void *, void *);
static s32 func_01E020C0_b549(void *, void *);
static s32 func_01E02280_b549(void *, void *);
#define b549_01E02CE0(scene, fn, arg) func_01E02CE0_b549((scene), (s32)(fn), (arg))
#define b549_01E01AE0 func_01E01AE0_b549
#define b549_01E01F10 func_01E01F10_b549
#define b549_01E020C0 func_01E020C0_b549
#define b549_01E02280 func_01E02280_b549
#define b549_01E01700 func_01E01700_b549

/* shape b003:01E00080, 552 insns, 183 copies: the module's first function. Texture coordinates of a
   sprite quad from a rectangle, in one of 8 corner orders (flips and quarter turns). Callers in the same
   file rely on it leaving $a0 alone, so it must stay in their file. */

typedef struct Rect_b003_01E00080 {
    s16 x, y, w, h;
} Rect_b003_01E00080;

typedef struct Uv_b003_01E00080 {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    u32 pad4;
    u64 xyz;
} Uv_b003_01E00080;

typedef struct Pk_b003_01E00080 {
    u8 pad0[0x18];
    Uv_b003_01E00080 c[4];
} Pk_b003_01E00080;


/* static in its module (callers that include this file #define OVL_LOCAL static first) */

static void func_01E00080_b549(Pk_b003_01E00080 *p, Rect_b003_01E00080 *r, s32 mode) {
    if (mode == 0) {
        p->c[0].u = (r->x) << 4;
        p->c[0].v = (r->y) << 4;
        p->c[1].u = (r->x + r->w) << 4;
        p->c[1].v = (r->y) << 4;
        p->c[2].u = (r->x) << 4;
        p->c[2].v = (r->y + r->h) << 4;
        p->c[3].u = (r->x + r->w) << 4;
        p->c[3].v = (r->y + r->h) << 4;
    } else if (mode == 1) {
        p->c[3].u = (r->x) << 4;
        p->c[3].v = (r->y) << 4;
        p->c[2].u = (r->x + r->w) << 4;
        p->c[2].v = (r->y) << 4;
        p->c[1].u = (r->x) << 4;
        p->c[1].v = (r->y + r->h) << 4;
        p->c[0].u = (r->x + r->w) << 4;
        p->c[0].v = (r->y + r->h) << 4;
    } else if (mode == 2) {
        p->c[1].u = (r->x) << 4;
        p->c[1].v = (r->y) << 4;
        p->c[0].u = (r->x + r->w) << 4;
        p->c[0].v = (r->y) << 4;
        p->c[3].u = (r->x) << 4;
        p->c[3].v = (r->y + r->h) << 4;
        p->c[2].u = (r->x + r->w) << 4;
        p->c[2].v = (r->y + r->h) << 4;
    } else if (mode == 3) {
        p->c[2].u = (r->x) << 4;
        p->c[2].v = (r->y) << 4;
        p->c[3].u = (r->x + r->w) << 4;
        p->c[3].v = (r->y) << 4;
        p->c[0].u = (r->x) << 4;
        p->c[0].v = (r->y + r->h) << 4;
        p->c[1].u = (r->x + r->w) << 4;
        p->c[1].v = (r->y + r->h) << 4;
    } else if (mode == 4) {
        p->c[1].u = (r->x) << 4;
        p->c[1].v = (r->y) << 4;
        p->c[3].u = (r->x + r->w) << 4;
        p->c[3].v = (r->y) << 4;
        p->c[0].u = (r->x) << 4;
        p->c[0].v = (r->y + r->h) << 4;
        p->c[2].u = (r->x + r->w) << 4;
        p->c[2].v = (r->y + r->h) << 4;
    } else if (mode == 5) {
        p->c[2].u = (r->x) << 4;
        p->c[2].v = (r->y) << 4;
        p->c[0].u = (r->x + r->w) << 4;
        p->c[0].v = (r->y) << 4;
        p->c[3].u = (r->x) << 4;
        p->c[3].v = (r->y + r->h) << 4;
        p->c[1].u = (r->x + r->w) << 4;
        p->c[1].v = (r->y + r->h) << 4;
    } else if (mode == 6) {
        p->c[3].u = (r->x) << 4;
        p->c[3].v = (r->y) << 4;
        p->c[1].u = (r->x + r->w) << 4;
        p->c[1].v = (r->y) << 4;
        p->c[2].u = (r->x) << 4;
        p->c[2].v = (r->y + r->h) << 4;
        p->c[0].u = (r->x + r->w) << 4;
        p->c[0].v = (r->y + r->h) << 4;
    } else if (mode == 7) {
        p->c[0].u = (r->x) << 4;
        p->c[0].v = (r->y) << 4;
        p->c[2].u = (r->x + r->w) << 4;
        p->c[2].v = (r->y) << 4;
        p->c[1].u = (r->x) << 4;
        p->c[1].v = (r->y + r->h) << 4;
        p->c[3].u = (r->x + r->w) << 4;
        p->c[3].v = (r->y + r->h) << 4;
    }
}

/* amp product in its own variable (u = v * amp) puts it in the amp conversion's register; plus the in-place divide (chatA 16 Oct). */

/* shape b016:01E00920, 362 insns, 90 copies: draw an object's parts as sprite quads, each part shaken on three
   axes from a signed byte table (scaled by cam->f50 + part / 2); same packet and depth modes as b016:01E00ED0 */

typedef struct Cam_b016_01E00920 {
    u8 pad0[8];
    s16 h8;
    u8 padA[6];
    f32 f10, f14, f18;
    u8 pad1C[4];
    Vec4f pos;
    u8 pad30[0x18];
    f32 f48;
    u8 pad4C[4];
    s16 f50;
    u8 pad52[8];
    s16 f5A;
    u8 pad5C[4];
    Vec4f at;
} Cam_b016_01E00920;

typedef struct Obj_b016_01E00920 {
    u8 pad0[0x10];
    Vec4f f10;
    u8 pad20[0x60];
    s32 f80;
    u8 pad84[4];
    s32 f88;
    u8 pad8C[8];
    Rect_b003_01E00080 rect;
    u8 pad9C[0x14];
    s16 fB0;
    u8 padB2[6];
    s16 fB8;
    u8 padBA[6];
    s16 fC0[12];
    u8 fD8[0x10];
} Obj_b016_01E00920;

typedef struct Uv_b016_01E00920 {
    f32 u, v;
} Uv_b016_01E00920;

typedef struct Xyz_b016_01E00920 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
    u64 reg;
} Xyz_b016_01E00920;

typedef struct Pk_b016_01E00920 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Uv_b016_01E00920 uv;
    u64 pad18;
    Xyz_b016_01E00920 v[4];
    u64 pad60[6];
} Pk_b016_01E00920;

typedef struct Buf_b016_01E00920 {
    u64 tag;
    Pk_b016_01E00920 pk;
} Buf_b016_01E00920;

static void func_01E00920_b549(Obj_b016_01E00920 *obj, Cam_b016_01E00920 *cam, s32 flags, s8 *table) {
    /* This controller uses the camera-facing variant only. */
    dotr_orbit_cloud_t d={
        .style=dotr_orbit_style(flags,obj->f88,&obj->rect,0,&cam->at,NULL),
        .origin=&cam->f10, .scale=&obj->f10, .sine=obj->fD8, .samples=table,
        .turns=obj->fC0, .half=cam->f48, .count=obj->fB8,
        .base=cam->h8, .spread=cam->f50, .spin=cam->f5A, .axis=0,
    };
    dotr_battle_orbit_cloud(obj->fB0 ? NULL : &d);
}

/* shape b016:01E00ED0, 175 insns, 99 copies: draw one sprite quad (GS packet of 9 qwords) at an object's
   position; mode (flags & 0xF) 0 = depth from the projection, 1 = far z, else -1. Needs func_01E00080_b549 in the
   same file and static (the original reuses $a0 across the call). The colour is passed by value. */

typedef struct Cam_b016_01E00ED0 {
    u8 pad0[8];
    s16 w;
    s16 h;
    u8 padC[0x14];
    Vec4f pos;
    u8 pad30[0x30];
    Vec4f at;
} Cam_b016_01E00ED0;

typedef struct Obj_b016_01E00ED0 {
    u8 pad0[0x80];
    s32 f80;
    u8 pad84[4];
    s32 f88;
    u8 pad8C[8];
    u8 f94[0x2A];
    s16 fBE;
} Obj_b016_01E00ED0;

typedef struct Xyz_b016_01E00ED0 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
    u64 reg;
} Xyz_b016_01E00ED0;

typedef struct Uv_b016_01E00ED0 {
    f32 u, v;
} Uv_b016_01E00ED0;

typedef struct Pk_b016_01E00ED0 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Uv_b016_01E00ED0 uv;
    u64 pad18;
    Xyz_b016_01E00ED0 v[4];
    u64 pad60[6];
} Pk_b016_01E00ED0;

typedef struct Buf_b016_01E00ED0 {
    u64 tag;
    Pk_b016_01E00ED0 pk;
} Buf_b016_01E00ED0;

static void func_01E00ED0_b549(Obj_b016_01E00ED0 *obj, Cam_b016_01E00ED0 *cam, s32 flags, Vec4f c) {
    extern void func_00108EF0(void *, void *, void *, void *);
    float m[16], view[4][4], scale[4]={0.1f,0.1f,0.1f,1};
    dotr_orbit_style_t style=dotr_orbit_style(flags,obj->f88,obj->f94,obj->fBE,&cam->at,NULL);
    func_00108EF0(m,scale,&cam->pos,&c);
    dotr_orbit_plane(view,cam->w,cam->h);
    dotr_battle_orbit_quad(view,m,&style);
}

/* OVL_WARM */
/* z offset: in-place divide (fq = t; fq /= 20.0f;) puts the quotient in the dividend's register (chatA fix pass 16 Oct). */

typedef struct {
    f32 x, y, z, w;
} Vec_b038_01E00920;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Col_b038_01E00920;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b038_01E00920;

typedef struct {
    u64 st;
    Xyz_b038_01E00920 p;
} Vtx_b038_01E00920;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    Col_b038_01E00920 c;
    Vtx_b038_01E00920 v[4];
    u8 tail[0x30];
} Pkt_b038_01E00920;

typedef struct {
    s32 rot[4];
    s32 v[4];
} Rot_b038_01E00920;

typedef struct {
    s8 x[100];
    s8 y[80];
    s8 z[1];
} Tbl_b038_01E00920;

typedef struct {
    u8 pad00[8];
    s16 base;
    u8 pad0A[0x3E];
    f32 size;
    u8 pad4C[4];
    s16 scale;
    u8 pad52[8];
    s16 spin;
    s16 tilt;
    u8 pad5E[2];
    u8 col[1];
} Anim_b038_01E00920;

typedef struct {
    u8 pad00[0x20];
    f32 x, y, z;
    u8 pad2C[0x54];
    s32 target;
    u8 pad84[4];
    s32 texture;
    u8 pad8C[8];
    u8 b94[0x24];
    s16 count;
    u8 padBA[6];
    s16 hC0;
    u8 padC2[0x16];
    u8 bD8[1];
} Obj_b038_01E00920;

extern void b549_01E00080(Pkt_b038_01E00920 *, void *, s32);

static void func_01E01190_b549(DOTR_JITTER_PARAMS(Obj_b038_01E00920, Anim_b038_01E00920, Tbl_b038_01E00920)) {
    DOTR_JITTER_VIEWS(Obj_b038_01E00920, Anim_b038_01E00920)
    dotr_orbit_cloud_t d={
        .style=dotr_orbit_style(mode,o->texture,o->b94,o->hC0,an->col,NULL),
        .origin=&o->x, .sine=o->bD8, .samples=tbl,
        .half=an->size, .count=o->count, .base=an->base, .spread=an->scale,
        .spin=an->spin, .tilt=an->tilt, .rotate_before_z=1,
    };
    dotr_battle_orbit_cloud(&d);
}

/* shape b549:01E01700 (B549_W_S), 246 insns, 1 copy: the effect scene's step: counts the frame (0xB2B8) and marks
   joint 0xB244 at 0xB1D0; frames 151..351 move the scene point onto the mark; frames 120..287 spawn three flakes
   (0x1E01AE0 first, then 0x1E02280) around the mark jittered by -2.5..2.4; up to frame 287 each of joints
   0xB246/0xB248 spawns 0x1E020C0 jittered by -5..4.9 in x and z, rising (or, for the second, sinking) 0..2.4, nudged
   2 in z by the scene side (0xB2B4) */

typedef struct {
    u8 pad0[0x250];
    Vec4f pos;
    u8 pad260[0xB1D0 - 0x260];
    Vec4f cam;
    u8 padB1E0[0xB244 - 0xB1E0];
    s16 ja;
    s16 ids[2];
    u8 padB24A[0x6A];
    s16 side;
    u8 padB2B6[2];
    s16 t;
} Scene_b549_01E01700;


static void func_01E01700_b549(Scene_b549_01E01700 *g) {
    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    f32 d;
    f32 c;
    f32 a;
    s16 i;

    g->t++;
    func_001F5620(func_001F53A0(), g->ja, &g->cam);
    if (g->t > 150 && g->t < 352) {
        func_001F5620(func_001F53A0(), g->ja, &g->cam);
        g->pos = g->cam;
    }
    if (g->t >= 120 && g->t < 288) {
        for (i = 0; i < 3; i++) {
            g->pos = g->cam;
            a = func_0019A5C8() % 50 - 25;
            d = func_0019A5C8() % 50 - 25;
            a /= 10.0f;
            g->pos.x += a;
            d /= 10.0f;
            g->pos.y += d;
            if (i == 0) {
                b549_01E02CE0(g, (s32)b549_01E01AE0, 0);
            } else {
                b549_01E02CE0(g, (s32)b549_01E02280, 0);
            }
        }
    }
    if (g->t < 288) {
        for (i = 0; i < 2; i++) {
            func_001F5620(func_001F53A0(), g->ids[i], &g->pos);
            a = func_0019A5C8() % 100 - 50;
            c = func_0019A5C8() % 100 - 50;
            if (i == 0) {
                d = func_0019A5C8() % 25;
            }
            if (i == 1) {
                d = -func_0019A5C8() % 25;
            }
            a /= 10.0f;
            g->pos.x += a;
            d /= 10.0f;
            g->pos.y += d;
            c /= 10.0f;
            g->pos.z += c;
            if (g->side != 0) {
                g->pos.z += 2.0f;
            } else {
                g->pos.z -= 2.0f;
            }
            b549_01E02CE0(g, (s32)b549_01E020C0, 0);
        }
    }
}

/* shape b549:01E01AE0, 268 insns: b549:01E02280's flake in violet (0x80, 0, 0xFF), 20..39 tall growing by 1 to 60
   every third tick (width up to 4 more), frame cycling 0..7; on tick 61, while the scene count is under 339, it
   copies its position to ctx+0x250 and spawns b549:01E01F10 */

typedef struct {
    u8 pad0[0x250];
    Vec4f at;
    u8 pad260[0xB2B4 - 0x260];
    s16 flag;
    u8 padB2B6[2];
    s16 count;
} Ctx_b549_01E01AE0;

typedef struct {
    s16 h0, h2, h4;
    u8 pad6[2];
    s16 h8;
    s16 hA;
    u8 padC[4];
    f32 x, y, z;
    u8 pad1C[4];
    s32 rot[4];
    f32 f30;
    f32 f34;
    f32 f38;
    u8 pad3C[0xC];
    f32 f48;
    u8 pad4C[6];
    s16 h52;
    s16 t;
    s16 h56;
    s16 state;
    s16 h5A;
    s16 h5C;
    u8 pad5E[2];
    u8 col[4];
} Obj_b549_01E01AE0;

static s32 func_01E01AE0_b549(void *scene, void *slot) {
    Ctx_b549_01E01AE0 *ctx = scene;
    Obj_b549_01E01AE0 *o = slot;


    if (o->state == 1) {
        o->h8 = func_0019A5C8() % 20 + 20;
        o->hA = o->h8 + 4;
        o->h52 = 0;
        if (o->h52 == 0) {
            func_001076F0(o->col, 0x80, 0, 0xFF);
            o->h56 = (func_0019A5C8() >> 4) % 8;
        } else {
            func_001076F0(o->col, 0xFF, 0, 0x80);
            o->h56 = (func_0019A5C8() >> 4) % 3;
        }
        o->state = 2;
        o->f34 = func_0019A5C8() % 100 - 50;
        o->f30 = func_0019A5C8() % 100 - 50;
        o->f34 /= 200.0f;
        o->f30 /= 200.0f;
        o->h5C = func_0019A5C8() % 360;
        func_00205C40(DOTR_EFFECT_PTR(o->rot));
        o->h4 = func_0019A5C8() % 0x800 - 0x400;
        o->h2 = func_0019A5C8() % 0x800 - 0x400;
        o->h0 = func_0019A5C8() % 0x800 - 0x400;
    }
    if (ctx->count < 350) {
        if (o->t < 76) {
            if (o->col[3] < 0x80) {
                o->col[3] += 0x40;
            }
        } else if (o->col[3] > 10) {
            o->col[3] -= 9;
        } else {
            o->state = 0;
        }
    } else if (o->col[3] > 10) {
        o->col[3] -= 9;
    } else {
        o->state = 0;
    }
    if (o->h52 == 0) {
        o->h56++;
        if (o->h56 > 7) {
            o->h56 = 0;
        }
    }
    if (o->t % 3 == 1) {
        if (o->h8 < 60) {
            o->h8++;
        }
        if (o->hA < o->h8 + 4) {
            o->hA++;
        }
    }
    if (o->t != 0) {
        if (ctx->flag != 0) {
            o->z -= 3.0f;
        } else {
            o->z += 3.0f;
        }
        o->x += o->f30;
        o->y += o->f34 - 0.09f;
    }
    if (ctx->count < 339 && o->t == 61) {
        ctx->at = *(Vec4f *)&o->x;
        b549_01E02CE0(ctx, b549_01E01F10, 0);
    }
    func_00205C40(DOTR_EFFECT_PTR(o->rot));
    o->rot[2] += o->h4;
    o->rot[1] += o->h2;
    o->rot[0] += o->h0;
    o->t++;
    return 0;
}

/* shape b549:01E01F10, 108 insns: b282:01E01C20 family spinning spark: white, size 15, frame 3, angle 10..24, spin 25, size 1..8, held 4..11 ticks at 0xC0, then out by 13 and ends; kind-1 ones blink white/grey */

typedef struct {
    u8 pad0[6];
    s16 h6;
    s16 h8;
    u8 padA[4];
    s16 hE;
    u8 pad10[0x10];
    s32 w20;
    s32 w24;
    s32 w28;
    u8 pad2C[0x1C];
    f32 f48;
    u8 pad4C[4];
    s16 h50;
    s16 h52;
    s16 t;
    s16 kind;
    s16 mode;
    s16 h5A;
    u8 pad5C[4];
    u8 col[4];
    u8 col2[4];
} Obj_b549_01E01F10;

static s32 func_01E01F10_b549(void *scene, void *slot) {
    s32 arg0 = (s32)scene;
    Obj_b549_01E01F10 *o = slot;


    if (o->mode == 1) {
        o->f48 = 15.0f;
        o->kind = 3;
        func_001076F0(o->col, 0xFF, 0xFF, 0xFF);
        o->h50 = func_0019A5C8() % 15 + 10;
        o->h5A = func_0019A5C8() % 360;
        o->hE = 25;
        o->h8 = func_0019A5C8() % 8 + 1;
        o->h6 = func_0019A5C8() % 8 + 4;
        o->mode = 2;
    }
    if (o->t < o->h6) {
        o->col[3] = 0xC0;
    } else if (o->col[3] > 14) {
        o->col[3] -= 13;
    } else {
        o->mode = 0;
    }
    if (o->t != 0) {
        o->h50 += o->hE;
    }
    o->t++;
    if (o->h52 == 1) {
        if (o->t % 2 == 1) {
            func_001076F0(o->col, 0xFF, 0xFF, 0xFF);
        } else {
            func_001076F0(o->col, 0x80, 0x80, 0x80);
        }
    }
    return 0;
}

/* shape b549:01E020C0, 111 insns: b593:01E020C0 family: a red spark (size 30 growing 2, random frame 0..7) spinning a random 2..9 a tick from 10..59, size 0..34, held 2..5 ticks: in by 32 up to 0x80, then out by 8 and ends */

typedef struct {
    s16 h0;
    s16 h2;
    s16 h4;
    s16 h6;
    s16 h8;
    s16 hA;
    s16 hC;
    s16 hE;
    f32 f10, f14, f18;
    u8 pad1C[4];
    s32 w20;
    u8 pad24[0xC];
    f32 f30;
    f32 f34;
    u8 pad38[0x10];
    f32 f48;
    u8 pad4C[4];
    s16 h50;
    s16 h52;
    s16 t;
    s16 kind;
    s16 mode;
    s16 h5A;
    u8 pad5C[4];
    u8 col[4];
    u8 col2[4];
} Obj_b549_01E020C0;

static s32 func_01E020C0_b549(void *scene, void *slot) {
    s32 arg0 = (s32)scene;
    Obj_b549_01E020C0 *o = slot;


    if (o->mode == 1) {
        o->f48 = 30.0f;
        o->kind = func_0019A5C8() % 8;
        func_001076F0(o->col, 0xFF, 0x80, 0x80);
        o->h5A = func_0019A5C8() % 360;
        o->hA = func_0019A5C8() % 8;
        o->hC = o->h50;
        o->h50 = func_0019A5C8() % 50 + 10;
        o->hE = func_0019A5C8() % 8 + 2;
        o->h8 = func_0019A5C8() % 35;
        o->h6 = func_0019A5C8() % 4 + 2;
        o->mode = 2;
    }
    if (o->t < o->h6) {
        if (o->col[3] < 0x80) {
            o->col[3] += 0x20;
        }
    } else if (o->col[3] > 9) {
        o->col[3] -= 8;
    } else {
        o->mode = 0;
    }
    if (o->t != 0) {
        o->h50 += o->hE;
    }
    o->f48 += 2.0f;
    o->t++;
    return 0;
}

/* shape b549:01E02280, 229 insns: b588:01E015B0 cousin: a red, violet or green flake (by h52) of height 43..72 growing
   2 to 300, frame 0..7, drift /200; alpha held for 76 ticks while the scene count (0xB2B8) is under 350. As
   b588:01E015B0: b256:01E02540's spark in green (0x40, 0xFF, 0x40), 50..89 wide growing by 5 to
   130 every third tick, drift /400 in x/y, sinking 0.09 a tick and moving 3 along z by the scene flag (ctx+0xA96A);
   fades in for 40 ticks then out by 9 */

typedef struct {
    u8 pad0[0xB2B4];
    s16 flag;
    u8 padB2B6[2];
    s16 count;
} Ctx_b549_01E02280;

typedef struct {
    s16 h0, h2, h4;
    u8 pad6[2];
    s16 h8;
    s16 hA;
    u8 padC[4];
    f32 x, y, z;
    u8 pad1C[4];
    s32 rot[4];
    f32 f30;
    f32 f34;
    f32 f38;
    u8 pad3C[0xC];
    f32 f48;
    u8 pad4C[6];
    s16 h52;
    s16 t;
    s16 h56;
    s16 state;
    s16 h5A;
    s16 h5C;
    u8 pad5E[2];
    u8 col[4];
} Obj_b549_01E02280;

static s32 func_01E02280_b549(void *scene, void *slot) {
    Ctx_b549_01E02280 *ctx = scene;
    Obj_b549_01E02280 *o = slot;


    if (o->state == 1) {
        o->h8 = func_0019A5C8() % 30 + 43;
        o->hA = o->h8 + 4;
        o->h52 = (func_0019A5C8() >> 4) % 3;
        if (o->h52 == 0) {
            func_001076F0(o->col, 0xFF, 0, 0);
        }
        if (o->h52 == 1) {
            func_001076F0(o->col, 0x80, 0, 0xFF);
        }
        if (o->h52 == 2) {
            func_001076F0(o->col, 0, 0xFF, 0);
        }
        o->h56 = (func_0019A5C8() >> 4) % 8;
        o->state = 2;
        o->f34 = func_0019A5C8() % 100 - 50;
        o->f30 = func_0019A5C8() % 100 - 50;
        o->f34 /= 200.0f;
        o->f30 /= 200.0f;
        o->h5C = func_0019A5C8() % 360;
        func_00205C40(DOTR_EFFECT_PTR(o->rot));
        o->h4 = func_0019A5C8() % 0x800 - 0x400;
        o->h2 = func_0019A5C8() % 0x800 - 0x400;
        o->h0 = func_0019A5C8() % 0x800 - 0x400;
    }
    if (ctx->count < 350) {
        if (o->t < 76) {
            if (o->col[3] < 0x80) {
                o->col[3] += 0x40;
            }
        } else if (o->col[3] > 10) {
            o->col[3] -= 9;
        } else {
            o->state = 0;
        }
    } else if (o->col[3] > 10) {
        o->col[3] -= 9;
    } else {
        o->state = 0;
    }
    if (o->h8 < 300) {
        o->h8 += 2;
    }
    o->hA = o->h8;
    if (o->t != 0) {
        if (ctx->flag != 0) {
            o->z -= 3.0f;
        } else {
            o->z += 3.0f;
        }
        o->x += o->f30;
        o->y += o->f34 - 0.09f;
    }
    func_00205C40(DOTR_EFFECT_PTR(o->rot));
    o->rot[2] += o->h4;
    o->rot[1] += o->h2;
    o->rot[0] += o->h0;
    o->t++;
    return 0;
}

/* shape b027:01E00DA0, 2 insns, 89 copies: an empty handler that returns 0 */

static s32 func_01E02620_b549(void) {
    return 0;
}

/* shape b549:01E02630 (b549), 427 insns, 1 copy: b549 scene manager in b631:01E01EF0 form: setup (three joints, two
   type-4 and three type-5 textures, two 256 s8 jitters with 100..179 zeroed, 30 s16 jitters), step b549:01E01700 and
   every slot except b549:01E02620, draw the b549:01E01AE0 and b549:01E02280 smoke, b549:01E01F10 gas and
   b549:01E020C0 flames; scene code from the timer */

typedef struct {
    u8 pad0[0x10];
    Vec4f pos;
    u8 pad20[0x24];
    s32 (*fn)(void *, void *);
    u8 pad48[8];
    s16 h50;
    s16 h52;
    u8 pad54[2];
    s16 h56;
    s16 used;
    u8 pad5A[0x16];
} Fx_b549_01E02630;

typedef struct {
    u8 pad0[0x10];
    f32 sx;
    f32 sy;
    f32 sz;
    u8 pad1C[4];
    f32 px;
    f32 py;
    f32 pz;
    u8 pad2C[0x54];
    s32 ot80;
    u8 pad84[4];
    s32 tex88;
    u8 pad8C[8];
    union {
        s32 rm[4];
        s16 uv[8];
    } u;
    u8 padA4[0xC];
    s16 hB0;
    u8 padB2[6];
    s16 hB8;
    u8 padBA[4];
    s16 hBE;
    s16 hC0;
    u8 padC2[0x16];
    u8 crdD8[0x188];
    s32 tex260[16];
    Fx_b549_01E02630 fx[400];
    u8 padB1A0[0x50];
    s32 tex[3];
    u8 padB1FC[0x14];
    s32 count;
    u8 padB214[8];
    s32 ot;
    u8 padB220[0x24];
    s16 jA;
    s16 jB;
    s16 jC;
    u8 padB24A[0xA];
    s16 cam;
    u8 padB256[0xE];
    s16 jit16[30];
    u8 padB2A0[0x14];
    s16 turn;
    s16 id;
    s16 frame;
    s8 jit[0x100];
    s8 jit2[0x100];
    u8 padB4BA[2];
    u8 crd[0x174];
} Scene_b549_01E02630;

static s32 func_01E02630_b549(s32 arg0, s32 id) {
    extern void func_00195108(void *, s32);
    extern void func_00107C10(f32 *table);
    extern u8 *func_00207500(void);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);

    extern s32 func_001F6160(s32 id, void *out);
    extern s32 func_00202BF0(s32, s32);


    Scene_b549_01E02630 *g = (Scene_b549_01E02630 *)arg0;
    s16 n;
    s32 rm[4];
    s32 rm2[4];
    s32 rm3[4];
    s32 rm4[4];
    s32 ang[4];
    s32 i;
    s16 k;

    n = 0;
    if (id >= 0) {
        func_00195108(g, 0xB630);
        DOTR_FILL_SINE_ARRAY(g->crd);
        DOTR_FILL_SINE_ARRAY(g->crdD8);
        g->id = id;
        g->count = 370;
        g->jA = dotr_effect_ref16(func_001F53A0(), 9, 1);
        g->jB = dotr_effect_ref16(func_001F53A0(), 0xB, 0);
        g->jC = dotr_effect_ref16(func_001F53A0(), 0xC, 0);
        g->cam = dotr_effect_ref16(func_001F5380(), 1, 1);
        for (i = 0; i < 3; ++i) g->tex[i] = i;
        func_001F6160(func_001F53A0(), ang);
        g->turn = ang[1] / 180.0f;
        g->sx = 0.1f;
        g->sy = 0.1f;
        g->sz = 0.1f;
        for (k = 0; k < 0x100; k++) {
            g->jit[k] = func_0019A5C8() % 30 - 15;
        }
        for (k = 100; k < 180; k++) {
            g->jit[k] = 0;
        }
        for (k = 0; k < 0x100; k++) {
            g->jit2[k] = func_0019A5C8() % 30 - 15;
        }
        for (k = 0; k < 30; k++) {
            g->jit16[k] = func_0019A5C8() % 8;
        }
        return 0;
    }
    DOTR_SCENE_STEP(b549_01E01700, g);
    for (k = 0; k < 400; k++) {
        if (g->fx[k].used != 0) {
            if (g->fx[k].fn != NULL) {
                if (g->fx[k].fn != (s32 (*)())func_01E02620_b549) {
                    g->fx[k].fn(g, &g->fx[k]);
                }
            }
        }
    }
    for (k = 0; k < 400; k++) {
        if (g->fx[k].used != 0) {
            n++;
            if (g->fx[k].fn == (s32 (*)())func_01E01AE0_b549) {
                g->tex88 = g->tex[g->fx[k].h52];
                dotr_orbit_cell(g->u.rm, g->fx[k].h56);
                if (g->fx[k].h52 == 1) {
                    g->u.uv[3] = 0x3F;
                }
                g->hBE = 0;
                func_01E00ED0_b549((Obj_b016_01E00ED0 *)g, (Cam_b016_01E00ED0 *)&g->fx[k], 0x20, g->fx[k].pos);
            }
            if (g->fx[k].fn == (s32 (*)())func_01E01F10_b549) {
                g->tex88 = g->tex[0];
                dotr_orbit_cell(g->u.rm, g->fx[k].h56);
                g->hB8 = 5;
                g->hB0 = 0;
                func_01E00920_b549((Obj_b016_01E00920 *)g, (Cam_b016_01E00920 *)&g->fx[k], 0x20, g->jit2);
                g->hB8 = 0;
                g->hB0 = 0;
            }
            if (g->fx[k].fn == (s32 (*)())func_01E020C0_b549) {
                dotr_orbit_cell(g->u.rm, g->fx[k].h56);
                g->tex88 = g->tex[2];
                g->hB8 = 6;
                g->hC0 = 0;
                g->px = g->fx[k].pos.x;
                g->py = g->fx[k].pos.y;
                g->pz = g->fx[k].pos.z;
                func_01E01190_b549((void *)g, (void *)&g->fx[k], 0x10, g->jit);
                g->hB8 = 0;
            }
            if (g->fx[k].fn == (s32 (*)())func_01E02280_b549) {
                g->tex88 = g->tex[2];
                dotr_orbit_cell(g->u.rm, g->fx[k].h56);
                g->hBE = 0;
                func_01E00ED0_b549((Obj_b016_01E00ED0 *)g, (Cam_b016_01E00ED0 *)&g->fx[k], 0x10, g->fx[k].pos);
            }
        }
    }
    if (g->count != 0) {
        g->count--;
    }
    if (g->frame == 130) {
        return 1;
    }
    if (g->frame == 365) {
        return 4;
    }
    if (g->frame == 355) {
        return 2;
    }
    if (g->frame > 140 && g->frame < 350) {
        return 6;
    }
    if (g->count <= 0) {
        return 8;
    }
    return 0;
}

/* shape b236:01E02330, 98 insns, 15 copies: take a free effect slot (400 of 0x70 bytes), clear it, colour it from the
   owner's colour, place it at the owner's position; returns 1, or 0 if every slot is in use */

typedef struct Slot_b236_01E02330 {
    u8 pad0[0x10];
    f32 pos[3];
    u8 pad1C[0x24];
    s32 f40;
    s32 f44;
    u8 pad48[8];
    s16 f50;
    u8 pad52[6];
    s16 used;
    u8 pad5A[6];
    u8 c60[4];
    u8 c64[4];
    u8 pad68[8];
} Slot_b236_01E02330;

typedef struct Obj_b236_01E02330 {
    u8 pad0[0x250];
    f32 pos[3];
    u8 pad25C[0x44];
    Slot_b236_01E02330 slots[400];
    u8 padB1A0[0x74];
    u8 rgba[4];
    u8 padB218[0x98];
    s16 fB2B0;
} Obj_b236_01E02330;

static s32 func_01E02CE0_b549(void *pool, s32 arg1, s32 arg2) {
    Obj_b236_01E02330 *obj = pool;
    extern s32 func_001076F0(void *rgb, s8 r, s8 g, s8 b);

    extern void func_00195108(void *, s32);
    Slot_b236_01E02330 *s = NULL;
    s16 i;

    for (i = 0; i < 400; i++) {
        if (obj->slots[i].used == 0) {
            func_00195108(&obj->slots[i], 0x70);
            obj->slots[i].used = 1;
            s = &obj->slots[i];
            i = 400;
        }
    }
    if (s != NULL) {
        func_001076F0(s->c60, obj->rgba[0], obj->rgba[1], obj->rgba[2]);
        s->c60[3] = obj->rgba[3];
        func_001076F0(s->c64, obj->rgba[0], obj->rgba[1], obj->rgba[2]);
        s->c64[3] = obj->rgba[3];
        func_00106AB0(s, obj->pos, 0);
        s->pos[0] = obj->pos[0];
        s->pos[1] = obj->pos[1];
        s->pos[2] = obj->pos[2];
        s->f50 = obj->fB2B0;
        s->f40 = arg2;
        s->f44 = arg1;
        return 1;
    }
    return 0;
}
