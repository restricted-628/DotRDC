#include "common.h"
#include "dreamcast/battle_arc.h"

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */

/* shape b010:01E00080, 226 insns, 89 copies: move an emitter (pos += vel) and set its level from the blend mode */

typedef struct Obj_b010_01E00080 {
    u8 b0;
    u8 b1;
    u8 b2;
    u8 b3;
    u8 b4;
    u8 pad5[0xB];
    u8 f10[0x10];
    Vec4f pos;
    u8 pad30[8];
    f32 level;
    u8 pad3C[4];
    Vec4f vel;
    f32 base;
} Obj_b010_01E00080;

#pragma optimization_level 2

static void func_01E00080_b534(Obj_b010_01E00080 *o) {
    extern s32 func_00101AF0(void *timerIn);
    extern void func_00101BA0(void *, void *);
    extern void func_001F6C10(s32 value);
    u8 d;
    u8 e;
    u8 a;
    s32 on;
    u8 n;
    f32 k;
    u8 m;

    if (func_00101AF0(o) == 0) {
        return;
    }
    o->pos.x += o->vel.x;
    o->pos.y += o->vel.y;
    o->pos.z += o->vel.z;
    func_00101BA0(o, &o->pos);
    a = o->b0;
    m = o->b3;
    d = a & m;
    n = o->b2;
    e = n - a;
    if (m == 0xFF) {
        k = o->base / n;
    } else {
        k = o->base / (m + 1);
    }
    on = 1;
    switch (o->b4 & 0xF) {
    case 1:
        o->level = k * d;
        break;
    case 2:
        if (m == 0xFF) {
            if (e < n >> 1) {
                k = 2.0f * k;
                o->level = k * e;
            } else {
                k = 2.0f * k;
                o->level = k * a;
            }
        } else {
            if (d < m >> 1) {
                k = 2.0f * k;
                o->level = k * (m - d);
            } else {
                k = 2.0f * k;
                o->level = k * d;
            }
        }
        break;
    case 4:
        o->level = o->base;
        if (o->b0 & 1) {
            o->level *= 0.5f;
        }
        break;
    case 8:
        if (a & 1) {
            on = 0;
        }
    default:
        o->level = o->base;
        break;
    }
    if (on == 0 || o->b0 == 0) {
        func_001F6C10(0);
    } else {
        func_001F6C10((s32)(o->f10));
    }
}
#pragma optimization_level reset

/* shape b035:01E00410 (ShFx_Flear01), 736 insns, 89 copies (-O2,p): draws each emitter of a list as a glowing ring: a
   fan of segs*4 triangles from the centre colour out to the edge colour, and unless flag 1 a textured band along the
   edge (two quads per slice); the radius grows each frame */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b035_01E00410;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
} Hdr_b035_01E00410;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    Xyz_b035_01E00410 xyz;
} Vtx1_b035_01E00410;

typedef struct {
    Hdr_b035_01E00410 h;
    Vtx1_b035_01E00410 v[3];
    u8 tail[8];
} Pkt1_b035_01E00410;

typedef struct {
    u64 st;
    Xyz_b035_01E00410 xyz;
} Vtx2_b035_01E00410;

typedef struct {
    Hdr_b035_01E00410 h;
    u8 r, g, b, a;
    f32 q;
    Vtx2_b035_01E00410 v[4];
    u8 tail[0x20];
} Pkt2_b035_01E00410;

typedef struct {
    f32 x, y, z, w;
} V4_b035_01E00410;

typedef struct {
    s32 id;
    u8 kind;
    u8 pad05[3];
    s32 w[4];
} Tex_b035_01E00410;

typedef struct {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 pad5[2];
    u8 segs;
    u8 b, g, r;
    u8 padB;
    u8 ib, ig, ir;
    u8 alpha;
    f32 radius;
    f32 grow;
    f32 width;
    V4_b035_01E00410 pos;
    V4_b035_01E00410 vel;
    V4_b035_01E00410 org;
} Obj_b035_01E00410;

#pragma optimization_level 2

static s32 func_01E00410_b534(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E04D00_b534;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E04D00_b534);
    return 1;
}

#pragma optimization_level reset

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */
/* OVL_WARM: compile warm (its (u32) cast is jal fptoui, func_001A23B0) */

/* shape b095:01E02120, 345 insns, 17 copies: draws n billboards (0x3C-byte emitters): a quad that shrinks with age
   and grows along y, turned by the emitter's rotation at its position, perspective STQ, texture frame from
   func_001020B0, blend from func_00101C80 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b095_01E02120;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    f32 s, t;
    Xyz_b095_01E02120 xyz;
} Vtx_b095_01E02120;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b095_01E02120 v[4];
    u8 tail[0x20];
} Pkt_b095_01E02120;

typedef struct {
    u8 pad0[5];
    u8 b5;
    u8 pad6[2];
    s32 u, w, v, h;
} Tex_b095_01E02120;

typedef struct {
    u8 life;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 pad5[3];
    u8 texid;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 b, g, r, a;
    f32 r0;
    f32 w0;
    f32 dw;
    Vec4f rot;
    Vec4f pos;
} Emit_b095_01E02120;

#pragma optimization_level 2

static s32 func_01E00F90_b534(void *arg0, s32 ot, s32 n) {
    (void)ot;
    dotr_arc_column(arg0, n);
    return 1;
}
#pragma optimization_level reset

/* shape b091:01E00410 (ShFx_Blade), 1182 insns, 43 copies (-O2,p): draws n blade ribbons (0x60 bytes each): shifts
   the two trail-point lists, spawns this frame's points, splines both edges and draws each segment as a quad lerped
   between them, plus up to three flat side quads offset by (dx, dy) */

typedef struct Pool_b091_01E00410 {
    u8 kind;
    u8 pad1[3];
    f32 x, y, z;
} Pool_b091_01E00410;

typedef struct Spl_b091_01E00410 {
    s32 n;
    f32 x[8];
    f32 y[8];
    f32 z[8];
    Vec4f out[28];
} Spl_b091_01E00410;

typedef struct Rib_b091_01E00410 {
    u8 kind;
    u8 pad1[3];
    u8 flags;
    u8 b5;
    u8 b6;
    u8 pad7;
    Pool_b091_01E00410 *pool;
    s16 idx[2][9];
    u8 slot;
    u8 count;
    u8 selA;
    u8 selB;
    u8 type;
    u8 pad35;
    s16 vset;
    f32 t1;
    f32 t2;
    f32 width;
    u8 b1, g1, r1, a1;
    u8 b2, g2, r2, a2;
    u8 b3, g3, r3, a3;
    f32 dx;
    f32 dy;
    u8 pad58[8];
} Rib_b091_01E00410;

typedef struct Uvs_b091_01E00410 {
    s32 kind;
    u8 tex;
    u8 b5;
    u16 pad6;
    s32 u0, v0, u1, v1;
} Uvs_b091_01E00410;

typedef struct Tbl_b091_01E00410 {
    Uvs_b091_01E00410 v[3];
} Tbl_b091_01E00410;

typedef struct Xyz_b091_01E00410 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Xyz_b091_01E00410;

typedef struct Vtx_b091_01E00410 {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b091_01E00410 xyz;
} Vtx_b091_01E00410;

typedef struct Pk_b091_01E00410 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Vtx_b091_01E00410 v[4];
    u64 pad70[3];
    u64 b0 : 2;
    u64 abe : 2;
    u64 b4 : 20;
    u64 fix : 10;
    u64 ref : 10;
    u64 b44 : 20;
} Pk_b091_01E00410;

#pragma optimization_level 2

static s32 func_01E01500_b534(Rib_b091_01E00410 *arg0, s32 id, s32 n) {
    extern Tbl_b091_01E00410 D_01E04D20_b534;
    extern Uvs_b091_01E00410 D_01E04D70_b534;
    extern Uvs_b091_01E00410 D_01E04D90_b534;
    (void)id;
    dotr_arc_blade(arg0, n, &D_01E04D20_b534, &D_01E04D70_b534, &D_01E04D90_b534);
    return 1;
}
#pragma optimization_level reset

/* shape b532:01E00080 (ShFx_Ndl), 737 insns, 73 copies (-O2,p): a needle beam: per emitter a strip of quads from a
   point out along a table-driven path (or a circle of growing radius), each quad turned to face its direction; the
   source of shape b011:01E04380, built here at -O2 */

#define ABS_b532_01E00080(x) ((x) >= 0 ? (x) : -(x))

typedef struct {
    f32 x, y, z, w;
} Vec_b532_01E00080;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b532_01E00080;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b532_01E00080 p;
} Vtx_b532_01E00080;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b532_01E00080 v[4];
    u8 tail[0x20];
} Pkt_b532_01E00080;

typedef struct {
    s32 id;
    u8 kind;
    u8 page;
    u8 pad06[6];
    s32 u;
    u8 pad10[4];
    s32 v;
} Tex_b532_01E00080;

typedef struct {
    u8 step;
    u8 pad01;
    u8 total;
    u8 pad03;
    u8 flags;
    u8 pad05[3];
    u8 segments;
    u8 index;
    u8 texkind;
    u8 texpage;
    u8 texmode;
    u8 delay;
    u8 target;
    u8 pad0F;
    u8 *table;
    f32 size;
    f32 radius;
    f32 width;
    u8 b0, g0, r0, a0;
    u8 b1, g1, r1, a1;
    Vec_b532_01E00080 pos;
    Vec_b532_01E00080 vel;
    s32 rot[4];
    s32 spin[4];
} Ray_b532_01E00080;

extern Tex_b532_01E00080 D_01E04DB0_b534;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E02780_b534(Ray_b532_01E00080 *obj, s32 target, s32 count) {
    (void)target;
    dotr_arc_needle(obj, count, &D_01E04DB0_b534);
    return 1;
}
#pragma optimization_level reset

/* OVL_WARM */

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */

/* shape b010:01E04D20, 646 insns, 49 copies: update and draw a pool of particles (0x44 bytes each): move,
   floor bounce, colour and frame, project, then one textured sprite whose corners follow the flip bits */

typedef struct Part_b010_01E04D20 {
    u8 age;
    u8 b1;
    u8 life;
    u8 b3;
    u8 flags;
    u8 follow;
    u8 b6[2];
    u8 tex;
    u8 frame;
    u8 anim;
    u8 bB;
    u8 r, g, b, a;
    f32 size;
    f32 grow;
    f32 grav;
    f32 floor;
    f32 pos[3];
    f32 vel[3];
    f32 acc[3];
} Part_b010_01E04D20;

typedef struct Xyz_b010_01E04D20 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
    u64 reg;
} Xyz_b010_01E04D20;

typedef struct Pk_b010_01E04D20 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b010_01E04D20 v[4];
    u64 pad60[3];
} Pk_b010_01E04D20;

typedef struct Buf_b010_01E04D20 {
    u64 tag;
    Pk_b010_01E04D20 pk;
} Buf_b010_01E04D20;

typedef struct Uvs_b010_01E04D20 {
    u8 b0[5];
    u8 b5;
    u8 pad6[0x12];
} Uvs_b010_01E04D20;

typedef struct Scr_b010_01E04D20 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Scr_b010_01E04D20;

static inline void b010_01E04D20_tag(Pk_b010_01E04D20 *p, s32 size, s32 flags, u64 regs) {
    p->flags = flags;
    p->size = size;
    p->regs = regs;
    p->pad4 = 0;
}

#pragma optimization_level 2

static s32 func_01E03310_b534(Part_b010_01E04D20 *arg0, s32 id, s32 n) {
    (void)id;
    dotr_arc_pool(arg0, n);
    return 1;
}
#pragma optimization_level reset

/* shape b534:01E03D30 (b534), 993 insns, 1 copy (-O2,p): b534 scene manager (b091:01E05310's -O2 form with
   b029:01E05F20's rings, flare and trail set-ups): code -3/-2 returns 8; code >= 0 clears the scene, takes both
   units, the camera and six joints; else counts the frame: 2 keeps the joint-5 point, 15/42/138 fan 36 puffs around
   joint 0, 50..110 every 12 frames a trail between two joint pairs, 54..114 every 12 frames three rings, a flare, 100
   gusts and the emitter, 170 ends; a ray every even frame in 54..114; steps every effect; returns 6 on 54..126, 1/2
   on frames 44/127; the trail loop has its own block counter */

typedef struct {
    s32 a;
    s32 dir;
    u8 pad8[0xC];
} Cam_b534_01E03D30;

typedef struct {
    u8 pad0[4];
    u8 on;
    u8 b5;
    u8 pad6[0xE];
    f32 f14;
    f32 f18;
    f32 f1C;
    Vec4f pos;
    f32 f30;
    f32 f34;
    u8 pad38[0x18];
    f32 f50;
    u8 pad54[0xC];
} Emit_b534_01E03D30;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 b5;
    u8 pad6;
    u8 segs;
    u8 b8;
    u8 b9;
    u8 bA;
    u8 padB;
    u8 c[4];
    f32 radius;
    f32 grow;
    f32 f18;
    Vec4f pos;
    u8 pad2C[0x10];
    f32 ox;
    f32 oy;
    f32 oz;
    u8 pad48[4];
} Flear_b534_01E03D30;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 b5;
    u8 pad6[2];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 c[4];
    f32 f10;
    f32 f14;
    f32 f18;
    u8 pad1C[8];
    s32 rot;
    u8 pad28[4];
    Vec4f pos;
} Ring_b534_01E03D30;

typedef struct {
    u8 step;
    u8 pad01;
    u8 total;
    u8 pad03;
    u8 flags;
    u8 b5;
    u8 pad06[2];
    u8 segments;
    u8 index;
    u8 texkind;
    u8 texpage;
    u8 texmode;
    u8 delay;
    u8 target;
    u8 pad0F;
    s8 *table;
    f32 size;
    f32 radius;
    f32 width;
    u8 b0, g0, r0, a0;
    u8 b1, g1, r1, a1;
    Vec4f pos;
    Vec4f vel;
    s32 rot[4];
    s32 spin[4];
} Ray_b534_01E03D30;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 pad5[3];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 c[4];
    f32 f10;
    f32 f14;
    f32 f18;
    f32 f1C;
    f32 x;
    f32 y;
    f32 z;
    f32 f2C;
    f32 f30;
    f32 f34;
    u8 pad38[0xC];
} Gus_b534_01E03D30;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 pad5[3];
    void *p8;
    s16 h0C[9];
    s16 h1E[9];
    u8 b30;
    u8 b31;
    u8 b32;
    u8 b33;
    u8 pad34[4];
    f32 f38;
    u8 pad3C[8];
    u8 c[4];
    u8 b48;
    u8 b49;
    u8 b4A;
    u8 pad4B[0x15];
    u8 buf[0x320];
} Trl_b534_01E03D30;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[6];
    u8 pad24[8];
    Cam_b534_01E03D30 cam;
    Emit_b534_01E03D30 emit;
    u16 frames[2];
    Flear_b534_01E03D30 flear[4];
    Ring_b534_01E03D30 ring[0x10];
    Ray_b534_01E03D30 ray[0x1E];
    Gus_b534_01E03D30 gus[0x1F4];
    Trl_b534_01E03D30 trl;
    Vec4f vec;
    s8 tbl[0x100];
    u8 pad9B24[0xC];
} Scene_b534_01E03D30;

#pragma optimization_level 2

static s32 func_01E03D30_b534(Scene_b534_01E03D30 *g, s32 code) {
    extern u8 *func_00207500(void);
    extern void * func_00198948(void *dst, s32 c, u32 n);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F6160(s32 id, void *out);
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_001F5560(s32, s32, s32);
    extern void func_00102330(s8 *out, s32 count);
    extern s32 func_001F5F90(s32, void *);
    extern s32 func_001F5620(s32, s32, void *);

    extern s32 func_00101C30(void *, s32, s32);
    extern s32 func_0019A5C8(void);

    s32 ot;
    s32 i;
    Vec4f v;
    Vec4f w;
    s32 j;
    s32 k;
    f32 a;
    f32 d;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x9B30);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, &g->cam);
        g->m[0] = func_001F5560(g->unitA, 1, 1);
        g->m[1] = func_001F5560(g->unitA, 0x2F, 0);
        g->m[2] = func_001F5560(g->unitA, 0x2E, 0);
        g->m[3] = func_001F5560(g->unitA, 0x3C, 0);
        g->m[4] = func_001F5560(g->unitA, 0x3B, 0);
        g->m[5] = func_001F5560(g->unitA, 0x48, 0);
        g->frames[0] = 0x30;
        g->frames[1] = 0xA4;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 2:
        func_001F5620(g->unitA, g->m[5], &g->vec);
        break;
    case 0xF:
    case 0x2A:
    case 0x8A:
        func_001F5620(g->unitA, g->m[0], &w);
        for (i = 0; i < 0x24; i++) {
            j = func_00101C30(g->gus, 0x44, 0x12C);
            if (j >= 0) {
                func_00101AD0(&g->gus[j], 0x20, func_0019A5C8() >> 4 & 7, 0xFF);
                g->gus[j].b4 = (func_0019A5C8() >> 4 & 3) << 4;
                g->gus[j].b8 = 0;
                g->gus[j].bB = 1;
                g->gus[j].bA = 5;
                g->gus[j].b9 = func_0019A5C8() >> 4 & 3;
                g->gus[j].c[0] = 0x80;
                g->gus[j].c[1] = 0x80;
                g->gus[j].c[2] = 0x80;
                g->gus[j].c[3] = 0x50;
                g->gus[j].f10 = 150.0f + (f32)((func_0019A5C8() >> 4) % 10 * 200 - 1000) / 100.0f;
                g->gus[j].f14 = 7.0f + (f32)((func_0019A5C8() >> 4) % 3 * 200 - 300) / 100.0f;
                g->gus[j].f18 = -0.02f;
                g->gus[j].f1C = g->vec.y;
                a = 10.0f * (f32)i;
                d = 2.0f + (f32)((func_0019A5C8() >> 4) % 190 - 95) / 100.0f;
                a = 3.1415927f * a / 180.0f;
                g->gus[j].x = w.x + d * func_001A6898(a);
                g->gus[j].y = g->vec.y;
                g->gus[j].z = w.z + d * func_001A6A88(a);
                d = 0.5f + (f32)((func_0019A5C8() >> 4) % 80 - 40) / 100.0f;
                g->gus[j].f2C = d * func_001A6898(a);
                g->gus[j].f34 = d * func_001A6A88(a);
                g->gus[j].f30 = 0.4f;
            }
        }
        break;
    case 0x32:
    case 0x3E:
    case 0x4A:
    case 0x56:
    case 0x62:
    case 0x6E:
        func_00101AD0(&g->trl, 9, 0, 0xFF);
        g->trl.b4 = 1;
        g->trl.p8 = g->trl.buf;
        g->trl.b30 = 0x32;
        g->trl.b31 = 8;
        switch (g->t) {
        case 0x32:
        case 0x4A:
        case 0x62:
            g->trl.b32 = g->m[1];
            g->trl.b33 = g->m[2];
            break;
        case 0x3E:
        case 0x56:
        case 0x6E:
            g->trl.b32 = g->m[3];
            g->trl.b33 = g->m[4];
            break;
        }
        g->trl.f38 = 1.0f;
        g->trl.c[0] = 0x80;
        g->trl.c[1] = 0x80;
        g->trl.c[2] = 0x80;
        g->trl.c[3] = 0xC0;
        g->trl.b4A = 0;
        g->trl.b49 = 0;
        g->trl.b48 = 0x80;
        {
            s32 n;

            for (n = 0; n < g->trl.b31 + 1; n++) {
                g->trl.h0C[n] = -1;
                g->trl.h1E[n] = -1;
            }
        }
        break;
    case 0x36:
    case 0x42:
    case 0x4E:
    case 0x5A:
    case 0x66:
    case 0x72:
        for (i = 0; i < 3; i++) {
            k = func_00101C30(g->ring, 0x3C, 6);
            if (k >= 0) {
                func_00101AD0(&g->ring[k], 0x10, 0, 0xFF);
                g->ring[k].b5 = 0;
                g->ring[k].b4 = 0;
                g->ring[k].b8 = 1;
                g->ring[k].bA = 0;
                g->ring[k].b9 = 6;
                g->ring[k].bB = 2;
                g->ring[k].c[0] = 0x80;
                g->ring[k].c[1] = 0x80;
                g->ring[k].c[2] = 0x80;
                g->ring[k].c[3] = 0x80;
                g->ring[k].pos = v;
                g->ring[k].f10 = 2.0f;
                g->ring[k].f14 = 1.0f;
                if (i == 1) {
                    g->ring[k].f18 = 2.5f;
                } else {
                    g->ring[k].f18 = 1.8f;
                }
                g->ring[k].pos.x += -1.0f + i;
                switch (g->t) {
                case 0x36:
                case 0x4E:
                case 0x66:
                    g->ring[k].rot = -0x1800;
                    break;
                case 0x42:
                case 0x5A:
                case 0x72:
                    g->ring[k].rot = 0x1800;
                    break;
                }
                if (g->cam.dir != 0x8000) {
                    g->ring[k].rot = -g->ring[k].rot;
                }
            }
        }
        k = func_00101C30(g->flear, 0x4C, 4);
        if (k >= 0) {
            func_00101AD0(&g->flear[k], 0xC, 0, 0xFF);
            g->flear[k].b5 = 0;
            g->flear[k].segs = 9;
            g->flear[k].flags = 0x81;
            g->flear[k].radius = 600.0f;
            g->flear[k].f18 = 0.0f;
            g->flear[k].grow = 0.0f;
            g->flear[k].c[3] = 0xF0;
            g->flear[k].c[0] = 0xF0;
            g->flear[k].c[1] = 0xF0;
            g->flear[k].c[2] = 0xF0;
            g->flear[k].bA = 0x20;
            g->flear[k].b9 = 0x20;
            g->flear[k].b8 = 0x80;
            g->flear[k].ox = g->flear[k].oy = g->flear[k].oz = 0.0f;
            g->flear[k].pos = v;
        }
        for (i = 0; i < 100; i++) {
            k = func_00101C30(g->gus, 0x44, 0x1F4);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x20, func_0019A5C8() >> 4 & 3, 0xFF);
                g->gus[k].b4 = 2;
                g->gus[k].b8 = 2;
                g->gus[k].bB = 2;
                g->gus[k].bA = 0;
                g->gus[k].b9 = 3;
                g->gus[k].c[3] = 0x80;
                g->gus[k].c[0] = 0x80;
                g->gus[k].c[1] = 0x80;
                g->gus[k].c[2] = 0x80;
                g->gus[k].f10 = 50.0f + (f32)((func_0019A5C8() >> 4) % 15 * 200 - 1500) / 100.0f;
                g->gus[k].f14 = -0.4f;
                g->gus[k].f18 = -0.09f;
                g->gus[k].f1C = g->vec.y;
                g->gus[k].x = v.x;
                g->gus[k].y = v.y;
                g->gus[k].z = v.z;
                g->gus[k].f2C = (f32)((func_0019A5C8() >> 4) % 180 - 90) / 100.0f;
                g->gus[k].f30 = 0.8f + (f32)((func_0019A5C8() >> 4) % 180 - 90) / 100.0f;
                g->gus[k].f34 = (f32)((func_0019A5C8() >> 4) % 180 - 90) / 100.0f;
            }
        }
        func_00101AD0(&g->emit, 9, 0, 0xFF);
        g->emit.b5 = 0;
        g->emit.on = 1;
        g->emit.f14 = 2.0f;
        g->emit.f18 = 1.6f;
        g->emit.f1C = 1.0f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 40.0f;
        g->emit.f50 = 6.0f;
        func_001F5F90(g->unitB, &g->emit.pos);
        break;
    case 0xAA:
        return 8;
    }
    if (g->t >= 0x36 && g->t < 0x73 && !(g->t & 1)) {
        k = func_00101C30(g->ray, 0x68, 0x1E);
        if (k >= 0) {
            func_00101AD0(&g->ray[k], 0x10, 0, 0xFF);
            g->ray[k].flags = 5;
            g->ray[k].size = 1.8f;
            g->ray[k].width = 25.0f;
            g->ray[k].segments = 0x28;
            g->ray[k].b5 = 0;
            g->ray[k].texkind = 2;
            g->ray[k].texpage = 2;
            g->ray[k].texmode = 5;
            g->ray[k].index = func_0019A5C8() >> 4;
            g->ray[k].table = g->tbl;
            g->ray[k].radius = 1.0f;
            g->ray[k].b1 = 0x80;
            g->ray[k].g1 = 0x80;
            g->ray[k].r1 = 0x80;
            g->ray[k].b0 = 0x80;
            g->ray[k].g0 = 0x80;
            g->ray[k].r0 = 0x80;
            g->ray[k].a0 = 0;
            g->ray[k].a1 = 0x60;
            g->ray[k].spin[0] = func_0019A5C8() >> 4 & 0x7F;
            g->ray[k].spin[1] = func_0019A5C8() >> 4 & 0x7F;
            g->ray[k].spin[2] = func_0019A5C8() >> 4 & 0x7F;
            g->ray[k].pos = v;
        }
    }
    func_01E00080_b534((Obj_b010_01E00080 *)&g->emit);
    dotr_blackout_frame16(g->frames, g->t);
    func_01E00410_b534((Obj_b035_01E00410 *)g->flear, ot, 4);
    func_01E00F90_b534(g->ring, ot, 0x10);
    func_01E03310_b534((Part_b010_01E04D20 *)g->gus, ot, 0x1F4);
    func_01E02780_b534((Ray_b532_01E00080 *)g->ray, ot, 0x1E);
    func_01E01500_b534((Rib_b091_01E00410 *)&g->trl, ot, 1);
    if (g->t >= 0x36 && g->t < 0x7F) {
        return 6;
    }
    switch (g->t) {
    case 0x2C:
        return 1;
    case 0x7F:
        return 2;
    }
    return 0;
}

#pragma optimization_level reset
