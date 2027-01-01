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

static void func_01E00080_b609(Obj_b010_01E00080 *o) {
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

/* shape b010:01E02000 (ShFx_Afx04), 903 insns, 15 copies (-O2,p): the -O2 build of b172:01E012E0 (ShFx_Afx04): draws
   n flare entities with a fan of up to 8 triangles per ring */

#include "dreamcast/battle_flare.h"

typedef struct {
    f32 x, y, z;
} V3_b010_01E02000;

typedef struct {
    u8 life;
    u8 pad1;
    u8 span;
    u8 pad3;
    u8 flags;
    u8 pad5[3];
    u8 scale;
    u8 blend;
    u8 mask;
    u8 len;
    s32 obj;
    u8 b2, g2, r2, a2;
    u8 b, g, r, a;
    V3_b010_01E02000 pos;
    f32 pad24;
    V3_b010_01E02000 vel;
    f32 pad34;
} Afx_b010_01E02000;

#pragma optimization_level 2

/* ot aligned: its spill slot, needed for the match */
static s32 func_01E00410_b609(Afx_b010_01E02000 *arg0, s32 ot, s32 n) {
    _Static_assert(sizeof(*arg0) == 0x38 && __builtin_offsetof(__typeof__(*arg0), pos) == 0x18,
                   "Afx04 work record");
    (void)ot;
    return dotr_battle_flare_draw(arg0, n);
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

static s32 func_01E01230_b609(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E06880_b609;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E06880_b609);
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

extern Tex_b532_01E00080 D_01E068A0_b609;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E01DB0_b609(Ray_b532_01E00080 *obj, s32 target, s32 count) {
    (void)target;
    dotr_arc_needle(obj, count, &D_01E068A0_b609);
    return 1;
}
#pragma optimization_level reset

/* shape b110:01E01B20 (ShFx_Vlt02), 724 insns, 18 copies (-O2,p): draws n lightning bolts (0x40-byte emitters):
   func_00102A50 builds the zigzag points between two ends (from func_00101BA0 or the emitter's moving ends); each
   projected segment becomes (life & 3) + 1 quads, widened across the shorter screen axis; the corner order rotates
   with age */

typedef struct {
    f32 x, y, z;
} Vec3_b110_01E01B20;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b110_01E01B20;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b110_01E01B20 xyz;
} Vtx_b110_01E01B20;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b110_01E01B20 v[4];
    u8 tail[0x20];
} Pkt_b110_01E01B20;

typedef struct {
    s32 k0, k1;
    s32 u, w, v, h;
} Tex_b110_01E01B20;

typedef struct {
    s32 n;
    f32 jitter;
    Vec3_b110_01E01B20 a;
    Vec3_b110_01E01B20 b;
    Vec3_b110_01E01B20 *pts;
} Bolt_b110_01E01B20;

typedef struct {
    u8 life;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 mode;
    u8 sel;
    u8 pad7;
    u8 nseg;
    u8 sel0;
    u8 sel1;
    u8 texid;
    u8 texsel;
    u8 wdiv;
    u8 padE[2];
    f32 jitter;
    f32 grow;
    u8 b, g, r, a;
    Vec3_b110_01E01B20 p0;
    Vec3_b110_01E01B20 p1;
    Vec3_b110_01E01B20 vel;
} Emit_b110_01E01B20;

typedef struct Wtmpl_b110_01E01B20 {
    Tex_b110_01E01B20 v[2];
} Wtmpl_b110_01E01B20;

#pragma optimization_level 2
#pragma opt_propagation off

static s32 func_01E02940_b609(void *arg0, s32 ot, s32 n) {
    extern Wtmpl_b110_01E01B20 D_01E068C0_b609;
    (void)ot;
    dotr_arc_bolt(arg0, n, &D_01E068C0_b609);
    return 1;
}

#pragma opt_propagation reset
#pragma optimization_level reset

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */

/* shape b044:01E03490, 221 insns, 15 copies: run a list of emitters (0x3C bytes each): a held emitter just moves;
   otherwise it takes a particle (0x40 bytes) from its pool, copies its colours/sizes/velocity into it and
   gives it a random offset (rand() % range - range / 2, in hundredths), either as is or as a +/- segment */

typedef struct Col_b044_01E03490 {
    u8 r, g, b, a;
} Col_b044_01E03490;

typedef struct Vec3_b044_01E03490 {
    f32 x, y, z;
} Vec3_b044_01E03490;

typedef struct Em_b044_01E03490 {
    u8 b0;
    u8 b1[2];
    u8 b3;
    u8 flags;
    u8 b5;
    u8 b6;
    u8 b7;
    u8 *pool;
    u8 count;
    u8 bD;
    u8 bE;
    u8 bF;
    u8 b10;
    u8 b11;
    u8 b12[2];
    s32 range;
    f32 f18;
    f32 f1C;
    Col_b044_01E03490 col;
    f32 pos[3];
    Vec3_b044_01E03490 vel;
} Em_b044_01E03490;

typedef struct Part_b044_01E03490 {
    u8 b0[4];
    u8 b4;
    u8 b5;
    u8 b6[2];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 bC;
    u8 bD;
    u8 bE[2];
    f32 f10;
    f32 f14;
    Col_b044_01E03490 col;
    f32 a[3];
    f32 b[3];
    Vec3_b044_01E03490 vel;
} Part_b044_01E03490;

#pragma optimization_level 2

static s32 func_01E03490_b609(Em_b044_01E03490 *arg0, s32 arg1, s32 n) {
    extern s32 func_00101C30(void *base, s32 size, s32 count);

    extern void func_00101BA0(void *, void *);
    extern s32 func_0019A5C8(void);
    Em_b044_01E03490 *e = arg0;
    Part_b044_01E03490 *q;
    s32 i;
    s32 k;
    f32 rx;
    f32 ry;
    f32 rz;
    Vec4f tmp;

    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        if (e->b0 & e->b3) {
            e->pos[0] += e->vel.x;
            e->pos[1] += e->vel.y;
            e->pos[2] += e->vel.z;
            continue;
        }
        k = func_00101C30(e->pool, 0x40, e->count);
        if (k < 0) {
            continue;
        }
        q = (Part_b044_01E03490 *)(e->pool + k * 0x40);
        func_00101AD0(q, e->b11, 0, 0xFF);
        q->b5 = e->b5;
        q->b4 = e->flags;
        q->b9 = e->b6;
        q->b8 = e->bD;
        q->bB = e->bE;
        q->bC = e->bF;
        q->bD = e->b10;
        q->f10 = e->f18;
        q->f14 = e->f1C;
        q->col = e->col;
        q->vel = e->vel;
        if (e->b5) {
            func_00101BA0(e, &tmp);
            e->pos[0] = tmp.x;
            e->pos[1] = tmp.y;
            e->pos[2] = tmp.z;
        }
        rx = ((func_0019A5C8() >> 4) % e->range - (e->range >> 1)) / 100.0f;
        ry = ((func_0019A5C8() >> 4) % e->range - (e->range >> 1)) / 100.0f;
        rz = ((func_0019A5C8() >> 4) % e->range - (e->range >> 1)) / 100.0f;
        if (e->flags & 2) {
            q->a[0] = rx;
            q->a[1] = ry;
            q->a[2] = rz;
        } else {
            q->a[0] = e->pos[0] + rx;
            q->a[1] = e->pos[1] + ry;
            q->a[2] = e->pos[2] + rz;
            q->b[0] = e->pos[0] - rx;
            q->b[1] = e->pos[1] - ry;
            q->b[2] = e->pos[2] - rz;
        }
        if (e->b5 == 0) {
            e->pos[0] += e->vel.x;
            e->pos[1] += e->vel.y;
            e->pos[2] += e->vel.z;
        }
    }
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
typedef struct W_tbl_func_01E03810_b609 {
    Uvs_b024_01E02120 v[4];
} W_tbl_func_01E03810_b609;

static s32 func_01E03810_b609(Rib_b024_01E02120 *arg0, s32 id, s32 n) {
    extern W_tbl_func_01E03810_b609 D_01E068F0_b609;
    (void)id;
    dotr_arc_ribbon(arg0, n, &D_01E068F0_b609);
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

#define DOTR_LOCAL_FADE func_01E045C0_b609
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

static s32 func_01E04B10_b609(Part_b010_01E04D20 *arg0, s32 id, s32 n) {
    (void)id;
    dotr_arc_pool(arg0, n);
    return 1;
}
#pragma optimization_level reset

/* shape b609:01E05530 (b609), 1234 insns, 1 copy (-O2,p): the b609 module main: code >= 0 clears the scene, takes
   both units and three joints; else counts the frame: 64 two flares and the light, 78 two flares, 128 two bolt
   emitters on the joints, 176 the afterimage, 191 the fade, the glow, eight ribbons, a flare and four bolt lines to
   the target, 192 two bolt emitters at the target, 420 ends; rays every other frame 78..399, particles to the joints
   on frames 78..149, flares and rays near the target on odd frames 192..396; steps every effect; returns 6 on frames
   192..396, 1/2 on frames 182/397 */

typedef struct {
    u8 count;
    u8 pad1;
    u8 len;
    u8 mask;
    u8 mode;
    u8 b5;
    u8 b6;
    u8 pad7[0xD];
    f32 sx, sy, sz;
    Vec4f pos;
    f32 f70;
    f32 f74;
    u8 pad78[0x18];
    f32 f90;
    u8 pad94[0xC];
} Fx_b609_01E05530;

typedef struct {
    f32 x, y, z;
} Vec3_b609_01E05530;

typedef struct {
    u8 life;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 mode;
    u8 pad6[2];
    u8 nseg;
    u8 sel0;
    u8 sel1;
    u8 texid;
    u8 texsel;
    u8 wdiv;
    u8 padE[2];
    f32 jitter;
    f32 grow;
    u8 b, g, r, a;
    Vec3_b609_01E05530 p0;
    Vec3_b609_01E05530 p1;
    Vec3_b609_01E05530 vel;
} Bolt_b609_01E05530;

typedef struct {
    s32 n;
    f32 jitter;
    Vec3_b609_01E05530 a;
    Vec3_b609_01E05530 b;
    Vec3_b609_01E05530 *pts;
} Line_b609_01E05530;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[3];
    u8 pad18[0x14];
    u8 cam[0x14];
    Fx_b609_01E05530 fx;
    s16 wv[2];
    Part_b010_01E04D20 part[0x64];
    Afx_b010_01E02000 afx;
    Ray_b532_01E00080 ray[0x3C];
    Obj_b035_01E00410 flear[0x10];
    Bolt_b609_01E05530 bolt[0x3C];
    Em_b044_01E03490 em[8];
    Rib_b024_01E02120 rib[0x14];
    Obj_b010_01E05740 fade;
    u8 pad5051[3];
    u8 tbl[0x100];
    u8 pad5154[0xC];
} Scene_b609_01E05530;

#pragma optimization_level 2

static s32 func_01E05530_b609(Scene_b609_01E05530 *g, s32 code) {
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

    extern void func_00102A50(void *);

    extern s32 func_01E02940_b609();
    s32 ot;
    Vec4f v;
    Vec4f p;
    Vec4f q[2];
    Line_b609_01E05530 line;
    Vec3_b609_01E05530 pts[17];
    s32 i;
    s32 k;
    s32 j;
    f32 s;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x5160);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, g->cam);
        g->m[0] = func_001F5560(g->unitA, 0x23, 1);
        g->m[1] = func_001F5560(g->unitA, 0x2A, 0);
        g->m[2] = func_001F5560(g->unitA, 2, 0);
        g->wv[0] = 2;
        g->wv[1] = 0x19E;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 0x40:
        for (i = 0; i < 2; i++) {
            func_00101AD0(&g->flear[i], 0x12, 0, 0xFF);
            g->flear[i].pad5[0] = 1;
            g->flear[i].pad5[1] = g->m[i];
            g->flear[i].flags = 0x80;
            g->flear[i].segs = 9;
            g->flear[i].radius = 50.0f;
            g->flear[i].grow = 10.0f;
            g->flear[i].ir = g->flear[i].ig = g->flear[i].ib = 0xC0;
            g->flear[i].r = 0x10;
            g->flear[i].g = 0x20;
            g->flear[i].b = 0x80;
            g->flear[i].alpha = 0xD0;
            g->flear[i].org.x = g->flear[i].org.y = g->flear[i].org.z = 0.0f;
            g->flear[i].width = 8.0f;
        }
        func_00101AD0(&g->fx, 0xFA, 0, 0xFF);
        g->fx.b5 = 1;
        g->fx.b6 = g->m[0];
        g->fx.mode = 1;
        g->fx.sx = 1.2f;
        g->fx.sy = 1.2f;
        g->fx.sz = 1.8f;
        g->fx.f70 = 0.0f;
        g->fx.f74 = 40.0f;
        g->fx.f90 = 2.0f;
        break;
    case 0x4E:
        for (i = 0; i < 2; i++) {
            k = func_00101C30(g->flear, 0x4C, 0x10);
            if (k < 0) {
                continue;
            }
            func_00101AD0(&g->flear[k], 0xFF, 0, 0xFF);
            g->flear[k].pad5[0] = 1;
            g->flear[k].pad5[1] = g->m[i];
            g->flear[k].flags = 5;
            g->flear[k].segs = 9;
            g->flear[k].r = 0x40;
            g->flear[k].g = 0x20;
            g->flear[k].b = 0x80;
            g->flear[k].ir = g->flear[k].ig = g->flear[k].ib = g->flear[k].alpha = 0xC0;
            g->flear[k].radius = 150.0f;
            g->flear[k].grow = 0.0f;
        }
        break;
    case 0x80:
        for (j = 0; j < 2; j++) {
            k = func_00101C30(g->em, 0x3C, 8);
            func_00101AD0(&g->em[k], 0x40, 4, 0);
            g->em[k].b5 = 1;
            g->em[k].b6 = g->m[j];
            g->em[k].flags = 2;
            g->em[k].pool = (u8 *)g->bolt;
            g->em[k].count = 0x28;
            g->em[k].bD = 8;
            g->em[k].bE = 1;
            g->em[k].bF = 0;
            g->em[k].b10 = 5;
            g->em[k].b11 = 0xC;
            g->em[k].range = 1100;
            g->em[k].f18 = 1.0f;
            g->em[k].f1C = 0.4f;
            g->em[k].col.r = 0x80;
            g->em[k].col.g = 0x80;
            g->em[k].col.b = 0x80;
            g->em[k].col.a = 0x20;
            g->em[k].vel.x = g->em[k].vel.y = g->em[k].vel.z = 0.0f;
        }
        break;
    case 0xB0:
        func_00101AD0(&g->afx, 0x1C, 0, 0xFF);
        g->afx.flags = 0;
        g->afx.blend = 2;
        g->afx.mask = 0xFF;
        g->afx.scale = 8;
        g->afx.len = 0x18;
        g->afx.obj = g->unitA;
        g->afx.b = 0x80;
        g->afx.g = 0x80;
        g->afx.r = 0x80;
        g->afx.a = 0;
        g->afx.b2 = 0x90;
        g->afx.g2 = 0x90;
        g->afx.r2 = 0x90;
        g->afx.a2 = 0x40;
        g->afx.pad5[0] = 1;
        g->afx.pad5[1] = g->m[2];
        break;
    case 0xBF:
        func_00101AD0(&g->fade, 0x10, 0, 0xFF);
        g->fade.flags = 1;
        func_00101AD0(&g->fx, 0xD0, 0, 0xFF);
        g->fx.b5 = 0;
        g->fx.mode = 8;
        g->fx.sx = 1.0f;
        g->fx.sy = 1.4f;
        g->fx.sz = 2.0f;
        g->fx.f70 = 0.0f;
        g->fx.f74 = 160.0f;
        g->fx.pos = v;
        g->fx.f90 = 8.0f;
        g->fx.pos.z = 0.0f;
        for (k = 0; k < 8; k++) {
            func_00101AD0(&g->rib[k], 0x20, (u8)k, 0xFF);
            g->rib[k].age -= 4;
            g->rib[k].flags = 5;
            g->rib[k].b5[0] = 0;
            g->rib[k].count = 0x1E;
            g->rib[k].k = k;
            g->rib[k].idx = 0;
            g->rib[k].b5c = 2;
            g->rib[k].frame = func_0019A5C8() >> 4 & 3;
            g->rib[k].width = 50.0f;
            g->rib[k].grow = -0.6f;
            g->rib[k].pts = g->tbl;
            g->rib[k].scale = 1.0f;
            g->rib[k].b = g->rib[k].g = g->rib[k].r = g->rib[k].a = 0x80;
            func_001F5620(g->unitA, g->m[2], g->rib[k].pos);
        }
        func_001F5620(g->unitA, g->m[2], &q[0]);
        func_001F5620(g->unitA, g->m[1], &q[1]);
        k = func_00101C30(g->flear, 0x4C, 0x10);
        if (k >= 0) {
            func_00101AD0(&g->flear[k], 0x18, 0, 0xFF);
            g->flear[k].pad5[0] = 0;
            g->flear[k].flags = 0x80;
            g->flear[k].segs = 9;
            g->flear[k].r = 0x40;
            g->flear[k].g = 0x20;
            g->flear[k].b = 0x80;
            g->flear[k].ir = g->flear[k].ig = g->flear[k].ib = g->flear[k].alpha = 0xC0;
            g->flear[k].radius = 100.0f;
            g->flear[k].grow = 150.0f;
            g->flear[k].width = 60.0f;
            g->flear[k].pos = *(V4_b035_01E00410 *)&q[0];
        }
        for (j = 0; j < 4; j++) {
            line.n = 6;
            line.jitter = 0.3f;
            line.pts = pts;
            line.a.x = q[j & 1].x;
            line.a.y = q[j & 1].y;
            line.a.z = q[j & 1].z;
            line.b.x = v.x;
            line.b.y = v.y;
            line.b.z = v.z;
            func_00102A50(&line);
            for (i = 0; i < 6; i++) {
                k = func_00101C30(g->bolt, 0x40, 0x3C);
                if (k < 0) {
                    break;
                }
                func_00101AD0(&g->bolt[k], 0xD0, (u8)(j & 1), 0xFF);
                g->bolt[k].mode = 0;
                g->bolt[k].flags = 0;
                g->bolt[k].p0 = pts[i];
                g->bolt[k].p1 = pts[i + 1];
                g->bolt[k].nseg = 9;
                g->bolt[k].jitter = 0.7f;
                g->bolt[k].grow = 0.2f;
                g->bolt[k].texid = 1;
                g->bolt[k].wdiv = 3;
                g->bolt[k].texsel = 0;
                g->bolt[k].b = 0x80;
                g->bolt[k].g = 0x80;
                g->bolt[k].r = 0x80;
                g->bolt[k].a = 0x20;
            }
        }
        break;
    case 0xC0:
        for (j = 0; j < 2; j++) {
            k = func_00101C30(g->em, 0x3C, 8);
            func_00101AD0(&g->em[k], 0xD0, 0, 3);
            g->em[k].b5 = 0;
            g->em[k].flags = 0;
            g->em[k].pool = (u8 *)g->bolt;
            g->em[k].count = 0x28;
            g->em[k].bD = 0xC;
            g->em[k].bE = 1;
            g->em[k].bF = 0;
            g->em[k].b10 = 5;
            g->em[k].b11 = 0xC;
            g->em[k].range = 4000;
            g->em[k].f18 = 1.0f;
            g->em[k].f1C = 0.4f;
            g->em[k].col.r = 0x80;
            g->em[k].col.g = 0x80;
            g->em[k].col.b = 0x80;
            g->em[k].col.a = 0x20;
            g->em[k].pos[0] = v.x;
            g->em[k].pos[1] = v.y;
            g->em[k].pos[2] = v.z;
            g->em[k].vel.x = g->em[k].vel.y = g->em[k].vel.z = 0.0f;
        }
        break;
    case 0x1A4:
        return 8;
    }
    if (g->t >= 0x4E && g->t < 0x190 && !(g->t & 1)) {
        for (j = 0; j < 2; j++) {
            k = func_00101C30(g->ray, 0x68, 0x3C);
            if (k < 0) {
                continue;
            }
            func_00101AD0(&g->ray[k], 0x10, 0, 0xFF);
            g->ray[k].flags = 5;
            if (g->t < 0xBB) {
                g->ray[k].size = 0.5f;
                g->ray[k].width = 10.0f;
                g->ray[k].segments = 8;
            } else {
                g->ray[k].size = 2.0f;
                g->ray[k].width = 30.0f;
                g->ray[k].segments = 0x12;
            }
            g->ray[k].pad05[0] = 1;
            g->ray[k].pad05[1] = g->m[j];
            g->ray[k].texkind = 0;
            g->ray[k].texpage = 2;
            g->ray[k].texmode = 3;
            g->ray[k].index = func_0019A5C8() >> 4;
            g->ray[k].table = g->tbl;
            g->ray[k].radius = 1.0f;
            g->ray[k].r0 = g->ray[k].g0 = g->ray[k].b0 = g->ray[k].r1 = g->ray[k].g1 = g->ray[k].b1 = 0x80;
            g->ray[k].a0 = 0x10;
            g->ray[k].a1 = 0x40;
            g->ray[k].spin[0] = func_0019A5C8() >> 4 & 0x7F;
            g->ray[k].spin[1] = func_0019A5C8() >> 4 & 0x7F;
            g->ray[k].spin[2] = func_0019A5C8() >> 4 & 0x7F;
        }
    }
    if (g->t >= 0x4E && g->t < 0x96) {
        for (i = 0; i < 8; i++) {
            k = func_00101C30(g->part, 0x44, 0x64);
            if (k < 0) {
                continue;
            }
            func_001F5620(g->unitA, g->m[i & 1], &q[0]);
            s = 16.0f + (f32)((func_0019A5C8() >> 4) % 6 * 200 - 600) / 100.0f;
            func_00101AD0(&g->part[k], (u8)(s32)s, 0, 0xFF);
            g->part[k].flags = 0x40;
            g->part[k].tex = 0;
            g->part[k].bB = 2;
            g->part[k].frame = 4;
            g->part[k].anim = 0;
            g->part[k].b = g->part[k].g = g->part[k].r = g->part[k].a = 0x80;
            g->part[k].size = 15.0f;
            g->part[k].grow = -0.5f;
            g->part[k].grav = g->part[k].floor = 0.0f;
            q[1].x = (f32)((func_0019A5C8() >> 4) % 8 * 200 - 800) / 100.0f;
            q[1].y = (f32)((func_0019A5C8() >> 4) % 8 * 200 - 800) / 100.0f;
            q[1].z = (f32)((func_0019A5C8() >> 4) % 8 * 200 - 800) / 100.0f;
            g->part[k].pos[0] = q[0].x + q[1].x;
            g->part[k].pos[1] = q[0].y + q[1].y;
            g->part[k].pos[2] = q[0].z + q[1].z;
            g->part[k].vel[0] = -(q[1].x / s);
            g->part[k].vel[1] = -(q[1].y / s);
            g->part[k].vel[2] = -(q[1].z / s);
            g->part[k].acc[0] = g->part[k].acc[1] = g->part[k].acc[2] = 0.0f;
        }
    }
    if (g->t >= 0xC0 && g->t < 0x18D && (g->t & 1)) {
        for (i = 0; i < 2; i++) {
            p.x = v.x + (f32)((func_0019A5C8() >> 4) % 2000 - 1000) / 100.0f;
            p.y = v.y + (f32)((func_0019A5C8() >> 4) % 2000 - 1000) / 100.0f;
            p.z = v.z + (f32)((func_0019A5C8() >> 4) % 1000 - 500) / 100.0f;
            p.w = 1.0f;
            k = func_00101C30(g->flear, 0x4C, 0x10);
            if (k >= 0) {
                func_00101AD0(&g->flear[k], 0xC, 0, 0xFF);
                g->flear[k].pad5[0] = 0;
                g->flear[k].flags = 1;
                g->flear[k].segs = 9;
                g->flear[k].ir = g->flear[k].ig = g->flear[k].ib = g->flear[k].alpha = 0xC0;
                g->flear[k].r = 0x60;
                g->flear[k].g = 0x10;
                g->flear[k].b = 0x40;
                g->flear[k].grow = 0.0f;
                g->flear[k].radius = 300.0f;
                g->flear[k].grow = 0.0f;
                g->flear[k].pos = *(V4_b035_01E00410 *)&p;
            }
            k = func_00101C30(g->ray, 0x68, 0x3C);
            if (k >= 0) {
                g->ray[k].flags = 5;
                func_00101AD0(&g->ray[k], 8, 0, 0xFF);
                g->ray[k].size = 5.0f;
                g->ray[k].width = 40.0f;
                g->ray[k].a1 = 0xC0;
                g->ray[k].a0 = 0;
                g->ray[k].pad05[0] = 0;
                g->ray[k].texkind = 0;
                g->ray[k].texpage = 2;
                g->ray[k].texmode = 3;
                g->ray[k].segments = 0x28;
                g->ray[k].index = func_0019A5C8() >> 4;
                g->ray[k].table = g->tbl;
                g->ray[k].radius = 1.0f;
                g->ray[k].b1 = g->ray[k].r0 = g->ray[k].g0 = g->ray[k].b0 = g->ray[k].r1 = g->ray[k].g1 = g->ray[k].b1 = 0x80;
                g->ray[k].pos = *(Vec_b532_01E00080 *)&p;
            }
        }
    }
    func_01E00080_b609((Obj_b010_01E00080 *)&g->fx);
    dotr_blackout_frame16(g->wv, g->t);
    func_01E045C0_b609(&g->fade, ot);
    func_01E00410_b609(&g->afx, ot, 1);
    func_01E01230_b609(g->flear, ot, 0x10);
    func_01E01DB0_b609(g->ray, ot, 0x3C);
    func_01E03490_b609(g->em, ot, 8);
    func_01E02940_b609(g->bolt, ot, 0x28);
    func_01E03810_b609(g->rib, ot, 0x14);
    func_01E04B10_b609(g->part, ot, 0x64);
    if (g->t >= 0xC0 && g->t < 0x18D) {
        return 6;
    }
    switch (g->t) {
    case 0xB6:
        return 1;
    case 0x18D:
        return 2;
    }
    return 0;
}
#pragma optimization_level reset
