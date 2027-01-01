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

static void func_01E00080_b843(Obj_b010_01E00080 *o) {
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

static s32 func_01E00410_b843(void *arg0, s32 ot, s32 n) {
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

static void func_01E00DC0_b843(Emit_b010_01E00DC0 *e) {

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

extern void b843_01E00DC0(Burst_b010_01E010E0 *);

#pragma optimization_level 2

static s32 func_01E010E0_b843(Obj_b010_01E010E0 *obj, u16 frame) {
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
                    DOTR_RING_BURST(func_01E00DC0_b843,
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

static s32 func_01E015A0_b843(Rib_b091_01E00410 *arg0, s32 id, s32 n) {
    extern Tbl_b091_01E00410 D_01E07A00_b843;
    extern Uvs_b091_01E00410 D_01E07A50_b843;
    extern Uvs_b091_01E00410 D_01E07A70_b843;
    (void)id;
    dotr_arc_blade(arg0, n, &D_01E07A00_b843, &D_01E07A50_b843, &D_01E07A70_b843);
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

static s32 func_01E02820_b843(Part_b010_01E04D20 *arg0, s32 id, s32 n) {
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

static s32 func_01E03240_b843(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E07A90_b843;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E07A90_b843);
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

extern Tex_b532_01E00080 D_01E07AB0_b843;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E03DC0_b843(Ray_b532_01E00080 *obj, s32 target, s32 count) {
    (void)target;
    dotr_arc_needle(obj, count, &D_01E07AB0_b843);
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

#define DOTR_LOCAL_FADE func_01E04950_b843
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
typedef struct W_tbl_func_01E04EA0_b843 {
    Uvs_b024_01E02120 v[4];
} W_tbl_func_01E04EA0_b843;

static s32 func_01E04EA0_b843(Rib_b024_01E02120 *arg0, s32 id, s32 n) {
    extern W_tbl_func_01E04EA0_b843 D_01E07AD0_b843;
    (void)id;
    dotr_arc_ribbon(arg0, n, &D_01E07AD0_b843);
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

static s32 func_01E05C50_b843(void *p, s32 target, s32 count) {
    extern Tex_b213_01E00F90 D_01E07B30_b843;
    (void)target;
    dotr_arc_core(p, count, &D_01E07B30_b843);
    return 1;
}

#pragma optimization_level reset

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */

/* shape b843:01E06660, 170 insns: b162:01E03F70 family id lookup for four sets: set 0 takes four (0x60 first, then 0x68, 0x75, 0x7E); sets 1-3 take 0x63 first, then 0x6B, 0x78, 0x81 and their own (0x40, 0x4D / 0x5A, 0x70 / 0x5D, 0x5C, 0x73, 0x72) */

typedef struct {
    u8 pad0[4];
    s32 bank;
    u8 pad8[4];
    s32 id[8];
} Obj_b843_01E06660;

#pragma optimization_level 2

static void func_01E06660_b843(Obj_b843_01E06660 *o, s32 set) {
    extern s32 func_001F5560(s32, s32, s32);

    switch (set) {
    case 0:
        o->id[0] = func_001F5560(o->bank, 0x60, 1);
        o->id[1] = func_001F5560(o->bank, 0x68, 0);
        o->id[2] = func_001F5560(o->bank, 0x75, 0);
        o->id[3] = func_001F5560(o->bank, 0x7E, 0);
        break;
    case 1:
        o->id[0] = func_001F5560(o->bank, 0x63, 1);
        o->id[1] = func_001F5560(o->bank, 0x6B, 0);
        o->id[2] = func_001F5560(o->bank, 0x78, 0);
        o->id[3] = func_001F5560(o->bank, 0x81, 0);
        o->id[4] = func_001F5560(o->bank, 0x40, 0);
        o->id[5] = func_001F5560(o->bank, 0x4D, 0);
        break;
    case 2:
        o->id[0] = func_001F5560(o->bank, 0x63, 1);
        o->id[1] = func_001F5560(o->bank, 0x6B, 0);
        o->id[2] = func_001F5560(o->bank, 0x78, 0);
        o->id[3] = func_001F5560(o->bank, 0x81, 0);
        o->id[4] = func_001F5560(o->bank, 0x5A, 0);
        o->id[5] = func_001F5560(o->bank, 0x70, 0);
        break;
    case 3:
        o->id[0] = func_001F5560(o->bank, 0x63, 1);
        o->id[1] = func_001F5560(o->bank, 0x6B, 0);
        o->id[2] = func_001F5560(o->bank, 0x78, 0);
        o->id[3] = func_001F5560(o->bank, 0x81, 0);
        o->id[4] = func_001F5560(o->bank, 0x5D, 0);
        o->id[5] = func_001F5560(o->bank, 0x5C, 0);
        o->id[6] = func_001F5560(o->bank, 0x73, 0);
        o->id[7] = func_001F5560(o->bank, 0x72, 0);
        break;
    }
}
#pragma optimization_level reset

/* shape b843:01E06910 (b843), 1053 insns, 1 copy (-O2,p): -O2 scene manager (b162:01E040F0's skeleton): code -3/-2
   returns 8; code >= 0 clears the scene, takes both units and the camera, loads id set 0 and arms the walk dust; else
   counts the frame: 0x32/0x46/0xB6 dust bursts at the joints, 0x45/0x9B/0xB8 reload id sets 1-3, 0xDF two blades,
   0xE4 the fade, the flare, two rays and ribbons, eight ribbons, four core beams and the emitter, 0x12C ends; steps
   every effect; returns 6 on frames 0xE4..0xF8, 1/2 on frames 0xDA/0xF9 */

typedef struct {
    s32 a;
    s32 dir;
    u8 pad8[0xC];
} Cam_b843_01E06910;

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
} Emit_b843_01E06910;

typedef struct {
    void *emits;
    void *parts;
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
} Walk_b843_01E06910;

typedef struct {
    u8 pad0[0x38];
} Smk_b843_01E06910;

typedef struct {
    u8 pad0[0x28];
} Dust_b843_01E06910;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 pad5[3];
    void *pool;
    s16 idx[2][9];
    u8 slot;
    u8 count;
    u8 selA;
    u8 selB;
    u8 type;
    u8 pad35;
    s16 vset;
    f32 t1;
    u8 pad3C[4];
    f32 width;
    u8 b1, g1, r1, a1;
    u8 b2, g2, r2, a2;
    u8 pad4C[0x14];
} Blade_b843_01E06910;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 b5;
    u8 pad6;
    u8 segs;
    u8 b, g, r;
    u8 padB;
    u8 ib, ig, ir;
    u8 alpha;
    f32 radius;
    f32 grow;
    f32 width;
    Vec4f pos;
    u8 pad2C[0x10];
    f32 ox, oy, oz;
    u8 pad48[4];
} Flear_b843_01E06910;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 b5;
    u8 pad6[2];
    u8 b, g, r;
    u8 padB;
    u8 b2, g2, r2, a;
    f32 len;
    f32 width;
    f32 angle;
    f32 spin;
    Vec4f pos;
    u8 pad30[0x20];
} Core_b843_01E06910;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 pad5[3];
    u8 b8, b9, bA, bB;
    u8 c[4];
    f32 f10;
    f32 f14;
    f32 f18;
    f32 f1C;
    f32 x, y, z;
    f32 f2C;
    f32 f30;
    f32 f34;
    u8 pad38[0xC];
} Gus_b843_01E06910;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 b5;
    u8 pad6[2];
    u8 b8, b9, bA, bB;
    u8 bC;
    u8 padD[3];
    s8 *table;
    f32 f14;
    f32 f18;
    f32 f1C;
    f32 f20;
    u8 c[4];
    Vec4f pos;
    u8 pad38[0x18];
    s32 rot;
    u8 pad54[4];
} Rib_b843_01E06910;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 b5;
    u8 pad6[2];
    u8 segments;
    u8 index;
    u8 texkind;
    u8 texpage;
    u8 texmode;
    u8 padD[3];
    s8 *table;
    f32 size;
    f32 radius;
    f32 width;
    u8 b0, g0, r0, a0;
    u8 b1, g1, r1, a1;
    Vec4f pos;
    u8 pad38[0x18];
    s32 rot;
    u8 pad54[0x14];
} Ray_b843_01E06910;

typedef struct {
    u8 pad0[4];
    u8 on;
    u8 pad5[3];
} Fade_b843_01E06910;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 id[8];
    Cam_b843_01E06910 cam;
    Emit_b843_01E06910 emit;
    Walk_b843_01E06910 walk;
    Smk_b843_01E06910 smk[0x20];
    Dust_b843_01E06910 dust[0x50];
    Blade_b843_01E06910 blade[2];
    u8 pool[0x280];
    Flear_b843_01E06910 flear;
    Core_b843_01E06910 core[4];
    Gus_b843_01E06910 gus[0x78];
    Rib_b843_01E06910 rib[0xA];
    Ray_b843_01E06910 ray[2];
    Fade_b843_01E06910 fade;
    s8 tbl[0x100];
    u8 pad3E58[8];
} Scene_b843_01E06910;

#pragma optimization_level 2

static s32 func_01E06910_b843(Scene_b843_01E06910 *g, s32 code) {
    extern u8 *func_00207500(void);
    extern void * func_00198948(void *dst, s32 c, u32 n);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F6160(s32 id, void *out);
    extern s32 func_00202BF0(s32, s32);
    extern void func_00102330(s8 *out, s32 count);
    extern s32 func_001F5F90(s32, void *);
    extern s32 func_001F5620(s32, s32, void *);

    extern s32 func_00101C30(void *, s32, s32);
    extern s32 func_0019A5C8(void);
    extern s16 D_01E07B70_b843[];
    extern s16 D_01E07B50_b843[];

    s32 ot;
    Vec4f v;
    Vec4f w;
    s32 i;
    s32 k;
    s32 j;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x3E60);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, &g->cam);
        func_01E06660_b843((Obj_b843_01E06660 *)g, 0);
        g->walk.bone[0] = g->id[0];
        g->walk.bone[1] = g->id[1];
        g->walk.bone[2] = g->id[2];
        g->walk.bone[3] = g->id[3];
        g->walk.frames[0] = D_01E07B70_b843;
        g->walk.frames[1] = D_01E07B50_b843;
        g->walk.frames[2] = D_01E07B50_b843;
        g->walk.frames[3] = D_01E07B70_b843;
        g->walk.emits = g->smk;
        g->walk.emit_kind = 0x20;
        g->walk.parts = g->dust;
        g->walk.part_kind = 0x50;
        g->walk.kind = 1;
        g->walk.lo = 0;
        g->walk.x0 = 140.0f;
        g->walk.x1 = 0.0f;
        g->walk.y = 2.5f;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 0x32:
        for (j = 0; j < 4; j++) {
            for (i = 0; i < 0x14; i++) {
                k = func_00101C30(g->gus, 0x44, 0x78);
                if (k >= 0) {
                    func_00101AD0(&g->gus[k], 0x20, func_0019A5C8() >> 4 & 7, 0xFF);
                    g->gus[k].b4 = 0;
                    g->gus[k].b8 = 2;
                    g->gus[k].bB = 2;
                    g->gus[k].bA = 0;
                    g->gus[k].b9 = 5;
                    g->gus[k].c[3] = 0x80;
                    g->gus[k].c[0] = 0x80;
                    g->gus[k].c[1] = 0x80;
                    g->gus[k].c[2] = 0x80;
                    g->gus[k].f10 = 20.0f;
                    g->gus[k].f14 = 1.5f;
                    g->gus[k].f18 = -0.05f;
                    g->gus[k].f1C = 0.0f;
                    func_001F5620(g->unitA, g->id[j], &w);
                    g->gus[k].x = w.x;
                    g->gus[k].y = w.y;
                    g->gus[k].z = w.z;
                    g->gus[k].f2C = (j < 2 ? 0.3f : -0.3f) + (f32)((func_0019A5C8() >> 4) % 40 - 20) / 100.0f;
                    g->gus[k].f30 = 0.6f + (f32)((func_0019A5C8() >> 4) % 30 - 15) / 100.0f;
                    g->gus[k].f34 = (f32)((func_0019A5C8() >> 4) % 50 - 25) / 100.0f;
                }
            }
        }
        break;
    case 0x45:
        func_01E06660_b843((Obj_b843_01E06660 *)g, 1);
        break;
    case 0x46:
        for (j = 0; j < 2; j++) {
            for (i = 0; i < 0x14; i++) {
                k = func_00101C30(g->gus, 0x44, 0x78);
                if (k >= 0) {
                    func_00101AD0(&g->gus[k], 0x20, func_0019A5C8() >> 4 & 7, 0xFF);
                    g->gus[k].b4 = 0;
                    g->gus[k].b8 = 2;
                    g->gus[k].bB = 2;
                    g->gus[k].bA = 0;
                    g->gus[k].b9 = 5;
                    g->gus[k].c[3] = 0x80;
                    g->gus[k].c[0] = 0x80;
                    g->gus[k].c[1] = 0x80;
                    g->gus[k].c[2] = 0x80;
                    g->gus[k].f10 = 20.0f;
                    g->gus[k].f14 = 1.5f;
                    g->gus[k].f18 = -0.05f;
                    g->gus[k].f1C = 0.0f;
                    func_001F5620(g->unitA, g->id[j + 4], &w);
                    g->gus[k].x = w.x;
                    g->gus[k].y = w.y;
                    g->gus[k].z = w.z;
                    g->gus[k].f2C = (f32)((func_0019A5C8() >> 4) % 40 - 20) / 100.0f;
                    g->gus[k].f30 = 0.8f + (f32)((func_0019A5C8() >> 4) % 20 - 10) / 100.0f;
                    g->gus[k].f34 = (f32)((func_0019A5C8() >> 4) % 40 - 20) / 100.0f;
                }
            }
        }
        break;
    case 0x9B:
        func_01E06660_b843((Obj_b843_01E06660 *)g, 2);
        break;
    case 0xB6:
        for (j = 0; j < 2; j++) {
            for (i = 0; i < 0x1E; i++) {
                k = func_00101C30(g->gus, 0x44, 0x78);
                if (k >= 0) {
                    func_00101AD0(&g->gus[k], 0x20, func_0019A5C8() >> 4 & 7, 0xFF);
                    g->gus[k].b4 = 0;
                    g->gus[k].b8 = 2;
                    g->gus[k].bB = 2;
                    g->gus[k].bA = 0;
                    g->gus[k].b9 = 5;
                    g->gus[k].c[3] = 0x80;
                    g->gus[k].c[0] = 0x80;
                    g->gus[k].c[1] = 0x80;
                    g->gus[k].c[2] = 0x80;
                    g->gus[k].f10 = 60.0f;
                    g->gus[k].f14 = -0.4f;
                    g->gus[k].f18 = -0.05f;
                    g->gus[k].f1C = 0.0f;
                    func_001F5620(g->unitA, g->id[j + 4], &w);
                    g->gus[k].x = w.x;
                    g->gus[k].y = w.y;
                    g->gus[k].z = w.z;
                    g->gus[k].f2C = (j < 1 ? 0.3f : -0.3f) + (f32)((func_0019A5C8() >> 4) % 30 - 15) / 100.0f;
                    g->gus[k].f30 = 0.4f + (f32)((func_0019A5C8() >> 4) % 20 - 10) / 100.0f;
                    g->gus[k].f34 = -1.8f;
                }
            }
        }
        break;
    case 0xB8:
        func_01E06660_b843((Obj_b843_01E06660 *)g, 3);
        break;
    case 0xDF:
        for (i = 0; i < 2; i++) {
            func_00101AD0(&g->blade[i], 0x10, 0, 0xFF);
            g->blade[i].flags = 1;
            g->blade[i].pool = g->pool;
            g->blade[i].slot = 0x28;
            g->blade[i].count = 8;
            g->blade[i].selA = g->id[i * 2 + 4];
            g->blade[i].selB = g->id[i * 2 + 5];
            g->blade[i].type = 1;
            g->blade[i].vset = 0x40;
            g->blade[i].t1 = 1.05f;
            g->blade[i].width = 10.0f;
            g->blade[i].r2 = 0x40;
            g->blade[i].g2 = 0x40;
            g->blade[i].b2 = 0x40;
            g->blade[i].r1 = 0xC0;
            g->blade[i].g1 = 0x10;
            g->blade[i].b1 = 0x30;
            g->blade[i].a1 = 0xC0;
            for (j = 0; j < g->blade[i].count + 1; j++) {
                g->blade[i].idx[0][j] = g->blade[i].idx[1][j] = -1;
            }
        }
        break;
    case 0xE4:
        func_00101AD0(&g->fade, 8, 0, 0xFF);
        g->fade.on = 1;
        func_00101AD0(&g->flear, 0x1C, 0, 0xFF);
        g->flear.b5 = 0;
        g->flear.flags = 0x81;
        g->flear.segs = 9;
        g->flear.radius = 300.0f;
        g->flear.grow = 30.0f;
        g->flear.ib = 0xC0;
        g->flear.ig = 0xC0;
        g->flear.ir = 0xC0;
        g->flear.r = 0x80;
        g->flear.g = 0x40;
        g->flear.b = 0x20;
        g->flear.alpha = 0xC0;
        g->flear.ox = g->flear.oy = g->flear.oz = 0.0f;
        g->flear.pos = v;
        g->flear.width = 20.0f;
        for (k = 0; k < 2; k++) {
            g->ray[k].flags = 4;
            func_00101AD0(&g->ray[k], 0x1C, 0, 0xFF);
            g->ray[k].width = 30.0f;
            g->ray[k].a1 = 0x80;
            g->ray[k].a0 = 0x10;
            g->ray[k].b5 = 0;
            g->ray[k].texkind = 3;
            g->ray[k].texpage = 2;
            g->ray[k].texmode = 3;
            g->ray[k].segments = 0x50;
            g->ray[k].index = func_0019A5C8() >> 4;
            g->ray[k].table = g->tbl;
            g->ray[k].size = 1.8f;
            g->ray[k].radius = 0.3f;
            g->ray[k].b1 = 0x80;
            g->ray[k].g1 = 0x80;
            g->ray[k].r1 = 0x80;
            g->ray[k].b0 = 0x80;
            g->ray[k].g0 = 0x80;
            g->ray[k].r0 = 0x80;
            g->ray[k].pos = v;
            if (k != 0) {
                g->ray[k].rot = 0x4000;
            } else {
                g->ray[k].rot = -0x4000;
            }
            func_00101AD0(&g->rib[k], 0x1C, 4, 0xFF);
            g->rib[k].f1C = 80.0f;
            g->rib[k].f14 = 0.8f;
            g->rib[k].f18 = 0.4f;
            g->rib[k].bA = 2;
            g->rib[k].bC = 2;
            g->rib[k].b8 = 0x50;
            g->rib[k].c[3] = 0xC0;
            g->rib[k].c[0] = 0xC0;
            g->rib[k].c[1] = 0xC0;
            g->rib[k].c[2] = 0xC0;
            g->rib[k].b4 = 4;
            g->rib[k].b5 = 0;
            g->rib[k].b9 = func_0019A5C8() >> 4;
            g->rib[k].table = g->tbl;
            g->rib[k].pos = v;
            g->rib[k].rot = g->ray[k].rot;
        }
        for (i = 0; i < 8; i++) {
            k = func_00101C30(g->rib, 0x58, 0xA);
            if (k >= 0) {
                func_00101AD0(&g->rib[k], (func_0019A5C8() >> 4 & 3) + 0x1E, i, 0xFF);
                g->rib[k].b4 = 5;
                g->rib[k].b5 = 0;
                g->rib[k].b8 = 0x14;
                g->rib[k].b9 = func_0019A5C8() >> 4;
                g->rib[k].bA = 3;
                g->rib[k].bC = 2;
                g->rib[k].bB = 3;
                g->rib[k].f1C = 60.0f;
                g->rib[k].f20 = -1.0f;
                g->rib[k].table = g->tbl;
                g->rib[k].f14 = 0.9f;
                g->rib[k].c[3] = 0x80;
                g->rib[k].c[0] = 0x80;
                g->rib[k].c[1] = 0x80;
                g->rib[k].c[2] = 0x80;
                g->rib[k].pos = v;
            }
        }
        for (i = 0; i < 4; i++) {
            func_00101AD0(&g->core[i], 0x18, 0, 0xFF);
            g->core[i].b5 = 0;
            g->core[i].flags = 0x80;
            if (i == 2) {
                g->core[i].len = 2000.0f;
            } else {
                g->core[i].len = 1000.0f;
            }
            g->core[i].width = 30.0f;
            g->core[i].b2 = 0x80;
            g->core[i].g2 = 0x80;
            g->core[i].r2 = 0x80;
            g->core[i].a = 0x30;
            g->core[i].r = 0x80;
            g->core[i].g = 0x40;
            g->core[i].b = 0x20;
            g->core[i].angle = 45.0f * (f32)i;
            g->core[i].spin = 6.0f;
            g->core[i].pos = v;
        }
        func_00101AD0(&g->emit, 0x24, 0, 0xFF);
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
    case 0x12C:
        return 8;
    }
    func_01E00080_b843((Obj_b010_01E00080 *)&g->emit);
    func_01E04950_b843(&g->fade, ot);
    func_01E010E0_b843((Obj_b010_01E010E0 *)&g->walk, g->t);
    func_01E00410_b843(g->smk, ot, 0x20);
    func_01E015A0_b843((Rib_b091_01E00410 *)g->blade, ot, 2);
    func_01E03240_b843((Obj_b035_01E00410 *)&g->flear, ot, 1);
    func_01E02820_b843((Part_b010_01E04D20 *)g->gus, ot, 0x78);
    func_01E04EA0_b843((Rib_b024_01E02120 *)g->rib, ot, 0xA);
    func_01E03DC0_b843((Ray_b532_01E00080 *)g->ray, ot, 2);
    func_01E05C50_b843(g->core, ot, 4);
    if (g->t >= 0xE4 && g->t < 0xF9) {
        return 6;
    }
    switch (g->t) {
    case 0xDA:
        return 1;
    case 0xF9:
        return 2;
    }
    return 0;
}

#pragma optimization_level reset
