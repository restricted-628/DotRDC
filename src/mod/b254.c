#include "common.h"
#include "dreamcast/battle_arc.h"

/* Module-private calls and slot addresses target this overlay's own functions. */
extern void b254_01E00080(void *) __asm__("_func_01E00080_b254");
extern s32 b254_01E00410(void *, s32, s32) __asm__("_func_01E00410_b254");
extern s32 b254_01E00F90(void *, s32, s32) __asm__("_func_01E00F90_b254");
extern s32 b254_01E01B20(void *, s32, s32) __asm__("_func_01E01B20_b254");
extern s32 b254_01E02A90(void *, s32, s32) __asm__("_func_01E02A90_b254");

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

static void func_01E00080_b254(Obj_b010_01E00080 *o) {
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

static s32 func_01E00410_b254(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E04780_b254;
    (void)tex;
    dotr_arc_ring(obj, n, &D_01E04780_b254);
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

extern Tex_b532_01E00080 D_01E047A0_b254;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E00F90_b254(Ray_b532_01E00080 *obj, s32 target, s32 count) {
    (void)target;
    dotr_arc_needle(obj, count, &D_01E047A0_b254);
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

static s32 func_01E01B20_b254(Part_b010_01E04D20 *arg0, s32 id, s32 n) {
    (void)id;
    dotr_arc_pool(arg0, n);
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

#define DOTR_LOCAL_FADE func_01E02540_b254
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

static s32 func_01E02A90_b254(void *p, s32 target, s32 count) {
    extern Tex_b213_01E00F90 D_01E047C0_b254;
    (void)target;
    dotr_arc_core(p, count, &D_01E047C0_b254);
    return 1;
}

#pragma optimization_level reset

/* shape b254:01E034A0 (b254), 1185 insns, 1 copy (-O2,p): b254 scene manager (-O2, b525:01E03D90's form): code -3/-2
   returns 8; code >= 0 clears the scene, takes both units, the camera and four joints; else counts the frame: 2 keeps
   the joint-3 point, 12 four core beams, the flare and the emitter, 45 a ring of 36 puffs around joint 0, 95 the
   fade, two flares and the emitter, 200 ends; three puffs per frame between joints 0/2 on 82..138, ten sparks and a
   needle per frame on 95..138; steps every effect; returns 6 on 95..151, 1/2 on frames 85/152 */

typedef struct {
    s32 a;
    s32 dir;
    u8 pad8[0xC];
} Cam_b254_01E034A0;

typedef struct {
    u8 pad0[4];
    u8 on;
    u8 b5;
    u8 b6;
    u8 pad7[0xD];
    f32 f14;
    f32 f18;
    f32 f1C;
    Vec4f pos;
    f32 f30;
    f32 f34;
    u8 pad38[0x18];
    f32 f50;
    u8 pad54[0xC];
} Emit_b254_01E034A0;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 pad5[3];
} Fade_b254_01E034A0;

typedef struct {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 b5;
    u8 b6;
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
} Flear_b254_01E034A0;

typedef struct {
    u8 step;
    u8 pad01;
    u8 total;
    u8 pad03;
    u8 flags;
    u8 b5;
    u8 pad06[2];
    u8 segments;
    u8 index;
    u8 texkind;
    u8 texpage;
    u8 texmode;
    u8 delay;
    u8 target;
    u8 pad0F;
    s8 *table;
    f32 size;
    f32 radius;
    f32 width;
    u8 b0, g0, r0, a0;
    u8 b1, g1, r1, a1;
    Vec4f pos;
    Vec4f vel;
    s32 rot[4];
    s32 spin[4];
} Ray_b254_01E034A0;

typedef struct {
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
} Gus_b254_01E034A0;

typedef struct {
    u8 life;
    u8 pad01;
    u8 total;
    u8 pad03;
    u8 flags;
    u8 b5;
    u8 b6;
    u8 pad07;
    u8 c[4];
    u8 c2[4];
    f32 len;
    f32 width;
    f32 angle;
    f32 spin;
    u8 pad20[0x30];
} Beam_b254_01E034A0;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[4];
    u8 pad1C[0x10];
    Cam_b254_01E034A0 cam;
    Emit_b254_01E034A0 emit;
    u16 frames[2];
    Fade_b254_01E034A0 fade;
    Flear_b254_01E034A0 flear[0x20];
    Ray_b254_01E034A0 ray[0x3C];
    Gus_b254_01E034A0 gus[0x1F4];
    u8 padA75C[0x1590];
    Beam_b254_01E034A0 beam[4];
    Vec4f vec;
    s8 tbl[0x100];
    u8 padBF3C[4];
} Scene_b254_01E034A0;

#pragma optimization_level 2

static s32 func_01E034A0_b254(Scene_b254_01E034A0 *g, s32 code) {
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


    s32 ot;
    s32 i;
    Vec4f v;
    Vec4f w[2];
    s32 j;
    s32 k;
    f32 a;
    f32 d;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0xBF40);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, &g->cam);
        g->m[0] = func_001F5560(g->unitA, 1, 1);
        g->m[1] = func_001F5560(g->unitA, 0x19, 0);
        g->m[2] = func_001F5560(g->unitA, 0x39, 0);
        g->m[3] = func_001F5560(g->unitA, 0x13, 0);
        g->frames[0] = 2;
        g->frames[1] = 0xC2;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 2:
        func_001F5620(g->unitA, g->m[3], &g->vec);
        break;
    case 0xC:
        for (i = 0; i < 4; i++) {
            func_00101AD0(&g->beam[i], 0x12, 0, 0xFF);
            g->beam[i].b5 = 1;
            g->beam[i].b6 = g->m[1];
            g->beam[i].flags = 0x80;
            switch (i) {
            case 0:
                g->beam[i].len = 600.0f;
                g->beam[i].angle = 45.0f;
                g->beam[i].width = 15.0f;
                break;
            case 1:
            case 2:
            case 3:
                g->beam[i].len = 200.0f;
                g->beam[i].angle = 45.0f + 45.0f * (f32)i;
                g->beam[i].width = 10.0f;
                break;
            }
            g->beam[i].c2[0] = 0x80;
            g->beam[i].c2[1] = 0x80;
            g->beam[i].c2[2] = 0x80;
            g->beam[i].c2[3] = 0x30;
            g->beam[i].c[2] = 0xC0;
            g->beam[i].c[1] = 0x20;
            g->beam[i].c[0] = 0x80;
            g->beam[i].spin = 6.0f;
        }
        func_00101AD0(&g->flear[0], 0x12, 0, 0xFF);
        g->flear[0].b5 = 1;
        g->flear[0].b6 = g->m[1];
        g->flear[0].flags = 0x81;
        g->flear[0].segs = 9;
        g->flear[0].radius = 90.0f;
        g->flear[0].grow = 8.0f;
        g->flear[0].ib = 0xC0;
        g->flear[0].ig = 0xC0;
        g->flear[0].ir = 0xC0;
        g->flear[0].r = 0x40;
        g->flear[0].g = 0x10;
        g->flear[0].b = 0x80;
        g->flear[0].alpha = 0xD0;
        g->flear[0].ox = g->flear[0].oy = g->flear[0].oz = 0.0f;
        func_00101AD0(&g->emit, 0x12, 0, 0xFF);
        g->emit.b5 = 1;
        g->emit.b6 = g->m[1];
        g->emit.on = 1;
        g->emit.f14 = 1.8f;
        g->emit.f18 = 1.8f;
        g->emit.f1C = 1.6f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 40.0f;
        g->emit.f50 = 8.0f;
        break;
    case 0x2D:
        func_001F5620(g->unitA, g->m[0], w);
        for (i = 0; i < 0x24; i++) {
            j = func_00101C30(g->gus, 0x44, 0x12C);
            if (j >= 0) {
                func_00101AD0(&g->gus[j], 0x20, func_0019A5C8() >> 4 & 7, 0xFF);
                g->gus[j].flags = (func_0019A5C8() >> 4 & 3) << 4;
                g->gus[j].tex = 1;
                g->gus[j].bB = 1;
                g->gus[j].anim = 5;
                g->gus[j].frame = func_0019A5C8() >> 4 & 3;
                g->gus[j].r = 0x80;
                g->gus[j].g = 0x80;
                g->gus[j].b = 0x80;
                g->gus[j].a = 0x50;
                g->gus[j].size = 130.0f + (f32)((func_0019A5C8() >> 4) % 8 * 200 - 800) / 100.0f;
                g->gus[j].grow = 6.0f + (f32)((func_0019A5C8() >> 4) % 3 * 200 - 300) / 100.0f;
                g->gus[j].grav = -0.02f;
                g->gus[j].floor = g->vec.y;
                a = 10.0f * (f32)i;
                d = 1.5f + (f32)((func_0019A5C8() >> 4) % 190 - 95) / 100.0f;
                a = 3.1415927f * a / 180.0f;
                g->gus[j].pos[0] = w[0].x + d * func_001A6898(a);
                g->gus[j].pos[1] = g->vec.y;
                g->gus[j].pos[2] = w[0].z + d * func_001A6A88(a);
                d = 0.5f + (f32)((func_0019A5C8() >> 4) % 80 - 40) / 100.0f;
                g->gus[j].vel[0] = d * func_001A6898(a);
                g->gus[j].vel[2] = d * func_001A6A88(a);
                g->gus[j].vel[1] = 0.4f;
            }
        }
        break;
    case 0x5F:
        func_00101AD0(&g->fade, 0x10, 0, 0xFF);
        g->fade.flags = 1;
        for (i = 0; i < 2; i++) {
            func_00101AD0(&g->flear[i], 0x48, 0, 0xFF);
            g->flear[i].b5 = 0;
            g->flear[i].segs = 9;
            if (i != 0) {
                g->flear[i].flags = 3;
                g->flear[i].radius = 200.0f;
                g->flear[i].alpha = 0xC0;
                g->flear[i].ib = 0xC0;
                g->flear[i].ig = 0xC0;
                g->flear[i].ir = 0xC0;
            } else {
                g->flear[i].flags = 0x83;
                g->flear[i].radius = 800.0f;
                g->flear[i].alpha = 0xC0;
                g->flear[i].ib = 0xC0;
                g->flear[i].ig = 0xC0;
                g->flear[i].ir = 0xC0;
            }
            g->flear[i].r = 0x60;
            g->flear[i].g = 0x10;
            g->flear[i].b = 0x80;
            g->flear[i].grow = 0.0f;
            g->flear[i].width = 0.0f;
            g->flear[i].pos = v;
        }
        func_00101AD0(&g->emit, 0x48, 0, 0xFF);
        g->emit.b5 = 0;
        g->emit.on = 8;
        g->emit.f14 = 2.0f;
        g->emit.f18 = 1.6f;
        g->emit.f1C = 1.0f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 40.0f;
        g->emit.f50 = 6.0f;
        g->emit.pos = v;
        break;
    case 0xC8:
        return 8;
    }
    if (g->t >= 0x52 && g->t < 0x8B) {
        func_001F5620(g->unitA, g->m[0], &w[0]);
        func_001F5620(g->unitA, g->m[2], &w[1]);
        w[0].x += 0.5f * (w[1].x - w[0].x);
        w[0].z += 0.5f * (w[1].z - w[0].z);
        w[0].y = g->vec.y;
        for (i = 0; i < 3; i++) {
            k = func_00101C30(g->gus, 0x44, 0x1F4);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x20, 0, 0xFF);
                g->gus[k].flags = (func_0019A5C8() >> 4 & 3) << 4;
                g->gus[k].tex = 1;
                g->gus[k].b = 0x80;
                g->gus[k].g = 0xA0;
                g->gus[k].r = 0xC0;
                g->gus[k].a = 0x60;
                g->gus[k].size = 90.0f + (f32)((func_0019A5C8() >> 4) % 30 * 200 - 3000) / 100.0f;
                g->gus[k].grow = 10.0f + (f32)((func_0019A5C8() >> 4) % 5 * 200 - 500) / 100.0f;
                g->gus[k].bB = 1;
                g->gus[k].anim = 5;
                g->gus[k].frame = func_0019A5C8() >> 4 & 3;
                g->gus[k].grav = 0.0f;
                g->gus[k].floor = g->vec.y;
                g->gus[k].pos[0] = w[0].x + (f32)((func_0019A5C8() >> 4) % 400 - 200) / 100.0f;
                g->gus[k].pos[1] = w[0].y + (f32)((func_0019A5C8() >> 4) % 400 - 200) / 100.0f;
                g->gus[k].pos[2] = w[0].z + (f32)((func_0019A5C8() >> 4) % 400 - 200) / 100.0f;
                g->gus[k].vel[1] = 0.2f + (f32)((func_0019A5C8() >> 4) % 30 - 15) / 100.0f;
                g->gus[k].vel[0] = (f32)((func_0019A5C8() >> 4) % 60 - 30) / 100.0f;
                g->gus[k].vel[2] = 1.5f + (f32)((func_0019A5C8() >> 4) % 180 - 90) / 100.0f;
                if (g->cam.dir != 0x8000) {
                    g->gus[k].vel[2] *= -1.0f;
                }
            }
        }
    }
    if (g->t >= 0x5F && g->t < 0x8B) {
        for (i = 0; i < 10; i++) {
            k = func_00101C30(g->gus, 0x44, 0x1F4);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x24, func_0019A5C8() >> 4 & 7, 0xFF);
                g->gus[k].flags = 0x42;
                g->gus[k].tex = 0;
                g->gus[k].bB = 2;
                g->gus[k].anim = 0;
                g->gus[k].frame = func_0019A5C8() >> 4 & 3;
                g->gus[k].r = 0x80;
                g->gus[k].g = 0x80;
                g->gus[k].b = 0x80;
                g->gus[k].a = 0x80;
                g->gus[k].size = 60.0f;
                g->gus[k].grow = -0.5f;
                g->gus[k].grav = -0.1f;
                g->gus[k].floor = g->vec.y;
                g->gus[k].pos[0] = v.x;
                g->gus[k].pos[1] = v.y;
                g->gus[k].pos[2] = v.z;
                g->gus[k].vel[0] = (f32)((func_0019A5C8() >> 4) % 120 - 60) / 100.0f;
                g->gus[k].vel[1] = 1.8f + (f32)((func_0019A5C8() >> 4) % 120 - 60) / 100.0f;
                g->gus[k].vel[2] = (f32)((func_0019A5C8() >> 4) % 190 - 95) / 100.0f;
                if (g->cam.dir != 0x8000) {
                    g->gus[k].vel[2] *= -1.0f;
                }
            }
        }
        k = func_00101C30(g->ray, 0x68, 0x3C);
        if (k >= 0) {
            func_00101AD0(&g->ray[k], 0x14, 0, 0xFF);
            g->ray[k].flags = 5;
            g->ray[k].size = 2.0f;
            g->ray[k].width = 30.0f;
            g->ray[k].segments = 0xC;
            g->ray[k].b5 = 0;
            g->ray[k].texkind = 0;
            g->ray[k].texpage = 2;
            g->ray[k].texmode = 6;
            g->ray[k].index = func_0019A5C8() >> 4;
            g->ray[k].table = g->tbl;
            g->ray[k].radius = 1.0f;
            g->ray[k].b1 = 0x80;
            g->ray[k].g1 = 0x80;
            g->ray[k].r1 = 0x80;
            g->ray[k].b0 = 0x80;
            g->ray[k].g0 = 0x80;
            g->ray[k].r0 = 0x80;
            g->ray[k].a0 = 0x10;
            g->ray[k].a1 = 0x80;
            g->ray[k].spin[2] = func_0019A5C8() >> 4 & 0x3FF;
            if (g->cam.dir != 0x8000) {
                g->ray[k].spin[2] = -g->ray[k].spin[2];
            }
            g->ray[k].pos = v;
        }
    }
    b254_01E00080(&g->emit);
    dotr_blackout_frame16(g->frames, g->t);
    func_01E02540_b254(&g->fade, ot);
    b254_01E00410(g->flear, ot, 5);
    b254_01E00F90(g->ray, ot, 0x3C);
    b254_01E01B20(g->gus, ot, 0x1F4);
    b254_01E02A90(g->beam, ot, 4);
    if (g->t >= 0x5F && g->t < 0x98) {
        return 6;
    }
    switch (g->t) {
    case 0x55:
        return 1;
    case 0x98:
        return 2;
    }
    return 0;
}

#pragma optimization_level reset
