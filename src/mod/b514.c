#include "common.h"

#include "dreamcast/battle_emitter.h"
typedef struct { u8 b, g, r, a; } Src_b000_01E01140;

typedef struct {
    f32 x, y, z;
    u8 a;
    u8 frame;
    s16 t;
} Pt_b000_01E01140;

typedef struct {
    void *texture;
    s32 flags;
    Src_b000_01E01140 color;
    f32 size;
    u8 pad10[0x10];
    Vec4f rot;
    union {
        struct {
            s16 u, v, w, h;
            s16 u0, v0, tw, th;
        } i;
        struct {
            f32 s, t, w, h;
        } f;
    } r;
    Pt_b000_01E01140 *pts;
    Vec4f *rots;
    u8 pad48[4];
    f32 radius;
    f32 grow;
    f32 amp;
    s16 freq;
    s16 count;
    s16 nframes;
    s16 rate;
} Emit_b000_01E01140;

typedef struct {
    u8 pad[0x30];
    f32 view[1];
} Cam_b000_01E01140;

/* shape b514:01E01A10 (b514), 516 insns, 1 copy: b514 scene manager: setup (three joints, a 32-sparkle emitter and a
   128-point rising ring), then the sparkles fade (out over frames 0x89-0xC0 and past 0x120) and respawn, the ring
   points climb and spread in three speeds and respawn on a random angle; b227:01E01A10 with other timings and colours
   */

typedef struct {
    u8 pad[0x10];
    Vec4f rot;
    Vec4f pos;
    u8 pad30[0x40];
} Crd_b514_01E01A10;

typedef struct {
    u8 crd[0x70];
    Crd_b514_01E01A10 m;
    Emit_b000_01E01140 ring;
    Pt_b000_01E01140 rpts[0x80];
    Vec4f rrots[0x80];
    Crd_b514_01E01A10 cam;
    Emit_b000_01E01140 emit;
    Pt_b000_01E01140 pts[32];
    s32 timer;
    s32 t;
    s32 code;
    s32 j[3];
    u8 pad1428[8];
} Scene_b514_01E01A10;

static s32 func_01E01A10_b514(s32 arg0, s32 code) {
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
    extern f32 func_0020B480(s32);
    extern f32 func_0020B550(s32);
    extern s32 func_0019A5C8(void);
    Scene_b514_01E01A10 *g = (Scene_b514_01E01A10 *)arg0;
    s32 ot;
    Vec4f p;
    Vec4f v[2];
    s32 tex[4];
    s32 i;
    s32 a;

    if (code >= 0) {
        func_00195108(g, 0x1430);
        func_00103890(g);
        func_00103890(&g->m);
        func_00103890(&g->cam);
        g->j[0] = func_001F5560(func_001F53A0(), 2, 1);
        g->j[1] = func_001F5560(func_001F53A0(), 9, 0);
        g->j[2] = func_001F5560(func_001F53A0(), 3, 0);
        g->timer = 0x136;
        g->t = 1;
        g->code = code;
        g->emit.flags = 0x48081003;
        g->emit.color.r = 0x80;
        g->emit.color.g = 0x80;
        g->emit.color.b = 0x80;
        g->emit.color.a = 0x80;
        g->emit.size = 20.0f;
        g->emit.rot.x = 0.0f;
        g->emit.rot.y = 0.0f;
        g->emit.rot.z = 0.0f;
        g->emit.r.i.u = 0;
        g->emit.r.i.v = 0;
        g->emit.r.i.w = 0x20;
        g->emit.r.i.h = 0x20;
        g->emit.r.i.u0 = 0;
        g->emit.r.i.v0 = 0;
        g->emit.r.i.tw = 0x80;
        g->emit.r.i.th = 0x40;
        g->emit.pts = g->pts;
        g->emit.rots = NULL;
        *(s32 *)g->emit.pad48 = 0;
        g->emit.radius = 15.0f;
        g->emit.grow = 10.0f;
        g->emit.count = 0x20;
        g->emit.nframes = 8;
        g->emit.rate = 0x10;
        for (i = 0; i < g->emit.count; i++) {
            func_001043F0(&p, 10.0f);
            g->pts[i].x = p.x;
            g->pts[i].y = p.y;
            g->pts[i].z = p.z;
            g->pts[i].t = -(func_0019A5C8() % 12);
            g->pts[i].a = 0x80;
            g->pts[i].frame = func_0019A5C8() % 8;
        }
        g->ring.flags = 0xF8000003;
        g->ring.color.r = 0x80;
        g->ring.color.g = 0x80;
        g->ring.color.b = 0x80;
        g->ring.color.a = 0;
        g->ring.size = 5.0f;
        g->ring.rot.x = 0.0f;
        g->ring.rot.y = 0.0f;
        g->ring.rot.z = 0.0f;
        g->ring.r.i.u = 0;
        g->ring.r.i.v = 0;
        g->ring.r.i.w = 0x40;
        g->ring.r.i.h = 0x40;
        g->ring.r.i.u0 = 0;
        g->ring.r.i.v0 = 0;
        g->ring.r.i.tw = 0x100;
        g->ring.r.i.th = 0x40;
        g->ring.pts = g->rpts;
        g->ring.rots = g->rrots;
        *(s32 *)g->ring.pad48 = 0;
        g->ring.radius = 3.0f;
        g->ring.grow = 0.5f;
        g->ring.count = 0x80;
        g->ring.nframes = 4;
        g->ring.rate = 0;
        for (i = 0; i < g->ring.count; i++) {
            a = func_0019A5C8() % 0x10000;
            g->rpts[i].y = func_0019A5C8() % 20;
            g->rpts[i].z = g->ring.radius * func_0020B480(a);
            g->rpts[i].x = g->ring.radius * func_0020B550(a);
            g->rpts[i].t = -(func_0019A5C8() % 20);
            g->rpts[i].a = 0;
            g->rpts[i].frame = 0;
        }
        return 0;
    }
    func_001F5620(func_001F53A0(), g->j[0], &v[0]);
    func_001F5620(func_001F53A0(), g->j[1], &v[1]);
    func_001F5620(func_001F53A0(), g->j[1], &g->m.pos);
    func_00103DB0(&v[0], &v[1], &g->m.rot);
    if (g->t >= 0xC0) {
        func_001F53C0(1, func_001F5380(), &g->cam.pos);
    } else {
        func_001F5620(func_001F53A0(), g->j[2], &g->cam.pos);
    }
    func_001038D0(g);
    func_001038D0(&g->m);
    func_001038D0(&g->cam);
    if (g->t == 0xC0) {
        g->emit.color.a = 0x80;
        g->emit.flags &= ~0x1000;
    }
    dotr_battle_emitter(&g->emit, (u8 *)&g->cam + 0x30, DOTR_EMITTER_SPARK);
    if (g->t >= 0x89 && g->t < 0xC0) {
        func_00103470(&g->emit.color.a, 0, 4);
    } else if (g->t > 0x120) {
        func_00103470(&g->emit.color.a, 0, 8);
    } else {
        func_001032C0(&g->emit.color.a, 0x80, 4);
    }
    for (i = 0; i < g->emit.count; i++) {
        if (g->pts[i].t >= 0) {
            g->pts[i].x *= 1.03f;
            g->pts[i].y *= 1.03f;
            g->pts[i].z *= 1.03f;
            func_00103470(&g->pts[i].a, 0, 8);
        }
        if (g->pts[i].t >= 0x10) {
            func_001043F0(&p, 10.0f);
            g->pts[i].x = p.x;
            g->pts[i].y = p.y;
            g->pts[i].z = p.z;
            g->pts[i].t = 0;
            g->pts[i].a = 0x80;
        }
    }
    dotr_battle_emitter(&g->ring, (u8 *)&g->m + 0x30, DOTR_EMITTER_RING);
    if (g->t >= 0x120) {
        func_00103470(&g->ring.color.a, 0, 8);
    } else {
        func_001032C0(&g->ring.color.a, 0x80, 8);
    }
    for (i = 0; i < g->ring.count; i++) {
        if (g->rpts[i].t >= 0) {
            if (g->rpts[i].y < 180.0f) {
                g->rpts[i].t = 0;
                if (i % 3 == 0) {
                    g->rpts[i].y += 8.0f;
                } else if (i % 3 == 1) {
                    g->rpts[i].y += 9.0f;
                } else {
                    g->rpts[i].y += 10.0f;
                }
                g->rpts[i].z *= 1.12f;
                g->rpts[i].x *= 1.12f;
            }
            if (g->t >= 0x89) {
                func_001032C0(&g->rpts[i].a, 0x80, 0x20);
            }
            if (g->rpts[i].y >= 180.0f && g->rpts[i].t > 4) {
                a = func_0019A5C8() % 0x10000;
                g->rpts[i].t = -(func_0019A5C8() % 20);
                g->rpts[i].z = g->ring.radius * func_0020B480(a);
                g->rpts[i].x = g->ring.radius * func_0020B550(a);
                g->rpts[i].y = func_0019A5C8() % 20;
                g->rpts[i].a = 0;
            }
        }
    }
    g->t++;
    g->timer--;
    if (g->t == 0x120) {
        return 2;
    }
    if (g->t == 0x8A) {
        return 1;
    }
    if (g->t >= 0x94 && g->t < 0x120) {
        return 6;
    }
    if (g->timer <= 0) {
        return 8;
    }
    return 0;
}
