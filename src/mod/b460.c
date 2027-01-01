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

static void func_01E00080_b460(Obj_b010_01E00080 *o) {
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

static s32 func_01E00410_b460(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E05280_b460;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E05280_b460);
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

extern Tex_b532_01E00080 D_01E052A0_b460;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E00F90_b460(Ray_b532_01E00080 *obj, s32 target, s32 count) {
    (void)target;
    dotr_arc_needle(obj, count, &D_01E052A0_b460);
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

static s32 func_01E01B20_b460(void *arg0, s32 ot, s32 n) {
    extern Wtmpl_b110_01E01B20 D_01E052C0_b460;
    (void)ot;
    dotr_arc_bolt(arg0, n, &D_01E052C0_b460);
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

static s32 func_01E02670_b460(Em_b044_01E03490 *arg0, s32 arg1, s32 n) {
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

/* shape b033:01E03590, 674 insns: update and draw a pool of jittering particles (0x3C bytes each): move, every
   (mask+1) ticks re-follow the owner and pick a new random offset, frame from the tick (fade-in frames while
   young), project, then one textured sprite whose corners (rounded) follow the flip bits */

typedef struct Part_b033_01E03590 {
    u8 age;
    u8 b1;
    u8 life;
    u8 mask;
    u8 flags;
    u8 follow;
    u8 b6[2];
    u8 tex;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 r, g, b, a;
    f32 size;
    s32 range;
    f32 pos[3];
    f32 vel[3];
    f32 off[3];
} Part_b033_01E03590;

typedef struct Xyz_b033_01E03590 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
    u64 reg;
} Xyz_b033_01E03590;

typedef struct Pk_b033_01E03590 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b033_01E03590 v[4];
    u64 pad60[3];
} Pk_b033_01E03590;

typedef struct Buf_b033_01E03590 {
    u64 tag;
    Pk_b033_01E03590 pk;
} Buf_b033_01E03590;

typedef struct Uvs_b033_01E03590 {
    u8 b0[5];
    u8 b5;
    u8 pad6[0x12];
} Uvs_b033_01E03590;

typedef struct Scr_b033_01E03590 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Scr_b033_01E03590;

static inline void b033_01E03590_tag(Pk_b033_01E03590 *p, s32 size, s32 flags, u64 regs) {
    p->flags = flags;
    p->size = size;
    p->regs = regs;
    p->pad4 = 0;
}

#pragma optimization_level 2

static s32 func_01E029F0_b460(Part_b033_01E03590 *arg0, s32 id, s32 n) {
    (void)id;
    dotr_arc_spark(arg0, n);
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
typedef struct W_tbl_func_01E03480_b460 {
    Uvs_b024_01E02120 v[4];
} W_tbl_func_01E03480_b460;

static s32 func_01E03480_b460(Rib_b024_01E02120 *arg0, s32 id, s32 n) {
    extern W_tbl_func_01E03480_b460 D_01E052F0_b460;
    (void)id;
    dotr_arc_ribbon(arg0, n, &D_01E052F0_b460);
    return 1;
}
#pragma optimization_level reset

/* shape b460:01E04230 (b460), 1031 insns, 1 copy (-O2,p): the b460 module main (b110:01E04230's form): code >= 0
   clears the scene, takes both units and six joints; else counts the frame: 2 the core, two flares and four joint
   bolts, 108 the bolts settle, 126 two flares, 128 the core, eight ribbons and four bolt lines to the target, 129
   bigger flares, 172 a big flare and two bolt emitters, 388 ends; two rays every other frame 2..219, flares and rays
   near the target on frames 172..368; steps every effect; returns 6 on frames 172..368, 1/2 on frames 162/369 */

typedef struct {
    u8 count;
    u8 pad1;
    u8 len;
    u8 mask;
    u8 mode;
    u8 b5;
    u8 pad6[0xE];
    f32 sx, sy, sz;
    Vec4f pos;
    f32 f70;
    f32 f74;
    u8 pad78[0x18];
    f32 f90;
    u8 pad94[0xC];
} Fx_b460_01E04230;

typedef struct {
    f32 x, y, z;
} Vec3_b460_01E04230;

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
    Vec3_b460_01E04230 p0;
    Vec3_b460_01E04230 p1;
    Vec3_b460_01E04230 vel;
} Bolt_b460_01E04230;

typedef struct {
    s32 n;
    f32 jitter;
    Vec3_b460_01E04230 a;
    Vec3_b460_01E04230 b;
    Vec3_b460_01E04230 *pts;
} Line_b460_01E04230;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[6];
    u8 pad24[8];
    u8 cam[0x14];
    Fx_b460_01E04230 fx;
    s16 wv[2];
    Ray_b532_01E00080 ray[0x3C];
    Obj_b035_01E00410 flear[0x10];
    Bolt_b460_01E04230 bolt[0x3C];
    Em_b044_01E03490 em[8];
    Part_b033_01E03590 part[0x3C];
    Rib_b024_01E02120 rib[0x14];
    u8 tbl[0x100];
    u8 pad4494[0xC];
} Scene_b460_01E04230;

#pragma optimization_level 2

static s32 func_01E04230_b460(Scene_b460_01E04230 *g, s32 code) {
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
    extern s32 func_01E01B20_b460();
    s32 ot;
    Vec4f v;
    Vec4f p;
    Vec4f q[2];
    Line_b460_01E04230 line;
    Vec3_b460_01E04230 pts[17];
    s32 i;
    s32 k;
    s32 j;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x44A0);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, g->cam);
        g->m[0] = func_001F5560(g->unitA, 0x22, 1);
        g->m[1] = func_001F5560(g->unitA, 0x38, 0);
        g->m[2] = func_001F5560(g->unitA, 0x1E, 0);
        g->m[3] = func_001F5560(g->unitA, 0x1C, 0);
        g->m[4] = func_001F5560(g->unitA, 0x35, 0);
        g->m[5] = func_001F5560(g->unitA, 0x32, 0);
        g->wv[0] = 2;
        g->wv[1] = 0x17E;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 0x2:
        func_00101AD0(&g->fx, 0xFF, 0, 0xFF);
        g->fx.b5 = 0;
        g->fx.mode = 8;
        g->fx.sx = 2.0f;
        g->fx.sy = 1.6f;
        g->fx.sz = 1.0f;
        g->fx.f70 = 0.0f;
        g->fx.f74 = 160.0f;
        g->fx.pos = v;
        g->fx.f90 = 4.0f;
        g->fx.pos.z = 0.0f;
        for (i = 0; i < 2; i++) {
            func_00101AD0(&g->flear[i], 0xFF, 0, 0xFF);
            g->flear[i].pad5[0] = 1;
            if (i) {
                g->flear[i].pad5[1] = g->m[3];
            } else {
                g->flear[i].pad5[1] = g->m[5];
            }
            g->flear[i].flags = 5;
            g->flear[i].segs = 9;
            g->flear[i].r = 0x40;
            g->flear[i].g = 0x20;
            g->flear[i].b = 0x80;
            g->flear[i].ir = g->flear[i].ig = g->flear[i].ib = g->flear[i].alpha = 0xC0;
            g->flear[i].radius = 150.0f;
            g->flear[i].grow = 0.0f;
        }
        for (j = 0; j < 2; j++) {
            for (i = 0; i < 2; i++) {
                k = i + j * 2;
                func_00101AD0(&g->bolt[k], 0xFF, (u8)j, 0xFF);
                g->bolt[k].mode = 1;
                g->bolt[k].flags = 1;
                if (j) {
                    if (i) {
                        g->bolt[k].sel0 = g->m[0];
                        g->bolt[k].sel1 = g->m[2];
                    } else {
                        g->bolt[k].sel0 = g->m[2];
                        g->bolt[k].sel1 = g->m[3];
                    }
                } else {
                    if (i) {
                        g->bolt[k].sel0 = g->m[1];
                        g->bolt[k].sel1 = g->m[4];
                    } else {
                        g->bolt[k].sel0 = g->m[4];
                        g->bolt[k].sel1 = g->m[5];
                    }
                }
                g->bolt[k].nseg = 6;
                g->bolt[k].jitter = 1.5f;
                g->bolt[k].grow = 0.4f;
                g->bolt[k].texid = 1;
                g->bolt[k].wdiv = 4;
                g->bolt[k].texsel = 0;
                g->bolt[k].b = 0x80;
                g->bolt[k].g = 0x80;
                g->bolt[k].r = 0x80;
                g->bolt[k].a = 0x30;
            }
        }
        break;
    case 0x6C:
        for (i = 0; i < 4; i++) {
            g->bolt[i].nseg = 8;
            g->bolt[i].jitter = 1.0f;
            g->bolt[i].grow = 0.3f;
        }
        break;
    case 0x7E:
        for (i = 0; i < 2; i++) {
            k = func_00101C30(g->flear, 0x4C, 0x10);
            if (k >= 0) {
                func_00101AD0(&g->flear[k], 0x14, 0, 0xFF);
                g->flear[k].pad5[0] = 1;
                g->flear[k].pad5[1] = g->m[i * 2 + 3];
                g->flear[k].flags = 0x80;
                g->flear[k].segs = 9;
                g->flear[k].r = 0x40;
                g->flear[k].g = 0x20;
                g->flear[k].b = 0x80;
                g->flear[k].ir = g->flear[k].ig = g->flear[k].ib = g->flear[k].alpha = 0xC0;
                g->flear[k].radius = 50.0f;
                g->flear[k].grow = 60.0f;
                g->flear[k].width = 30.0f;
            }
        }
        break;
    case 0x80:
        func_00101AD0(&g->fx, 0xFF, 0, 0xFF);
        g->fx.b5 = 0;
        g->fx.mode = 8;
        g->fx.sx = 2.0f;
        g->fx.sy = 1.6f;
        g->fx.sz = 1.0f;
        g->fx.f70 = 0.0f;
        g->fx.f74 = 160.0f;
        g->fx.pos = v;
        g->fx.f90 = 8.0f;
        g->fx.pos.z = 0.0f;
        for (k = 0; k < 8; k++) {
            func_00101AD0(&g->rib[k], 0x1C, (u8)k, 0xFF);
            g->rib[k].age -= 4;
            g->rib[k].flags = 5;
            g->rib[k].b5[0] = 0;
            g->rib[k].count = 0x19;
            g->rib[k].k = k;
            g->rib[k].idx = 0;
            g->rib[k].b5c = 2;
            g->rib[k].frame = func_0019A5C8() >> 4 & 3;
            g->rib[k].width = 35.0f;
            g->rib[k].grow = -0.6f;
            g->rib[k].pts = g->tbl;
            g->rib[k].scale = 1.0f;
            g->rib[k].b = g->rib[k].g = g->rib[k].r = g->rib[k].a = 0x80;
            if (k < 4) {
                func_001F5620(g->unitA, g->m[3], g->rib[k].pos);
            } else {
                func_001F5620(g->unitA, g->m[5], g->rib[k].pos);
            }
        }
        func_001F5620(g->unitA, g->m[0], &q[0]);
        func_001F5620(g->unitA, g->m[1], &q[1]);
        for (j = 0; j < 4; j++) {
            line.n = 6;
            line.jitter = 0.5f;
            line.pts = pts;
            line.a.x = q[j >> 1].x;
            line.a.y = q[j >> 1].y;
            line.a.z = q[j >> 1].z;
            line.b.x = v.x;
            line.b.y = v.y;
            line.b.z = v.z;
            func_00102A50(&line);
            for (i = 0; i < 6; i++) {
                k = func_00101C30(g->bolt, 0x40, 0x3C);
                if (k < 0) {
                    break;
                }
                func_00101AD0(&g->bolt[k], 0x8C, (u8)(j + i * 9), 0xFF);
                g->bolt[k].mode = 0;
                g->bolt[k].flags = 1;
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
    case 0x81:
        g->flear[0].radius = g->flear[1].radius = 400.0f;
        break;
    case 0xAC:
        func_00101AD0(&g->flear[2], 0x84, 0, 0xFF);
        g->flear[2].pad5[0] = 0;
        g->flear[2].flags = 0x83;
        g->flear[2].segs = 9;
        g->flear[2].r = 0x40;
        g->flear[2].g = 0x20;
        g->flear[2].b = 0x80;
        g->flear[2].ir = g->flear[2].ig = g->flear[2].ib = g->flear[2].alpha = 0x80;
        g->flear[2].radius = 1000.0f;
        g->flear[2].grow = 0.0f;
        g->flear[2].pos = *(V4_b035_01E00410 *)&v;
        for (j = 0; j < 2; j++) {
            func_00101AD0(&g->em[j], 0xC8, 0, 3);
            g->em[j].b5 = 0;
            g->em[j].flags = 0;
            g->em[j].pool = (u8 *)g->bolt;
            g->em[j].count = 0x28;
            g->em[j].bD = 0xC;
            g->em[j].bE = 1;
            g->em[j].bF = 0;
            g->em[j].b10 = 5;
            g->em[j].b11 = 0xC;
            g->em[j].range = 6000;
            g->em[j].f18 = 1.0f;
            g->em[j].f1C = 0.4f;
            g->em[j].col.r = 0x80;
            g->em[j].col.g = 0x80;
            g->em[j].col.b = 0x80;
            g->em[j].col.a = 0x20;
            g->em[j].pos[0] = v.x;
            g->em[j].pos[1] = v.y;
            g->em[j].pos[2] = v.z;
            g->em[j].vel.x = g->em[j].vel.y = g->em[j].vel.z = 0.0f;
        }
        break;
    case 0x184:
        return 8;
    }
    if (g->t >= 0x2 && g->t < 0xDC && !(g->t & 1)) {
        for (i = 0; i < 2; i++) {
            k = func_00101C30(g->ray, 0x68, 0x3C);
            if (k < 0) {
                continue;
            }
            func_00101AD0(&g->ray[k], 0x10, 0, 0xFF);
            g->ray[k].flags = 5;
            if (g->t < 0x80) {
                g->ray[k].size = 0.6f;
                g->ray[k].width = 15.0f;
                g->ray[k].segments = 0x8;
            } else {
                g->ray[k].size = 2.0f;
                g->ray[k].width = 30.0f;
                g->ray[k].segments = 0x12;
            }
            g->ray[k].pad05[0] = 1;
            if (i) {
                g->ray[k].pad05[1] = g->m[3];
            } else {
                g->ray[k].pad05[1] = g->m[5];
            }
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
    if (g->t >= 0xAC && g->t < 0x171) {
        for (i = 0; i < 2; i++) {
            p.x = v.x + (f32)((func_0019A5C8() >> 4) % 2800 - 1400) / 100.0f;
            p.y = v.y + (f32)((func_0019A5C8() >> 4) % 2800 - 1400) / 100.0f;
            p.z = v.z;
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
    func_01E00080_b460((Obj_b010_01E00080 *)&g->fx);
    dotr_blackout_frame16(g->wv, g->t);
    func_01E00410_b460(g->flear, ot, 0x10);
    func_01E00F90_b460(g->ray, ot, 0x3C);
    func_01E02670_b460(g->em, ot, 8);
    func_01E01B20_b460(g->bolt, ot, 0x28);
    func_01E029F0_b460(g->part, ot, 0x3C);
    func_01E03480_b460(g->rib, ot, 0x14);
    if (g->t >= 0xAC && g->t < 0x171) {
        return 6;
    }
    switch (g->t) {
    case 0xA2:
        return 1;
    case 0x171:
        return 2;
    }
    return 0;
}
#pragma optimization_level reset
