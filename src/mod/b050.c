#include "common.h"
#include "dreamcast/battle_arc.h"
#include "dreamcast/effect_ribbon.h"
#include "dreamcast/local_burst.h"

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

static void func_01E00080_b050(Obj_b010_01E00080 *o) {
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

/* shape b010:01E00410 (ShFx_Smk01), 620 insns, 35 copies (-O2,p): n particle emitters (0x38 bytes each), each with up
   to 8 particles (0x28 bytes, indexes into a shared table): moves each live particle (gravity, floor), sizes it by
   age, and draws it as a textured screen-space quad of radius func_001018E0(scale, depth), flipped by the particle's
   flags & 0x30; the source of shape b011:01E00440, built here at -O2 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b010_01E00410;

typedef struct {
    f32 s, t;
    Xyz_b010_01E00410 xyz;
} Vtx_b010_01E00410;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Vtx_b010_01E00410 v[4];
    u8 tail[0x20];
} Pkt_b010_01E00410;

typedef struct {
    s32 id;
    u8 sub;
    u8 b5;
    u8 pad6[2];
    s32 u, w, v, h;
} Tex_b010_01E00410;

typedef struct {
    f32 x, y, z;
} V3_b010_01E00410;

typedef struct {
    u8 life;
    u8 pad1;
    u8 max;
    u8 flags;
    V3_b010_01E00410 pos;
    V3_b010_01E00410 vel;
    V3_b010_01E00410 acc;
} Part_b010_01E00410;

typedef struct {
    u8 drawn;
    u8 pad1[3];
    u8 flags;
    u8 pad5[3];
    Part_b010_01E00410 *parts;
    s16 idx[8];
    u8 pad1C;
    u8 count;
    u8 sub;
    u8 texid;
    u8 size;
    u8 shift;
    u8 b, g, r, a;
    f32 scale;
    f32 dscale;
    f32 grav;
    f32 floor;
} Emit_b010_01E00410;

#pragma optimization_level 2

static s32 func_01E00410_b050(void *arg0, s32 ot, s32 n) {
    (void)ot;
    dotr_arc_smoke(arg0, n);
    return 1;
}
#pragma optimization_level reset

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */

/* shape b010:01E00DC0, 200 insns, 34 copies: spawns the emitter's particle ring: one particle per slot, evenly spaced from a
   random start angle, placed on the radius and moving outwards; the slot keeps the particle index (-1 if none) */

typedef struct {
    u8 pad0[3];
    s8 flag;
    f32 x, y, z;
    f32 vx, vy, vz;
    f32 ax;
    s32 ay;
    f32 az;
} Part_b010_01E00DC0;

typedef struct {
    u8 pad0[8];
    u8 *parts;
    s16 idx[8];
    u8 type;
    u8 count;
} Sys_b010_01E00DC0;

typedef struct {
    Sys_b010_01E00DC0 *sys;
    u8 kind;
    u8 mask;
    u8 pad6[2];
    f32 speed;
    f32 vy;
    f32 radius;
    f32 cx, cy, cz;
} Emit_b010_01E00DC0;

#pragma optimization_level 2

static void func_01E00DC0_b050(Emit_b010_01E00DC0 *e) {

    Sys_b010_01E00DC0 *sys;
    f32 ang;
    f32 step;
    Part_b010_01E00DC0 *p;
    s32 i;
    s32 k;
    f32 r;
    f32 s;
    f32 c;

    sys = e->sys;
    ang = 180.0f + (f32)((func_0019A5C8() >> 4) % 36000 - 18000) / 100.0f;
    step = 360.0f / sys->count;
    for (i = 0; i < sys->count; i++) {
        k = func_00101C30(sys->parts, 0x28, sys->type);
        if (k >= 0) {
            sys->idx[i] = k;
            p = (Part_b010_01E00DC0 *)(sys->parts + k * 0x28);
            func_00101B40(p, e->kind, e->mask & (func_0019A5C8() >> 4));
            p->flag = ((func_0019A5C8() >> 4) & 3) * 16;
            ang += step;
            if (ang > 360.0f) {
                ang -= 360.0f;
            }
            r = 3.1415927f * ang / 180.0f;
            s = func_001A6A88(r);
            c = func_001A6898(r);
            p->x = e->cx + e->radius * c;
            p->z = e->cz + e->radius * s;
            p->y = e->cy;
            p->vx = e->speed * c;
            p->vz = e->speed * s;
            p->vy = e->vy;
            p->ax = -(p->vx / e->kind);
            p->az = -(p->vz / e->kind);
            p->ay = 0;
        } else {
            sys->idx[i] = -1;
        }
    }
}
#pragma optimization_level reset

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */

/* shape b010:01E010E0, 304 insns, 34 copies: on a given frame, starts the effect emitters listed for it:
   each of the 8 frame tables starts a 4-particle burst at its bone, and the frame window lo..hi starts a
   2-particle emitter with randomly spread particles. */

typedef struct {
    u8 pad0[4];
    u8 type;
    u8 pad5[3];
    void *pool;
    s16 idx[8];
    u8 pool_kind;
    u8 count;
    u8 one;
    u8 kind;
    u8 four;
    u8 pad21;
    u8 r, g, b, a;
    u8 pad26[2];
    f32 x;
    f32 y;
    f32 speed;
    f32 depth;
} Emit_b010_01E010E0;

typedef struct {
    u8 pad0[3];
    u8 frame;
    f32 x, y, z;
    s32 w[6];
} Part_b010_01E010E0;

typedef struct {
    Emit_b010_01E010E0 *emits;
    Part_b010_01E010E0 *parts;
    s16 *frames[8];
    u8 bone[8];
    u8 emit_kind;
    u8 part_kind;
    u8 kind;
    u8 bone2;
    s16 lo;
    s16 hi;
    f32 x0;
    f32 x1;
    f32 y;
} Obj_b010_01E010E0;

typedef struct {
    Emit_b010_01E010E0 *e;
    u8 n;
    u8 m;
    f32 a, b, c;
    Vec4f pos;
} Burst_b010_01E010E0;

extern void b050_01E00DC0(Burst_b010_01E010E0 *);

#pragma optimization_level 2

static s32 func_01E010E0_b050(Obj_b010_01E010E0 *obj, u16 frame) {
    extern s32 func_001F53A0(void);
    extern s32 func_00101C30(void *base, s32 size, s32 count);
    extern s32 func_001F5620(s32, s32, void *);

    Vec4f pos;
    Burst_b010_01E010E0 burst;
    Emit_b010_01E010E0 *e;
    Part_b010_01E010E0 *pt;
    s32 i;
    s16 *list;
    s32 k;
    s32 j;

    for (i = 0; i < 8; i++) {
        list = obj->frames[i];
        if (list != NULL) {
            for (; *list > 0; list++) {
                if (*list == frame) {
                    if (func_001F5620(func_001F53A0(), obj->bone[i], &pos) == 0) {
                        break;
                    }
                    k = func_00101C30(obj->emits, 0x38, obj->emit_kind);
                    if (k < 0) {
                        return 0;
                    }
                    e = &obj->emits[k];
                    func_00101AD0(e, 1, 0, 0xFF);
                    e->type = 4;
                    e->pool = obj->parts;
                    e->pool_kind = obj->part_kind;
                    e->count = 4;
                    e->one = 1;
                    e->kind = obj->kind;
                    e->four = 4;
                    e->r = 0x90;
                    e->g = 0x90;
                    e->b = 0x90;
                    e->a = 0x30;
                    e->x = obj->x0;
                    e->y = obj->y;
                    e->speed = -0.015f;
                    e->depth = pos.y;
                    burst.e = e;
                    burst.n = 0x20;
                    burst.m = 3;
                    burst.a = 0.25f;
                    burst.b = 0.3f;
                    burst.c = 0.15f;
                    burst.pos = pos;
                    DOTR_RING_BURST(func_01E00DC0_b050,
                                    Emit_b010_01E00DC0, kind, vy, burst);
                }
            }
        }
    }
    if (obj->lo != 0) {
        if ((s16)obj->lo <= frame && obj->hi >= frame) {
            if (func_001F5620(func_001F53A0(), obj->bone2, &pos) == 0) {
                return 0;
            }
            k = func_00101C30(obj->emits, 0x38, obj->emit_kind);
            if (k < 0) {
                return 0;
            }
            e = &obj->emits[k];
            func_00101AD0(e, 1, 0, 0xFF);
            e->type = 4;
            e->pool = obj->parts;
            e->pool_kind = obj->part_kind;
            e->count = 2;
            e->one = 1;
            e->kind = obj->kind;
            e->four = 4;
            e->r = 0x90;
            e->g = 0x90;
            e->b = 0x90;
            e->a = 0x30;
            e->x = obj->x1;
            e->y = obj->y;
            e->speed = -0.007f;
            e->depth = 0.0f;
            for (j = 0; j < e->count; j++) {
                k = func_00101C30(obj->parts, 0x28, obj->part_kind);
                if (k >= 0) {
                    e->idx[j] = k;
                    pt = &obj->parts[k];
                    func_00101B40(pt, 0x20, 0);
                    pt->frame = ((func_0019A5C8() >> 4) & 3) * 0x10;
                    pt->x = pos.x + (f32)((func_0019A5C8() >> 4) % 500 - 250) / 100.0f;
                    pt->z = pos.z + (f32)((func_0019A5C8() >> 4) % 500 - 250) / 100.0f;
                    pt->y = pos.y + (f32)((func_0019A5C8() >> 4) % 500 - 250) / 100.0f;
                    pt->w[5] = 0;
                    pt->w[4] = 0;
                    pt->w[3] = 0;
                    pt->w[2] = 0;
                    pt->w[1] = 0;
                    pt->w[0] = 0;
                } else {
                    e->idx[j] = -1;
                }
            }
        }
    }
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

static s32 func_01E015A0_b050(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E05580_b050;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E05580_b050);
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
typedef struct W_tbl_func_01E02120_b050 {
    Uvs_b024_01E02120 v[4];
} W_tbl_func_01E02120_b050;

static s32 func_01E02120_b050(Rib_b024_01E02120 *arg0, s32 id, s32 n) {
    extern W_tbl_func_01E02120_b050 D_01E055A0_b050;
    (void)id;
    dotr_arc_ribbon(arg0, n, &D_01E055A0_b050);
    return 1;
}
#pragma optimization_level reset

/* shape b299:01E01D40 (ShFx_Mndl), 730 insns, 10 copies (-O2,p): ribbon emitters (0x74 bytes each, family of
   b029:01E02B80): either moving ones (pos += vel, rot += drot) or ones aimed at a target point (flags & 2); each
   draws count streaks from its origin to points read from a byte table (raw offsets with flags & 1, else a spiral of
   radius/height bytes), widened on screen; alpha fades in over the first 16 ticks on the far edge; the source of
   shape b097:01E025A0, built here at -O2 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b299_01E01D40;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b299_01E01D40 xyz;
} Vtx_b299_01E01D40;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b299_01E01D40 v[4];
    u8 tail[0x20];
} Pkt_b299_01E01D40;

typedef struct {
    s32 kind;
    u8 tex;
    u8 b5;
    u16 pad6;
    s32 u0, v0, u1, v1;
} Uvs_b299_01E01D40;

typedef struct {
    u8 age;
    u8 pad1;
    u8 life;
    u8 pad3;
    u8 flags;
    u8 pad5[3];
    u8 count;
    u8 k;
    u8 padA[2];
    u8 *pts;
    f32 scale;
    f32 rad;
    f32 width;
    u8 b0, g0, r0, a0;
    u8 b1, g1, r1, a1;
    Vec4f pos;
    Vec4f tgt;
    Vec4f vel;
    s32 rot[4];
    s32 drot[4];
} Rib_b299_01E01D40;

typedef struct Tbl_b299_01E01D40 {
    Uvs_b299_01E01D40 v[2];
} Tbl_b299_01E01D40;

#pragma optimization_level 2

/* ot aligned: its spill slot, needed for the match */
static s32 func_01E02ED0_b050(Rib_b299_01E01D40 *arg0, s32 ot, s32 n) {
    extern Tbl_b299_01E01D40 D_01E05600_b050;
    (void)ot;
    dotr_arc_spiral(arg0, n, &D_01E05600_b050);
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

static s32 func_01E03A40_b050(Rib_b091_01E00410 *arg0, s32 id, s32 n) {
    extern Tbl_b091_01E00410 D_01E05630_b050;
    extern Uvs_b091_01E00410 D_01E05680_b050;
    extern Uvs_b091_01E00410 D_01E056A0_b050;
    (void)id;
    dotr_arc_blade(arg0, n, &D_01E05630_b050, &D_01E05680_b050, &D_01E056A0_b050);
    return 1;
}
#pragma optimization_level reset

/* shape b050:01E04CC0 (b050), 549 insns, 1 copy (-O2,p): b050, the effect scene manager (b024:01E04CC0 form): code >=
   0 clears the scene, takes both units, the camera and seven joints and sets up the walk emitters; else counts the
   frame: 122/140 start blade 0/1, 127/145 needle 0/1, light and flare 0/1 at the target plus five ribbons, 216 ends;
   steps every effect; returns 1/6/7/1/2 on frames 118/125/135/136/143 */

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
} Emit_b050_01E04CC0;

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
    f32 f3C;
    f32 f40;
    u8 c44[4];
    u8 c48[4];
    u8 c4C[4];
    u8 pad50[4];
    f32 f54;
    u8 pad58[8];
} Blade_b050_01E04CC0;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 b5;
    u8 pad6[2];
    u8 b8;
    u8 index;
    u8 padA[2];
    u8 *table;
    f32 f10;
    f32 f14;
    f32 f18;
    u8 c1C;
    u8 c1D;
    u8 c1E;
    u8 pad1F;
    u8 c20[4];
    Vec4f pos;
    u8 pad34[0x20];
    s32 rot;
    u8 pad58[0x14];
    s32 f6C;
    u8 pad70[4];
} Ndl_b050_01E04CC0;

typedef struct {
    s32 a;
    s32 dir;
    u8 pad8[0xC];
} Cam_b050_01E04CC0;

typedef struct {
    s32 a;
    s32 b;
} Jp_b050_01E04CC0;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m0;
    s32 m1;
    s32 m2;
    Jp_b050_01E04CC0 jp[2];
    u8 pad28[4];
    Cam_b050_01E04CC0 cam;
    Emit_b050_01E04CC0 emit;
    Obj_b010_01E010E0 walk;
    Emit_b010_01E010E0 smk[8];
    Part_b010_01E010E0 parts[0x32];
    Blade_b050_01E04CC0 blade[2];
    u8 pool[0x400];
    Obj_b035_01E00410 flear[2];
    Rib_b024_01E02120 rib[10];
    Ndl_b050_01E04CC0 ndl[2];
    s8 tbl[0x100];
    u8 pad1524[0xC];
} Scene_b050_01E04CC0;

#pragma optimization_level 2

static s32 func_01E04CC0_b050(Scene_b050_01E04CC0 *g, s32 code) {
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
    extern s32 func_0019A5C8(void);


    extern s16 D_01E056B8_b050[];
    extern s16 D_01E056C8_b050[];
    s32 kind;
    s32 ot;
    Vec4f v;
    s32 i;
    s32 j;
    s32 k;
    Rib_b024_01E02120 *r;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x1530);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, &g->cam);
        g->m0 = func_001F5560(g->unitA, 1, 1);
        g->m1 = func_001F5560(g->unitA, 0xC, 0);
        g->m2 = func_001F5560(g->unitA, 0x40, 0);
        g->jp[0].a = func_001F5560(g->unitA, 0x1B, 0);
        g->jp[0].b = func_001F5560(g->unitA, 0x16, 0);
        g->jp[1].a = func_001F5560(g->unitA, 0x31, 0);
        g->jp[1].b = func_001F5560(g->unitA, 0x2C, 0);
        g->walk.bone[0] = g->m1;
        g->walk.bone[1] = g->m2;
        g->walk.frames[0] = D_01E056B8_b050;
        g->walk.frames[1] = D_01E056C8_b050;
        g->walk.emits = g->smk;
        g->walk.emit_kind = 8;
        g->walk.parts = g->parts;
        g->walk.part_kind = 0x32;
        g->walk.kind = 0;
        g->walk.lo = 0;
        g->walk.x0 = 160.0f;
        g->walk.x1 = 0.0f;
        g->walk.y = 6.0f;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 0x7A:
    case 0x8C:
        if (g->t == 0x7A) {
            i = 0;
            func_00101AD0(&g->blade[0], 0xC, 0, 0xFF);
            g->blade[0].f38 = 1.6f;
        } else {
            i = 1;
            func_00101AD0(&g->blade[1], 0x10, 0, 0xFF);
            g->blade[1].f38 = 1.3f;
        }
        g->blade[i].kind = 0xD;
        g->blade[i].pool = g->pool;
        g->blade[i].b30 = 0x40;
        g->blade[i].count = 8;
        g->blade[i].b32 = g->jp[i].a;
        g->blade[i].b33 = g->jp[i].b;
        g->blade[i].f3C = 6.0f;
        g->blade[i].f40 = 20.0f;
        g->blade[i].c44[2] = 0x80;
        g->blade[i].c44[1] = 0x10;
        g->blade[i].c44[0] = 0x60;
        g->blade[i].c44[3] = 0x80;
        g->blade[i].c48[2] = 0x80;
        g->blade[i].c48[1] = 0x10;
        g->blade[i].c48[0] = 0x60;
        g->blade[i].c4C[2] = 0x80;
        g->blade[i].c4C[1] = 0x10;
        g->blade[i].c4C[0] = 0x60;
        g->blade[i].c4C[3] = 0xF0;
        g->blade[i].f54 = 0.8f;
        for (j = 0; j < g->blade[i].count + 1; j++) {
            g->blade[i].a[j] = g->blade[i].b[j] = -1;
        }
        break;
    case 0x7F:
    case 0x91:
        if (g->t == 0x7F) {
            i = 0;
        } else {
            i = 1;
        }
        func_00101AD0(&g->ndl[i], 0x14, 0, 0xFF);
        g->ndl[i].b4 = 0;
        g->ndl[i].b5 = 0;
        g->ndl[i].b8 = 0x32;
        g->ndl[i].index = func_0019A5C8() >> 4;
        g->ndl[i].f18 = 60.0f;
        g->ndl[i].table = (u8 *)g->tbl;
        g->ndl[i].f10 = 3.0f;
        g->ndl[i].f14 = 2.5f;
        g->ndl[i].c1E = 0x80;
        g->ndl[i].c1D = 0x10;
        g->ndl[i].c1C = 0x60;
        g->ndl[i].c20[0] = 0x80;
        g->ndl[i].c20[1] = 0x80;
        g->ndl[i].c20[2] = 0x80;
        g->ndl[i].c20[3] = 0x80;
        g->ndl[i].pos = v;
        g->ndl[i].rot = 0x4000;
        if (g->cam.dir == 0x8000) {
            g->ndl[i].rot = -g->ndl[i].rot;
        }
        g->ndl[i].f6C = 0x200;
        func_00101AD0(&g->emit, 0x10, 0, 0xFF);
        g->emit.b5 = 0;
        g->emit.on = 1;
        g->emit.f14 = 2.0f;
        g->emit.f18 = 1.0f;
        g->emit.f1C = 1.6f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 80.0f;
        g->emit.f50 = 6.0f;
        g->emit.pos = v;
        func_00101AD0(&g->flear[i], 0x14, 0, 0xFF);
        g->flear[i].pad5[0] = 0;
        g->flear[i].flags = 0x81;
        g->flear[i].segs = 9;
        g->flear[i].radius = 500.0f;
        g->flear[i].grow = 0.0f;
        g->flear[i].ir = g->flear[i].ig = g->flear[i].ib = 0xC0;
        g->flear[i].r = 0x80;
        g->flear[i].g = 0x10;
        g->flear[i].b = 0x60;
        g->flear[i].alpha = 0xB0;
        g->flear[i].org.x = g->flear[i].org.y = g->flear[i].org.z = 0;
        g->flear[i].pos = *(V4_b035_01E00410 *)&v;
        for (i = 0; i < 5; i++) {
            k = func_00101C30(g->rib, 0x58, 10);
            if (k >= 0) {
                kind = (u8)((func_0019A5C8() >> 4 & 3) + 0x14);
                func_00101AD0(&g->rib[k], kind, func_0019A5C8() >> 4 & 7, 0xFF);
                g->rib[k].flags = 1;
                g->rib[k].b5[0] = 0;
                g->rib[k].count = 0x1E;
                g->rib[k].k = func_0019A5C8() >> 4;
                g->rib[k].idx = 0;
                g->rib[k].width = 10.0f + (f32)(i * 4);
                g->rib[k].grow = 0.0f;
                g->rib[k].pts = (u8 *)g->tbl;
                g->rib[k].scale = 1.5f - 0.2f * (f32)i;
                g->rib[k].b = 0x80;
                g->rib[k].g = 0x10;
                g->rib[k].r = 0x60;
                g->rib[k].a = 0xF0;
                r = g->rib;
                *(Vec4f *)r[k].pos = v;
            }
        }
        break;
    case 0xD8:
        return 8;
    }
    func_01E00080_b050((Obj_b010_01E00080 *)&g->emit);
    func_01E010E0_b050(&g->walk, g->t);
    func_01E00410_b050(g->smk, ot, 8);
    func_01E02120_b050(g->rib, ot, 10);
    func_01E02ED0_b050(DOTR_RIBBON_VIEW(Rib_b299_01E01D40, g->ndl, table, pts, 0x74), ot, 2);
    func_01E015A0_b050(g->flear, ot, 2);
    func_01E03A40_b050(DOTR_RIBBON_VIEW(Rib_b091_01E00410, g->blade, pool, pool, 0x60), ot, 2);
    switch (g->t) {
    case 0x76:
        return 1;
    case 0x7D:
        return 6;
    case 0x87:
        return 7;
    case 0x88:
        return 1;
    case 0x8F:
        return 2;
    }
    return 0;
}
#pragma optimization_level reset
