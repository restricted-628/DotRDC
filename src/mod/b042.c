#include "common.h"
#include "dreamcast/battle_arc.h"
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

static void func_01E00080_b042(Obj_b010_01E00080 *o) {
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

static s32 func_01E00410_b042(void *arg0, s32 ot, s32 n) {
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

static void func_01E00DC0_b042(Emit_b010_01E00DC0 *e) {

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

extern void b042_01E00DC0(Burst_b010_01E010E0 *);

#pragma optimization_level 2

static s32 func_01E010E0_b042(Obj_b010_01E010E0 *obj, u16 frame) {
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
                    DOTR_RING_BURST(func_01E00DC0_b042,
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

static s32 func_01E015A0_b042(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E06D00_b042;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E06D00_b042);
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

static s32 func_01E02120_b042(void *p, s32 target, s32 count) {
    extern Tex_b213_01E00F90 D_01E06D20_b042;
    (void)target;
    dotr_arc_core(p, count, &D_01E06D20_b042);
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
typedef struct W_tbl_func_01E02B30_b042 {
    Uvs_b024_01E02120 v[4];
} W_tbl_func_01E02B30_b042;

static s32 func_01E02B30_b042(Rib_b024_01E02120 *arg0, s32 id, s32 n) {
    extern W_tbl_func_01E02B30_b042 D_01E06D40_b042;
    (void)id;
    dotr_arc_ribbon(arg0, n, &D_01E06D40_b042);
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

static s32 func_01E038E0_b042(Emit_b042_01E038E0 *arg0, s32 arg1, s32 n) {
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

static s32 func_01E03E30_b042(Rib_b091_01E00410 *arg0, s32 id, s32 n) {
    extern Tbl_b091_01E00410 D_01E06DA0_b042;
    extern Uvs_b091_01E00410 D_01E06DF0_b042;
    extern Uvs_b091_01E00410 D_01E06E10_b042;
    (void)id;
    dotr_arc_blade(arg0, n, &D_01E06DA0_b042, &D_01E06DF0_b042, &D_01E06E10_b042);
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
static s32 func_01E050B0_b042(Rib_b299_01E01D40 *arg0, s32 ot, s32 n) {
    extern Tbl_b299_01E01D40 D_01E06E30_b042;
    (void)ot;
    dotr_arc_spiral(arg0, n, &D_01E06E30_b042);
    return 1;
}
#pragma optimization_level reset

/* shape b042:01E05C20 (ShFx_BladeNdl), 353 insns, 4 copies (-O2,p): b097:01E03260 at -O2, the lerped
   points and the copied point one Vec4f v[3]: spawners riding a ribbon emitter spawn a 0x74-byte particle per segment
   between the lerped trail points */

typedef struct {
    u8 kind;
    u8 pad1[3];
    f32 x, y, z;
} Pool_b042_01E05C20;

typedef struct {
    s32 n;
    f32 x[8];
    f32 y[8];
    f32 z[8];
    Vec4f out[28];
} Spl_b042_01E05C20;

typedef struct {
    u8 kind;
    u8 pad1[3];
    u8 flags;
    u8 b5;
    u8 b6;
    u8 pad7;
    Pool_b042_01E05C20 *pool;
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
} Rib_b042_01E05C20;

typedef struct {
    u8 r, g, b, a;
} Col_b042_01E05C20;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 b5;
    u8 pad6[2];
    u8 b8;
    u8 b9;
    u8 padA[2];
    s32 wC;
    f32 len;
    f32 f14;
    f32 f18;
    Col_b042_01E05C20 c0;
    Col_b042_01E05C20 c1;
    Vec4f a;
    Vec4f b;
    u8 pad44[0x10];
    u8 x54[0x20];
} Part_b042_01E05C20;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 pad5[3];
    Rib_b042_01E05C20 *rib;
    Part_b042_01E05C20 *pool;
    s32 w10;
    u8 slot;
    u8 sub;
    u8 b16;
    u8 count;
    f32 scale;
    f32 f1C;
    f32 f20;
    Col_b042_01E05C20 c0;
    Col_b042_01E05C20 c1;
} Spawn_b042_01E05C20;

#pragma optimization_level 2

static s32 func_01E05C20_b042(Spawn_b042_01E05C20 *arg0, s32 unused, s32 n) {
    extern s32 func_00101C30(void *, s32, s32);

    extern s32 func_00102550(void *);


    extern s32 func_0019A5C8(void);
    Spawn_b042_01E05C20 *e = arg0;
    s32 i;
    Rib_b042_01E05C20 *rib;
    s32 k;
    s32 idx;
    Pool_b042_01E05C20 *pool;
    Pool_b042_01E05C20 *pt;
    s32 j;
    Spl_b042_01E05C20 spl[2];
    Vec4f d;
    Vec4f v[3];

    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0 || e->rib == NULL) {
            continue;
        }
        rib = e->rib;
        pool = rib->pool;
        for (j = 0; j < 2; j++) {
            spl[j].n = 0;
            for (k = 0; k < rib->count; k++) {
                if (rib->idx[j][k] >= 0) {
                    pt = &pool[rib->idx[j][k]];
                    spl[j].x[spl[j].n] = pt->x;
                    spl[j].y[spl[j].n] = pt->y;
                    spl[j].z[spl[j].n] = pt->z;
                    spl[j].n++;
                }
            }
        }
        if (spl[0].n != spl[1].n || func_00102550(&spl[0]) == 0 || func_00102550(&spl[1]) == 0) {
            continue;
        }
        for (k = 0; k < e->count; k++) {
            v[0].x = spl[1].out[k].x + rib->t1 * (spl[0].out[k].x - spl[1].out[k].x);
            v[0].y = spl[1].out[k].y + rib->t1 * (spl[0].out[k].y - spl[1].out[k].y);
            v[0].z = spl[1].out[k].z + rib->t1 * (spl[0].out[k].z - spl[1].out[k].z);
            v[1].x = spl[1].out[k + 1].x + rib->t1 * (spl[0].out[k + 1].x - spl[1].out[k + 1].x);
            v[1].y = spl[1].out[k + 1].y + rib->t1 * (spl[0].out[k + 1].y - spl[1].out[k + 1].y);
            v[1].z = spl[1].out[k + 1].z + rib->t1 * (spl[0].out[k + 1].z - spl[1].out[k + 1].z);
            v[2] = spl[1].out[k];
            idx = func_00101C30(e->pool, 0x74, e->slot);
            if (idx < 0) {
                continue;
            }
            func_00101AD0(&e->pool[idx], (u8)(e->sub - ((e->flags & 1) ? k : 0)), 0, 0xFF);
            if (e->flags & 2) {
                d.x = v[1].x - v[0].x;
                d.y = v[1].y - v[0].y;
                d.z = v[1].z - v[0].z;
            } else {
                d.x = v[0].x - v[2].x;
                d.y = v[0].y - v[2].y;
                d.z = v[0].z - v[2].z;
            }
            if (!(func_0020D0E0(&d) <= 1.0f)) {
                func_0020D070(&d);
            }
            e->pool[idx].len = func_0020D0E0(&d);
            if (e->scale) {
                e->pool[idx].len *= e->scale;
            }
            e->pool[idx].f14 = e->f1C;
            e->pool[idx].flags = 2;
            e->pool[idx].b5 = 0;
            e->pool[idx].b8 = e->b16;
            e->pool[idx].f18 = e->f20;
            e->pool[idx].b9 = func_0019A5C8() >> 4;
            e->pool[idx].wC = e->w10;
            e->pool[idx].c0 = e->c0;
            e->pool[idx].c1 = e->c1;
            /* Both full positions are copied into persistent emitter work. */
            v[0].w = v[1].w = 1.0f;
            e->pool[idx].a = v[0];
            e->pool[idx].b = v[1];
            func_00101940(&d, e->pool[idx].x54);
        }
    }
    return 1;
}
#pragma optimization_level reset

/* shape b042:01E061B0 (b042), 697 insns, 1 copy (-O2,p): b042, the effect scene manager in b473:01E061B0's form: code
   >= 0 clears the scene, takes both units, the camera and five joints and sets up the walk emitters; else counts the
   frame: 195 arms the blade, 204/230 the light, a flare and the trail emitter, 206/232 the needle spawner, 80 starts
   four core beams, the flare and the light, which follow the lerp between joints 3 and 4 until 110; 320 ends; steps
   every effect; returns 1/6/7/1/2 on frames 195/202/220/221/228 */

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
} Emit_b042_01E061B0;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m0;
    s32 m1;
    s32 m2;
    s32 m3;
    s32 m4;
    u8 pad20[0xC];
    u8 cam[0x14];
    Emit_b042_01E061B0 emit;
    Obj_b010_01E010E0 walk;
    Emit_b010_01E010E0 smk[8];
    Part_b010_01E010E0 parts[0x32];
    Rib_b042_01E05C20 blade;
    Obj_b035_01E00410 flear[2];
    Part_b042_01E05C20 mndl[0x14];
    Rib_b024_01E02120 rib[0x14];
    Emit_b042_01E038E0 act;
    Spawn_b042_01E05C20 spawn;
    Beam_b213_01E00F90 core[0xC];
    u8 pool[0x320];
    s8 tbl[0x100];
    u8 pad23F4[0xC];
} Scene_b042_01E061B0;

#pragma optimization_level 2

static s32 func_01E061B0_b042(Scene_b042_01E061B0 *g, s32 code) {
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
    extern s32 func_0019A5C8(void);
    extern s16 D_01E06E60_b042[];
    extern s16 D_01E06E70_b042[];
    s32 ot;
    Vec4f v;
    Vec_b213_01E00F90 a[2];
    s32 i;
    s32 j;
    f32 s;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x2400);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, g->cam);
        g->m0 = func_001F5560(g->unitA, 1, 1);
        g->m1 = func_001F5560(g->unitA, 0x14, 0);
        g->m2 = func_001F5560(g->unitA, 0xC, 0);
        g->m3 = func_001F5560(g->unitA, 0x3B, 0);
        g->m4 = func_001F5560(g->unitA, 0x3A, 0);
        g->walk.bone[0] = g->m1;
        g->walk.bone[1] = g->m2;
        g->walk.frames[0] = D_01E06E60_b042;
        g->walk.frames[1] = D_01E06E70_b042;
        g->walk.emits = g->smk;
        g->walk.emit_kind = 8;
        g->walk.parts = g->parts;
        g->walk.part_kind = 0x32;
        g->walk.kind = 0;
        g->walk.lo = 0;
        g->walk.x0 = 140.0f;
        g->walk.x1 = 0.0f;
        g->walk.y = 6.0f;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 0xC3:
        func_00101AD0(&g->blade, 0x30, 0, 0xFF);
        g->blade.flags = 0xB;
        g->blade.pool = (Pool_b042_01E05C20 *)g->pool;
        g->blade.slot = 0x32;
        g->blade.count = 8;
        g->blade.selA = g->m3;
        g->blade.selB = g->m4;
        g->blade.t1 = 1.0f;
        g->blade.t2 = 3.0f;
        g->blade.width = 20.0f;
        g->blade.b1 = 0x80;
        g->blade.g1 = 0x80;
        g->blade.r1 = 0x80;
        g->blade.a1 = 0x80;
        g->blade.r2 = 0x20;
        g->blade.g2 = 0x20;
        g->blade.b2 = 0x80;
        g->blade.r3 = 0x20;
        g->blade.g3 = 0x20;
        g->blade.b3 = 0x80;
        g->blade.a3 = 0xF0;
        for (j = 0; j < g->blade.count + 1; j++) {
            g->blade.idx[0][j] = g->blade.idx[1][j] = -1;
        }
        break;
    case 0xCC:
    case 0xE6:
        if (g->t == 0xCC) {
            i = 0;
        } else {
            i = 1;
        }
        func_00101AD0(&g->emit, 0x10, 0, 0xFF);
        g->emit.b5 = 0;
        g->emit.on = 1;
        g->emit.f14 = 2.0f;
        g->emit.f18 = 1.5f;
        g->emit.f1C = 1.0f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 80.0f;
        g->emit.f50 = 6.0f;
        g->emit.pos = v;
        func_00101AD0(&g->flear[i], 0x14, 0, 0xFF);
        g->flear[i].pad5[0] = 0;
        g->flear[i].flags = 0x81;
        g->flear[i].segs = 9;
        g->flear[i].radius = 600.0f;
        g->flear[i].grow = 0.0f;
        g->flear[i].ir = g->flear[i].ig = g->flear[i].ib = 0xC0;
        g->flear[i].r = 0x80;
        g->flear[i].g = 0x40;
        g->flear[i].b = 0x20;
        g->flear[i].alpha = 0xC0;
        g->flear[i].org.x = g->flear[i].org.y = g->flear[i].org.z = 0;
        g->flear[i].pos = *(V4_b035_01E00410 *)&v;
        func_00101AD0(&g->act, 4, 0, 0xFF);
        g->act.flags = 0;
        g->act.attached = 1;
        g->act.pad6[0] = g->m3;
        g->act.pool = (Part_b042_01E038E0 *)g->rib;
        g->act.kind = 0x14;
        g->act.f12 = 0x1E;
        g->act.sub = 0x24;
        g->act.f13 = 0;
        g->act.scale = 0.6f;
        g->act.f1C = 0.1f;
        g->act.f20 = 20.0f;
        g->act.fC = (s32)g->tbl;
        g->act.col.b = 0x80;
        g->act.col.g = 0x40;
        g->act.col.r = 0x20;
        g->act.col.a = 0xF0;
        func_001F5620(g->unitA, g->m3, &g->act.prev);
        g->act.prev2 = g->act.prev;
        break;
    case 0xCE:
    case 0xE8:
        func_00101AD0(&g->spawn, 1, 0, 0xFF);
        g->spawn.flags = 2;
        g->spawn.rib = &g->blade;
        g->spawn.pool = g->mndl;
        g->spawn.slot = 0x14;
        g->spawn.b16 = 0xA;
        g->spawn.sub = 0x12;
        g->spawn.count = 0xC;
        g->spawn.scale = 3.0f;
        g->spawn.f1C = 0.5f;
        g->spawn.f20 = 8.0f;
        g->spawn.w10 = (s32)g->tbl;
        g->spawn.c0.g = 0;
        g->spawn.c0.b = 0;
        g->spawn.c0.r = 0x80;
        g->spawn.c1.r = 0x80;
        g->spawn.c1.g = 0x80;
        g->spawn.c1.b = 0x80;
        g->spawn.c1.a = 0x80;
        break;
    case 0x140:
        return 8;
    }
    if (g->t >= 0x50 && g->t < 0x6F) {
        if (g->t == 0x50) {
            s = ((func_0019A5C8() >> 4) % 40000 - 20000) / 100.0f;
            for (i = 0; i < 4; i++) {
                func_00101AD0(&g->core[i], 0x1E, 0, 0xFF);
                g->core[i].pad05[0] = 0;
                g->core[i].flags = 0x80;
                switch (i) {
                case 0:
                    g->core[i].len = 200.0f;
                    break;
                case 1:
                case 3:
                    g->core[i].len = 60.0f;
                    break;
                case 2:
                    g->core[i].len = 90.0f;
                    break;
                }
                g->core[i].width = 2.0f;
                g->core[i].b2 = 0x80;
                g->core[i].g2 = 0x80;
                g->core[i].r2 = 0x80;
                g->core[i].a = 0x40;
                g->core[i].r = 0x20;
                g->core[i].g = 0x20;
                g->core[i].b = 0x80;
                g->core[i].angle = s + 45.0f * i;
                g->core[i].spin = 12.0f;
            }
            func_00101AD0(&g->flear[0], 0x1E, 0, 0xFF);
            g->flear[0].flags = 0x81;
            g->flear[0].radius = 100.0f;
            g->flear[0].grow = 0.0f;
            g->flear[0].alpha = 0x70;
            g->flear[0].pad5[0] = 0;
            g->flear[0].segs = 9;
            g->flear[0].ib = 0xF0;
            g->flear[0].ig = 0xF0;
            g->flear[0].ir = 0xF0;
            g->flear[0].r = 0x20;
            g->flear[0].g = 0x20;
            g->flear[0].b = 0x80;
            func_00101AD0(&g->emit, 0x1E, 0, 0xFF);
            g->emit.b5 = 0;
            g->emit.on = 2;
            g->emit.f14 = 1.0f;
            g->emit.f18 = 1.0f;
            g->emit.f1C = 1.5f;
            g->emit.f30 = 0.0f;
            g->emit.f34 = 40.0f;
            g->emit.f50 = 1.8f;
        }
        s = 0.015f * ((f32)(u32)g->t - 79.0f);
        func_001F5620(g->unitA, g->m3, &a[0]);
        func_001F5620(g->unitA, g->m4, &a[1]);
        a[0].x = a[1].x + s * (a[0].x - a[1].x);
        a[0].y = a[1].y + s * (a[0].y - a[1].y);
        a[0].z = a[1].z + s * (a[0].z - a[1].z);
        for (i = 0; i < 0xC; i++) {
            g->core[i].pos = a[0];
        }
        g->flear[0].pos = *(V4_b035_01E00410 *)&a[0];
        g->emit.pos = *(Vec4f *)&a[0];
    }
    func_01E00080_b042((Obj_b010_01E00080 *)&g->emit);
    func_01E010E0_b042(&g->walk, g->t);
    func_01E00410_b042(g->smk, ot, 8);
    func_01E02B30_b042(g->rib, ot, 0x14);
    func_01E038E0_b042(&g->act, ot, 1);
    func_01E02120_b042(g->core, ot, 0xC);
    func_01E015A0_b042(g->flear, ot, 2);
    func_01E03E30_b042((Rib_b091_01E00410 *)&g->blade, ot, 1);
    func_01E05C20_b042(&g->spawn, ot, 1);
    func_01E050B0_b042((Rib_b299_01E01D40 *)g->mndl, ot, 0x14);
    func_01E02B30_b042(g->rib, ot, 0x14);
    switch (g->t) {
    case 0xC3:
        return 1;
    case 0xCA:
        return 6;
    case 0xDC:
        return 7;
    case 0xDD:
        return 1;
    case 0xE4:
        return 2;
    }
    return 0;
}
#pragma optimization_level reset
