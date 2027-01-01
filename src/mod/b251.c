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

static void func_01E00080_b251(Obj_b010_01E00080 *o) {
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

static s32 func_01E00410_b251(Rib_b091_01E00410 *arg0, s32 id, s32 n) {
    extern Tbl_b091_01E00410 D_01E05F00_b251;
    extern Uvs_b091_01E00410 D_01E05F50_b251;
    extern Uvs_b091_01E00410 D_01E05F70_b251;
    (void)id;
    dotr_arc_blade(arg0, n, &D_01E05F00_b251, &D_01E05F50_b251, &D_01E05F70_b251);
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

static s32 func_01E01690_b251(Part_b010_01E04D20 *arg0, s32 id, s32 n) {
    (void)id;
    dotr_arc_pool(arg0, n);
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

static s32 func_01E020B0_b251(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E05F90_b251;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E05F90_b251);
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

static s32 func_01E02C30_b251(void *arg0, s32 ot, s32 n) {
    (void)ot;
    dotr_arc_column(arg0, n);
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

#define DOTR_LOCAL_FADE func_01E031A0_b251
static s32 DOTR_LOCAL_FADE(void *work, s32 ot) {
    (void)ot;
    return dotr_arc_fade(work);
}
#undef DOTR_LOCAL_FADE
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

extern Tex_b532_01E00080 D_01E05FB0_b251;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E036F0_b251(Ray_b532_01E00080 *obj, s32 target, s32 count) {
    (void)target;
    dotr_arc_needle(obj, count, &D_01E05FB0_b251);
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
typedef struct W_tbl_func_01E04280_b251 {
    Uvs_b024_01E02120 v[4];
} W_tbl_func_01E04280_b251;

static s32 func_01E04280_b251(Rib_b024_01E02120 *arg0, s32 id, s32 n) {
    extern W_tbl_func_01E04280_b251 D_01E05FD0_b251;
    (void)id;
    dotr_arc_ribbon(arg0, n, &D_01E05FD0_b251);
    return 1;
}
#pragma optimization_level reset

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */

/* shape b198:01E05C30, 260 insns, 4 copies: moves n trail emitters (0x7C bytes each) and drops trail particles into the
   emitter's pool: one at the head (flag 1) or four along a spline through the last three positions. */

typedef struct {
    s32 n;
    f32 x[8];
    f32 y[8];
    f32 z[8];
    Vec4f out[28];
} Spline_b198_01E05C30;

typedef struct {
    u8 r, g, b, a;
} C4_b198_01E05C30;

typedef struct {
    u8 pad00[4];
    u8 flags;
    u8 b5;
    u8 pad06[2];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 bC;
    u8 bD;
    u8 pad0E[2];
    s32 w10;
    f32 f14;
    f32 f18;
    f32 f1C;
    f32 f20;
    C4_b198_01E05C30 col;
    Vec4f pos;
    u8 pad38[0x10];
    u8 x48[0x10];
} Part_b198_01E05C30;

typedef struct {
    u8 life;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 follow;
    u8 pad6[2];
    Part_b198_01E05C30 *list;
    s32 w0C;
    u8 b10;
    u8 b11;
    u8 b12;
    u8 b13;
    u8 b14;
    u8 b15;
    u8 b16;
    u8 pad17;
    f32 f18;
    f32 f1C;
    f32 f20;
    f32 f24;
    C4_b198_01E05C30 col;
    Vec4f pos;
    Vec4f prev;
    Vec4f prev2;
    Vec4f vel;
    Vec4f off;
} Trail_b198_01E05C30;

#pragma optimization_level 2

static s32 func_01E05030_b251(void *arg0, s32 arg1, s32 n) {
    extern s32 func_00101AF0(void *);
    extern void func_00101BA0(void *, void *);
    extern s32 func_00102550(void *effect);
    extern s32 func_00101C30(void *, s32, s32);


    Spline_b198_01E05C30 sp;
    Vec4f tmp;
    Trail_b198_01E05C30 *e;
    s32 i;
    s32 k;
    s32 cnt;
    s32 idx;

    e = arg0;
    for (i = 0; i < n; i++) {
        if (i != 0) {
            e = (Trail_b198_01E05C30 *)((u8 *)e + 0x7C);
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        if (e->life == e->max - 1) {
            continue;
        }
        e->pos.x += e->vel.x;
        e->pos.y += e->vel.y;
        e->pos.z += e->vel.z;
        func_00101BA0(e, &e->pos);
        if (e->follow != 0) {
            e->pos.x += e->off.x;
            e->pos.y += e->off.y;
            e->pos.z += e->off.z;
        }
        if (e->flags & 1) {
            sp.out[0] = e->pos;
            sp.out[1] = e->prev;
            cnt = 1;
        } else {
            sp.n = 3;
            sp.x[0] = e->pos.x;
            sp.y[0] = e->pos.y;
            sp.z[0] = e->pos.z;
            sp.x[1] = e->prev.x;
            sp.y[1] = e->prev.y;
            sp.z[1] = e->prev.z;
            sp.x[2] = e->prev2.x;
            sp.y[2] = e->prev2.y;
            sp.z[2] = e->prev2.z;
            func_00102550(&sp);
            cnt = 4;
        }
        for (k = 0; k < cnt; k++) {
            idx = func_00101C30(e->list, 0x58, e->b10);
            if (idx >= 0) {
                func_00101AD0(&e->list[idx], e->b11, 0, 0xFF);
                e->list[idx].f14 = e->f18;
                e->list[idx].f18 = e->f1C;
                e->list[idx].flags = 5;
                if (e->flags & 2) {
                    e->list[idx].flags |= 8;
                }
                e->list[idx].bC = e->b16;
                e->list[idx].b5 = 0;
                e->list[idx].b8 = e->b12;
                e->list[idx].f1C = e->f20;
                e->list[idx].f20 = e->f24;
                e->list[idx].b9 = func_0019A5C8() >> 4;
                e->list[idx].bA = e->b13;
                e->list[idx].bB = e->b14;
                e->list[idx].bD = e->b15;
                e->list[idx].w10 = e->w0C;
                e->list[idx].col = e->col;
                e->list[idx].pos = sp.out[k];
                /* Match the directed trail variant: head to previous sample,
                 * or the local spline tangent. Never rotate from stack data. */
                tmp.x = sp.out[k + 1].x - sp.out[k].x;
                tmp.y = sp.out[k + 1].y - sp.out[k].y;
                tmp.z = sp.out[k + 1].z - sp.out[k].z;
                func_00101940(&tmp, e->list[idx].x48);
            }
        }
        e->prev2 = e->prev;
        e->prev = e->pos;
    }
    return 1;
}
#pragma optimization_level reset

/* shape b251:01E05440 (b251), 680 insns, 1 copy (-O2,p): b368:01E05440's ShFx scene form: 30 sparks fanned out from a
   joint at frames 7/45/79, blade and joint trail at 51, fade, three slashes, flare, needle ray and emitter at 57,
   ends at 120; returns 6 on frames 57..77, else 1/2 on frames 47/78 */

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
} Emit_b251_01E05440;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 b5;
    u8 pad6[2];
    u8 texid;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 b, g, r, a;
    f32 r0;
    f32 w0;
    f32 dw;
    u8 pad1C[8];
    s32 rot;
    u8 pad28[4];
    Vec4f pos;
} Slash_b251_01E05440;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m0;
    s32 m1;
    s32 m2;
    u8 pad18[0x14];
    s32 cam;
    s32 dir;
    u8 pad34[0xC];
    Emit_b251_01E05440 emit;
    u16 frames[2];
    u8 padA4[0x24];
    Rib_b091_01E00410 blade;
    u8 pool[0x640];
    Obj_b035_01E00410 flear;
    Part_b010_01E04D20 parts[0x3C];
    Slash_b251_01E05440 slash[0x10];
    Obj_b010_01E05740 fade;
    u8 pad1B69[3];
    Ray_b532_01E00080 ray;
    Trail_b198_01E05C30 trail;
    Rib_b024_01E02120 rib[0x28];
    s8 tbl[0x100];
} Scene_b251_01E05440;

#pragma optimization_level 2

static s32 func_01E05440_b251(Scene_b251_01E05440 *g, s32 code) {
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
    extern f32 func_001A6898(f32);
    extern f32 func_001A6A88(f32);


    extern s32 func_01E02C30_b251();

    s32 ot;
    Vec4f v;
    Vec4f p;
    f32 ang;
    f32 spd;
    s32 i;
    s32 k;
    s32 j;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x2B10);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, &g->cam);
        g->m0 = func_001F5560(g->unitA, 0x64, 1);
        g->m1 = func_001F5560(g->unitA, 0x60, 0);
        g->m2 = func_001F5560(g->unitA, 0x56, 0);
        g->frames[0] = 2;
        g->frames[1] = 0x72;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 7:
    case 0x2D:
    case 0x4F:
        for (i = 0; i < 0x1E; i++) {
            k = func_00101C30(g->parts, 0x44, 0x3C);
            if (k >= 0) {
                func_00101AD0(&g->parts[k], 0x20, func_0019A5C8() >> 4 & 3, 0xFF);
                g->parts[k].flags = (func_0019A5C8() >> 4 & 3) * 16;
                g->parts[k].tex = 1;
                g->parts[k].bB = 1;
                g->parts[k].anim = 5;
                g->parts[k].frame = func_0019A5C8() >> 4 & 3;
                g->parts[k].r = 0x80;
                g->parts[k].g = 0x80;
                g->parts[k].b = 0x80;
                g->parts[k].a = 0x60;
                g->parts[k].size = 6.0f + (f32)((func_0019A5C8() >> 4) % 2 * 200 - 200) / 100.0f;
                g->parts[k].grow = 13.0f + (f32)((func_0019A5C8() >> 4) % 4 * 200 - 400) / 100.0f;
                g->parts[k].grav = -0.02f;
                g->parts[k].floor = 0.0f;
                func_001F5620(g->unitA, g->m2, &p);
                g->parts[k].pos[0] = p.x;
                g->parts[k].pos[1] = p.y;
                g->parts[k].pos[2] = p.z;
                ang = 12.0f * i;
                spd = 0.5f + (f32)((func_0019A5C8() >> 4) % 40 - 20) / 100.0f;
                ang = 3.1415927f * ang / 180.0f;
                g->parts[k].vel[0] = spd * func_001A6898(ang);
                g->parts[k].vel[2] = spd * func_001A6A88(ang);
                g->parts[k].vel[1] = 0.3f;
            }
        }
        break;
    case 0x33:
        func_00101AD0(&g->blade, 0x24, 0, 0xFF);
        g->blade.flags = 1;
        g->blade.pool = (Pool_b091_01E00410 *)g->pool;
        g->blade.slot = 100;
        g->blade.count = 8;
        g->blade.selA = g->m0;
        g->blade.selB = g->m1;
        g->blade.t1 = 1.0f;
        g->blade.type = 0;
        g->blade.vset = 0;
        g->blade.width = 10.0f;
        g->blade.r1 = g->blade.g1 = g->blade.b1 = g->blade.a1 = 0xC0;
        g->blade.r2 = 0x10;
        g->blade.g2 = 0x80;
        g->blade.b2 = 0x10;
        for (j = 0; j < g->blade.count + 1; j++) {
            g->blade.idx[0][j] = g->blade.idx[1][j] = -1;
        }
        func_00101AD0(&g->trail, 9, 4, 0xFF);
        g->trail.flags = 0;
        g->trail.follow = 1;
        g->trail.pad6[0] = g->m0;
        g->trail.list = (Part_b198_01E05C30 *)g->rib;
        g->trail.b10 = 0x28;
        g->trail.b12 = 0xA;
        g->trail.b11 = 0x1C;
        g->trail.b13 = 0;
        g->trail.b16 = 2;
        g->trail.b14 = 3;
        g->trail.f18 = 0.4f;
        g->trail.f1C = 0.4f;
        g->trail.f20 = 50.0f;
        g->trail.f24 = -0.5f;
        g->trail.w0C = (s32)g->tbl;
        g->trail.col.b = g->trail.col.g = g->trail.col.r = g->trail.col.a = 0x80;
        func_001F5620(g->unitA, g->m0, &g->trail.prev);
        g->trail.prev2 = g->trail.prev;
        break;
    case 0x39:
        func_00101AD0(&g->fade, 0xA, 0, 0xFF);
        g->fade.flags = 1;
        for (i = 0; i < 3; i++) {
            func_00101AD0(&g->slash[i], 0x1C, 0, 0xFF);
            g->slash[i].b5 = 0;
            g->slash[i].flags = 0;
            g->slash[i].texid = 2;
            g->slash[i].bA = 0;
            g->slash[i].b9 = 6;
            g->slash[i].bB = 2;
            g->slash[i].b = 0x80;
            g->slash[i].g = 0x80;
            g->slash[i].r = 0x80;
            g->slash[i].a = 0x80;
            g->slash[i].pos = v;
            g->slash[i].pos.y += -0.6f + 0.6f * i;
            g->slash[i].r0 = 1.5f;
            g->slash[i].w0 = 0.6f;
            if (i == 1) {
                g->slash[i].dw = 2.5f;
            } else {
                g->slash[i].dw = 1.8f;
            }
            g->slash[i].rot = 0x3C00;
            if (g->dir != 0x8000) {
                g->slash[i].rot = -g->slash[i].rot;
            }
        }
        func_00101AD0(&g->flear, 0x1C, 0, 0xFF);
        g->flear.pad5[0] = 0;
        g->flear.flags = 0x81;
        g->flear.segs = 9;
        g->flear.radius = 50.0f;
        g->flear.grow = 40.0f;
        g->flear.ir = g->flear.ig = g->flear.ib = 0xC0;
        g->flear.r = 0x40;
        g->flear.g = 0x10;
        g->flear.b = 0x80;
        g->flear.alpha = 0xC0;
        g->flear.org.x = g->flear.org.y = g->flear.org.z = 0;
        g->flear.pos = *(V4_b035_01E00410 *)&v;
        func_00101AD0(&g->ray, 0x18, 0, 0xFF);
        g->ray.flags = 5;
        g->ray.size = 2.0f;
        g->ray.width = 30.0f;
        g->ray.pad05[0] = 0;
        g->ray.texkind = 0;
        g->ray.texpage = 2;
        g->ray.texmode = 3;
        g->ray.segments = 0xA0;
        g->ray.index = func_0019A5C8() >> 4;
        g->ray.table = (u8 *)g->tbl;
        g->ray.radius = 1.0f;
        g->ray.r0 = g->ray.g0 = g->ray.b0 = g->ray.r1 = g->ray.g1 = g->ray.b1 = 0x80;
        g->ray.a0 = 0x20;
        g->ray.a1 = 0x80;
        g->ray.pos = *(Vec_b532_01E00080 *)&v;
        g->ray.spin[0] = 0x40;
        g->ray.spin[1] = 0x80;
        g->ray.spin[2] = 0x100;
        func_00101AD0(&g->emit, 0x20, 0, 0xFF);
        g->emit.b5 = 0;
        g->emit.on = 1;
        g->emit.f14 = 1.8f;
        g->emit.f18 = 1.8f;
        g->emit.f1C = 1.0f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 40.0f;
        g->emit.f50 = 4.0f;
        func_001F5F90(g->unitB, &g->emit.pos);
        break;
    case 0x78:
        return 8;
    }
    func_01E00080_b251((Obj_b010_01E00080 *)&g->emit);
    dotr_blackout_frame16(g->frames, g->t);
    func_01E00410_b251(&g->blade, ot, 1);
    func_01E05030_b251(&g->trail, ot, 1);
    func_01E04280_b251(g->rib, ot, 0x28);
    func_01E020B0_b251(&g->flear, ot, 1);
    func_01E01690_b251(g->parts, ot, 0x3C);
    func_01E02C30_b251(g->slash, ot, 0x10);
    func_01E031A0_b251(&g->fade, ot);
    func_01E036F0_b251(&g->ray, ot, 1);
    if (g->t >= 0x39 && g->t < 0x4E) {
        return 6;
    }
    switch (g->t) {
    case 0x2F:
        return 1;
    case 0x4E:
        return 2;
    }
    return 0;
}
#pragma optimization_level reset
