#include "common.h"
#include "dreamcast/battle_fountain.h"

/* Module-private calls and slot addresses target this overlay's own functions. */
extern s32 b047_01E00410(s32, void *, void *) __asm__("_func_01E00410_b047");
extern s32 b047_01E01270(s32, void *, void *) __asm__("_func_01E01270_b047");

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

static s32 func_01E00250_b047(Obj_b015_01E01620 *obj, s32 life, f32 y) {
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

static s32 func_01E01170_b047(Obj_b047_01E01170 *o, s32 owner) {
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

/* shape b047:01E01990 (b047), 429 insns, 1 copy: b047 scene manager: code >= 0 sets up three beams between joint
   pairs and a 256-particle emitter; else aims the beams, fades in, draws them (random blue from tick 58, faded past
   170) and the emitter (shown from 82, particles grown x1.3 and respawned), returns 2/1/6/8 by tick */

typedef struct {
    u8 pad0[0x10];
    Vec4f rot;
    Vec4f pos;
    u8 pad30[0x40];
} Crd_b047_01E01990;

typedef struct {
    s32 tex;
    s32 flags;
    u8 c[4];
    u8 pad[4];
} Item_b047_01E01990;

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
    Item_b047_01E01990 *items;
    s16 count;
    s16 tick;
    f32 speed;
    u8 pad154[0xC];
} Beam_b047_01E01990;

typedef struct {
    f32 x, y, z;
    u8 c;
    u8 d;
    s16 t;
} Part_b047_01E01990;

typedef struct {
    s32 tex;
    s32 flags;
    u8 c[4];
    Part_b047_01E01990 *parts;
    s16 uv[8];
    f32 f20;
    f32 f24;
    f32 radius;
    s16 count;
    u8 b2E;
    u8 b2F;
} Emit_b047_01E01990;

typedef struct {
    Crd_b047_01E01990 crd;
    Crd_b047_01E01990 m[3];
    Beam_b047_01E01990 beam[3];
    Item_b047_01E01990 items[3][64];
    Crd_b047_01E01990 cam;
    Emit_b047_01E01990 emit;
    Part_b047_01E01990 parts[256];
    s32 timer;
    s32 t;
    s32 code;
    s32 j[6];
    s32 fade;
    u8 pad22A8[8];
} Scene_b047_01E01990;

static s32 func_01E01990_b047(s32 arg0, s32 code) {
    extern void func_00195108(void *, s32);
    extern void func_00103890(void *);
    extern void func_001038D0(void *);
    extern u8 *func_00207500(void);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F5560(s32, s32, s32);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_001F53C0(s32 what, s32 unit, void *out);
    extern s32 func_00103260(s32 *out, s32 id);
    extern s32 func_00103290(s32 *out, s32 id);
    extern s32 func_00103DB0(void *, void *, void *);
    extern s32 func_001043F0(void *, f32);
    extern s32 func_00103470(u8 *, u8, s32);
    extern void func_001F6D00(s32);

    extern s32 func_0019A5C8(void);


    Scene_b047_01E01990 *g = (Scene_b047_01E01990 *)arg0;
    Vec4f v[2];
    Vec4f p;
    s32 tex[2];
    u8 col[8];
    s32 i;

    if (code >= 0) {
        func_00195108(g, 0x22B0);
        func_00103890(&g->crd);
        for (i = 0; i < 3; i++) {
            func_00103890(&g->m[i]);
        }
        func_00103890(&g->cam);
        g->j[0] = func_001F5560(func_001F53A0(), 8, 1);
        g->j[1] = func_001F5560(func_001F53A0(), 9, 0);
        g->j[2] = func_001F5560(func_001F53A0(), 0xA, 0);
        g->j[3] = func_001F5560(func_001F53A0(), 3, 0);
        g->j[4] = func_001F5560(func_001F53A0(), 4, 0);
        g->j[5] = func_001F5560(func_001F53A0(), 5, 0);
        g->timer = 0xBE;
        g->t = 1;
        g->code = code;
        g->fade = 0x80;
        tex[0] = 0;
        g->beam[0].items = g->items[0];
        g->beam[1].items = g->items[1];
        g->beam[2].items = g->items[2];
        for (i = 0; i < 3; i++) {
            g->beam[i].tex = tex[0];
            g->beam[i].c[2] = 0x80;
            g->beam[i].c[1] = 0x80;
            g->beam[i].c[0] = 0x80;
            g->beam[i].c[3] = 0x80;
            g->beam[i].flags = 0x8000;
            g->beam[i].scale = 1.0f;
            g->beam[i].n = 0x20;
            g->beam[i].h142 = 0;
            g->beam[i].width = 5.0f;
            g->beam[i].uv[0] = 0;
            g->beam[i].uv[1] = 0;
            g->beam[i].uv[2] = 0x80;
            g->beam[i].uv[3] = 0x80;
            g->beam[i].uv[4] = 0;
            g->beam[i].uv[5] = 0;
            g->beam[i].uv[6] = 0x80;
            g->beam[i].uv[7] = 0x80;
            g->beam[i].count = 0x14;
            g->beam[i].tick = 0;
            g->beam[i].speed = 0.1f;
            func_01E01170_b047((Obj_b047_01E01170 *)&g->beam[i], tex[0]);
        }
        g->emit.tex = tex[0];
        g->emit.flags = 3;
        g->emit.c[2] = 0x80;
        g->emit.c[1] = 0x70;
        g->emit.c[0] = 0x40;
        g->emit.c[3] = 0;
        g->emit.f20 = 0.3f;
        g->emit.f24 = 11.0f;
        g->emit.uv[0] = 0xB0;
        g->emit.uv[1] = 0x60;
        g->emit.uv[2] = 0x20;
        g->emit.uv[3] = 0x20;
        g->emit.uv[4] = 0xB0;
        g->emit.uv[5] = 0x60;
        g->emit.uv[6] = 0x100;
        g->emit.uv[7] = 0x100;
        g->emit.parts = g->parts;
        g->emit.radius = 10.0f;
        g->emit.count = 0x100;
        g->emit.b2E = 1;
        g->emit.b2F = 0;
        func_01E00250_b047((Obj_b015_01E01620 *)&g->emit, 0xC, 3.0f);
        return 0;
    }
    for (i = 0; i < 3; i++) {
        func_001F5620(func_001F53A0(), g->j[i], &v[0]);
        func_001F5620(func_001F53A0(), g->j[i + 3], &v[1]);
        func_00103DB0(&v[0], &v[1], &g->m[i].rot);
        func_001F5620(func_001F53A0(), g->j[i], &g->m[i].pos);
        if (g->t >= 100) {
            g->m[i].pos.z = 0.0f;
            g->m[i].pos.y -= 25.0f;
            g->beam[i].speed = 0.5f;
        }
    }
    func_001F53C0(1, func_001F5380(), &g->cam.pos);
    func_001038D0(&g->crd);
    for (i = 0; i < 3; i++) {
        func_001038D0(&g->m[i]);
    }
    func_001038D0(&g->cam);
    if (g->t < 0xAA) {
        func_00103470((u8 *)&g->fade, 0x20, 4);
    } else {
        func_001032C0((u8 *)&g->fade, 0x80, 4);
    }
    func_001F6D00((u8)g->fade);
    if (g->t >= 0x3A) {
        dotr_fountain_history();
    }
    if (g->t < 100) {
        i = func_001F53A0();
        col[4] = 0x80;
        col[5] = 0x80;
        col[6] = 0x80;
        col[3] = 0x80;
        col[0] = 0x80;
        col[1] = 0x80;
        col[2] = 0x80;
        col[7] = 0;
        dotr_motion_blur_colors(i, 3, 0, col, &col[4], 0);
    }
    if (g->t >= 0x3A) {
        for (i = 0; i < 3; i++) {
            g->beam[i].c[0] = func_0019A5C8() % 64 + 64;
            dotr_fountain_beam(&g->beam[i], g->m[i].pad30);
            if (g->t > 0xAA) {
                func_00103470(&g->beam[i].c[3], 0, 8);
            }
            g->beam[i].tick++;
        }
    }
    if (g->t == 0x52) {
        g->emit.c[3] = 0x80;
    }
    dotr_fountain_lines(&g->emit, g->cam.pad30);
    if (g->t > 0xAA) {
        func_00103470(&g->emit.c[3], 0, 8);
    }
    for (i = 0; i < g->emit.count; i++) {
        if (g->parts[i].t >= 0) {
            g->parts[i].x *= 1.3f;
            g->parts[i].y *= 1.3f;
            g->parts[i].z *= 1.3f;
            if (g->parts[i].t > 0x10) {
                func_001043F0(&p, 1.0f);
                g->parts[i].y = p.y;
                g->parts[i].z = p.z;
                g->parts[i].x = p.x;
                g->parts[i].t = -(func_0019A5C8() % 12);
                if (g->t >= 0x52) {
                    g->parts[i].c = 0x80;
                } else {
                    g->parts[i].c = 0;
                }
            }
        }
    }
    g->t++;
    g->timer--;
    if (g->t == 0xAA) {
        return 2;
    }
    if (g->t == 0x48) {
        return 1;
    }
    if (g->t >= 0x52 && g->t < 0xAA) {
        return 6;
    }
    if (g->timer <= 0) {
        return 8;
    }
    return 0;
}
