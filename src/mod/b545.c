#include "common.h"
#include "dreamcast/battle_fountain.h"

/* Native entries for the private EE jumps and handler addresses in this overlay. */
static s32 func_01E001B0_b545(void *raw_obj, s32 life, f32 y);
#define b545_01E001B0 func_01E001B0_b545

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

static s32 func_01E001B0_b545(void *raw_obj, s32 life, f32 y) {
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

/* shape b545:01E01630 (b545), 705 insns, 1 copy: scene manager: three line emitters (a fountain rising 10/7 by
   parity, a 1.3x burst, a 1.3x ring respawned above 30) and a 30-radius disc from frame 160, auto-blur from frame 160
   */

typedef struct {
    f32 x, y, z;
    u8 c;
    u8 d;
    s16 t;
} Pt_b545_01E01630;

typedef struct {
    void *texture;
    s32 flags;
    u8 b, g, r, a;
    Pt_b545_01E01630 *parts;
    s16 u, v, w, h;
    s16 u0, v0, tw, th;
    f32 width;
    f32 len;
    f32 radius;
    s16 count;
    u8 nframes;
    u8 rate;
} Emit_b545_01E01630;

typedef struct {
    s32 flags;
    u8 b, g, r, a;
    f32 radius;
    s16 count;
    s16 height;
} Disc_b545_01E01630;

typedef struct {
    u8 crd[0x70];
    u8 cam[0x10];
    Vec4f dir;
    Vec4f joint;
    u8 padA0[0x40];
    Emit_b545_01E01630 emit;
    Pt_b545_01E01630 pts[256];
    u8 crd1[0x20];
    Vec4f v1130;
    u8 pad1140[0x40];
    Emit_b545_01E01630 emit2;
    Pt_b545_01E01630 pts2[512];
    u8 crd4[0x10];
    Vec4f v31C0;
    Vec4f v31D0;
    u8 pad31E0[0x40];
    Emit_b545_01E01630 emit3;
    Pt_b545_01E01630 pts3[256];
    u8 crd2[0x20];
    Vec4f v4270;
    u8 pad4280[0x40];
    Disc_b545_01E01630 disc;
    Vec4f v42D0;
    s32 count;
    s32 frame;
    s32 id;
    u8 col[4];
    s32 jA;
    u8 b42F4;
    u8 pad42F5[0xB];
} Scene_b545_01E01630;

static s32 func_01E01630_b545(s32 arg0, s32 code) {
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
    Scene_b545_01E01630 *g = (Scene_b545_01E01630 *)arg0;
    f32 v2[4];
    Vec4f t[2];
    s32 i;
    s32 a;
    s32 n;
    f32 r;

    if (code >= 0) {
        func_00195108(g, 0x4300);
        func_00103890(g);
        func_00103890(g->crd2);
        func_00103890(g->cam);
        func_00103890(g->crd1);
        func_00103890(g->crd4);
        g->jA = func_001F5560(func_001F53A0(), 0xF, 1);
        g->count = 0x11E;
        g->frame = 1;
        g->id = code;
        g->b42F4 = 0x80;
        g->col[3] = 0x80;
        g->col[0] = 0x80;
        g->col[1] = 0x80;
        g->col[2] = 0x80;
        g->disc.flags = 0x80000;
        g->disc.r = 0x40;
        g->disc.g = 0x40;
        g->disc.b = 0x80;
        g->disc.a = 0;
        g->disc.radius = 30.0f;
        g->disc.count = 0x24;
        g->disc.height = 0;
        g->emit.flags = 0x60000003;
        g->emit.r = 0x80;
        g->emit.g = 0x80;
        g->emit.b = 0x80;
        g->emit.a = 0;
        g->emit.width = 0.5f;
        g->emit.len = 22.0f;
        g->emit.u = 0;
        g->emit.v = 0;
        g->emit.w = 0x20;
        g->emit.h = 0x20;
        g->emit.u0 = 0;
        g->emit.v0 = 0;
        g->emit.tw = 0x80;
        g->emit.th = 0x40;
        g->emit.parts = g->pts;
        g->emit.radius = 10.0f;
        g->emit.count = 0x100;
        g->emit.nframes = 8;
        g->emit.rate = 0;
        {

            b545_01E001B0(&g->emit, 0xC, 3.0f);
        }
        for (i = 0; i < g->emit.count; i++) {
            a = func_0019A5C8() % 0x10000;
            r = 0.1f * (f32)(func_0019A5C8() % 200);
            g->emit.parts[i].y = 0.1f * (f32)(func_0019A5C8() % 2000);
            g->emit.parts[i].z = r * func_0020B480(a);
            g->emit.parts[i].x = r * func_0020B550(a);
            g->emit.parts[i].c = 0;
        }
        g->emit2.flags = 3;
        g->emit2.r = 0x80;
        g->emit2.g = 0x80;
        g->emit2.b = 0x80;
        g->emit2.a = 0;
        g->emit2.width = 0.4f;
        g->emit2.len = 10.0f;
        g->emit2.u = 0;
        g->emit2.v = 0;
        g->emit2.w = 0x20;
        g->emit2.h = 0x20;
        g->emit2.u0 = 0;
        g->emit2.v0 = 0;
        g->emit2.tw = 0x80;
        g->emit2.th = 0x40;
        g->emit2.parts = g->pts2;
        g->emit2.radius = 10.0f;
        g->emit2.count = 0x200;
        g->emit2.nframes = 8;
        g->emit2.rate = 0;
        {

            b545_01E001B0(&g->emit2, 0xC, 3.0f);
        }
        g->emit3.flags = 0x20000003;
        g->emit3.r = 0x80;
        g->emit3.g = 0x80;
        g->emit3.b = 0x80;
        g->emit3.a = 0xFF;
        g->emit3.width = 0.5f;
        g->emit3.len = 3.0f;
        g->emit3.u = 0;
        g->emit3.v = 0x20;
        g->emit3.w = 0x20;
        g->emit3.h = 0x20;
        g->emit3.u0 = 0;
        g->emit3.v0 = 0x20;
        g->emit3.tw = 0x80;
        g->emit3.th = 0x40;
        g->emit3.parts = g->pts3;
        g->emit3.radius = 10.0f;
        g->emit3.count = 0x100;
        g->emit3.nframes = 1;
        g->emit3.rate = 0;
        func_01E001B0_b545((Obj_b015_01E01620 *)&g->emit3, 0xC, 3.0f);
        return 0;
    }
    func_001F5F90(func_001F5380(), &g->v42D0);
    func_001F5620(func_001F53A0(), g->jA, &g->joint);
    func_001F5F90(func_001F5380(), &g->v31D0);
    func_001F5F90(func_001F5380(), &t[0]);
    func_001F5620(func_001F53A0(), g->jA, &t[1]);
    func_00103DB0(&t[0], &t[1], &g->dir);
    func_00103DB0(&t[1], &t[0], &g->v31C0);
    func_001F5620(func_001F53A0(), g->jA, &g->v1130);
    func_001F5620(func_001F53A0(), g->jA, &g->v4270);
    func_001038D0(g);
    func_001039A0(g->crd2);
    func_001038D0(g->cam);
    func_001038D0(g->crd1);
    func_001038D0(g->crd4);
    if (g->frame >= 0x10A) {
        func_001032C0(&g->b42F4, 0x80, 4);
    } else {
        func_00103470(&g->b42F4, 0x20, 4);
    }
    func_001F6D00(g->b42F4);
    if (g->frame >= 0xA0) {
        dotr_fountain_history();
    }
    if (g->frame > 0xB5 && g->frame <= 0x109) {
        dotr_model_filter_color(func_001F5380(), g->col);
        g->col[2] = func_0019A5C8() % 128;
        g->col[1] = func_0019A5C8() % 128;
        g->col[0] = func_0019A5C8() % 128;
    }
    if (g->frame == 0x10A) {
        dotr_model_filter_color(func_001F5380(), 0);
    }
    if (g->frame >= 0xA0) {
        dotr_fountain_spot(&g->disc, g->pad4280);
        if (g->frame >= 0x10A) {
            func_00103470(&g->disc.a, 0, 0x10);
        } else {
            func_001032C0(&g->disc.a, 0xFF, 0x10);
        }
    }
    dotr_fountain_lines(&g->emit, g->padA0);
    if (g->frame > 0x10A) {
        func_00103470(&g->emit.a, 0, 8);
    } else if (g->frame >= 0xA0 && g->frame < 0x10A) {
        func_001032C0(&g->emit.a, 0x80, 8);
    }
    for (i = 0; i < g->emit.count; i++) {
        if (g->pts[i].t >= 0) {
            if (i % 2 == 0) {
                g->pts[i].y += 10.0f;
            } else {
                g->pts[i].y += 7.0f;
            }
            func_001032C0(&g->pts[i].c, 0x80, 0x10);
            if (g->pts[i].y > 200.0f) {
                a = func_0019A5C8() % 0x10000;
                r = 0.1f * (f32)(func_0019A5C8() % 200);
                g->emit.parts[i].y = 0.1f * (f32)(func_0019A5C8() % 30);
                g->emit.parts[i].z = r * func_0020B480(a);
                g->emit.parts[i].x = r * func_0020B550(a);
                g->pts[i].c = 0;
                g->pts[i].t = 0;
            }
        }
    }
    dotr_fountain_lines(&g->emit2, g->pad1140);
    if (g->frame > 0x10A) {
        func_00103470(&g->emit2.a, 0, 8);
    } else if (g->frame >= 0xA0 && g->frame < 0x10A) {
        func_001032C0(&g->emit2.a, 0x80, 8);
    }
    for (i = 0; i < g->emit2.count; i++) {
        if (g->pts2[i].t >= 0) {
            if (g->frame >= 0xA0) {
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
    dotr_fountain_lines(&g->emit3, g->pad31E0);
    if (g->frame > 0x10A) {
        func_00103470(&g->emit3.a, 0, 0x10);
    }
    for (i = 0; i < g->emit3.count; i++) {
        if (g->pts3[i].t >= 0) {
            g->pts3[i].x *= 1.3f;
            g->pts3[i].y *= 1.3f;
            g->pts3[i].z *= 1.3f;
            if (g->pts3[i].y > 30.0f) {
                n = (s32)(10.0f * g->emit3.radius);
                a = func_0019A5C8() % 0x10000;
                r = 0.1f * (f32)(func_0019A5C8() % n);
                g->pts3[i].y = 4.0f;
                g->pts3[i].z = r * func_0020B480(a);
                g->pts3[i].x = r * func_0020B550(a);
                g->pts3[i].t = -(func_0019A5C8() % 12);
            }
        }
    }
    g->frame++;
    g->count--;
    if (g->frame == 0x10A) {
        return 2;
    }
    if (g->frame == 0xAB) {
        return 1;
    }
    if (g->frame >= 0xB5 && g->frame < 0x10A) {
        return 6;
    }
    if (g->count <= 0) {
        return 8;
    }
    return 0;
}
