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

static void func_01E00080_b525(Obj_b010_01E00080 *o) {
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

static s32 func_01E00410_b525(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E04D00_b525;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E04D00_b525);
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

extern Tex_b532_01E00080 D_01E04D20_b525;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E00F90_b525(Ray_b532_01E00080 *obj, s32 target, s32 count) {
    (void)target;
    dotr_arc_needle(obj, count, &D_01E04D20_b525);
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

static s32 func_01E01B20_b525(Part_b010_01E04D20 *arg0, s32 id, s32 n) {
    (void)id;
    dotr_arc_pool(arg0, n);
    return 1;
}
#pragma optimization_level reset

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */

/* shape b010:01E05740, 337 insns, 56 copies: full-screen fade quad (4 vertices); its alpha follows the emitter's counter */

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
} Hdr_b010_01E05740;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Vtx_b010_01E05740;

typedef struct {
    Hdr_b010_01E05740 h;
    Vtx_b010_01E05740 v[4];
    u8 tail[8];
} Pkt_b010_01E05740;

typedef struct {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
} Obj_b010_01E05740;

#pragma optimization_level 2

#define DOTR_LOCAL_FADE func_01E02540_b525
static s32 DOTR_LOCAL_FADE(void *work, s32 ot) {
    (void)ot;
    return dotr_arc_fade(work);
}
#undef DOTR_LOCAL_FADE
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
typedef struct W_tbl_func_01E02A90_b525 {
    Uvs_b024_01E02120 v[4];
} W_tbl_func_01E02A90_b525;

static s32 func_01E02A90_b525(Rib_b024_01E02120 *arg0, s32 id, s32 n) {
    extern W_tbl_func_01E02A90_b525 D_01E04D40_b525;
    (void)id;
    dotr_arc_ribbon(arg0, n, &D_01E04D40_b525);
    return 1;
}
#pragma optimization_level reset

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */

/* shape b042:01E038E0, 339 insns: trail emitters (0x8C bytes each): move, follow a bone, then spawn
   particles (0x58 bytes) along the path from the last three positions (a spline of 4 points, or just the
   last segment when flags & 1). */

typedef struct {
    u8 r, g, b, a;
} Col_b042_01E038E0;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 f5;
    u8 pad6[2];
    u8 f8;
    u8 f9;
    u8 fA;
    u8 fB;
    u8 fC;
    u8 fD;
    u8 padE[2];
    s32 f10;
    f32 len;
    f32 f18;
    f32 f1C;
    f32 f20;
    Col_b042_01E038E0 col;
    Vec4f pos;
    u8 pad38[0x10];
    u8 f48[0x10];
} Part_b042_01E038E0;

typedef struct {
    u8 age;
    u8 pad1;
    u8 life;
    u8 pad3;
    u8 flags;
    u8 attached;
    u8 pad6[2];
    Part_b042_01E038E0 *pool;
    s32 fC;
    u8 kind;
    u8 sub;
    u8 f12;
    u8 f13;
    u8 f14;
    u8 f15;
    u8 f16;
    u8 pad17;
    f32 scale;
    f32 f1C;
    f32 f20;
    f32 f24;
    Col_b042_01E038E0 col;
    Vec4f pos;
    Vec4f prev;
    Vec4f prev2;
    Vec4f vel;
    Vec4f off;
    f32 drift[3];
    u8 pad88[4];
} Emit_b042_01E038E0;

typedef struct {
    s32 n;
    f32 x[8];
    f32 y[8];
    f32 z[8];
    Vec4f pts[28];
    u8 pad[0xC];
} Spline_b042_01E038E0;

#pragma optimization_level 2

static s32 func_01E03840_b525(Emit_b042_01E038E0 *arg0, s32 arg1, s32 n) {
    extern void func_00101BA0(void *, void *);
    extern s32 func_00101C30(void *base, s32 size, s32 count);


    Emit_b042_01E038E0 *e = arg0;
    Spline_b042_01E038E0 spl;
    f32 dir[4];
    s32 i;
    s32 j;
    s32 k;
    s32 idx;
    s32 off;
    f32 len;

    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) != 0 && e->age != e->life - 1) {
            e->pos.x += e->vel.x;
            e->pos.y += e->vel.y;
            e->pos.z += e->vel.z;
            func_00101BA0(e, &e->pos);
            if (e->attached != 0) {
                e->pos.x += e->off.x;
                e->pos.y += e->off.y;
                e->pos.z += e->off.z;
            }
            if (e->flags & 1) {
                spl.pts[0] = e->pos;
                spl.pts[1] = e->prev;
                k = 1;
            } else {
                spl.n = 3;
                spl.x[0] = e->pos.x;
                spl.y[0] = e->pos.y;
                spl.z[0] = e->pos.z;
                spl.x[1] = e->prev.x;
                spl.y[1] = e->prev.y;
                spl.z[1] = e->prev.z;
                spl.x[2] = e->prev2.x;
                spl.y[2] = e->prev2.y;
                spl.z[2] = e->prev2.z;
                func_00102550(&spl);
                k = 4;
            }
            for (j = 0; j < k; j++) {
                idx = func_00101C30(e->pool, 0x58, e->kind);
                if (idx >= 0) {
                    func_00101AD0(&e->pool[idx], e->sub, 0, 0xFF);
                    dir[0] = spl.pts[j + 1].x - spl.pts[j].x;
                    dir[1] = spl.pts[j + 1].y - spl.pts[j].y;
                    dir[2] = spl.pts[j + 1].z - spl.pts[j].z;
                    len = func_0020D0E0(dir);
                    if (len < 0.3f) {
                        dir[0] += e->drift[0];
                        dir[1] += e->drift[1];
                        dir[2] += e->drift[2];
                    } else if (!(len <= 1.0f)) {
                        func_0020D070(dir);
                    }
                    e->pool[idx].len = func_0020D0E0(dir);
                    if (e->scale) {
                        e->pool[idx].len *= e->scale;
                    }
                    e->pool[idx].f18 = e->f1C;
                    e->pool[idx].flags = 0;
                    if (e->flags & 2) {
                        e->pool[idx].flags |= 4;
                        e->pool[idx].fC = e->f16;
                    }
                    if (e->flags & 4) {
                        e->pool[idx].flags |= 8;
                    }
                    e->pool[idx].f5 = 0;
                    e->pool[idx].f8 = e->f12;
                    e->pool[idx].f1C = e->f20;
                    e->pool[idx].f20 = e->f24;
                    e->pool[idx].f9 = func_0019A5C8() >> 4;
                    e->pool[idx].fA = e->f13;
                    e->pool[idx].fB = e->f14;
                    e->pool[idx].fD = e->f15;
                    e->pool[idx].f10 = e->fC;
                    e->pool[idx].col = e->col;
                    e->pool[idx].pos = spl.pts[j];
                    func_00101940(dir, (u8 *)e->pool + idx * 0x58 + 0x48);
                }
            }
            e->prev2 = e->prev;
            e->prev = e->pos;
        }
    }
    return 1;
}
#pragma optimization_level reset

/* shape b525:01E03D90 (b525), 980 insns, 1 copy (-O2,p): b525 scene manager (b091:01E05310's -O2 form,
   b288:01E045F0's trail-emitter and ray set-ups): code -3/-2 returns 8; code >= 0 clears the scene, takes both units,
   the camera and four joints; else counts the frame: 2 keeps the joint-1 point, 69 the trail emitter, 72 the fade,
   flare, two rays and the emitter, 83 a ring of 36 puffs around joint 0, 132 ends; two puffs per frame at joints 1/2
   in 2..71; steps every effect; returns 6 on 72..100, 1/2 on frames 62/101; the joint vector is Vec4f w[2] (frame
   size) */

typedef struct {
    s32 a;
    s32 dir;
    u8 pad8[0xC];
} Cam_b525_01E03D90;

typedef struct {
    u8 pad0[4];
    u8 on;
    u8 b5;
    u8 b6;
    u8 pad7[0xD];
    f32 f14;
    f32 f18;
    f32 f1C;
    Vec4f pos;
    f32 f30;
    f32 f34;
    u8 pad38[0x18];
    f32 f50;
    u8 pad54[0xC];
} Emit_b525_01E03D90;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[4];
    u8 pad1C[0x10];
    Cam_b525_01E03D90 cam;
    Emit_b525_01E03D90 emit;
    u16 frames[2];
    Obj_b010_01E05740 fade;
    u8 padA9[3];
    Obj_b035_01E00410 flear;
    Ray_b532_01E00080 ray[0x3C];
    Part_b010_01E04D20 gus[0x1F4];
    u8 pad9E28[0x1590];
    Rib_b024_01E02120 mptc[0x28];
    Emit_b042_01E038E0 act;
    Vec4f vec;
    s8 tbl[0x100];
    u8 padC314[0xC];
} Scene_b525_01E03D90;

#pragma optimization_level 2

static s32 func_01E03D90_b525(Scene_b525_01E03D90 *g, s32 code) {
    extern u8 *func_00207500(void);
    extern void * func_00198948(void *dst, s32 c, u32 n);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F6160(s32 id, void *out);
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_001F5560(s32, s32, s32);
    extern void func_00102330(s8 *out, s32 count);
    extern s32 func_001F5F90(s32, void *);

    extern s32 func_00101C30(void *, s32, s32);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_0019A5C8(void);


    s32 ot;
    s32 i;
    Vec4f v;
    Vec4f w[2];
    s32 j;
    s32 k;
    f32 a;
    f32 d;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0xC320);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, &g->cam);
        g->m[0] = func_001F5560(g->unitA, 1, 1);
        g->m[1] = func_001F5560(g->unitA, 0xE, 0);
        g->m[2] = func_001F5560(g->unitA, 0x2D, 0);
        g->m[3] = func_001F5560(g->unitA, 0x41, 0);
        g->frames[0] = 0x42;
        g->frames[1] = 0x7E;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 2:
        func_001F5620(g->unitA, g->m[1], &g->vec);
        break;
    case 0x45:
        func_00101AD0(&g->act, 5, 0, 0xFF);
        g->act.flags = 2;
        g->act.attached = 1;
        g->act.pad6[0] = g->m[3];
        g->act.pool = (Part_b042_01E038E0 *)g->mptc;
        g->act.kind = 0x28;
        g->act.f12 = 0x10;
        g->act.sub = 0x20;
        g->act.f13 = 1;
        g->act.f16 = 2;
        g->act.f14 = 4;
        g->act.scale = 1.0f;
        g->act.f1C = 0.5f;
        g->act.f20 = 100.0f;
        g->act.fC = (s32)g->tbl;
        g->act.col.b = g->act.col.g = g->act.col.r = g->act.col.a = 0x80;
        func_001F5620(g->unitA, g->m[1], &g->act.prev);
        g->act.prev2 = g->act.prev;
        break;
    case 0x53:
        func_001F5620(g->unitA, g->m[0], w);
        for (i = 0; i < 0x24; i++) {
            j = func_00101C30(g->gus, 0x44, 0x1F4);
            if (j >= 0) {
                func_00101AD0(&g->gus[j], 0x20, func_0019A5C8() >> 4 & 7, 0xFF);
                g->gus[j].flags = (func_0019A5C8() >> 4 & 3) << 4;
                g->gus[j].tex = 2;
                g->gus[j].bB = 1;
                g->gus[j].anim = 5;
                g->gus[j].frame = func_0019A5C8() >> 4 & 3;
                g->gus[j].r = 0x80;
                g->gus[j].g = 0x80;
                g->gus[j].b = 0x80;
                g->gus[j].a = 0x50;
                g->gus[j].size = 130.0f + (f32)((func_0019A5C8() >> 4) % 8 * 200 - 800) / 100.0f;
                g->gus[j].grow = 6.0f + (f32)((func_0019A5C8() >> 4) % 3 * 200 - 300) / 100.0f;
                g->gus[j].grav = -0.02f;
                g->gus[j].floor = 0.0f;
                a = 10.0f * (f32)i;
                d = 1.5f + (f32)((func_0019A5C8() >> 4) % 190 - 95) / 100.0f;
                a = 3.1415927f * a / 180.0f;
                g->gus[j].pos[0] = w[0].x + d * func_001A6898(a);
                g->gus[j].pos[1] = g->vec.y;
                g->gus[j].pos[2] = w[0].z + d * func_001A6A88(a);
                d = 0.5f + (f32)((func_0019A5C8() >> 4) % 80 - 40) / 100.0f;
                g->gus[j].vel[0] = d * func_001A6898(a);
                g->gus[j].vel[2] = d * func_001A6A88(a);
                g->gus[j].vel[1] = 0.4f;
            }
        }
        break;
    case 0x48:
        func_00101AD0(&g->fade, 0x10, 0, 0xFF);
        g->fade.flags = 1;
        func_00101AD0(&g->flear, 0x20, 0, 0xFF);
        g->flear.pad5[0] = 0;
        g->flear.flags = 0x80;
        g->flear.segs = 9;
        g->flear.radius = 300.0f;
        g->flear.grow = 30.0f;
        g->flear.ir = g->flear.ig = g->flear.ib = 0xC0;
        g->flear.r = 0x80;
        g->flear.g = 0;
        g->flear.b = 0x40;
        g->flear.alpha = 0xF0;
        g->flear.org.x = g->flear.org.y = g->flear.org.z = 0;
        g->flear.pos = *(V4_b035_01E00410 *)&v;
        g->flear.width = 30.0f;
        for (i = 0; i < 2; i++) {
            if (i != 0) {
                func_00101AD0(&g->ray[i], 0x1E, 0, 0xFF);
                g->ray[i].flags = 5;
                g->ray[i].texkind = 0;
                g->ray[i].texmode = 3;
                g->ray[i].size = 2.0f;
                g->ray[i].width = 40.0f;
                g->ray[i].a0 = 0;
                g->ray[i].a1 = 0x60;
                g->ray[i].segments = 0xA0;
                g->ray[i].spin[0] = 0x40;
                g->ray[i].spin[1] = 0x80;
                g->ray[i].spin[2] = 0x100;
            } else {
                func_00101AD0(&g->ray[i], 0x20, 0, 0xFF);
                g->ray[i].flags = 7;
                g->ray[i].texkind = 1;
                g->ray[i].texmode = 3;
                g->ray[i].size = 1.5f;
                g->ray[i].width = 120.0f;
                g->ray[i].a0 = 0x80;
                g->ray[i].a1 = 0;
                g->ray[i].segments = 0x78;
            }
            g->ray[i].pad05[0] = 0;
            g->ray[i].texpage = 2;
            g->ray[i].index = func_0019A5C8() >> 4;
            g->ray[i].table = (u8 *)g->tbl;
            g->ray[i].r0 = g->ray[i].g0 = g->ray[i].b0 = g->ray[i].r1 = g->ray[i].g1 = g->ray[i].b1 = 0x80;
            g->ray[i].pos = *(Vec_b532_01E00080 *)&v;
        }
        func_00101AD0(&g->emit, 0x20, 0, 0xFF);
        g->emit.b5 = 0;
        g->emit.on = 1;
        g->emit.f14 = 1.6f;
        g->emit.f18 = 1.6f;
        g->emit.f1C = 1.0f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 80.0f;
        g->emit.f50 = 6.0f;
        g->emit.pos = v;
        break;
    case 0x84:
        return 8;
    }
    if (g->t >= 2 && g->t < 0x48) {
        for (i = 0; i < 2; i++) {
            func_001F5620(g->unitA, g->m[i + 1], w);
            for (j = 0; j < 2; j++) {
                k = func_00101C30(g->gus, 0x44, 0x1F4);
                if (k >= 0) {
                    func_00101AD0(&g->gus[k], 0x20, 0, 0xFF);
                    g->gus[k].flags = (func_0019A5C8() >> 4 & 3) << 4;
                    g->gus[k].tex = 2;
                    g->gus[k].b = 0x80;
                    g->gus[k].g = 0xA0;
                    g->gus[k].r = 0xC0;
                    g->gus[k].a = 0x60;
                    g->gus[k].size = 150.0f + (f32)((func_0019A5C8() >> 4) % 30 * 200 - 3000) / 100.0f;
                    g->gus[k].grow = 6.0f + (f32)((func_0019A5C8() >> 4) % 2 * 200 - 200) / 100.0f;
                    g->gus[k].bB = 1;
                    g->gus[k].anim = 5;
                    g->gus[k].frame = func_0019A5C8() >> 4 & 3;
                    g->gus[k].grav = 0.0f;
                    g->gus[k].floor = 0.0f;
                    g->gus[k].pos[0] = w[0].x + (f32)((func_0019A5C8() >> 4) % 400 - 200) / 100.0f;
                    g->gus[k].pos[1] = w[0].y + (f32)((func_0019A5C8() >> 4) % 400 - 200) / 100.0f;
                    g->gus[k].pos[2] = w[0].z + (f32)((func_0019A5C8() >> 4) % 400 - 200) / 100.0f;
                    g->gus[k].vel[1] = 0.2f + (f32)((func_0019A5C8() >> 4) % 30 - 15) / 100.0f;
                    g->gus[k].vel[0] = (f32)((func_0019A5C8() >> 4) % 60 - 30) / 100.0f;
                    if (g->t < 0x3E) {
                        g->gus[k].vel[2] = 1.3f + (f32)((func_0019A5C8() >> 4) % 180 - 90) / 100.0f;
                    } else {
                        g->gus[k].vel[2] = (f32)((func_0019A5C8() >> 4) % 30 - 15) / 100.0f;
                    }
                    if (g->cam.dir != 0x8000) {
                        g->gus[k].vel[2] *= -1.0f;
                    }
                }
            }
        }
    }
    func_01E00080_b525((Obj_b010_01E00080 *)&g->emit);
    dotr_blackout_frame16(g->frames, g->t);
    func_01E02540_b525(&g->fade, ot);
    func_01E00410_b525(&g->flear, ot, 1);
    func_01E00F90_b525(g->ray, ot, 0x3C);
    func_01E01B20_b525(g->gus, ot, 0x1F4);
    func_01E03840_b525(&g->act, ot, 1);
    func_01E02A90_b525(g->mptc, ot, 0x28);
    if (g->t >= 0x48 && g->t < 0x65) {
        return 6;
    }
    switch (g->t) {
    case 0x3E:
        return 1;
    case 0x65:
        return 2;
    }
    return 0;
}

#pragma optimization_level reset
