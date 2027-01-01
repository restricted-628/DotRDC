#include "common.h"
#include "dreamcast/battle_fountain.h"
#include "dreamcast/effect_spot_projection.h"

/* Native entries for the private EE jumps and handler addresses in this overlay. */
static s32 func_01E00120_b496(void *raw_obj, s32 life, f32 y);
#define b496_01E00120 func_01E00120_b496

/* shape b015:01E01620, 110 insns, 54 copies: scatter the particles on a random ring (flag 0x1D) or at a spawn point */

typedef struct {
    f32 x, y, z;
    u8 c;
    u8 d;
    s16 t;
} Part_b015_01E01620;

typedef struct {
    u8 pad00[4];
    s32 flags;
    u8 pad08[3];
    u8 c;
    Part_b015_01E01620 *parts;
    u8 pad10[0x18];
    f32 radius;
    s16 count;
} Obj_b015_01E01620;

static s32 func_01E00120_b496(void *raw_obj, s32 life, f32 y) {
    Obj_b015_01E01620 *obj = raw_obj;
    f32 v[4];
    s32 a;
    s32 n;
    s32 i;
    f32 r;

    n = (s32)(10.0f * obj->radius);
    for (i = 0; i < obj->count; i++) {
        if (func_00104520(obj->flags, 0x1D) != 0) {
            a = func_0019A5C8() % 0x10000;
            r = 0.1f * (f32)(func_0019A5C8() % n);
            obj->parts[i].y = y;
            obj->parts[i].z = r * func_0020B480(a);
            obj->parts[i].x = r * func_0020B550(a);
        } else {
            func_001043F0(v, y);
            obj->parts[i].x = v[0];
            obj->parts[i].y = v[1];
            obj->parts[i].z = v[2];
        }
        obj->parts[i].t = -(func_0019A5C8() % life);
        obj->parts[i].c = obj->c;
        obj->parts[i].d = 0;
    }
    return 0;
}

/* shape b496:01E02E90 (b496), 675 insns, 1 copy: b269:01E02E90's scene manager with a second joint (5) for the
   frame-70 direction, 0.8 burst size, random burst frames, greener emitters, the first emitter's setup through a
   prototyped alias */

typedef struct {
    f32 x, y, z;
    u8 c;
    u8 d;
    s16 t;
} Pt_b496_01E02E90;

typedef struct {
    void *texture;
    s32 flags;
    u8 b, g, r, a;
    Pt_b496_01E02E90 *parts;
    s16 u, v, w, h;
    s16 u0, v0, tw, th;
    f32 width;
    f32 len;
    f32 radius;
    s16 count;
    u8 nframes;
    u8 rate;
} Emit_b496_01E02E90;

typedef struct {
    f32 x, y, z;
    u8 a;
    u8 frame;
    s16 t;
} PtB_b496_01E02E90;

typedef struct {
    void *texture;
    s32 flags;
    u8 b, g, r, a;
    f32 size;
    u8 pad10[0x10];
    Vec4f rot;
    s16 u, v, w, h;
    s16 u0, v0, tw, th;
    PtB_b496_01E02E90 *pts;
    Vec4f *rots;
    s32 w48;
    f32 radius;
    f32 grow;
    f32 amp;
    s16 freq;
    s16 count;
    s16 nframes;
    s16 rate;
} EmitB_b496_01E02E90;

typedef struct {
    s32 flags;
    u8 b, g, r, a;
    f32 radius;
    s16 count;
    s16 height;
} Disc_b496_01E02E90;

typedef struct {
    u8 crd[0x70];
    Vec4f scale;
    Vec4f dir;
    Vec4f joint;
    u8 padA0[0x40];
    Emit_b496_01E02E90 emit;
    Pt_b496_01E02E90 pts[256];
    Emit_b496_01E02E90 emit2;
    Pt_b496_01E02E90 pts2[256];
    u8 crd2[0x20];
    Vec4f v2160;
    u8 pad2170[0x40];
    Disc_b496_01E02E90 disc;
    u8 crd3[0x20];
    Vec4f v21E0;
    u8 pad21F0[0x40];
    EmitB_b496_01E02E90 emitB;
    PtB_b496_01E02E90 ptsB[128];
    Vec4f v2A90;
    s32 count;
    s32 frame;
    s32 id;
    u8 col[4];
    s32 jA;
    s32 jB;
    u8 b2AB4;
    u8 pad26B5[0x7];
} Scene_b496_01E02E90;

static s32 func_01E02E90_b496(s32 arg0, s32 code) {
    extern void func_00195108(void *, s32);
    extern void func_00103890(void *);
    extern void func_001038D0(void *);
    extern s32 func_001039A0(void *obj);
    extern u8 *func_00207500(void);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F5560(s32, s32, s32);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_001F5F90(s32, void *);

    extern void func_001F6D00(s32);
    extern s32 func_00103290(s32 *out, s32 id);
    extern s32 func_00103DB0(void *, void *, void *);
    extern s32 func_00103470(u8 *, u8, s32);
    extern s32 func_001032C0(u8 *, u8, u8);
    extern s32 func_001043F0(void *, f32);
    extern f32 func_0020B480(s32);
    extern f32 func_0020B550(s32);
    extern s32 func_0019A5C8(void);
    Scene_b496_01E02E90 *g = (Scene_b496_01E02E90 *)arg0;
    f32 v2[4];
    f32 v[4];
    Vec4f t[2];
    s32 i;
    s32 a;
    f32 r;

    if (code >= 0) {
        func_00195108(g, 0x2AC0);
        func_00103890(g);
        func_00103890(g->crd2);
        func_00103890(&g->scale);
        func_00103890(g->crd3);
        g->jA = func_001F5560(func_001F53A0(), 1, 1);
        g->jB = func_001F5560(func_001F53A0(), 5, 0);
        g->count = 0x100;
        g->frame = 1;
        g->id = code;
        g->b2AB4 = 0x80;
        g->col[3] = 0x80;
        g->col[0] = 0x80;
        g->col[1] = 0x80;
        g->col[2] = 0x80;
        g->disc.flags = 0x80000;
        g->disc.r = 0x80;
        g->disc.g = 0x40;
        g->disc.b = 0x40;
        g->disc.a = 0;
        g->disc.radius = 3.0f;
        g->disc.count = 0x24;
        g->disc.height = 0;
        g->emitB.flags = 0x70000003;
        g->emitB.r = 0x80;
        g->emitB.g = 0x80;
        g->emitB.b = 0x80;
        g->emitB.a = 0x80;
        g->emitB.size = 0.8f;
        g->emitB.rot.x = 0.0f;
        g->emitB.rot.y = 0.0f;
        g->emitB.rot.z = 0.0f;
        g->emitB.u = 0;
        g->emitB.v = 0;
        g->emitB.w = 0x20;
        g->emitB.h = 0x20;
        g->emitB.u0 = 0;
        g->emitB.v0 = 0;
        g->emitB.tw = 0x80;
        g->emitB.th = 0x40;
        g->emitB.pts = g->ptsB;
        g->emitB.rots = 0;
        g->emitB.w48 = 0;
        g->emitB.radius = 15.0f;
        g->emitB.count = 0x80;
        g->emitB.nframes = 8;
        g->emitB.rate = 0;
        for (i = 0; i < g->emitB.count; i++) {
            func_001043F0(v, 8.0f);
            g->ptsB[i].x = v[0];
            g->ptsB[i].y = v[1];
            g->ptsB[i].z = v[2];
            g->ptsB[i].t = -(func_0019A5C8() % 12);
            g->ptsB[i].a = 0;
            g->ptsB[i].frame = func_0019A5C8() % 8;
        }
        g->emit.flags = 0x60000003;
        g->emit.r = 0x70;
        g->emit.g = 0x80;
        g->emit.b = 0x70;
        g->emit.a = 0x80;
        g->emit.width = 0.4f;
        g->emit.len = 22.0f;
        g->emit.u = 0;
        g->emit.v = 0;
        g->emit.w = 0x20;
        g->emit.h = 0x10;
        g->emit.u0 = 0;
        g->emit.v0 = 0;
        g->emit.tw = 0x80;
        g->emit.th = 0x40;
        g->emit.parts = g->pts;
        g->emit.radius = 10.0f;
        g->emit.count = 0x100;
        g->emit.nframes = 8;
        g->emit.rate = 0;
        { b496_01E00120(&g->emit, 0xC, 3.0f); }
        for (i = 0; i < g->emit.count; i++) {
            a = func_0019A5C8() % 0x10000;
            r = 0.1f * (f32)(func_0019A5C8() % 60);
            g->emit.parts[i].y = 0.1f * (f32)(func_0019A5C8() % 2000);
            g->emit.parts[i].z = r * func_0020B480(a);
            g->emit.parts[i].x = r * func_0020B550(a);
            g->emit.parts[i].c = 0;
        }
        g->emit2.flags = 3;
        g->emit2.r = 0x70;
        g->emit2.g = 0x80;
        g->emit2.b = 0x70;
        g->emit2.a = 0;
        g->emit2.width = 0.2f;
        g->emit2.len = 10.0f;
        g->emit2.u = 0;
        g->emit2.v = 0;
        g->emit2.w = 0x20;
        g->emit2.h = 0x10;
        g->emit2.u0 = 0;
        g->emit2.v0 = 0;
        g->emit2.tw = 0x80;
        g->emit2.th = 0x40;
        g->emit2.parts = g->pts2;
        g->emit2.radius = 10.0f;
        g->emit2.count = 0x100;
        g->emit2.nframes = 8;
        g->emit2.rate = 0;
        func_01E00120_b496((Obj_b015_01E01620 *)&g->emit2, 0xC, 3.0f);
        return 0;
    }
    if (g->frame == 70) {
        func_001F5F90(func_001F5380(), &g->v2A90);
        func_001F5620(func_001F53A0(), g->jB, &g->joint);
        func_001F5F90(func_001F5380(), &t[0]);
        func_001F5620(func_001F53A0(), g->jB, &t[1]);
        func_00103DB0(&t[0], &t[1], &g->dir);
    }
    func_001F5620(func_001F53A0(), g->jA, &g->v21E0);
    func_001F5620(func_001F53A0(), g->jA, &g->v2160);
    func_001038D0(g);
    func_001039A0(g->crd2);
    func_001038D0(&g->scale);
    func_001038D0(g->crd3);
    if (g->frame >= 0xEC) {
        func_001032C0(&g->b2AB4, 0x80, 4);
    } else {
        func_00103470(&g->b2AB4, 0x20, 4);
    }
    func_001F6D00(g->b2AB4);
    if (g->frame > 0x5B && g->frame <= 0xEB) {
        dotr_model_filter_color(func_001F5380(), g->col);
        g->col[2] = func_0019A5C8() % 128;
        g->col[1] = func_0019A5C8() % 128;
        g->col[0] = func_0019A5C8() % 64;
    }
    if (g->frame == 0xEC) {
        dotr_model_filter_color(func_001F5380(), 0);
    }
    if (g->frame == 70) {
        g->disc.radius = 6.0f;
    }
    dotr_fountain_spot(&g->disc, g->crd2 + 0x30);
    if (g->frame >= 0xEC) {
        func_00103470(&g->disc.a, 0, 0x10);
    } else {
        func_001032C0(&g->disc.a, 0xFF, 0x10);
    }
    dotr_fountain_sparks(&g->emitB, g->crd3 + 0x30);
    if (g->frame >= 0x35) {
        func_00103470(&g->emitB.a, 0, 8);
    }
    for (i = 0; i < g->emitB.count; i++) {
        if (g->ptsB[i].t >= 0) {
            func_001032C0(&g->ptsB[i].a, 0x80, 0x10);
            g->ptsB[i].x *= 0.8f;
            g->ptsB[i].y *= 0.8f;
            g->ptsB[i].z *= 0.8f;
        }
        if (g->ptsB[i].t >= 8) {
            func_001043F0(v, 8.0f);
            g->ptsB[i].x = v[0];
            g->ptsB[i].y = v[1];
            g->ptsB[i].z = v[2];
            g->ptsB[i].a = 0;
            g->ptsB[i].t = 0;
        }
    }
    dotr_fountain_lines(&g->emit, (const u8 *)&g->scale + 0x30);
    if (g->frame > 0xEC) {
        func_00103470(&g->emit.a, 0, 8);
    }
    for (i = 0; i < g->emit.count; i++) {
        if (g->pts[i].t >= 0) {
            g->pts[i].y += 4.0f;
            func_001032C0(&g->pts[i].c, 0x80, 0x10);
            if (g->pts[i].y > 200.0f) {
                a = func_0019A5C8() % 0x10000;
                r = 0.1f * (f32)(func_0019A5C8() % 60);
                g->emit.parts[i].y = 0.1f * (f32)(func_0019A5C8() % 30);
                g->emit.parts[i].z = r * func_0020B480(a);
                g->emit.parts[i].x = r * func_0020B550(a);
                g->pts[i].c = 0;
                g->pts[i].t = 0;
            }
        }
    }
    if (g->frame == 70) {
        g->emit2.a = 0x80;
    }
    dotr_fountain_lines(&g->emit2, g->crd3 + 0x30);
    if (g->frame > 0xEC) {
        func_00103470(&g->emit2.a, 0, 8);
    }
    for (i = 0; i < g->emit2.count; i++) {
        if (g->pts2[i].t >= 0) {
            if (g->frame >= 70) {
                func_001032C0(&g->pts2[i].c, 0x80, 0x10);
            }
            g->pts2[i].x *= 1.3f;
            g->pts2[i].y *= 1.3f;
            g->pts2[i].z *= 1.3f;
            if (g->pts2[i].t > 16) {
                func_001043F0(v2, 1.0f);
                g->pts2[i].y = v2[1];
                g->pts2[i].z = v2[2];
                g->pts2[i].x = v2[0];
                g->pts2[i].t = -(func_0019A5C8() % 12);
                g->pts2[i].c = 0;
            }
        }
    }
    g->frame++;
    g->count--;
    if (g->frame == 0xEC) {
        return 2;
    }
    if (g->frame == 0x51) {
        return 1;
    }
    if (g->frame >= 0x5B && g->frame <= 0xEB) {
        return 6;
    }
    if (g->count <= 0) {
        return 8;
    }
    return 0;
}
