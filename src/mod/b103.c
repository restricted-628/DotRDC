#include "common.h"
#include "dreamcast/effect_billboard.h"
#include "dreamcast/effect_spot_projection.h"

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

static s32 func_01E011A0_b103(Obj_b015_01E01620 *obj, s32 life, f32 y) {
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

static s32 func_01E020C0_b103(Trail_b025_01E01EF0 *o, Pt_b025_01E01EF0 *pts, Vec_b025_01E01EF0 *pos) {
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


/* shape b103:01E02B40 (b103), 616 insns, 1 copy: b103 scene manager: code >= 0 sets up the trail, the disc, the band
   sprite and two 128-particle emitters; else follows joints (then drifts the camera), flashes from 90 to 157, fades
   the screen from 310, draws disc/band from 146, the first emitter and trail in 292..325, the second from 292;
   returns 2/1/6/8 by tick */

typedef struct {
    f32 x, y, z;
    u8 padC[4];
    Vec4f rot;
    Vec4f pos;
    u8 pad30[0x40];
} Crd_b103_01E02B40;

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
} Spot_b103_01E02B40;

typedef struct {
    f32 x, y, z;
    u8 c;
    u8 d;
    s16 t;
} Pt_b103_01E02B40;

typedef struct {
    s32 flags;
    u8 c[4];
    f32 radius;
    s16 count;
    s16 height;
} Disc_b103_01E02B40;

typedef struct {
    s16 uv[8];
    u8 pad10[0x20];
    f32 scale;
    u8 c[4];
    s32 mode;
    u8 pad3C[0xC];
    s16 s[6];
    u8 pad54[0xC];
} Band_b103_01E02B40;

typedef struct {
    s32 tex;
    u8 pad4[4];
    f32 scale;
    u8 c[4];
    f32 x, y, z;
    u8 pad1C[4];
} Aux_b103_01E02B40;

typedef struct {
    s32 tex;
    s32 flags;
    u8 c[4];
    Pt_b103_01E02B40 *parts;
    s16 uv[8];
    f32 f20;
    f32 f24;
    f32 radius;
    s16 count;
    u8 life;
    u8 f2F;
} Emit_b103_01E02B40;

typedef struct {
    Crd_b103_01E02B40 m0;
    Spot_b103_01E02B40 trail;
    Pt_b103_01E02B40 pts[24];
    Crd_b103_01E02B40 cam1;
    Disc_b103_01E02B40 disc;
    Band_b103_01E02B40 band;
    Aux_b103_01E02B40 aux;
    Crd_b103_01E02B40 cam2;
    Crd_b103_01E02B40 cam3;
    Emit_b103_01E02B40 emit1;
    Pt_b103_01E02B40 parts1[128];
    Crd_b103_01E02B40 cam4;
    Emit_b103_01E02B40 emit2;
    Pt_b103_01E02B40 parts2[128];
    s32 timer;
    s32 t;
    s32 code;
    s32 cnt;
    s32 ja;
    s32 jb;
    u8 c[4];
    u8 pad14FC[4];
} Scene_b103_01E02B40;

static s32 func_01E02B40_b103(s32 arg0, s32 code) {
    Scene_b103_01E02B40 *g = (Scene_b103_01E02B40 *)arg0;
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
    extern void func_001036E0(void *, void *, void *);
    extern s32 func_00103DB0(void *, void *, void *);

    extern s32 func_001043F0(void *out, f32 length);
    extern s32 func_001A22C0(f32);
    extern f32 func_0020B480(s32);
    extern f32 func_0020B550(s32);
    extern s32 func_00103470(u8 *, u8, s32);

    extern s32 func_0019A5C8(void);
    Vec4f v[2];
    Vec4f p;
    s32 tx[4] = {0}; /* Material identity belongs to the resident. */
    s32 ot;
    s32 i;
    s32 r;
    s32 a;
    f32 d;

    ot = 0;
    if (code >= 0) {
        func_00195108(g, 0x1500);
        func_00103890(&g->m0);
        func_00103890(&g->cam1);
        g->cam1.x = g->cam1.y = g->cam1.z = 0.1f;
        func_00103890(&g->cam2);
        func_00103890(&g->cam3);
        func_00103890(&g->cam4);
        g->ja = func_001F5560(func_001F53A0(), 0xB, 1);
        g->jb = func_001F5560(func_001F53A0(), 0x1A, 0);
        g->timer = 0x154;
        g->t = 1;
        g->code = code;
        g->cnt = 0x12;
        g->c[2] = 0xC0;
        g->c[1] = 0x80;
        g->c[0] = 0xA0;
        g->c[3] = 0;
        g->disc.flags = 0;
        g->disc.c[2] = 0xA0;
        g->disc.c[1] = 0x60;
        g->disc.c[0] = 0x80;
        g->disc.c[3] = 0;
        g->disc.radius = 4.0f;
        g->disc.count = 0x24;
        g->disc.height = 0;
        g->band.mode = 3;
        g->band.uv[0] = 0;
        g->band.uv[1] = 0;
        g->band.uv[2] = 0x40;
        g->band.uv[3] = 0x40;
        g->band.uv[4] = 0;
        g->band.uv[5] = 0;
        g->band.uv[6] = 0x80;
        g->band.uv[7] = 0x80;
        g->band.scale = 1.0f;
        g->band.c[2] = 0x80;
        g->band.c[1] = 0x80;
        g->band.c[0] = 0x80;
        g->band.c[3] = 0;
        g->band.s[0] = 0;
        g->band.s[1] = 2;
        g->band.s[2] = 3;
        g->band.s[3] = 4;
        g->band.s[4] = 0;
        g->band.s[5] = 999;
        r = tx[0];
        g->aux.z = 0.0f;
        g->aux.y = 0.0f;
        g->aux.x = 0.0f;
        g->aux.scale = 3.0f;
        g->aux.tex = r;
        g->aux.c[2] = 0x80;
        g->aux.c[1] = 0x80;
        g->aux.c[0] = 0x80;
        g->aux.c[3] = 0x80;
        g->trail.tex = tx[0];
        g->trail.c[2] = 0x80;
        g->trail.c[1] = 0x80;
        g->trail.c[0] = 0x80;
        g->trail.c[3] = 0x50;
        g->trail.flags = 0x8003;
        g->trail.size = 20.0f;
        g->trail.uv[0] = 0x9C;
        g->trail.uv[1] = 0;
        g->trail.uv[2] = 0x40;
        g->trail.uv[3] = 0x40;
        g->trail.uv[4] = 0x9C;
        g->trail.uv[5] = 0;
        g->trail.uv[6] = 0x100;
        g->trail.uv[7] = 0x80;
        g->trail.rate = 0.1f;
        g->trail.a = 0;
        g->trail.b = 0x10;
        g->trail.c34 = 0x18;
        g->trail.count = 0;
        g->trail.e = 1;
        g->emit1.tex = tx[0];
        g->emit1.flags = 0x20000003;
        g->emit1.c[2] = 0x80;
        g->emit1.c[1] = 0x80;
        g->emit1.c[0] = 0x80;
        g->emit1.c[3] = 0x80;
        g->emit1.f20 = 0.5f;
        g->emit1.f24 = 5.0f;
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
        func_01E011A0_b103((Obj_b015_01E01620 *)&g->emit1, 0xC, 4.0f);
        g->emit2.tex = tx[0];
        g->emit2.flags = 3;
        g->emit2.c[2] = 0x80;
        g->emit2.c[1] = 0x80;
        g->emit2.c[0] = 0x80;
        g->emit2.c[3] = 0;
        g->emit2.f20 = 0.5f;
        g->emit2.f24 = 5.0f;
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
        func_01E011A0_b103((Obj_b015_01E01620 *)&g->emit2, 0xC, 4.0f);
        return 0;
    }
    func_001F5F90(func_001F5380(), &g->cam2.pos);
    if (g->t < 0x124) {
        func_001F5620(func_001F53A0(), g->ja, &v[0]);
        func_001F5620(func_001F53A0(), g->jb, &v[1]);
        func_001036E0(&v[0], &v[1], &g->cam1.pos);
    } else {
        func_00104490(&g->cam1.pos, &g->cam2.pos, g->cnt);
        if (g->cnt != 0) {
            g->cnt--;
        }
        func_01E020C0_b103((Trail_b025_01E01EF0 *)&g->trail, (Pt_b025_01E01EF0 *)g->pts,
                           (Vec_b025_01E01EF0 *)&g->cam1.pos);
    }
    func_001F5F90(func_001F53A0(), &v[0]);
    g->cam4.pos = g->cam1.pos;
    g->cam3.pos = g->cam4.pos;
    func_00103DB0(&v[0], &g->cam2.pos, &g->cam3.rot);
    func_001038D0(&g->m0);
    func_001039A0(&g->cam1);
    func_001039A0(&g->cam2);
    func_001038D0(&g->cam3);
    func_001038D0(&g->cam4);
    if (g->t >= 0x5A && g->t < 0x9E) {
        dotr_fountain_history();
    }
    if (g->t >= 0x136) {
        dotr_fountain_flash(g->c);
        if (g->t < 0x146) {
            func_001032C0(&g->c[3], 0xFF, 0x10);
        } else {
            func_00103470(&g->c[3], 0, 0x20);
        }
    }
    if (g->t > 0x91) {
        dotr_fountain_spot(&g->disc, (const u8 *)&g->cam1 + 0x30);
        dotr_fountain_band(&g->band, &g->aux, (const u8 *)&g->cam1 + 0x30);
        if (g->t < 0x124) {
            { f32 x = 1.0f; f32 h = 0.05f; func_001033D0(&g->cam1, x, h); }
            func_001032C0(&g->disc.c[3], 0xFF, 0x20);
            func_001032C0(&g->band.c[3], 0x80, 0x10);
        }
    }
    if (g->t >= 0x124 && g->t < 0x146) {
        dotr_fountain_lines(&g->emit1, (const u8 *)&g->cam3 + 0x30);
        if (g->t > 0x146) {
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
        dotr_fountain_trail(&g->trail, g->pts, (const u8 *)&g->m0 + 0x30);
        for (i = 0; i < g->trail.count; i++) {
            func_00103470(&g->pts[i].c, 0, 5);
        }
    }
    if (g->t == 0x146) {
        g->emit2.c[3] = 0x80;
        for (i = 0; i < g->emit2.count; i++) {
            g->parts2[i].c = 0x80;
        }
    }
    if (g->t >= 0x124) {
        dotr_fountain_lines(&g->emit2, (const u8 *)&g->cam4 + 0x30);
        if (g->t > 0x146) {
            func_00103470(&g->emit2.c[3], 0, 8);
        }
        for (i = 0; i < g->emit2.count; i++) {
            if (g->parts2[i].t >= 0) {
                g->parts2[i].x *= 1.4f;
                g->parts2[i].y *= 1.4f;
                g->parts2[i].z *= 1.4f;
                if (g->parts2[i].t > 8) {
                    func_001043F0(&p, 1.0f);
                    g->parts2[i].y = p.y;
                    g->parts2[i].z = p.z;
                    g->parts2[i].x = p.x;
                    g->parts2[i].t = -(func_0019A5C8() % 12);
                    g->parts2[i].c = g->emit2.c[3];
                }
            }
        }
    }
    if (g->cnt == 0) {
        func_001033D0(&g->cam1, 10.0f, 1.0f);
        func_00103470(&g->disc.c[3], 0, 0x10);
        func_00103470(&g->band.c[3], 0, 8);
        func_00103470(&g->trail.c[3], 0, 5);
    }
    g->t++;
    g->timer--;
    if (g->t == 0x146) {
        return 2;
    }
    if (g->t == 0x12C) {
        return 1;
    }
    if (g->t >= 0x136 && g->t < 0x146) {
        return 6;
    }
    if (g->timer <= 0) {
        return 8;
    }
    return 0;
}
