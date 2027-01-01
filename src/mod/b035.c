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

static void func_01E00080_b035(Obj_b010_01E00080 *o) {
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

static s32 func_01E00410_b035(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E02A00_b035;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E02A00_b035);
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

extern Tex_b532_01E00080 D_01E02A20_b035;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E00F90_b035(Ray_b532_01E00080 *obj, s32 target, s32 count) {
    (void)target;
    dotr_arc_needle(obj, count, &D_01E02A20_b035);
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

#define DOTR_LOCAL_FADE func_01E01B20_b035
static s32 DOTR_LOCAL_FADE(void *work, s32 ot) {
    (void)ot;
    return dotr_arc_fade(work);
}
#undef DOTR_LOCAL_FADE
#pragma optimization_level reset

/* shape b035:01E02070 (b035), 583 insns, 1 copy (-O2,p): b035, the effect scene manager in b023:01E00990's form with
   the cue table: code >= 0 clears the scene, takes both units, the camera and three joints and arms the wave; else
   counts the frame: 92 lights two joint glows and the fade, 132 the emitter at unit B, 226 ends; frames 95..179 (not
   multiples of 8) spawn two joint needles, 132..176 two scattered glows and needles; steps the emitter, the wave and
   the cue table, draws glows, fade and needles; returns 6 on 132..176, 1/5 on frames 122/177 */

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
} Cue_b035_01E02070;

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
} Emit_b035_01E02070;

typedef struct {
    s16 a;
    s16 b;
} Wv_b035_01E02070;

typedef struct {
    Obj_b010_01E05740 o;
    u8 pad5[3];
} Fade_b035_01E02070;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[3];
    u8 pad18[0x14];
    u8 cam[0x14];
    Emit_b035_01E02070 emit;
    Wv_b035_01E02070 wv;
    Obj_b035_01E00410 glow[0x28];
    Fade_b035_01E02070 fade;
    Ray_b532_01E00080 ray[0x28];
    s8 tbl[0x100];
    u8 pad1DCC[4];
} Scene_b035_01E02070;

#pragma optimization_level 2
#pragma opt_propagation off

static s32 func_01E02070_b035(Scene_b035_01E02070 *arg0, s32 arg1) {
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


    extern Cue_b035_01E02070 D_01E02A40_b035[];
    Scene_b035_01E02070 *g = arg0;
    s32 code = arg1;
    s32 ot;
    Vec4f v;
    Vec4f p;
    s32 i;
    s32 k;
    Cue_b035_01E02070 *e;
    u16 t;
    s32 unit;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x1DD0);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, g->cam);
        g->m[0] = func_001F5560(g->unitA, 0x29, 1);
        g->m[1] = func_001F5560(g->unitA, 0x2A, 0);
        g->m[2] = func_001F5560(g->unitA, 0x4F, 0);
        g->wv.a = 2;
        g->wv.b = 0xDC;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 0x5C:
        for (i = 0; i < 2; i++) {
            k = func_00101C30(g->glow, 0x4C, 0x28);
            if (k >= 0) {
                func_00101AD0(&g->glow[k], 0xFF, (u8)i, 0xFF);
                g->glow[k].pad5[0] = 1;
                g->glow[k].pad5[1] = g->m[i];
                g->glow[k].flags = 0x85;
                g->glow[k].segs = 9;
                g->glow[k].r = 0x40;
                g->glow[k].g = 0x10;
                g->glow[k].b = 0x80;
                g->glow[k].ir = g->glow[k].ig = g->glow[k].ib = g->glow[k].alpha = 0xC0;
                g->glow[k].radius = 35.0f;
                g->glow[k].grow = 0.0f;
            }
        }
        func_00101AD0(&g->fade, 0x14, 0x14, 0xFF);
        g->fade.o.flags = 0x82;
        break;
    case 0x84:
        func_00101AD0(&g->emit, 0x30, 0, 0xFF);
        g->emit.b5 = 0;
        g->emit.on = 8;
        g->emit.f14 = 1.6f;
        g->emit.f18 = 1.0f;
        g->emit.f1C = 2.0f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 40.0f;
        g->emit.pos = v;
        g->emit.f50 = 4.0f;
        break;
    case 0xE2:
        return 8;
    }
    if (g->t >= 0x5F && g->t < 0xB4 && (g->t & 7)) {
        for (i = 0; i < 2; i++) {
            k = func_00101C30(g->ray, 0x68, 0x28);
            if (k >= 0) {
                func_00101AD0(&g->ray[k], 5, 1, 0xFF);
                g->ray[k].flags = 0x85;
                g->ray[k].size = 4.0f;
                g->ray[k].width = 15.0f;
                g->ray[k].segments = 0x10;
                g->ray[k].pad05[1] = g->m[i];
                g->ray[k].pad05[0] = 1;
                g->ray[k].texkind = 0;
                g->ray[k].texpage = 2;
                g->ray[k].texmode = 3;
                g->ray[k].index = func_0019A5C8() >> 4;
                g->ray[k].table = (u8 *)g->tbl;
                g->ray[k].radius = 1.0f;
                g->ray[k].r0 = g->ray[k].g0 = g->ray[k].b0 = g->ray[k].r1 = g->ray[k].g1 = g->ray[k].b1 = 0x80;
                g->ray[k].a0 = 0x10;
                g->ray[k].a1 = 0x40;
                g->ray[k].spin[0] = (func_0019A5C8() >> 4) & 0x7F;
                g->ray[k].spin[1] = (func_0019A5C8() >> 4) & 0x7F;
                g->ray[k].spin[2] = (func_0019A5C8() >> 4) & 0x7F;
            }
        }
    }
    if (g->t >= 0x84 && g->t < 0xB1) {
        for (i = 0; i < 2; i++) {
            p.x = v.x + (f32)((func_0019A5C8() >> 4) % 3000 - 1500) / 100.0f;
            p.y = v.y + (f32)((func_0019A5C8() >> 4) % 3000 - 1500) / 100.0f;
            p.z = v.z + (f32)((func_0019A5C8() >> 4) % 3000 - 1500) / 100.0f;
            p.w = 1.0f;
            k = func_00101C30(g->glow, 0x4C, 0x28);
            if (k >= 0) {
                func_00101AD0(&g->glow[k], 0xC, 0, 0xFF);
                g->glow[k].pad5[0] = 0;
                g->glow[k].flags = 0;
                g->glow[k].segs = 9;
                g->glow[k].ir = g->glow[k].ig = g->glow[k].ib = g->glow[k].alpha = 0xB0;
                g->glow[k].r = 0x40;
                g->glow[k].g = 0x10;
                g->glow[k].b = 0x80;
                g->glow[k].grow = 0.0f;
                g->glow[k].radius = 300.0f;
                g->glow[k].grow = 15.0f;
                g->glow[k].width = 10.0f;
                g->glow[k].pos = *(V4_b035_01E00410 *)&p;
            }
            k = func_00101C30(g->ray, 0x68, 0x28);
            if (k >= 0) {
                g->ray[k].flags = 5;
                func_00101AD0(&g->ray[k], 0xA, 0, 0xFF);
                g->ray[k].size = 5.0f;
                g->ray[k].width = 40.0f;
                g->ray[k].a1 = 0xA0;
                g->ray[k].a0 = 0;
                g->ray[k].pad05[0] = 0;
                g->ray[k].texkind = 0;
                g->ray[k].texpage = 2;
                g->ray[k].texmode = 3;
                g->ray[k].segments = 0x28;
                g->ray[k].index = func_0019A5C8() >> 4;
                g->ray[k].table = (u8 *)g->tbl;
                g->ray[k].radius = 1.0f;
                g->ray[k].r0 = g->ray[k].g0 = g->ray[k].b0 = g->ray[k].r1 = g->ray[k].g1 = g->ray[k].b1 = 0x80;
                g->ray[k].pos = *(Vec_b532_01E00080 *)&p;
            }
        }
    }
    func_01E00080_b035((Obj_b010_01E00080 *)&g->emit);
    dotr_blackout_frame16(&g->wv, g->t);
    t = g->t;
    for (e = D_01E02A40_b035; e->start != 0; e++) {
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
    func_01E00410_b035(g->glow, ot, 0x28);
    func_01E01B20_b035(&g->fade, ot);
    func_01E00F90_b035(g->ray, ot, 0x28);
    if (g->t >= 0x84 && g->t < 0xB1) {
        return 6;
    }
    switch (g->t) {
    case 0x7A:
        return 1;
    case 0xB1:
        return 5;
    }
    return 0;
}
#pragma optimization_level reset
#pragma opt_propagation reset
