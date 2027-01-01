#include "common.h"
#include "dreamcast/effect_billboard.h"
#include "dreamcast/effect_spot_projection.h"

/* Native entries for the private EE jumps and handler addresses in this overlay. */
static s32 func_01E011A0_b419(void *raw_obj, s32 life, f32 y);
#define b419_01E011A0 func_01E011A0_b419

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

static s32 func_01E011A0_b419(void *raw_obj, s32 life, f32 y) {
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


typedef struct {
    f32 x, y, z;
    u8 c;
    u8 d;
    s16 e;
} Pt_b025_01E01EF0;

typedef struct {
    f32 x, y, z, w;
} Vec_b025_01E01EF0;

typedef struct {
    u8 pad00[7];
    u8 col;
    u8 pad08[0x2E];
    s16 life;
    s16 max;
    s16 used;
} Trail_b025_01E01EF0;

static s32 func_01E020C0_b419(Trail_b025_01E01EF0 *o, Pt_b025_01E01EF0 *pts, Vec_b025_01E01EF0 *pos) {
    s32 k;

    if (o->used <= o->max - 1) {
        o->used++;
    }
    for (k = o->used; k > -1; k--) {
        if (pts[k].e > o->life) {
            o->used = k;
        }
    }
    for (k = o->used; k > 0; k--) {
        pts[k].x = pts[k - 1].x;
        pts[k].y = pts[k - 1].y;
        pts[k].z = pts[k - 1].z;
        pts[k].d = pts[k - 1].d;
        pts[k].e = pts[k - 1].e;
        pts[k].c = pts[k - 1].c;
    }
    pts[0].x = pos->x;
    pts[0].y = pos->y;
    pts[0].z = pos->z;
    pts[0].d = 0;
    pts[0].e = 0;
    pts[0].c = o->col;
    return 0;
}


/* shape b419:01E02B40 (b419), 811 insns, 1 copy: b419 scene manager (b103:01E02B40's form): code >= 0 sets up two
   trails, two discs/band sprites and two 128-particle emitters; else follows joint 0x35 (each side shifted by 8 on
   x), trails from 0x66/0x7A, flashes from 0x98, draws discs/bands from 0x65/0x79, emitters and trails until 0xA2;
   returns 2/1/6/8 by tick */

typedef struct {
    f32 x, y, z;
    u8 padC[4];
    Vec4f rot;
    Vec4f pos;
    u8 pad30[0x40];
} Crd_b419_01E02B40;

typedef struct {
    s32 tex;
    u8 c[4];
    s32 flags;
    f32 size;
    s16 uv[8];
    u8 pad20[0x10];
    f32 rate;
    s16 a;
    s16 b;
    s16 c34;
    s16 count;
    s16 e;
    u8 pad3E[2];
} Spot_b419_01E02B40;

typedef struct {
    f32 x, y, z;
    u8 c;
    u8 d;
    s16 t;
} Pt_b419_01E02B40;

typedef struct {
    s32 flags;
    u8 c[4];
    f32 radius;
    s16 count;
    s16 height;
} Disc_b419_01E02B40;

typedef struct {
    s16 uv[8];
    u8 pad10[0x20];
    f32 scale;
    u8 c[4];
    s32 mode;
    u8 pad3C[0xC];
    s16 s[6];
    u8 pad54[0xC];
} Band_b419_01E02B40;

typedef struct {
    s32 tex;
    u8 pad4[4];
    f32 scale;
    u8 c[4];
    f32 x, y, z;
    u8 pad1C[4];
} Aux_b419_01E02B40;

typedef struct {
    s32 tex;
    s32 flags;
    u8 c[4];
    Pt_b419_01E02B40 *parts;
    s16 uv[8];
    f32 f20;
    f32 f24;
    f32 radius;
    s16 count;
    u8 life;
    u8 f2F;
} Emit_b419_01E02B40;

typedef struct {
    Crd_b419_01E02B40 m0;
    Spot_b419_01E02B40 trail1;
    Pt_b419_01E02B40 pts1[24];
    Spot_b419_01E02B40 trail2;
    Pt_b419_01E02B40 pts2[24];
    Crd_b419_01E02B40 cam1;
    Disc_b419_01E02B40 disc1;
    Band_b419_01E02B40 band1;
    Aux_b419_01E02B40 aux1;
    Crd_b419_01E02B40 cam2;
    Disc_b419_01E02B40 disc2;
    Band_b419_01E02B40 band2;
    Aux_b419_01E02B40 aux2;
    Crd_b419_01E02B40 cam3;
    Crd_b419_01E02B40 cam4;
    Crd_b419_01E02B40 cam5;
    Emit_b419_01E02B40 emit1;
    Pt_b419_01E02B40 parts1[128];
    Crd_b419_01E02B40 cam6;
    Emit_b419_01E02B40 emit2;
    Pt_b419_01E02B40 parts2[128];
    s32 timer;
    s32 t;
    s32 code;
    s32 cnt1;
    s32 cnt2;
    s32 ja;
    s32 jb;
    u8 c[4];
} Scene_b419_01E02B40;

static s32 func_01E02B40_b419(s32 arg0, s32 code) {
    Scene_b419_01E02B40 *g = (Scene_b419_01E02B40 *)arg0;
    extern u8 *func_00207500(void);
    extern void func_00195108(void *, s32);
    extern void func_00103890(void *);
    extern void func_001038D0(void *);
    extern s32 func_001039A0(void *obj);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F5560(s32, s32, s32);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_001F5F90(s32, void *);
    extern s32 func_00103290(s32 *out, s32 id);
    extern s32 func_00103DB0(void *, void *, void *);

    extern s32 func_001A22C0(f32);
    extern f32 func_0020B480(s32);
    extern f32 func_0020B550(s32);
    extern s32 func_00103470(u8 *, u8, s32);

    extern s32 func_0019A5C8(void);
    Vec4f v[2];
    s32 tx[4] = {0}; /* Material identity belongs to the resident. */
    s32 ot;
    s32 i;
    s32 r;
    s32 a;
    f32 d;

    ot = 0;
    if (code >= 0) {
        func_00195108(g, 0x1830);
        func_00103890(&g->m0);
        func_00103890(&g->cam1);
        func_00103890(&g->cam2);
        func_00103890(&g->cam3);
        func_00103890(&g->cam4);
        func_00103890(&g->cam5);
        func_00103890(&g->cam6);
        g->ja = func_001F5560(func_001F53A0(), 0x35, 1);
        g->jb = func_001F5560(func_001F53A0(), 0x34, 0);
        g->timer = 0xB4;
        g->t = 1;
        g->code = code;
        g->cnt1 = 0x1E;
        g->cnt2 = 0x1E;
        g->c[2] = 0xE0;
        g->c[1] = 0xB0;
        g->c[0] = 0x70;
        g->c[3] = 0;
        g->disc1.flags = 0;
        g->disc1.c[2] = 0xE0;
        g->disc1.c[1] = 0xB0;
        g->disc1.c[0] = 0x70;
        g->disc1.c[3] = 0xFF;
        g->disc1.radius = 4.0f;
        g->disc1.count = 0x24;
        g->disc1.height = 0;
        g->disc2.flags = 0;
        g->disc2.c[2] = 0xE0;
        g->disc2.c[1] = 0xB0;
        g->disc2.c[0] = 0x70;
        g->disc2.c[3] = 0xFF;
        g->disc2.radius = 4.0f;
        g->disc2.count = 0x24;
        g->disc2.height = 0;
        g->band1.mode = 3;
        g->band1.uv[0] = 0;
        g->band1.uv[1] = 0;
        g->band1.uv[2] = 0x40;
        g->band1.uv[3] = 0x40;
        g->band1.uv[4] = 0;
        g->band1.uv[5] = 0;
        g->band1.uv[6] = 0x80;
        g->band1.uv[7] = 0x80;
        g->band1.scale = 1.0f;
        g->band1.c[2] = 0x80;
        g->band1.c[1] = 0x80;
        g->band1.c[0] = 0x80;
        g->band1.c[3] = 0x80;
        g->band1.s[0] = 0;
        g->band1.s[1] = 2;
        g->band1.s[2] = 3;
        g->band1.s[3] = 4;
        g->band1.s[4] = 0;
        g->band1.s[5] = 999;
        r = tx[0];
        g->aux1.z = 0.0f;
        g->aux1.y = 0.0f;
        g->aux1.x = 0.0f;
        g->aux1.scale = 3.0f;
        g->aux1.tex = r;
        g->aux1.c[2] = 0x80;
        g->aux1.c[1] = 0x80;
        g->aux1.c[0] = 0x80;
        g->aux1.c[3] = 0x80;
        g->band2.mode = 3;
        g->band2.uv[0] = 0;
        g->band2.uv[1] = 0;
        g->band2.uv[2] = 0x40;
        g->band2.uv[3] = 0x40;
        g->band2.uv[4] = 0;
        g->band2.uv[5] = 0;
        g->band2.uv[6] = 0x80;
        g->band2.uv[7] = 0x80;
        g->band2.scale = 1.0f;
        g->band2.c[2] = 0x80;
        g->band2.c[1] = 0x80;
        g->band2.c[0] = 0x80;
        g->band2.c[3] = 0x80;
        g->band2.s[0] = 0;
        g->band2.s[1] = 2;
        g->band2.s[2] = 3;
        g->band2.s[3] = 4;
        g->band2.s[4] = 0;
        g->band2.s[5] = 999;
        r = tx[0];
        g->aux2.z = 0.0f;
        g->aux2.y = 0.0f;
        g->aux2.x = 0.0f;
        g->aux2.scale = 3.0f;
        g->aux2.tex = r;
        g->aux2.c[2] = 0x80;
        g->aux2.c[1] = 0x80;
        g->aux2.c[0] = 0x80;
        g->aux2.c[3] = 0x80;
        g->trail1.tex = tx[0];
        g->trail1.c[2] = 0x80;
        g->trail1.c[1] = 0x80;
        g->trail1.c[0] = 0x80;
        g->trail1.c[3] = 0x80;
        g->trail1.flags = 0x8003;
        g->trail1.size = 20.0f;
        g->trail1.uv[0] = 0x60;
        g->trail1.uv[1] = 0;
        g->trail1.uv[2] = 0x20;
        g->trail1.uv[3] = 0x20;
        g->trail1.uv[4] = 0x60;
        g->trail1.uv[5] = 0;
        g->trail1.uv[6] = 0x80;
        g->trail1.uv[7] = 0x40;
        g->trail1.rate = 0.05f;
        g->trail1.a = 0;
        g->trail1.b = 0x10;
        g->trail1.c34 = 0x18;
        g->trail1.count = 0;
        g->trail1.e = 1;
        g->trail2.tex = tx[0];
        g->trail2.c[2] = 0x80;
        g->trail2.c[1] = 0x80;
        g->trail2.c[0] = 0x80;
        g->trail2.c[3] = 0x80;
        g->trail2.flags = 0x8003;
        g->trail2.size = 20.0f;
        g->trail2.uv[0] = 0x60;
        g->trail2.uv[1] = 0;
        g->trail2.uv[2] = 0x20;
        g->trail2.uv[3] = 0x20;
        g->trail2.uv[4] = 0x60;
        g->trail2.uv[5] = 0;
        g->trail2.uv[6] = 0x80;
        g->trail2.uv[7] = 0x40;
        g->trail2.rate = 0.05f;
        g->trail2.a = 0;
        g->trail2.b = 0x10;
        g->trail2.c34 = 0x18;
        g->trail2.count = 0;
        g->trail2.e = 1;
        g->emit1.tex = tx[0];
        g->emit1.flags = 0x20000003;
        g->emit1.c[2] = 0x80;
        g->emit1.c[1] = 0x80;
        g->emit1.c[0] = 0x80;
        g->emit1.c[3] = 0x80;
        g->emit1.f20 = 0.3f;
        g->emit1.f24 = 10.0f;
        g->emit1.uv[0] = 0;
        g->emit1.uv[1] = 0;
        g->emit1.uv[2] = 0x20;
        g->emit1.uv[3] = 0x20;
        g->emit1.uv[4] = 0;
        g->emit1.uv[5] = 0;
        g->emit1.uv[6] = 0x80;
        g->emit1.uv[7] = 0x40;
        g->emit1.parts = g->parts1;
        g->emit1.radius = 5.0f;
        g->emit1.count = 0x80;
        g->emit1.life = 8;
        g->emit1.f2F = 0;
        { b419_01E011A0(&g->emit1, 0xC, 4.0f); }
        g->emit2.tex = tx[0];
        g->emit2.flags = 0x20000003;
        g->emit2.c[2] = 0x80;
        g->emit2.c[1] = 0x80;
        g->emit2.c[0] = 0x80;
        g->emit2.c[3] = 0x80;
        g->emit2.f20 = 0.3f;
        g->emit2.f24 = 10.0f;
        g->emit2.uv[0] = 0;
        g->emit2.uv[1] = 0;
        g->emit2.uv[2] = 0x20;
        g->emit2.uv[3] = 0x20;
        g->emit2.uv[4] = 0;
        g->emit2.uv[5] = 0;
        g->emit2.uv[6] = 0x80;
        g->emit2.uv[7] = 0x40;
        g->emit2.parts = g->parts2;
        g->emit2.radius = 5.0f;
        g->emit2.count = 0x80;
        g->emit2.life = 8;
        g->emit2.f2F = 0;
        { f32 y; y = 4.0f; func_01E011A0_b419((Obj_b015_01E01620 *)&g->emit2, 0xC, y); }
        return 0;
    }
    func_001F5F90(func_001F5380(), &g->cam3.pos);
    func_001F5F90(func_001F5380(), &g->cam4.pos);
    if (g->cam3.pos.z < 0.0f) {
        f32 e = 8.0f;
        g->cam3.pos.x += e;
        g->cam4.pos.x -= e;
    } else {
        f32 e = 8.0f;
        g->cam3.pos.x -= e;
        g->cam4.pos.x += e;
    }
    if (g->t < 0x66) {
        func_001F5620(func_001F53A0(), g->ja, &g->cam1.pos);
    } else {
        func_00104490(&g->cam1.pos, &g->cam3.pos, g->cnt1);
        if (g->cnt1 != 0) {
            g->cnt1--;
        }
        func_01E020C0_b419((Trail_b025_01E01EF0 *)&g->trail1, (Pt_b025_01E01EF0 *)g->pts1,
                           (Vec_b025_01E01EF0 *)&g->cam1.pos);
    }
    if (g->t < 0x7A) {
        func_001F5620(func_001F53A0(), g->ja, &g->cam2.pos);
    } else {
        func_00104490(&g->cam2.pos, &g->cam4.pos, g->cnt2);
        if (g->cnt2 != 0) {
            g->cnt2--;
        }
        func_01E020C0_b419((Trail_b025_01E01EF0 *)&g->trail2, (Pt_b025_01E01EF0 *)g->pts2,
                           (Vec_b025_01E01EF0 *)&g->cam2.pos);
    }
    func_001F5F90(func_001F53A0(), &v[0]);
    g->cam5.pos = g->cam1.pos;
    func_00103DB0(&v[0], &g->cam3.pos, &g->cam5.rot);
    func_001F5F90(func_001F53A0(), &v[1]);
    g->cam6.pos = g->cam2.pos;
    func_00103DB0(&v[1], &g->cam4.pos, &g->cam6.rot);
    func_001038D0(&g->m0);
    func_001039A0(&g->cam1);
    func_001039A0(&g->cam2);
    func_001039A0(&g->cam3);
    func_001039A0(&g->cam4);
    func_001038D0(&g->cam5);
    func_001038D0(&g->cam6);
    if (g->t >= 0x66) {
        dotr_fountain_history();
    }
    if (g->t >= 0x98) {
        dotr_fountain_flash(g->c);
        if (g->t < 0xA2) {
            func_001032C0(&g->c[3], 0xFF, 0x10);
        } else {
            func_00103470(&g->c[3], 0, 0x10);
        }
    }
    if (g->t >= 0x65) {
        dotr_fountain_spot(&g->disc1, (const u8 *)&g->cam1 + 0x30);
        dotr_fountain_band(&g->band1, &g->aux1, (const u8 *)&g->cam1 + 0x30);
        if (g->t >= 0x84) {
            { f32 x = 5.0f; f32 h = 0.2f; func_001033D0(&g->cam1, x, h); }
            func_00103470(&g->disc1.c[3], 0, 0x10);
            func_00103470(&g->band1.c[3], 0, 8);
        }
    }
    if (g->t >= 0x79) {
        dotr_fountain_spot(&g->disc2, (const u8 *)&g->cam2 + 0x30);
        dotr_fountain_band(&g->band2, &g->aux2, (const u8 *)&g->cam2 + 0x30);
        if (g->t >= 0x98) {
            { f32 x; f32 h; h = 0.2f; x = 5.0f; func_001033D0(&g->cam2, x, h); }
            func_00103470(&g->disc2.c[3], 0, 0x10);
            func_00103470(&g->band2.c[3], 0, 8);
        }
    }
    if (g->t >= 0x66 && g->t < 0xA2) {
        dotr_fountain_lines(&g->emit1, (const u8 *)&g->cam5 + 0x30);
        if (g->t > 0x84) {
            func_00103470(&g->emit1.c[3], 0, 8);
        }
        for (i = 0; i < g->emit1.count; i++) {
            if (g->parts1[i].t >= 0) {
                g->parts1[i].x *= 1.2f;
                g->parts1[i].y *= 1.2f;
                g->parts1[i].z *= 1.2f;
                if (g->parts1[i].y > 30.0f) {
                    r = func_001A22C0(10.0f * g->emit1.radius);
                    a = func_0019A5C8() % 0x10000;
                    d = 0.1f * (f32)(func_0019A5C8() % r);
                    g->parts1[i].y = 4.0f;
                    g->parts1[i].z = d * func_0020B480(a);
                    g->parts1[i].x = d * func_0020B550(a);
                    g->parts1[i].t = -(func_0019A5C8() % 12);
                }
            }
        }
        dotr_fountain_trail(&g->trail1, g->pts1, (const u8 *)&g->m0 + 0x30);
        for (i = 0; i < g->trail1.count; i++) {
            func_00103470(&g->pts1[i].c, 0, 8);
        }
    }
    if (g->t >= 0x7A && g->t < 0xA2) {
        dotr_fountain_lines(&g->emit2, (const u8 *)&g->cam6 + 0x30);
        if (g->t > 0x98) {
            func_00103470(&g->emit2.c[3], 0, 8);
        }
        for (i = 0; i < g->emit2.count; i++) {
            if (g->parts2[i].t >= 0) {
                g->parts2[i].x *= 1.2f;
                g->parts2[i].y *= 1.2f;
                g->parts2[i].z *= 1.2f;
                if (g->parts2[i].y > 30.0f) {
                    r = func_001A22C0(10.0f * g->emit2.radius);
                    a = func_0019A5C8() % 0x10000;
                    d = 0.1f * (f32)(func_0019A5C8() % r);
                    g->parts2[i].y = 4.0f;
                    g->parts2[i].z = d * func_0020B480(a);
                    g->parts2[i].x = d * func_0020B550(a);
                    g->parts2[i].t = -(func_0019A5C8() % 12);
                }
            }
        }
        dotr_fountain_trail(&g->trail2, g->pts2, (const u8 *)&g->m0 + 0x30);
        for (i = 0; i < g->trail2.count; i++) {
            func_00103470(&g->pts2[i].c, 0, 3);
        }
    }
    if (g->cnt1 == 0) {
        { f32 x = 10.0f; f32 h = 1.0f; func_001033D0(&g->cam1, x, h); }
        func_00103470(&g->disc1.c[3], 0, 0x10);
        func_00103470(&g->band1.c[3], 0, 8);
        func_00103470(&g->trail1.c[3], 0, 5);
    }
    if (g->cnt2 == 0) {
        func_001033D0(&g->cam2, 10.0f, 1.0f);
        func_00103470(&g->disc2.c[3], 0, 0x10);
        func_00103470(&g->band2.c[3], 0, 8);
        func_00103470(&g->trail2.c[3], 0, 5);
    }
    g->t++;
    g->timer--;
    if (g->t == 0xA2) {
        return 2;
    }
    if (g->t == 0x7A) {
        return 1;
    }
    if (g->t >= 0x84 && g->t < 0xA2) {
        return 6;
    }
    if (g->timer <= 0) {
        return 8;
    }
    return 0;
}
