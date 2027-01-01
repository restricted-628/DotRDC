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

static void func_01E00080_b536(Obj_b010_01E00080 *o) {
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

static s32 func_01E00410_b536(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E04880_b536;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E04880_b536);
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

extern Tex_b532_01E00080 D_01E048A0_b536;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E00F90_b536(Ray_b532_01E00080 *obj, s32 target, s32 count) {
    (void)target;
    dotr_arc_needle(obj, count, &D_01E048A0_b536);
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

static s32 func_01E01B20_b536(void *arg0, s32 ot, s32 n) {
    extern Wtmpl_b110_01E01B20 D_01E048C0_b536;
    (void)ot;
    dotr_arc_bolt(arg0, n, &D_01E048C0_b536);
    return 1;
}

#pragma opt_propagation reset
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

#define DOTR_LOCAL_FADE func_01E02670_b536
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
typedef struct W_tbl_func_01E02BC0_b536 {
    Uvs_b024_01E02120 v[4];
} W_tbl_func_01E02BC0_b536;

static s32 func_01E02BC0_b536(Rib_b024_01E02120 *arg0, s32 id, s32 n) {
    extern W_tbl_func_01E02BC0_b536 D_01E048F0_b536;
    (void)id;
    dotr_arc_ribbon(arg0, n, &D_01E048F0_b536);
    return 1;
}
#pragma optimization_level reset

/* shape b536:01E03970 (b536), 941 insns, 1 copy (-O2,p): the b536 module main: code >= 0 clears the scene, takes both
   units and a joint; else counts the frame: 60 the fade, a flare, eight ribbons, the glow and four bolt lines to the
   target, 224 ends; frames 10..139 three bolts and a flare at the joint, rays every other frame 36..199, frames
   60..196 flares and rays near the target; steps every effect; returns 6 on frames 60..196, 1/2 on frames 50/197 */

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
} Fx_b536_01E03970;

typedef struct {
    f32 x, y, z;
} Vec3_b536_01E03970;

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
    Vec3_b536_01E03970 p0;
    Vec3_b536_01E03970 p1;
    Vec3_b536_01E03970 vel;
} Bolt_b536_01E03970;

typedef struct {
    s32 n;
    f32 jitter;
    Vec3_b536_01E03970 a;
    Vec3_b536_01E03970 b;
    Vec3_b536_01E03970 *pts;
} Line_b536_01E03970;

typedef struct {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 mode;
    u8 pad5[3];
} Fade_b536_01E03970;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[3];
    u8 pad18[0x14];
    u8 cam[0x14];
    Fx_b536_01E03970 fx;
    s16 wv[2];
    Ray_b532_01E00080 ray[0x3C];
    Obj_b035_01E00410 flear[0x18];
    Bolt_b536_01E03970 bolt[0x64];
    Rib_b024_01E02120 rib[8];
    Fade_b536_01E03970 fade;
    u8 tbl[0x100];
    u8 pad3CEC[4];
} Scene_b536_01E03970;

#pragma optimization_level 2

static s32 func_01E03970_b536(Scene_b536_01E03970 *g, s32 code) {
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
    Line_b536_01E03970 line;
    Vec3_b536_01E03970 pts[17];
    s32 i;
    s32 k;
    s32 j;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x3CF0);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, g->cam);
        g->m[0] = func_001F5560(g->unitA, 1, 1);
        g->wv[0] = 2;
        g->wv[1] = 0xDA;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 0x3C:
        func_00101AD0(&g->fade, 0x18, 0, 0xFF);
        g->fade.mode = 1;
        func_001F5620(g->unitA, g->m[2], &q[0]);
        k = func_00101C30(g->flear, 0x4C, 0x18);
        if (k >= 0) {
            func_00101AD0(&g->flear[k], 0x14, 0, 0xFF);
            g->flear[k].pad5[0] = 0;
            g->flear[k].flags = 0x80;
            g->flear[k].segs = 9;
            g->flear[k].r = 0x40;
            g->flear[k].g = 0x20;
            g->flear[k].b = 0x80;
            g->flear[k].ir = g->flear[k].ig = g->flear[k].ib = g->flear[k].alpha = 0xF0;
            g->flear[k].radius = 100.0f;
            g->flear[k].grow = 100.0f;
            g->flear[k].width = 60.0f;
            g->flear[k].pos = *(V4_b035_01E00410 *)&q[0];
        }
        for (k = 0; k < 8; k++) {
            func_00101AD0(&g->rib[k], 0x20, (u8)k, 0xFF);
            g->rib[k].age -= 4;
            g->rib[k].flags = 5;
            g->rib[k].b5[0] = 0;
            g->rib[k].count = 0x1E;
            g->rib[k].k = k;
            g->rib[k].idx = 0;
            g->rib[k].b5c = 2;
            g->rib[k].frame = (func_0019A5C8() >> 4 & 3) + 4;
            g->rib[k].width = 60.0f;
            g->rib[k].grow = 1.0f;
            g->rib[k].pts = g->tbl;
            g->rib[k].scale = 2.0f;
            g->rib[k].b = g->rib[k].g = g->rib[k].r = 0x80;
            g->rib[k].a = 0x60;
            func_001F5620(g->unitA, g->m[0], g->rib[k].pos);
        }
        func_00101AD0(&g->fx, 0x8C, 0, 0xFF);
        g->fx.b5 = 0;
        g->fx.mode = 8;
        g->fx.sx = 1.0f;
        g->fx.sy = 1.8f;
        g->fx.sz = 1.8f;
        g->fx.f70 = 0.0f;
        g->fx.f74 = 160.0f;
        g->fx.pos = v;
        g->fx.f90 = 8.0f;
        g->fx.pos.z = 0.0f;
        func_001F5620(g->unitA, g->m[0], &q[0]);
        for (j = 0; j < 4; j++) {
            line.n = 6;
            line.jitter = 0.5f;
            line.pts = pts;
            line.a.x = q[0].x;
            line.a.y = q[0].y;
            line.a.z = q[0].z;
            line.b.x = v.x;
            line.b.y = v.y;
            line.b.z = v.z;
            func_00102A50(&line);
            for (i = 0; i < 6; i++) {
                k = func_00101C30(g->bolt, 0x40, 0x64);
                if (k < 0) {
                    break;
                }
                func_00101AD0(&g->bolt[k], 0x8C, i & 1, 0xFF);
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
    case 0xE0:
        return 8;
    }
    if (g->t >= 0xA && g->t < 0x8C) {
        func_001F5620(g->unitA, g->m[0], &q[0]);
        q[1].x = q[0].x + (f32)((func_0019A5C8() >> 4) % 2000 - 1000) / 100.0f;
        q[1].y = q[0].y + (f32)((func_0019A5C8() >> 4) % 2000 - 1000) / 100.0f;
        q[1].z = q[0].z + (f32)((func_0019A5C8() >> 4) % 2000 - 1000) / 100.0f;
        q[1].w = 1.0f;
        for (i = 0; i < 3; i++) {
            k = func_00101C30(g->bolt, 0x40, 0x64);
            if (k < 0) {
                break;
            }
            func_00101AD0(&g->bolt[k], 0xC, (u8)i, 0xFF);
            g->bolt[k].mode = 0;
            g->bolt[k].flags = 0;
            g->bolt[k].p0.x = g->bolt[k].p1.x = q[1].x;
            g->bolt[k].p0.y = g->bolt[k].p1.y = q[1].y;
            g->bolt[k].p0.z = g->bolt[k].p1.z = q[1].z;
            g->bolt[k].p1.x += (f32)((func_0019A5C8() >> 4) % 11 * 200 - 1100) / 100.0f;
            g->bolt[k].p1.y += (f32)((func_0019A5C8() >> 4) % 11 * 200 - 1100) / 100.0f;
            g->bolt[k].p1.z += (f32)((func_0019A5C8() >> 4) % 11 * 200 - 1100) / 100.0f;
            g->bolt[k].nseg = 6;
            g->bolt[k].jitter = 1.0f;
            g->bolt[k].grow = 0.3f;
            g->bolt[k].texid = 1;
            g->bolt[k].wdiv = 4;
            g->bolt[k].texsel = 0;
            g->bolt[k].b = 0x80;
            g->bolt[k].g = 0x80;
            g->bolt[k].r = 0x80;
            g->bolt[k].a = 0x20;
        }
        k = func_00101C30(g->flear, 0x4C, 0x18);
        if (k >= 0) {
            func_00101AD0(&g->flear[k], 0xC, 0, 0xFF);
            g->flear[k].pad5[0] = 0;
            g->flear[k].flags = 5;
            g->flear[k].segs = 9;
            g->flear[k].ir = g->flear[k].ig = g->flear[k].ib = g->flear[k].alpha = 0xD0;
            g->flear[k].r = 0;
            g->flear[k].g = 0;
            g->flear[k].b = 0x80;
            g->flear[k].grow = 0.0f;
            g->flear[k].radius = 350.0f;
            g->flear[k].grow = 0.0f;
            g->flear[k].pos = *(V4_b035_01E00410 *)&q[1];
        }
    }
    if (g->t >= 0x24 && g->t < 0xC8 && !(g->t & 1)) {
        for (j = 0; j < 1; j++) {
            k = func_00101C30(g->ray, 0x68, 0x3C);
            if (k < 0) {
                continue;
            }
            func_00101AD0(&g->ray[k], 0x10, 0, 0xFF);
            g->ray[k].flags = 5;
            g->ray[k].size = 4.0f;
            g->ray[k].width = 80.0f;
            g->ray[k].segments = 0x18;
            g->ray[k].pad05[0] = 1;
            g->ray[k].pad05[1] = g->m[0];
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
    if (g->t >= 0x3C && g->t < 0xC5) {
        for (i = 0; i < 4; i++) {
            p.x = v.x + (f32)((func_0019A5C8() >> 4) % 2800 - 1400) / 100.0f;
            p.y = v.y + (f32)((func_0019A5C8() >> 4) % 2800 - 1400) / 100.0f;
            p.z = v.z + (f32)((func_0019A5C8() >> 4) % 2800 - 1400) / 100.0f;
            p.w = 1.0f;
            k = func_00101C30(g->flear, 0x4C, 0x18);
            if (k >= 0) {
                func_00101AD0(&g->flear[k], 0xC, 0, 0xFF);
                g->flear[k].pad5[0] = 0;
                g->flear[k].flags = 1;
                g->flear[k].segs = 9;
                g->flear[k].ir = g->flear[k].ig = g->flear[k].ib = g->flear[k].alpha = 0xD0;
                g->flear[k].r = 0;
                g->flear[k].g = 0;
                g->flear[k].b = 0x80;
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
                g->ray[k].a1 = 0x80;
                g->ray[k].a0 = 0;
                g->ray[k].pad05[0] = 0;
                g->ray[k].texkind = 0;
                g->ray[k].texpage = 2;
                g->ray[k].texmode = 3;
                g->ray[k].segments = 0x28;
                g->ray[k].index = func_0019A5C8() >> 4;
                g->ray[k].table = g->tbl;
                g->ray[k].radius = 1.0f;
                g->ray[k].r0 = g->ray[k].g0 = g->ray[k].b0 = g->ray[k].r1 = g->ray[k].g1 = g->ray[k].b1 = 0x80;
                g->ray[k].pos = *(Vec_b532_01E00080 *)&p;
            }
        }
    }
    func_01E00080_b536((Obj_b010_01E00080 *)&g->fx);
    dotr_blackout_frame16(g->wv, g->t);
    func_01E02670_b536(&g->fade, ot);
    func_01E00410_b536(g->flear, ot, 0x18);
    func_01E00F90_b536(g->ray, ot, 0x3C);
    func_01E01B20_b536(g->bolt, ot, 0x64);
    func_01E02BC0_b536(g->rib, ot, 8);
    if (g->t >= 0x3C && g->t < 0xC5) {
        return 6;
    }
    switch (g->t) {
    case 0x32:
        return 1;
    case 0xC5:
        return 2;
    }
    return 0;
}
#pragma optimization_level reset
