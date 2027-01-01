#include "common.h"
#include "dreamcast/battle_fountain.h"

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

static s32 func_01E00250_b102(Obj_b015_01E01620 *obj, s32 life, f32 y) {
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

/* shape b047:01E01170, 61 insns, 6 copies: sets up a ring: n points (at most 0x24) on the unit circle, then gives
   every item the object's alpha. */

typedef struct {
    f32 x, y;
} Pt_b047_01E01170;

typedef struct {
    u8 pad0[0xC];
    u8 a;
    u8 padD[3];
} Item_b047_01E01170;

typedef struct {
    s32 owner;
    u8 pad4[3];
    u8 a;
    u8 pad8[0x18];
    Pt_b047_01E01170 pts[0x24];
    s16 n;
    u8 pad142[6];
    Item_b047_01E01170 *items;
    s16 count;
} Obj_b047_01E01170;

static s32 func_01E01170_b102(Obj_b047_01E01170 *o, s32 owner) {
    s32 i;
    s32 ang;
    s32 step;

    o->owner = owner;
    if (o->n > 0x24) {
        o->n = 0x24;
    }
    step = 0x10000 - 0x10000 / o->n;
    for (i = 0, ang = 0; i < o->n; i++) {
        o->pts[i].x = func_0020B480(ang);
        o->pts[i].y = func_0020B550(ang);
        ang += step;
    }
    for (i = 0; i < o->count; i++) {
        o->items[i].a = o->a;
    }
    return 0;
}

/* shape b102:01E01990 (b102), 547 insns, 1 copy: b102 scene manager (b047:01E01990 form): code >= 0 sets up one beam,
   a 128-particle rising emitter and a 256-particle burst; else aims the beam between joints 3 and 2 until tick 190,
   fades, draws the beam from tick 103 (random red), the rising particles (respawned above 150, lit from 117) and the
   burst (shown from 152, grown x1.3 and respawned), returns 2/1/6/8 by tick */

typedef struct {
    u8 pad0[0x10];
    Vec4f rot;
    Vec4f pos;
    u8 pad30[0x40];
} Crd_b102_01E01990;

typedef struct {
    s32 tex;
    s32 flags;
    u8 c[4];
    u8 pad[4];
} Item_b102_01E01990;

typedef struct {
    s32 tex;
    u8 c[4];
    s32 flags;
    f32 scale;
    s16 uv[8];
    f32 pts[0x24][2];
    s16 n;
    s16 h142;
    f32 width;
    Item_b102_01E01990 *items;
    s16 count;
    s16 tick;
    f32 speed;
    u8 pad154[0xC];
} Beam_b102_01E01990;

typedef struct {
    f32 x, y, z;
    u8 c;
    u8 d;
    s16 t;
} Part_b102_01E01990;

typedef struct {
    s32 tex;
    s32 flags;
    u8 c[4];
    Part_b102_01E01990 *parts;
    s16 uv[8];
    f32 f20;
    f32 f24;
    f32 radius;
    s16 count;
    u8 b2E;
    u8 b2F;
} Emit_b102_01E01990;

typedef struct {
    Crd_b102_01E01990 crd;
    Beam_b102_01E01990 beam;
    Item_b102_01E01990 items[64];
    Crd_b102_01E01990 m;
    Emit_b102_01E01990 emit;
    Part_b102_01E01990 parts[256];
    Crd_b102_01E01990 cam;
    Emit_b102_01E01990 emit2;
    Part_b102_01E01990 parts2[256];
    s32 timer;
    s32 t;
    s32 code;
    s32 j[2];
    s32 fade;
    u8 pad2728[8];
} Scene_b102_01E01990;

static s32 func_01E01990_b102(s32 arg0, s32 code) {
    extern void func_00195108(void *, s32);
    extern void func_00103890(void *);
    extern void func_001038D0(void *);
    extern u8 *func_00207500(void);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F5560(s32, s32, s32);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_001F53C0(s32 what, s32 unit, void *out);
    extern s32 func_00103290(s32 *out, s32 id);
    extern s32 func_00103DB0(void *, void *, void *);
    extern s32 func_001043F0(void *, f32);
    extern s32 func_00103470(u8 *, u8, s32);
    extern void func_001F6D00(s32);
    extern f32 func_0020B480(s32);
    extern f32 func_0020B550(s32);
    extern s32 func_0019A5C8(void);
    Scene_b102_01E01990 *g = (Scene_b102_01E01990 *)arg0;
    Vec4f v[2];
    Vec4f p;
    s32 tex[4];
    s32 i;
    s32 a;
    f32 r;

    if (code >= 0) {
        func_00195108(g, 0x2730);
        func_00103890(&g->crd);
        func_00103890(&g->m);
        func_00103890(&g->cam);
        g->j[0] = func_001F5560(func_001F53A0(), 3, 1);
        g->j[1] = func_001F5560(func_001F53A0(), 2, 0);
        g->timer = 0x147;
        g->t = 1;
        g->code = code;
        g->fade = 0x80;
        tex[0] = 0;
        g->beam.tex = tex[0];
        g->beam.c[2] = 0x40;
        g->beam.c[1] = 0x40;
        g->beam.c[0] = 0x80;
        g->beam.c[3] = 0x80;
        g->beam.flags = 0;
        g->beam.scale = 7.0f;
        g->beam.n = 0x20;
        g->beam.h142 = 0;
        g->beam.width = 4.0f;
        g->beam.uv[0] = 0;
        g->beam.uv[1] = 0;
        g->beam.uv[2] = 0x80;
        g->beam.uv[3] = 0x80;
        g->beam.uv[4] = 0;
        g->beam.uv[5] = 0;
        g->beam.uv[6] = 0x80;
        g->beam.uv[7] = 0x80;
        g->beam.items = g->items;
        g->beam.count = 0x24;
        g->beam.tick = 0;
        g->beam.speed = 1.0f;
        func_01E01170_b102((Obj_b047_01E01170 *)&g->beam, tex[0]);
        g->emit.tex = tex[0];
        g->emit.flags = 0x60000003;
        g->emit.c[2] = 0x80;
        g->emit.c[1] = 0x80;
        g->emit.c[0] = 0x80;
        g->emit.c[3] = 0x40;
        g->emit.f20 = 2.0f;
        g->emit.f24 = 11.0f;
        g->emit.uv[0] = 0;
        g->emit.uv[1] = 0;
        g->emit.uv[2] = 0x20;
        g->emit.uv[3] = 0x40;
        g->emit.uv[4] = 0;
        g->emit.uv[5] = 0;
        g->emit.uv[6] = 0x80;
        g->emit.uv[7] = 0x80;
        g->emit.parts = g->parts;
        g->emit.radius = 10.0f;
        g->emit.count = 0x80;
        g->emit.b2E = 5;
        g->emit.b2F = 0x64;
        func_01E00250_b102((Obj_b015_01E01620 *)&g->emit, 0xC, 3.0f);
        for (i = 0; i < g->emit.count; i++) {
            a = func_0019A5C8() % 0x10000;
            r = 0.1f * (func_0019A5C8() % 60);
            g->emit.parts[i].y = 0.1f * (func_0019A5C8() % 1500);
            g->emit.parts[i].z = r * func_0020B480(a);
            g->emit.parts[i].x = r * func_0020B550(a);
            g->emit.parts[i].c = 0;
            g->emit.parts[i].d = func_0019A5C8() % 5;
        }
        g->emit2.tex = tex[0];
        g->emit2.flags = 3;
        g->emit2.c[2] = 0x80;
        g->emit2.c[1] = 0x80;
        g->emit2.c[0] = 0x80;
        g->emit2.c[3] = 0;
        g->emit2.f20 = 3.0f;
        g->emit2.f24 = 11.0f;
        g->emit2.uv[0] = 0;
        g->emit2.uv[1] = 0;
        g->emit2.uv[2] = 0x20;
        g->emit2.uv[3] = 0x40;
        g->emit2.uv[4] = 0;
        g->emit2.uv[5] = 0;
        g->emit2.uv[6] = 0x80;
        g->emit2.uv[7] = 0x80;
        g->emit2.parts = g->parts2;
        g->emit2.radius = 10.0f;
        g->emit2.count = 0x100;
        g->emit2.b2E = 5;
        g->emit2.b2F = 0x64;
        func_01E00250_b102((Obj_b015_01E01620 *)&g->emit2, 0xC, 3.0f);
        for (i = 0; i < g->emit2.count; i++) {
            g->emit2.parts[i].d = func_0019A5C8() % 5;
        }
        return 0;
    }
    if (g->t < 0xBE) {
        func_001F5620(func_001F53A0(), g->j[0], &v[0]);
        func_001F5620(func_001F53A0(), g->j[1], &v[1]);
        func_00103DB0(&v[0], &v[1], &g->m.rot);
        func_001F5620(func_001F53A0(), g->j[0], &g->m.pos);
    }
    func_001F53C0(1, func_001F5380(), &g->cam.pos);
    func_001038D0(&g->crd);
    func_001038D0(&g->m);
    func_001038D0(&g->cam);
    if (g->t < 0x136) {
        func_00103470((u8 *)&g->fade, 0x20, 4);
    } else {
        func_001032C0((u8 *)&g->fade, 0x80, 4);
    }
    func_001F6D00((u8)g->fade);
    if (g->t >= 0xBE) {
        dotr_fountain_history();
    }
    if (g->t >= 0x67) {
        g->beam.c[0] = func_0019A5C8() % 64 + 64;
        dotr_fountain_beam(&g->beam, g->m.pad30);
        if (g->t > 0x10E) {
            func_00103470(&g->beam.c[3], 0, 8);
        }
        g->beam.tick++;
    }
    dotr_fountain_lines(&g->emit, g->m.pad30);
    if (g->t > 0x10E) {
        func_00103470(&g->emit.c[3], 0, 8);
    }
    for (i = 0; i < g->emit.count; i++) {
        if (g->parts[i].t >= 0) {
            g->parts[i].y += 4.0f;
            if (g->parts[i].y > 150.0f) {
                a = func_0019A5C8() % 0x10000;
                r = 0.1f * (func_0019A5C8() % 60);
                g->emit.parts[i].y = 0.1f * (func_0019A5C8() % 30);
                g->emit.parts[i].z = r * func_0020B480(a);
                g->emit.parts[i].x = r * func_0020B550(a);
                g->parts[i].t = 0;
                if (g->t >= 0x75) {
                    g->parts[i].c = 1;
                } else {
                    g->parts[i].c = 0;
                }
            }
            if (g->parts[i].c != 0) {
                func_001032C0(&g->parts[i].c, 0x80, 0x10);
            }
        }
    }
    if (g->t == 0x98) {
        g->emit2.c[3] = 0x80;
    }
    dotr_fountain_lines(&g->emit2, g->cam.pad30);
    if (g->t > 0x136) {
        func_00103470(&g->emit2.c[3], 0, 8);
    }
    for (i = 0; i < g->emit2.count; i++) {
        if (g->parts2[i].t >= 0) {
            g->parts2[i].x *= 1.3f;
            g->parts2[i].y *= 1.3f;
            g->parts2[i].z *= 1.3f;
            if (g->parts2[i].t > 0x10) {
                func_001043F0(&p, 1.0f);
                g->parts2[i].y = p.y;
                g->parts2[i].z = p.z;
                g->parts2[i].x = p.x;
                g->parts2[i].t = -(func_0019A5C8() % 12);
                if (g->t >= 0x98) {
                    g->parts2[i].c = 0x80;
                } else {
                    g->parts2[i].c = 0;
                }
            }
        }
    }
    g->t++;
    g->timer--;
    if (g->t == 0x136) {
        return 2;
    }
    if (g->t == 0x8E) {
        return 1;
    }
    if (g->t >= 0x98 && g->t < 0x136) {
        return 6;
    }
    if (g->timer <= 0) {
        return 8;
    }
    return 0;
}
