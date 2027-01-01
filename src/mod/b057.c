#include "common.h"
#include "dreamcast/battle_fountain.h"

/* OVL_WARM: compile warm (DK_WARM=1, after a runtime-helper call as in the original many-files-per-run build).
   Its float -> int casts are MWCC runtime calls: fptosi = 0x001A22C0, fptoui = 0x001A23B0 (link names). */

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

static s32 func_01E00120_b057(Obj_b015_01E01620 *obj, s32 life, f32 y) {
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


/* shape b057:01E01BD0 (b057), 532 insns, 1 copy (-O2,p): b057 scene manager: setup (a 256-point line-particle emitter
   scattered on a ring, a 16-point sprite emitter jittered around its centre), then the joints at frame 0x14, random
   colour flashes, the particles risen by 4 and respawned above 200, the sprites drawn from frame 0x14 at scale 1.01
   */

typedef struct {
    f32 x, y, z;
    u8 c;
    u8 d;
    s16 t;
} Pt_b057_01E01BD0;

typedef struct {
    void *texture;
    s32 flags;
    u8 b, g, r, a;
    Pt_b057_01E01BD0 *parts;
    s16 u, v, w, h;
    s16 u0, v0, tw, th;
    f32 width;
    f32 len;
    f32 radius;
    s16 count;
    u8 nframes;
    u8 rate;
} Emit_b057_01E01BD0;

typedef struct {
    f32 x, y, z;
    s16 pad;
    s16 life;
} Dot_b057_01E01BD0;

typedef struct {
    void *texture;
    s32 flags;
    u8 b, g, r, a;
    f32 size;
    f32 cx, cy, cz, cw;
    s16 u, v, w, h;
    s16 s28, s2A, s2C, s2E;
    Dot_b057_01E01BD0 pts[16];
    s16 count;
    s16 angle;
    s16 cur;
    s16 s136;
    s16 s138;
    s16 step;
    s16 s13C;
    s16 s13E;
    s16 s140;
    u8 pad142[0xE];
} Emit2_b057_01E01BD0;

typedef struct {
    u8 crd[0x70];
    Vec4f scale;
    Vec4f dir;
    Vec4f joint;
    u8 padA0[0x40];
    Emit_b057_01E01BD0 emit;
    Pt_b057_01E01BD0 pts[256];
    u8 crd2[0x70];
    u8 crd3[0x20];
    Vec4f v11A0;
    u8 pad11B0[0x40];
    Emit2_b057_01E01BD0 emit2;
    Vec4f v1340;
    s32 count;
    s32 frame;
    s32 id;
    u8 col[4];
} Scene_b057_01E01BD0;

static inline void set_b057_01E01BD0(void *p) {
    func_01E00120_b057(p, 0xC, 3.0f);
}

#pragma optimization_level 2

static s32 func_01E01BD0_b057(s32 arg0, s32 code) {
    extern void func_00195108(void *, s32);
    extern void func_00103890(void *);
    extern void func_001038D0(void *);
    extern s32 func_001039A0(void *obj);
    extern u8 *func_00207500(void);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F53C0(s32 what, s32 unit, void *out);
    extern s32 func_001F5F90(s32, void *);

    extern s32 func_00103260(s32 *out, s32 id);
    extern s32 func_00103DB0(void *, void *, void *);
    extern s32 func_00103470(u8 *, u8, s32);
    extern f32 func_0020B480(s32);
    extern f32 func_0020B550(s32);
    extern s32 func_0019A5C8(void);

    Scene_b057_01E01BD0 *g = (Scene_b057_01E01BD0 *)arg0;
    Vec4f t[2];
    s32 i;
    s32 a;
    f32 r;

    if (code >= 0) {
        func_00195108(g, 0x1360);
        func_00103890(g);
        func_00103890(g->crd2);
        func_00103890(&g->scale);
        func_00103890(g->crd3);
        g->count = 0x7D;
        g->frame = 1;
        g->id = code;
        g->col[3] = 0x80;
        g->col[0] = 0x80;
        g->col[1] = 0x80;
        g->col[2] = 0x80;
        g->emit.flags = 0x60000003;
        g->emit.r = 0x80;
        g->emit.g = 0x80;
        g->emit.b = 0x80;
        g->emit.a = 0x80;
        g->emit.width = 0.1f;
        g->emit.len = 3.0f;
        g->emit.u = 0xB0;
        g->emit.v = 0x60;
        g->emit.w = 0x20;
        g->emit.h = 0x20;
        g->emit.u0 = 0xB0;
        g->emit.v0 = 0x60;
        g->emit.tw = 0x100;
        g->emit.th = 0x100;
        g->emit.parts = g->pts;
        g->emit.radius = 10.0f;
        g->emit.count = 0x100;
        g->emit.nframes = 1;
        g->emit.rate = 0;
        set_b057_01E01BD0(&g->emit);
        for (i = 0; i < g->emit.count; i++) {
            a = func_0019A5C8() % 0x10000;
            r = 0.1f * (f32)(func_0019A5C8() % 60);
            g->emit.parts[i].y = 0.1f * (f32)(func_0019A5C8() % 2000);
            g->emit.parts[i].z = r * func_0020B480(a);
            g->emit.parts[i].x = r * func_0020B550(a);
        }
        g->emit2.flags = 0x85;
        g->emit2.cx = 0.0f;
        g->emit2.cy = 0.0f;
        g->emit2.cz = 0.0f;
        g->emit2.cw = 0.0f;
        g->emit2.s28 = 0xF0;
        g->emit2.s2A = 0;
        g->emit2.w = 0x10;
        g->emit2.h = 0x10;
        g->emit2.s2C = 0x100;
        g->emit2.s2E = 0x100;
        g->emit2.size = 20.0f;
        g->emit2.count = 0x10;
        g->emit2.step = 1;
        g->emit2.s13C = 1;
        g->emit2.s140 = 8;
        g->emit2.s136 = 0xA;
        g->emit2.s138 = 0xA;
        g->emit2.r = 0x80;
        g->emit2.g = 0x80;
        g->emit2.b = 0x80;
        g->emit2.a = 0x20;
        for (i = 0; i < g->emit2.count; i++) {
            g->emit2.pts[i].x = g->emit2.cx + (f32)(func_0019A5C8() % 20 - 10);
            g->emit2.pts[i].y = g->emit2.cy + (f32)(func_0019A5C8() % 20 - 10);
            g->emit2.pts[i].z = g->emit2.cz;
            g->emit2.pts[i].life = -g->emit2.step * i;
            g->emit2.pts[i].pad = 0;
            g->emit2.s13E = g->emit2.s140 - 1;
        }
        return 0;
    }
    if (g->frame == 0x14) {
        func_001F5F90(func_001F5380(), &g->v1340);
        func_001F53C0(1, func_001F53A0(), &g->v11A0);
        func_001F53C0(1, func_001F53A0(), &g->joint);
        func_001F5F90(func_001F5380(), &t[0]);
        func_001F53C0(1, func_001F53A0(), &t[1]);
        func_00103DB0(&t[0], &t[1], &g->dir);
    }
    func_001038D0(g);
    func_001039A0(g->crd2);
    func_001038D0(&g->scale);
    func_001039A0(g->crd3);
    if (g->frame > 0x29 && g->frame <= 0x6C) {
        dotr_model_filter_color(func_001F5380(), g->col);
        g->col[2] = func_0019A5C8() % 128;
        g->col[1] = func_0019A5C8() % 128;
        g->col[0] = func_0019A5C8() % 128;
    }
    if (g->frame == 0x6D) {
        dotr_model_filter_color(func_001F5380(), 0);
    }
    g->emit.r = func_0019A5C8() % 128;
    g->emit.g = func_0019A5C8() % 0x70;
    g->emit.b = func_0019A5C8() % 0xA0;
    dotr_fountain_lines(&g->emit, (const u8 *)&g->scale + 0x30);
    if (g->frame > 0x6D) {
        func_00103470(&g->emit.a, 0, 8);
    }
    for (i = 0; i < g->emit.count; i++) {
        if (g->pts[i].t >= 0) {
            g->pts[i].y += 4.0f;
            if (g->pts[i].y > 200.0f) {
                a = func_0019A5C8() % 0x10000;
                r = 0.1f * (f32)(func_0019A5C8() % 60);
                g->emit.parts[i].y = 0.1f * (f32)(func_0019A5C8() % 30);
                g->emit.parts[i].z = r * func_0020B480(a);
                g->emit.parts[i].x = r * func_0020B550(a);
                g->pts[i].t = 0;
            }
        }
    }
    if (g->frame >= 0x14) {
        dotr_fountain_drift(&g->emit2, (const u8 *)g->crd3 + 0x30);
        func_00103470(&g->emit2.a, 0, 1);
    }
    g->frame++;
    g->count--;
    if (g->frame == 0x6D) {
        return 2;
    }
    if (g->frame == 0x1F) {
        return 1;
    }
    if (g->frame >= 0x29 && g->frame <= 0x6C) {
        return 6;
    }
    if (g->count <= 0) {
        return 8;
    }
    return 0;
}
#pragma optimization_level reset
