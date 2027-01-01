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

static void func_01E00080_b230(Obj_b010_01E00080 *o) {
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

static s32 func_01E00410_b230(Rib_b091_01E00410 *arg0, s32 id, s32 n) {
    extern Tbl_b091_01E00410 D_01E05A00_b230;
    extern Uvs_b091_01E00410 D_01E05A50_b230;
    extern Uvs_b091_01E00410 D_01E05A70_b230;
    (void)id;
    dotr_arc_blade(arg0, n, &D_01E05A00_b230, &D_01E05A50_b230, &D_01E05A70_b230);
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

static s32 func_01E01690_b230(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E05A90_b230;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E05A90_b230);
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

extern Tex_b532_01E00080 D_01E05AB0_b230;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E02210_b230(Ray_b532_01E00080 *obj, s32 target, s32 count) {
    (void)target;
    dotr_arc_needle(obj, count, &D_01E05AB0_b230);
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

#define DOTR_LOCAL_FADE func_01E02DA0_b230
static s32 DOTR_LOCAL_FADE(void *work, s32 ot) {
    (void)ot;
    return dotr_arc_fade(work);
}
#undef DOTR_LOCAL_FADE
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

static s32 func_01E032F0_b230(Part_b010_01E04D20 *arg0, s32 id, s32 n) {
    (void)id;
    dotr_arc_pool(arg0, n);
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
typedef struct W_tbl_func_01E03D10_b230 {
    Uvs_b024_01E02120 v[4];
} W_tbl_func_01E03D10_b230;

static s32 func_01E03D10_b230(Rib_b024_01E02120 *arg0, s32 id, s32 n) {
    extern W_tbl_func_01E03D10_b230 D_01E05AD0_b230;
    (void)id;
    dotr_arc_ribbon(arg0, n, &D_01E05AD0_b230);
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

static s32 func_01E04AC0_b230(Emit_b042_01E038E0 *arg0, s32 arg1, s32 n) {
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

/* shape b230:01E05010 (b230), 634 insns, 1 copy (-O2,p): b230, the effect scene manager in b245:01E058B0's form with
   the cue table: code >= 0 clears the scene, takes both units, the camera and four joints; else counts the frame: 223
   arms the joint swirl, 224 the fade, glow, three rays and the emitter, 333 ends; from frame 71 sprays four smoke
   puffs a frame around joint 0; draws all; returns 6 on 224..252, 1/2 on frames 214/221 */

typedef struct {
    u16 start;
    u16 end;
    u8 motion;
    u8 flags;
    u8 rate;
    u8 pad7;
    s32 w8;
    u8 c0[4];
    u8 c1[4];
} Cue_b230_01E05010;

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
} Emit_b230_01E05010;

typedef struct {
    s16 a;
    s16 b;
} Wv_b230_01E05010;

typedef struct {
    Obj_b010_01E05740 o;
    u8 pad5[3];
} Fade_b230_01E05010;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m0;
    s32 m1;
    s32 m2;
    s32 m3;
    u8 pad1C[0x10];
    u8 cam[0x14];
    Emit_b230_01E05010 emit;
    Wv_b230_01E05010 wv;
    Rib_b024_01E02120 rib[0x28];
    Emit_b042_01E038E0 sw;
    Rib_b091_01E00410 band;
    Pool_b091_01E00410 pool[0x14];
    Ray_b532_01E00080 ray[4];
    Fade_b230_01E05010 fade;
    Obj_b035_01E00410 glow;
    Part_b010_01E04D20 parts[0xFA];
    s8 tbl[0x100];
    u8 pad55EC[4];
} Scene_b230_01E05010;

#pragma optimization_level 2

static s32 func_01E05010_b230(Scene_b230_01E05010 *g, s32 code) {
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


    extern Cue_b230_01E05010 D_01E05B30_b230[];
    s32 ot;
    Vec4f v;
    Vec4f p;
    s32 i;
    s32 k;
    f32 a;
    f32 r;
    Cue_b230_01E05010 *e;
    u16 t;
    s32 unit;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x55F0);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, g->cam);
        g->m0 = func_001F5560(g->unitA, 5, 1);
        g->m1 = func_001F5560(g->unitA, 0x58, 0);
        g->m2 = func_001F5560(g->unitA, 0x5A, 0);
        g->m3 = func_001F5560(g->unitA, 0x59, 0);
        g->wv.a = 2;
        g->wv.b = 0x147;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 0xDF:
        func_00101AD0(&g->sw, 6, 0, 0xFF);
        g->sw.flags = 2;
        g->sw.attached = 1;
        g->sw.pad6[0] = g->m3;
        g->sw.pool = (Part_b042_01E038E0 *)g->rib;
        g->sw.kind = 0x28;
        g->sw.f12 = 0x14;
        g->sw.sub = 0x28;
        g->sw.f13 = 1;
        g->sw.f16 = 2;
        g->sw.f14 = 4;
        g->sw.scale = 2.0f;
        g->sw.f1C = 0.4f;
        g->sw.f20 = 120.0f;
        g->sw.fC = (s32)g->tbl;
        g->sw.col.b = g->sw.col.g = g->sw.col.r = g->sw.col.a = 0x80;
        func_001F5620(g->unitA, g->m3, &g->sw.prev);
        g->sw.prev2 = g->sw.prev;
        break;
    case 0xE0:
        func_00101AD0(&g->fade, 0xC, 0, 0xFF);
        g->fade.o.flags = 1;
        func_00101AD0(&g->glow, 0x20, 0, 0xFF);
        g->glow.pad5[0] = 0;
        g->glow.flags = 0x80;
        g->glow.segs = 9;
        g->glow.radius = 100.0f;
        g->glow.grow = 50.0f;
        g->glow.ib = 0xF0;
        g->glow.ig = 0xF0;
        g->glow.ir = 0xF0;
        g->glow.r = 0x40;
        g->glow.g = 0x10;
        g->glow.b = 0x80;
        g->glow.alpha = 0xC0;
        g->glow.org.x = g->glow.org.y = g->glow.org.z = 0.0f;
        g->glow.pos = *(V4_b035_01E00410 *)&v;
        g->glow.width = 60.0f;
        for (i = 0; i < 3; i++) {
            func_00101AD0(&g->ray[i], 0x1C, (u8)(i * 2), 0xFF);
            g->ray[i].flags = 4;
            g->ray[i].flags |= 3;
            g->ray[i].texkind = 1;
            g->ray[i].texmode = 4;
            g->ray[i].size = 2.5f;
            g->ray[i].width = 120.0f;
            g->ray[i].a0 = 0x80;
            g->ray[i].a1 = 0x10;
            g->ray[i].segments = 0x78;
            g->ray[i].pad05[0] = 0;
            g->ray[i].texpage = 2;
            g->ray[i].index = func_0019A5C8() >> 4;
            g->ray[i].table = (u8 *)g->tbl;
            g->ray[i].b1 = 0x80;
            g->ray[i].g1 = 0x80;
            g->ray[i].r1 = 0x80;
            g->ray[i].b0 = 0x80;
            g->ray[i].g0 = 0x80;
            g->ray[i].r0 = 0x80;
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
    case 0x14D:
        return 8;
    }
    if (g->t > 0x46) {
        func_001F5620(g->unitA, g->m0, &p);
        p.y -= 5.0f;
        for (i = 0; i < 4; i++) {
            k = func_00101C30(g->parts, 0x44, 0xFA);
            if (k >= 0) {
                func_00101AD0(&g->parts[k], 0x26, 0, 0xFF);
                g->parts[k].flags = (func_0019A5C8() >> 4 & 3) << 4;
                g->parts[k].tex = 0;
                g->parts[k].bB = 1;
                g->parts[k].anim = 5;
                g->parts[k].frame = func_0019A5C8() >> 4 & 3;
                g->parts[k].r = 0x80;
                g->parts[k].g = 0x80;
                g->parts[k].b = 0x80;
                g->parts[k].a = 0x50;
                g->parts[k].size = 80.0f + (f32)((func_0019A5C8() >> 4) % 5 * 200 - 500) / 100.0f;
                g->parts[k].grow = 10.0f + (f32)((func_0019A5C8() >> 4) % 5 * 200 - 500) / 100.0f;
                g->parts[k].grav = -0.03f;
                g->parts[k].floor = p.y;
                g->parts[k].pos[0] = p.x;
                g->parts[k].pos[1] = p.y;
                g->parts[k].pos[2] = p.z;
                a = 6.0f * (f32)(g->t % 360) + 90.0f * (f32)i;
                a = 360.0f - a;
                r = 0.8f + (f32)((func_0019A5C8() >> 4) % 80 - 40) / 100.0f;
                a = 3.1415927f * a / 180.0f;
                g->parts[k].vel[0] = r * func_001A6898(a);
                g->parts[k].vel[2] = r * func_001A6A88(a);
                g->parts[k].vel[1] = 0.4f;
            }
        }
    }
    func_01E00080_b230((Obj_b010_01E00080 *)&g->emit);
    dotr_blackout_frame16(&g->wv, g->t);
    t = g->t;
    for (e = D_01E05B30_b230; e->start != 0; e++) {
        if (t >= (u16)e->start && t <= e->end) {
            if (e->flags & 0x80) {
                unit = func_001F5380();
            } else {
                unit = func_001F53A0();
            }
            if (e->flags & 0x40) {
                e->c0[3] = e->c1[3] = (t - *(u8 *)&e->start) * e->rate;
            }
            dotr_motion_blur_colors(unit, e->motion, e->flags & 3, e->c0, e->c1, e->w8);
            break;
        }
    }
    func_01E02DA0_b230(&g->fade, ot);
    func_01E00410_b230(&g->band, ot, 1);
    func_01E02210_b230(g->ray, ot, 4);
    func_01E01690_b230(&g->glow, ot, 1);
    func_01E04AC0_b230(&g->sw, ot, 1);
    func_01E03D10_b230(g->rib, ot, 0x28);
    func_01E032F0_b230(g->parts, ot, 0xFA);
    if (g->t >= 0xE0 && g->t < 0xFD) {
        return 6;
    }
    switch (g->t) {
    case 0xD6:
        return 1;
    case 0xDD:
        return 2;
    }
    return 0;
}
#pragma optimization_level reset
