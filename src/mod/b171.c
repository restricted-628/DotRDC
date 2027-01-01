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

static void func_01E00080_b171(Obj_b010_01E00080 *o) {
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

static s32 func_01E00410_b171(Rib_b091_01E00410 *arg0, s32 id, s32 n) {
    extern Tbl_b091_01E00410 D_01E04E00_b171;
    extern Uvs_b091_01E00410 D_01E04E50_b171;
    extern Uvs_b091_01E00410 D_01E04E70_b171;
    (void)id;
    dotr_arc_blade(arg0, n, &D_01E04E00_b171, &D_01E04E50_b171, &D_01E04E70_b171);
    return 1;
}
#pragma optimization_level reset

/* OVL_WARM */

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */

/* shape b024:01E02120, 875 insns, 51 copies: update and draw ribbon emitters (0x58 bytes each); every segment
   is projected straight into the packet's vertex slots and widened on screen */

typedef struct Uvs_b024_01E02120 {
    s32 kind;
    u8 tex;
    u8 b5;
    u16 pad6;
    s32 u0, v0, u1, v1;
} Uvs_b024_01E02120;

typedef struct Rib_b024_01E02120 {
    u8 age;
    u8 b1;
    u8 life;
    u8 b3;
    u8 flags;
    u8 b5[3];
    u8 count;
    u8 k;
    u8 idx;
    u8 frame;
    u8 b5c;
    u8 div;
    u8 padE[2];
    u8 *pts;
    f32 scale;
    f32 f18;
    f32 width;
    f32 grow;
    u8 r, g, b, a;
    f32 pos[3];
    u8 pad34[4];
    f32 vel[3];
    u8 pad44[4];
    f32 rot[4];
} Rib_b024_01E02120;

typedef struct Xyz_b024_01E02120 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
    u64 reg;
} Xyz_b024_01E02120;

typedef struct Pk_b024_01E02120 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b024_01E02120 v[4];
    u64 pad60[3];
} Pk_b024_01E02120;

static inline void b024_01E02120_tag(Pk_b024_01E02120 *p, s32 size, s32 flags, u64 regs) {
    p->flags = flags;
    p->size = size;
    p->regs = regs;
    p->pad4 = 0;
}

#pragma optimization_level 2
typedef struct W_tbl_func_01E01690_b171 {
    Uvs_b024_01E02120 v[4];
} W_tbl_func_01E01690_b171;

static s32 func_01E01690_b171(Rib_b024_01E02120 *arg0, s32 id, s32 n) {
    extern W_tbl_func_01E01690_b171 D_01E04E90_b171;
    (void)id;
    dotr_arc_ribbon(arg0, n, &D_01E04E90_b171);
    return 1;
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

static s32 func_01E02440_b171(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E04EF0_b171;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E04EF0_b171);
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

extern Tex_b532_01E00080 D_01E04F10_b171;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E02FC0_b171(Ray_b532_01E00080 *obj, s32 target, s32 count) {
    (void)target;
    dotr_arc_needle(obj, count, &D_01E04F10_b171);
    return 1;
}
#pragma optimization_level reset

/* shape b213:01E00F90 (ShFx_Core01), 644 insns, 28 copies (-O2,p): update and draw spinning 2-D beams (0x50 bytes
   each): move, project, and draw each as two quads per half-turn, alpha and length fading in and out */

#define ABS_b213_01E00F90(x) ((x) >= 0.0f ? (x) : -(x))

typedef struct {
    f32 x, y, z, w;
} Vec_b213_01E00F90;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b213_01E00F90;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b213_01E00F90 p;
} Vtx_b213_01E00F90;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b213_01E00F90 v[4];
    u8 tail[0x20];
} Pkt_b213_01E00F90;

typedef struct {
    s32 id;
    u8 kind;
    u8 pad05[0x13];
} Tex_b213_01E00F90;

typedef struct {
    u8 life;
    u8 pad01;
    u8 total;
    u8 pad03;
    u8 flags;
    u8 pad05[3];
    u8 b, g, r;
    u8 pad0B;
    u8 b2, g2, r2, a;
    f32 len;
    f32 width;
    f32 angle;
    f32 spin;
    Vec_b213_01E00F90 pos;
    Vec_b213_01E00F90 vel;
    Vec_b213_01E00F90 point;
} Beam_b213_01E00F90;

#pragma optimization_level 2

static s32 func_01E03B50_b171(void *p, s32 target, s32 count) {
    extern Tex_b213_01E00F90 D_01E04F30_b171;
    (void)target;
    dotr_arc_core(p, count, &D_01E04F30_b171);
    return 1;
}

#pragma optimization_level reset

/* shape b171:01E04560 (b171), 527 insns, 1 copy (-O2,p): the b171 module main: code >= 0 clears the scene, takes both
   units, the camera and four joints; else counts the frame: 164/186 start one side (blade, two needles, two particle
   rings, four cores, the flare and the light at the target), 260 ends; steps every effect; returns 1/6/7/1/2 on
   frames 166/173/185/186/193 */

typedef struct {
    s32 a;
    s32 dir;
    u8 pad8[0xC];
} Cam_b171_01E04560;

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
} Emit_b171_01E04560;

typedef struct {
    u8 pad0[4];
    u8 kind;
    u8 pad5[3];
    u8 *pool;
    s16 a[9];
    s16 b[9];
    u8 b30;
    u8 count;
    u8 b32;
    u8 b33;
    u8 pad34[4];
    f32 f38;
    u8 pad3C[8];
    u8 c44[4];
    u8 c48[4];
    u8 pad4C[0x14];
} Blade_b171_01E04560;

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
    u8 pad18[4];
    Vec4f pos;
    u8 pad2C[0x20];
} Flear_b171_01E04560;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 b5;
    u8 pad6[2];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 padB;
    u8 c[4];
    f32 f10;
    f32 f14;
    f32 f18;
    f32 f1C;
    Vec4f pos;
    u8 pad30[0x20];
} Core_b171_01E04560;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 b5;
    u8 pad6[2];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 padB;
    u8 bC;
    u8 padD[3];
    s8 *tbl;
    f32 f14;
    f32 f18;
    f32 f1C;
    u8 pad20[4];
    u8 c24[4];
    Vec4f pos;
    u8 pad38[0x18];
    s32 rot;
    u8 pad54[4];
} Mptc_b171_01E04560;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 b5;
    u8 pad6[2];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 bC;
    u8 padD[3];
    s8 *tbl;
    f32 f14;
    f32 f18;
    f32 f1C;
    u8 c20[4];
    u8 c24[4];
    Vec4f pos;
    u8 pad38[0x18];
    s32 rot;
    u8 pad54[0x14];
} Ndl_b171_01E04560;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[4];
    u8 pad1C[0x10];
    Cam_b171_01E04560 cam;
    Emit_b171_01E04560 emit;
    Blade_b171_01E04560 blade[2];
    u8 pool[0x320];
    Flear_b171_01E04560 flear[2];
    Core_b171_01E04560 core[4];
    Mptc_b171_01E04560 mptc[4];
    Ndl_b171_01E04560 ndl[4];
    s8 tbl[0x100];
    u8 padA58[8];
} Scene_b171_01E04560;
_Static_assert(__builtin_offsetof(Scene_b171_01E04560, emit) == 0x40 &&
               sizeof(((Scene_b171_01E04560 *)0)->emit) == 0x60 && sizeof(Obj_b010_01E00080) == 0x54 &&
               __alignof__(Scene_b171_01E04560) >= __alignof__(Obj_b010_01E00080) &&
               0x40 % __alignof__(Obj_b010_01E00080) == 0, "retail emit view");

#pragma optimization_level 2

static s32 func_01E04560_b171(Scene_b171_01E04560 *g, s32 code) {
    extern u8 *func_00207500(void);
    extern void * func_00198948(void *dst, s32 c, u32 n);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F6160(s32 id, void *out);
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_001F5560(s32, s32, s32);
    extern void func_00102330(s8 *out, s32 count);
    extern s32 func_001F5F90(s32, void *);

    extern s32 func_0019A5C8(void);
    extern void func_01E00080_b171();
    extern s32 func_01E00410_b171();
    extern s32 func_01E01690_b171();
    extern s32 func_01E02440_b171();
    extern s32 func_01E02FC0_b171();
    extern s32 func_01E03B50_b171();
    s32 ot;
    Vec4f v;
    s32 i;
    s32 j;
    s32 k;
    s32 n;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0xA60);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, &g->cam);
        g->m[0] = func_001F5560(g->unitA, 0x11, 1);
        g->m[1] = func_001F5560(g->unitA, 0x12, 0);
        g->m[2] = func_001F5560(g->unitA, 0x1D, 0);
        g->m[3] = func_001F5560(g->unitA, 0x1E, 0);
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 0xA4:
    case 0xBA:
        if (g->t == 0xA4) {
            k = 0;
        } else {
            k = 1;
        }
        func_00101AD0(&g->blade[k], 0x14, 0, 0xFF);
        g->blade[k].kind = 1;
        g->blade[k].pool = g->pool;
        g->blade[k].b30 = 0x32;
        g->blade[k].count = 8;
        g->blade[k].b32 = g->m[k * 2];
        g->blade[k].b33 = g->m[k * 2 + 1];
        g->blade[k].f38 = 1.0f;
        g->blade[k].c44[2] = g->blade[k].c44[1] = g->blade[k].c44[0] = g->blade[k].c44[3] = 0xC0;
        g->blade[k].c48[1] = g->blade[k].c48[2] = 0x10;
        g->blade[k].c48[0] = 0x80;
        for (j = 0; j < g->blade[k].count + 1; j++) {
            g->blade[k].a[j] = g->blade[k].b[j] = -1;
        }
        for (i = 0; i < 2; i++) {
            n = i + k * 2;
            g->ndl[n].b4 = 4;
            func_00101AD0(&g->ndl[n], 0x12, 0xA, 0xFF);
            g->ndl[n].f1C = 25.0f;
            g->ndl[n].c24[3] = 0x80;
            g->ndl[n].c20[3] = 0x30;
            g->ndl[n].b5 = 0;
            g->ndl[n].bA = 0;
            g->ndl[n].bB = 2;
            g->ndl[n].bC = 3;
            g->ndl[n].b8 = 0x3C;
            g->ndl[n].b9 = func_0019A5C8() >> 4;
            g->ndl[n].tbl = g->tbl;
            g->ndl[n].f14 = 2.2f;
            g->ndl[n].f18 = 0.5f;
            g->ndl[n].c24[0] = 0x80;
            g->ndl[n].c24[1] = 0x80;
            g->ndl[n].c24[2] = 0x80;
            g->ndl[n].c20[0] = 0x80;
            g->ndl[n].c20[1] = 0x80;
            g->ndl[n].c20[2] = 0x80;
            g->ndl[n].pos = v;
            if (g->cam.dir == 0x8000) {
                g->ndl[n].rot = -0x2000;
            } else {
                g->ndl[n].rot = 0x2000;
            }
            if (i != 0) {
                g->ndl[n].rot += 0x8000;
            }
            if (k != 0) {
                g->ndl[n].rot = -g->ndl[n].rot;
            }
            func_00101AD0(&g->mptc[n], 0x1C, 0xA, 0xFF);
            g->mptc[n].f1C = 80.0f;
            g->mptc[n].f14 = 1.2f;
            g->mptc[n].f18 = 0.4f;
            g->mptc[n].bA = 0;
            g->mptc[n].bC = 2;
            g->mptc[n].b8 = 0x50;
            g->mptc[n].c24[2] = g->mptc[n].c24[1] = g->mptc[n].c24[0] = g->mptc[n].c24[3] = 0x80;
            g->mptc[n].b4 = 4;
            g->mptc[n].b5 = 0;
            g->mptc[n].b9 = func_0019A5C8() >> 4;
            g->mptc[n].tbl = g->tbl;
            g->mptc[n].pos = v;
            g->mptc[n].rot = g->ndl[n].rot;
        }
        for (i = 0; i < 4; i++) {
            func_00101AD0(&g->core[i], 0x14, 0xA, 0xFF);
            g->core[i].b5 = 0;
            g->core[i].b4 = 0x80;
            if (i == 0) {
                g->core[i].f10 = 1200.0f;
                if (k != 0) {
                    g->core[i].f18 = 115.0f;
                } else {
                    g->core[i].f18 = 25.0f;
                }
            } else {
                g->core[i].f10 = 500.0f;
                g->core[i].f18 = g->core[0].f18 + 45.0f * (f32)i;
            }
            g->core[i].f14 = 40.0f;
            g->core[i].c[0] = 0x80;
            g->core[i].c[1] = 0x80;
            g->core[i].c[2] = 0x80;
            g->core[i].c[3] = 0x20;
            g->core[i].bA = 0x80;
            g->core[i].b9 = 0x10;
            g->core[i].b8 = 0x20;
            g->core[i].f1C = 1.0f;
            g->core[i].pos = v;
        }
        func_00101AD0(&g->flear[k], 0x18, 0xA, 0xFF);
        g->flear[k].b5 = 0;
        g->flear[k].flags = 0x81;
        g->flear[k].segs = 9;
        g->flear[k].c[2] = g->flear[k].c[1] = g->flear[k].c[0] = g->flear[k].c[3] = 0xC0;
        g->flear[k].bA = 0x80;
        g->flear[k].b9 = 0x10;
        g->flear[k].b8 = 0x40;
        g->flear[k].grow = 0.0f;
        g->flear[k].radius = 600.0f;
        g->flear[k].pos = v;
        func_00101AD0(&g->emit, 0x18, 0xA, 0xFF);
        g->emit.b5 = 0;
        g->emit.on = 1;
        g->emit.f14 = 2.0f;
        g->emit.f18 = 1.0f;
        g->emit.f1C = 1.6f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 80.0f;
        g->emit.f50 = 6.0f;
        g->emit.pos = v;
        break;
    case 0x104:
        return 8;
    }
    func_01E00080_b171((Obj_b010_01E00080 *)(void *)&g->emit);
    func_01E02440_b171(DOTR_SLOT_VIEW(Obj_b035_01E00410, g->flear), ot, 2);
    func_01E00410_b171(DOTR_SLOT_VIEW(Rib_b091_01E00410, g->blade), ot, 2);
    func_01E01690_b171(DOTR_SLOT_VIEW(Rib_b024_01E02120, g->mptc), ot, 4);
    func_01E02FC0_b171(DOTR_SLOT_VIEW(Ray_b532_01E00080, g->ndl), ot, 4);
    func_01E03B50_b171(g->core, ot, 4);
    switch (g->t) {
    case 0xA6:
        return 1;
    case 0xAD:
        return 6;
    case 0xB9:
        return 7;
    case 0xBA:
        return 1;
    case 0xC1:
        return 2;
    }
    return 0;
}
#pragma optimization_level reset
