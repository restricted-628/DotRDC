#include "common.h"
#include "dreamcast/battle_arc.h"

/* Native entries for the private EE jumps and handler addresses in this overlay. */
static void func_01E00080_b410(void *raw_o);
#define b410_01E00080 func_01E00080_b410
static s32 func_01E00410_b410(void *raw_obj, s32 tex, s32 n);
#define b410_01E00410 func_01E00410_b410
static s32 func_01E00F90_b410(void *raw_obj, s32 target, s32 count);
#define b410_01E00F90 func_01E00F90_b410
static s32 func_01E01B20_b410(void *arg0, s32 ot, s32 n);
#define b410_01E01B20 func_01E01B20_b410
static s32 func_01E02670_b410(void *raw_arg0, s32 arg1, s32 n);
#define b410_01E02670 func_01E02670_b410
static s32 func_01E029F0_b410(void *raw_arg0, s32 id, s32 n);
#define b410_01E029F0 func_01E029F0_b410
static s32 func_01E03480_b410(void *raw_arg0, s32 id, s32 n);
#define b410_01E03480 func_01E03480_b410
static s32 func_01E04780_b410(void *p, s32 target, s32 count);
#define b410_01E04780 func_01E04780_b410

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

static void func_01E00080_b410(void *raw_o) {
    Obj_b010_01E00080 *o = raw_o;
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

static s32 func_01E00410_b410(void *raw_obj, s32 tex, s32 n) {
    Obj_b035_01E00410 *obj = raw_obj;
    extern Tex_b035_01E00410 D_01E06380_b410;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E06380_b410);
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

extern Tex_b532_01E00080 D_01E063A0_b410;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E00F90_b410(void *raw_obj, s32 target, s32 count) {
    Ray_b532_01E00080 *obj = raw_obj;
    (void)target;
    dotr_arc_needle(obj, count, &D_01E063A0_b410);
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

static s32 func_01E01B20_b410(void *arg0, s32 ot, s32 n) {

    extern Wtmpl_b110_01E01B20 D_01E063C0_b410;
    (void)ot;
    dotr_arc_bolt(arg0, n, &D_01E063C0_b410);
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

static s32 func_01E02670_b410(void *raw_arg0, s32 arg1, s32 n) {
    Em_b044_01E03490 *arg0 = raw_arg0;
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

static s32 func_01E029F0_b410(void *raw_arg0, s32 id, s32 n) {
    Part_b033_01E03590 *arg0 = raw_arg0;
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
typedef struct W_tbl_func_01E03480_b410 {
    Uvs_b024_01E02120 v[4];
} W_tbl_func_01E03480_b410;

static s32 func_01E03480_b410(void *raw_arg0, s32 id, s32 n) {
    Rib_b024_01E02120 *arg0 = raw_arg0;
    extern W_tbl_func_01E03480_b410 D_01E063F0_b410;
    (void)id;
    dotr_arc_ribbon(arg0, n, &D_01E063F0_b410);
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

#define DOTR_LOCAL_FADE func_01E04230_b410
static s32 DOTR_LOCAL_FADE(void *work, s32 ot) {
    (void)ot;
    return dotr_arc_fade(work);
}
#undef DOTR_LOCAL_FADE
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

static s32 func_01E04780_b410(void *p, s32 target, s32 count) {

    extern Tex_b213_01E00F90 D_01E06450_b410;
    (void)target;
    dotr_arc_core(p, count, &D_01E06450_b410);
    return 1;
}

#pragma optimization_level reset

/* shape b410:01E05190 (b410), 1126 insns, 1 copy (-O2,p): b497:01E05190's -O2 manager form: code -3/-2 ends, code >=
   0 sets up six mounts; flear/bolt, core, fade/ribbon/lightning and emitter cases, then rays and flears per frame and
   the nine draw calls */

typedef struct {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 mode;
    u8 on;
    u8 pad6[0xE];
    f32 sx, sy, sz;
    Vec4f pos;
    f32 f30;
    f32 f34;
    u8 pad38[0x18];
    f32 f50;
    u8 pad54[0xC];
} Fx_b410_01E05190;

typedef struct {
    u8 life;
    u8 pad01;
    u8 total;
    u8 pad03;
    u8 flags;
    u8 on;
    u8 m;
    u8 pad07;
    u8 segments;
    u8 index;
    u8 texkind;
    u8 texpage;
    u8 texmode;
    u8 pad0D[3];
    u8 *table;
    f32 size;
    f32 radius;
    f32 width;
    u8 b0, g0, r0, a0;
    u8 b1, g1, r1, a1;
    Vec4f pos;
    Vec4f vel;
    s32 rot[4];
    s32 spin[4];
} Ray_b410_01E05190;

typedef struct {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 on;
    u8 m;
    u8 segs;
    u8 b, g, r;
    u8 padB;
    u8 ib, ig, ir;
    u8 alpha;
    f32 radius;
    f32 grow;
    f32 width;
    Vec4f pos;
    Vec4f vel;
    f32 ox, oy, oz, ow;
} Flear_b410_01E05190;

typedef struct {
    f32 x, y, z;
} Vec3_b410_01E05190;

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
    Vec3_b410_01E05190 p0;
    Vec3_b410_01E05190 p1;
    Vec3_b410_01E05190 vel;
} Bolt_b410_01E05190;

typedef struct {
    u8 b0;
    u8 b1[2];
    u8 b3;
    u8 flags;
    u8 on;
    u8 m;
    u8 b7;
    void *pool;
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
    u8 r, g, b, a;
    f32 pos[3];
    Vec3_b410_01E05190 vel;
} Em_b410_01E05190;

typedef struct {
    u8 pad[0x3C];
} Part_b410_01E05190;

typedef struct {
    u8 age;
    u8 b1;
    u8 life;
    u8 b3;
    u8 flags;
    u8 on;
    u8 pad6[2];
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
} Rib_b410_01E05190;

typedef struct {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 on;
    u8 pad5[3];
} Fade_b410_01E05190;

typedef struct {
    u8 life;
    u8 pad01;
    u8 total;
    u8 pad03;
    u8 flags;
    u8 on;
    u8 m;
    u8 pad07;
    u8 b, g, r;
    u8 pad0B;
    u8 b2, g2, r2, a;
    f32 len;
    f32 width;
    f32 angle;
    f32 spin;
    Vec4f pos;
    Vec4f vel;
    Vec4f point;
} Core_b410_01E05190;

typedef struct {
    s32 n;
    f32 jitter;
    Vec3_b410_01E05190 a;
    Vec3_b410_01E05190 b;
    Vec3_b410_01E05190 *pts;
} Line_b410_01E05190;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[6];
    u8 pad24[8];
    u8 cam[0x14];
    Fx_b410_01E05190 fx;
    s16 wv[2];
    Ray_b410_01E05190 ray[0x3C];
    Flear_b410_01E05190 flear[0x10];
    Bolt_b410_01E05190 bolt[0x3C];
    Em_b410_01E05190 em[8];
    Part_b410_01E05190 part[0x3C];
    Rib_b410_01E05190 rib[0x14];
    Fade_b410_01E05190 fade;
    Core_b410_01E05190 core[4];
    u8 tbl[0x100];
    u8 pad45DC[4];
} Scene_b410_01E05190;

#pragma optimization_level 2

static s32 func_01E05190_b410(Scene_b410_01E05190 *g, s32 code) {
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


    s32 ot;
    Vec4f v;
    Vec4f p;
    Vec4f q[2];
    Line_b410_01E05190 line;
    Vec3_b410_01E05190 pts[17];
    s32 i;
    s32 k;
    s32 j;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x45E0);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, g->cam);
        g->m[0] = func_001F5560(g->unitA, 0xB, 1);
        g->m[1] = func_001F5560(g->unitA, 0x16, 0);
        g->m[2] = func_001F5560(g->unitA, 4, 0);
        g->m[3] = func_001F5560(g->unitA, 0xE, 0);
        g->m[4] = func_001F5560(g->unitA, 0x14, 0);
        g->m[5] = func_001F5560(g->unitA, 5, 0);
        g->wv[0] = 2;
        g->wv[1] = 0xF4;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 2:
        for (i = 0; i < 2; i++) {
            func_00101AD0(&g->flear[i], 0xA0, 0, 0xFF);
            g->flear[i].on = 1;
            g->flear[i].m = g->m[i];
            g->flear[i].flags = 0x85;
            g->flear[i].segs = 9;
            g->flear[i].r = 0x40;
            g->flear[i].g = 0x20;
            g->flear[i].b = 0x80;
            g->flear[i].ir = g->flear[i].ig = g->flear[i].ib = g->flear[i].alpha = 0xC0;
            g->flear[i].radius = 150.0f;
            g->flear[i].grow = 0.0f;
        }
        for (i = 0; i < 5; i++) {
            k = func_00101C30(g->bolt, 0x40, 0x3C);
            if (k < 0) {
                break;
            }
            func_00101AD0(&g->bolt[k], 0x56, 0, 0xFF);
            g->bolt[k].mode = 1;
            g->bolt[k].flags = 1;
            switch (i) {
            case 0:
                g->bolt[k].sel0 = g->m[0];
                g->bolt[k].sel1 = g->m[1];
                break;
            case 1:
                g->bolt[k].sel0 = g->m[0];
                g->bolt[k].sel1 = g->m[3];
                break;
            case 2:
                g->bolt[k].sel0 = g->m[1];
                g->bolt[k].sel1 = g->m[4];
                break;
            case 3:
                g->bolt[k].sel0 = g->m[0];
                g->bolt[k].sel1 = g->m[5];
                break;
            case 4:
                g->bolt[k].sel0 = g->m[1];
                g->bolt[k].sel1 = g->m[5];
                break;
            }
            g->bolt[k].nseg = 5;
            g->bolt[k].jitter = 1.0f;
            g->bolt[k].grow = 0.3f;
            g->bolt[k].texid = 1;
            g->bolt[k].wdiv = 4;
            g->bolt[k].texsel = 0;
            g->bolt[k].b = 0x80;
            g->bolt[k].g = 0x80;
            g->bolt[k].r = 0x80;
            g->bolt[k].a = 0x30;
        }
        func_00101AD0(&g->fx, 0x8C, 0, 0xFF);
        g->fx.on = 0;
        g->fx.mode = 8;
        g->fx.sx = 1.8f;
        g->fx.sy = 1.8f;
        g->fx.sz = 1.8f;
        g->fx.f30 = 0.0f;
        g->fx.f34 = 160.0f;
        g->fx.pos = v;
        g->fx.f50 = 4.0f;
        g->fx.pos.z = 0.0f;
        break;
    case 0x28:
        for (i = 0; i < 4; i++) {
            func_00101AD0(&g->core[i], 0x1C, 0, 0xFF);
            g->core[i].on = 1;
            g->core[i].m = g->m[2];
            g->core[i].flags = 0x80;
            switch (i) {
            case 0:
                g->core[i].len = 1400.0f;
                g->core[i].angle = 0.0f;
                g->core[i].width = 30.0f;
                break;
            case 1:
            case 2:
            case 3:
                g->core[i].len = 700.0f;
                g->core[i].angle = 45.0f * i;
                g->core[i].width = 15.0f;
                break;
            }
            g->core[i].b2 = 0x80;
            g->core[i].g2 = 0x80;
            g->core[i].r2 = 0x80;
            g->core[i].a = 0x30;
            g->core[i].r = 0x80;
            g->core[i].g = 0x60;
            g->core[i].b = 0x10;
            g->core[i].spin = 6.0f;
        }
        func_00101AD0(&g->flear[2], 0x1C, 0, 0xFF);
        g->flear[2].on = 1;
        g->flear[2].m = g->m[2];
        g->flear[2].flags = 0x81;
        g->flear[2].segs = 9;
        g->flear[2].radius = 300.0f;
        g->flear[2].grow = 0.0f;
        g->flear[2].ib = 0xC0;
        g->flear[2].ig = 0xC0;
        g->flear[2].ir = 0xC0;
        g->flear[2].r = 0x60;
        g->flear[2].g = 0x80;
        g->flear[2].b = 0x10;
        g->flear[2].alpha = 0xD0;
        g->flear[2].ox = g->flear[2].oy = g->flear[2].oz = 0.0f;
        break;
    case 0x52:
        func_00101AD0(&g->fade, 0x10, 0, 0xFF);
        g->fade.on = 1;
        func_00101AD0(&g->fx, 0x8C, 0, 0xFF);
        g->fx.on = 0;
        g->fx.mode = 8;
        g->fx.sx = 1.0f;
        g->fx.sy = 1.4f;
        g->fx.sz = 2.0f;
        g->fx.f30 = 0.0f;
        g->fx.f34 = 160.0f;
        g->fx.pos = v;
        g->fx.f50 = 8.0f;
        g->fx.pos.z = 0.0f;
        for (k = 0; k < 8; k++) {
            func_00101AD0(&g->rib[k], 0x1C, (u8)k, 0xFF);
            g->rib[k].age -= 4;
            g->rib[k].flags = 5;
            g->rib[k].on = 0;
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
            if (k & 1) {
                func_001F5620(g->unitA, g->m[0], g->rib[k].pos);
            } else {
                func_001F5620(g->unitA, g->m[1], g->rib[k].pos);
            }
        }
        func_001F5620(g->unitA, g->m[0], &q[0]);
        func_001F5620(g->unitA, g->m[1], &q[1]);
        for (i = 0; i < 2; i++) {
            k = func_00101C30(g->flear, 0x4C, 0x10);
            if (k >= 0) {
                func_00101AD0(&g->flear[k], 0x18, 0, 0xFF);
                g->flear[k].on = 0;
                g->flear[k].flags = 0x80;
                g->flear[k].segs = 9;
                g->flear[k].r = 0x40;
                g->flear[k].g = 0x20;
                g->flear[k].b = 0x80;
                g->flear[k].ir = g->flear[k].ig = g->flear[k].ib = g->flear[k].alpha = 0xC0;
                g->flear[k].radius = 100.0f;
                g->flear[k].grow = 150.0f;
                g->flear[k].width = 60.0f;
                if (i == 0) {
                    g->flear[k].pos = v;
                } else {
                    g->flear[k].pos = q[0];
                }
            }
        }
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
                func_00101AD0(&g->bolt[k], 0x8C, j & 1, 0xFF);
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
    case 0x4C:
        g->flear[0].radius = g->flear[1].radius = 200.0f;
        break;
    case 0x53:
        for (j = 0; j < 2; j++) {
            func_00101AD0(&g->em[j], 0x80, 0, 3);
            g->em[j].on = 0;
            g->em[j].flags = 0;
            g->em[j].pool = g->bolt;
            g->em[j].count = 0x28;
            g->em[j].bD = 0xC;
            g->em[j].bE = 1;
            g->em[j].bF = 0;
            g->em[j].b10 = 5;
            g->em[j].b11 = 0xC;
            g->em[j].range = 6000;
            g->em[j].f18 = 1.0f;
            g->em[j].f1C = 0.4f;
            g->em[j].r = 0x80;
            g->em[j].g = 0x80;
            g->em[j].b = 0x80;
            g->em[j].a = 0x20;
            g->em[j].pos[0] = v.x;
            g->em[j].pos[1] = v.y;
            g->em[j].pos[2] = v.z;
            g->em[j].vel.x = g->em[j].vel.y = g->em[j].vel.z = 0.0f;
        }
        break;
    case 0xFA:
        return 8;
    }
    if (g->t >= 2 && g->t < 0xD2 && !(g->t & 1)) {
        for (i = 0; i < 2; i++) {
            k = func_00101C30(g->ray, 0x68, 0x3C);
            if (k < 0) {
                continue;
            }
            func_00101AD0(&g->ray[k], 0x10, 0, 0xFF);
            g->ray[k].flags = 5;
            if (g->t < 0x52) {
                g->ray[k].size = 1.0f;
                g->ray[k].width = 20.0f;
                g->ray[k].segments = 0xC;
            } else {
                g->ray[k].size = 3.0f;
                g->ray[k].width = 40.0f;
                g->ray[k].segments = 0x14;
            }
            g->ray[k].on = 1;
            g->ray[k].m = g->m[i];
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
    if (g->t >= 0x53 && g->t < 0xDC) {
        for (i = 0; i < 2; i++) {
            p.x = v.x + (f32)((func_0019A5C8() >> 4) % 2800 - 1400) / 100.0f;
            p.y = v.y + (f32)((func_0019A5C8() >> 4) % 2800 - 1400) / 100.0f;
            p.z = v.z + (f32)((func_0019A5C8() >> 4) % 1200 - 600) / 100.0f;
            p.w = 1.0f;
            k = func_00101C30(g->flear, 0x4C, 0x10);
            if (k >= 0) {
                func_00101AD0(&g->flear[k], 0xC, 0, 0xFF);
                g->flear[k].on = 0;
                g->flear[k].flags = 1;
                g->flear[k].segs = 9;
                g->flear[k].ir = g->flear[k].ig = g->flear[k].ib = g->flear[k].alpha = 0xC0;
                g->flear[k].r = 0x60;
                g->flear[k].g = 0x10;
                g->flear[k].b = 0x40;
                g->flear[k].grow = 0.0f;
                g->flear[k].radius = 300.0f;
                g->flear[k].pos = p;
            }
            k = func_00101C30(g->ray, 0x68, 0x3C);
            if (k >= 0) {
                g->ray[k].flags = 5;
                func_00101AD0(&g->ray[k], 8, 0, 0xFF);
                g->ray[k].size = 5.0f;
                g->ray[k].width = 40.0f;
                g->ray[k].a1 = 0xC0;
                g->ray[k].a0 = 0;
                g->ray[k].on = 0;
                g->ray[k].texkind = 0;
                g->ray[k].texpage = 2;
                g->ray[k].texmode = 3;
                g->ray[k].segments = 0x28;
                g->ray[k].index = func_0019A5C8() >> 4;
                g->ray[k].table = g->tbl;
                g->ray[k].radius = 1.0f;
                g->ray[k].b1 = g->ray[k].r0 = g->ray[k].g0 = g->ray[k].b0 = g->ray[k].r1 = g->ray[k].g1 = g->ray[k].b1 = 0x80;
                g->ray[k].pos = p;
            }
        }
    }
    b410_01E00080(&g->fx);
    dotr_blackout_frame16(g->wv, g->t);
    func_01E04230_b410(&g->fade, ot);
    b410_01E00410(g->flear, ot, 0x10);
    b410_01E00F90(g->ray, ot, 0x3C);
    b410_01E02670(g->em, ot, 8);
    b410_01E01B20(g->bolt, ot, 0x28);
    b410_01E04780(g->core, ot, 4);
    b410_01E029F0(g->part, ot, 0x3C);
    b410_01E03480(g->rib, ot, 0x14);
    if (g->t >= 0x53 && g->t < 0xDC) {
        return 6;
    }
    switch (g->t) {
    case 0x49:
        return 1;
    case 0xDC:
        return 2;
    }
    return 0;
}
#pragma optimization_level reset
