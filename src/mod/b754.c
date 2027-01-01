#include "common.h"
#include "dreamcast/c_mesh.h"

/* shape b754:01E00080 (b754), 2839 insns, 1 copy (-O3,p): scene effect: flash fan, orb sparks, streaks, swirls and
   spinning rim rings */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b754_01E00080;

typedef struct {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    u32 pad;
} Uv_b754_01E00080;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Rgbaq_b754_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Rgbaq_b754_01E00080 c;
    Uv_b754_01E00080 uv0;
    Xyz_b754_01E00080 p0;
    Uv_b754_01E00080 uv1;
    Xyz_b754_01E00080 p1;
    u8 tail[0x20];
} Spr_b754_01E00080;

typedef struct {
    Rgbaq_b754_01E00080 c;
    f32 s, t;
    Xyz_b754_01E00080 p;
} Tv_b754_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Tv_b754_01E00080 v[4];
    u8 tail[0x20];
} Quad_b754_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    struct {
        Rgbaq_b754_01E00080 c;
        Uv_b754_01E00080 uv;
        Xyz_b754_01E00080 p;
    } v[3];
    u64 pad58;
    u64 tex0;
    u64 tex1;
    u64 tail;
} Tri_b754_01E00080;

typedef struct {
    f32 m[4][4];
} Mtx_b754_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
} Flash_b754_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 c[4][4];
    u8 pad18[8];
    Vec4f p[4];
    Vec4f v[4][4];
} Orb_b754_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    s32 c[8];
    f32 sc[8];
    f32 w[8];
    u8 pad68[8];
    Vec4f p;
    Vec4f v[8];
} Streak_b754_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    s32 c[6];
    s32 ang[6];
    u8 pad38[8];
    Vec4f p;
    Vec4f v[6];
} Swirl_b754_01E00080;

typedef struct {
    Vec4f a;
    Vec4f b;
    Vec4f mid;
} Rim_b754_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 pad8[8];
    Mtx_b754_01E00080 mat;
} Spin_b754_01E00080;

typedef struct {
    s32 t;
    s32 unitA;
    s32 unitB;
    s32 obj;
    s32 tex[3];
    s32 jn[2];
    u8 pad24[0xC];
    Vec4f jp[2];
    Vec4f dir;
    Vec4f tgt;
    Vec4f pos;
    Vec4f scr;
    f32 lift;
    s32 z;
    Flash_b754_01E00080 flash[12];
    u8 on1;
    u8 padF9[3];
    s32 t1;
    Orb_b754_01E00080 orb[32];
    Streak_b754_01E00080 streak[64];
    Swirl_b754_01E00080 swirl[64];
    Rim_b754_01E00080 rim[17];
    Spin_b754_01E00080 spin[32];
} Scene_b754_01E00080;


#pragma optimization_level 3

static s32 func_01E00080_b754(s32 arg0, s32 code) {
    dotr_mesh_span_t view_tri;
    dotr_mesh_span_t view_spr;
    Scene_b754_01E00080 *g = (Scene_b754_01E00080 *)arg0;
    extern u8 *func_00207500(void);
    extern void func_00195108(void *, s32);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_00100D00(s32);
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_001F5560(s32, s32, s32);
    extern s32 func_001F5F90(s32, void *);
    extern f32 func_001F5860(s32);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_001F53C0(s32 what, s32 unit, void *out);
    extern s32 func_0019A5C8(void);
    extern f32 func_0020B550(s32);
    extern f32 func_0020B480(s32);
    extern void func_00205CA0(void *);
    extern s32 func_00101050(s32, s32, s32);
    extern f32 func_00100FF0(f32, f32, f32);
    extern f32 func_00101020(f32, f32);
    extern f32 func_00100D50(s32, s32, s32);
    extern void func_00101080(void *, f32);
    extern void func_00187B18(void *, void *, void *);
    extern void func_00187B00(void *, void *, void *);
    extern void func_00187B48(void *, void *, f32);
    extern void func_001878E0(void *, void *, void *);
    extern void func_00187B60(void *, void *, void *);
    extern void func_00100E00(void *, s32, s32);
    extern f32 func_001A6C48(f32, f32);
    extern f32 func_001A6C60(f32);
    extern s64 func_00208D00(s32 mode);
    extern s32 func_002086D0(void *, s64);

    extern s32 func_002087A0(void *, s32);
    extern s32 func_00208CB0(void *, s64);
    extern void func_0020EB40(void *);
    extern void func_0020BBB0(void *);
    extern void func_0020BC00(void *, void *);
    extern void func_0020C940(void *, void *, void *, void *);
    extern void func_0020CB20(void *, void *);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern s32 func_00205630(void *, void *, void *, void *, f32 *);
    extern s32 func_00100BA0(void *, void *, void *, void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    extern s32 func_00207F60(void);
    extern void func_00207FD0(s32, s32, s32);
    extern void func_00208460(void);

    extern void func_001F6D00(s32);
    extern Vec4f D_28B960[];
    extern u8 D_0030FF00[];
    s32 ret;
    s32 ot;
    u8 on;
    s32 buf;
    s32 i;
    s32 j;
    s32 k;
    s32 l;
    s32 n;
    s32 x;
    s32 y;
    u8 alpha;
    f32 r;
    f32 s;
    f32 h;
    f32 f;
    f32 a;
    f32 b;
    f32 u;
    f32 u5;
    f32 u1;
    f32 s0;
    f32 w0;
    f32 m[4][4];
    f32 m2[4][4];
    f32 m3[4][4];
    Vec4f cn[2];
    Vec4f out[2];
    Vec4f v;
    Vec4f w;
    Spr_b754_01E00080 spr __attribute__((aligned(8)));
    Tri_b754_01E00080 tri __attribute__((aligned(8)));
    Quad_b754_01E00080 pk __attribute__((aligned(8)));
    Xyz_b754_01E00080 xyz;
    f32 depth;

    ret = 0;
    ot = 0;
    if (code >= 0) {
        func_00195108(g, 0xA630);
        g->t = 0;
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        g->obj = func_00100D00(g->unitA);
        g->tex[0] = dotr_b_sheet(5, 0);
        g->tex[1] = dotr_b_sheet(5, 1);
        g->tex[2] = dotr_b_sheet(5, 2);
        g->jn[0] = func_001F5560(g->unitA, 0x22, 1);
        g->jn[1] = func_001F5560(g->unitA, 0x23, 0);
        func_001F5F90(g->unitB, &g->tgt);
        g->lift = 1.5f * func_001F5860(g->unitA);
        for (i = 0; i < 12; i++) {
            g->flash[i].on = 0;
        }
        g->on1 = 0;
        for (i = 0; i < 32; i++) {
            g->orb[i].on = 0;
        }
        for (i = 0; i < 64; i++) {
            g->streak[i].on = 0;
        }
        for (i = 0; i < 64; i++) {
            g->swirl[i].on = 0;
        }
        for (i = 0; i < 17; i++) {
            s = func_0020B550((i << 16) >> 4);
            h = func_0020B480((i << 16) >> 4);
            g->rim[i].a.x = 30.0f * s;
            g->rim[i].a.y = 30.0f * h;
            g->rim[i].a.z = 0.0f;
            g->rim[i].a.w = 1.0f;
            g->rim[i].b.x = 80.0f * s;
            g->rim[i].b.y = 80.0f * h;
            g->rim[i].b.z = 0.0f;
            g->rim[i].b.w = 1.0f;
            func_00187B00(&g->rim[i].mid, &g->rim[i].a, &g->rim[i].b);
            func_00187B48((void *)&g->rim[i].mid, &g->rim[i].mid, 0.5f);
        }
        for (k = 0; k < 32; k++) {
            g->spin[k].on = 0;
        }
        return 0;
    }
    func_00205CA0(m3);
    for (i = 0; i < 2; i++) {
        func_001F5620(g->unitA, g->jn[i], &g->jp[i]);
    }
    func_00187B18(&g->dir, &g->jp[1], &g->jp[0]);
    func_001F53C0(1, g->unitA, &g->pos);
    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    dotr_b_mesh_anchor(&g->pos, m, &g->scr, &depth);
    v.x = 0.0f;
    v.y = 0.0f;
    v.z = -g->lift;
    v.w = 1.0f;
    func_001878E0(&v, m3, &v);
    func_00187B00(&v, &v, &g->pos);
    g->z = dotr_b_mesh_anchor(&v, m, NULL, &depth);

    if (g->t > 0x1E && g->t < 0x198) {
        n = g->t % 12;
        g->flash[n].on = 1;
        g->flash[n].t = 0;
    }
    dotr_mesh_begin(&tri, DOTR_MESH_LIT_TRI);
    dotr_mesh_texels(&tri);
    dotr_mesh_blend(&tri, DOTR_MESH_ADD);
    f = (f32)func_00101050(g->t - 0x1E, 0, 64) * (f32)func_00101050(0x198 - g->t, 0, 64) / 4096.0f;
    on = 0;
    for (n = 0; n < 12; n++) {
        if (g->flash[n].on == 0) {
            continue;
        }
        if (on == 0) {
            on = 1;
            buf = dotr_b_mesh_group_begin();
            dotr_b_mesh_shot(&tri, g->unitA, 1);
        }
        alpha = (u32)(f * (128.0f * func_0020B550(((g->flash[n].t + 1) << 15) / 13)));
        tri.v[0].c.r = 0xFF;
        tri.v[0].c.g = 0x1C;
        tri.v[0].c.b = 0x1C;
        tri.v[0].c.a = alpha;
        tri.v[0].c.q = 1.0f;
        alpha = (u32)(f * (128.0f * func_0020B550(((g->flash[n].t + 1) << 15) / 13)));
        tri.v[1].c.r = 0xFF;
        tri.v[1].c.g = 0x40;
        tri.v[1].c.b = 0x20;
        tri.v[1].c.a = alpha;
        tri.v[1].c.q = 1.0f;
        tri.v[2].c = tri.v[1].c;
        r = 1.0f + (-0.15f + 0.3f * g->flash[n].t / 12.0f) + 0.15f / 12.0f;
        for (j = 0; j < 8; j++) {
            x = (s32)g->scr.x;
            y = (s32)g->scr.y;
            ((Uv_b754_01E00080 *)(s32)&tri.v[0].uv)->u = x << 4;
            ((Uv_b754_01E00080 *)(s32)&tri.v[0].uv)->v = y << 4;
            x = (s32)D_28B960[j].x;
            y = (s32)D_28B960[j].y;
            ((Uv_b754_01E00080 *)(s32)&tri.v[1].uv)->u = x << 4;
            ((Uv_b754_01E00080 *)(s32)&tri.v[1].uv)->v = y << 4;
            x = (s32)D_28B960[j + 1].x;
            y = (s32)D_28B960[j + 1].y;
            ((Uv_b754_01E00080 *)(s32)&tri.v[2].uv)->u = x << 4;
            ((Uv_b754_01E00080 *)(s32)&tri.v[2].uv)->v = y << 4;
            func_00187B18((void *)&out[0], &D_28B960[j], (void *)&g->scr);
            func_00187B18(&out[1], &D_28B960[j + 1], (void *)&g->scr);
            func_00187B48(&out[0], &out[0], r);
            func_00187B48(&out[1], &out[1], r);
            func_00187B00(&out[0], &out[0], &g->scr);
            func_00187B00(&out[1], &out[1], &g->scr);
            x = (s32)g->scr.x;
            y = (s32)g->scr.y;
            view_tri.v[0][0] = x + 1728;
            view_tri.v[0][1] = y + 1824;
            view_tri.v[0][2] = (g->z) * 0x1p-24f;
            x = (s32)out[0].x;
            y = (s32)out[0].y;
            view_tri.v[1][0] = x + 1728;
            view_tri.v[1][1] = y + 1824;
            view_tri.v[1][2] = (g->z) * 0x1p-24f;
            x = (s32)out[1].x;
            y = (s32)out[1].y;
            view_tri.v[2][0] = x + 1728;
            view_tri.v[2][1] = y + 1824;
            view_tri.v[2][2] = (g->z) * 0x1p-24f;
            dotr_b_mesh_submit(&view_tri, &tri, 0);
        }
        g->flash[n].t++;
        if (g->flash[n].t > 12) {
            g->flash[n].on = 0;
        }
    }
    if (on == 1) {
        dotr_b_mesh_group_end(buf);
    }

    if (g->t == 0x84) {
        g->on1 = 1;
        g->t1 = 0;
    }
    if (g->on1 == 1) {
        dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
        dotr_mesh_texels(&spr);
        dotr_mesh_surface(&spr, (unsigned)(g->tex[0]), 1);
        dotr_mesh_blend(&spr, DOTR_MESH_ADD);
        func_0020EB40(m);
        func_0020BBB0(m2);
        func_0020BC00(m, m2);
        x = 0;
        ((Uv_b754_01E00080 *)(s32)&spr.uv0)->u = 0x600;
        ((Uv_b754_01E00080 *)(s32)&spr.uv0)->v = x;
        ((Uv_b754_01E00080 *)(s32)&spr.uv1)->u = 0x800;
        ((Uv_b754_01E00080 *)(s32)&spr.uv1)->v = 0x200;
        f = (f32)func_00101050(g->t1, 0, 32) * (f32)func_00101050(0x114 - g->t1, 0, 32) / 1024.0f;
        r = 9.0f;
        cn[0].x = -r;
        cn[0].y = -r;
        cn[0].z = 0.0f;
        cn[0].w = 1.0f;
        cn[1].x = r;
        cn[1].y = r;
        cn[1].z = 0.0f;
        cn[1].w = 1.0f;
        func_001878E0(&cn[0], m3, &cn[0]);
        func_001878E0(&cn[1], m3, &cn[1]);
        for (j = 0; j < 16; j++) {
            alpha = (u32)((0.8f + 0.2f * (g->t1 % 2)) * (f * (128.0f * func_0020B550(((j + 1) << 15) / 17))));
            spr.c.r = 0xFF;
            spr.c.g = 0x44;
            spr.c.b = 0x1C;
            spr.c.a = alpha;
            spr.c.q = 1.0f;
            func_00187B48(&v, &g->dir, 0.2f + j / 15.0f);
            func_00187B00(&v, &v, &g->jp[0]);
            func_00187B00(&out[0], &cn[0], &v);
            func_00187B00(&out[1], &cn[1], (void *)&v);
            dotr_b_mesh_draw(out, m, &spr, &depth, DOTR_ORDER_FRONT_BIAS);
        }
        g->t1++;
        if (g->t1 > 0x114) {
            g->on1 = 0;
        }
    }

    if (g->t > 0x84 && g->t < 0x198) {
        n = g->t % 32;
        g->orb[n].on = 1;
        g->orb[n].t = 0;
        for (k = 0; k < 4; k++) {
            func_00187B48(&v, &g->dir, 0.3f + (0.9f - 0.3f) * k / 3.0f);
            func_00187B00(&v, &v, &g->jp[0]);
            g->orb[n].p[k] = v;
            for (y = 0; y < 4; y++) {
                g->orb[n].c[k][y] = (func_0019A5C8() >> 23) % 4;
                func_00101080(&g->orb[n].v[k][y], 0.3f);
            }
        }
    }

    dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
    dotr_mesh_texels(&spr);
    dotr_mesh_surface(&spr, (unsigned)(g->tex[0]), 1);
    dotr_mesh_blend(&spr, DOTR_MESH_ADD);
    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    f = (f32)func_00101050(g->t - 0x84, 0, 32) * (f32)func_00101050(0x198 - g->t, 0, 32) / 1024.0f;
    for (i = 0; i < 32; i++) {
        if (g->orb[i].on == 0) {
            continue;
        }
        alpha = (u32)(f * (255.0f * func_0020B550((g->orb[i].t << 15) >> 5)));
        spr.c.r = 0xFF;
        spr.c.g = 0x23;
        spr.c.b = 0x0F;
        spr.c.a = alpha;
        spr.c.q = 1.0f;
        r = 0.8f * (0.2f + 0.8f * (32 - g->orb[i].t) / 32.0f);
        cn[0].x = -r;
        cn[0].y = -r;
        cn[0].z = 0.0f;
        cn[0].w = 1.0f;
        cn[1].x = r;
        cn[1].y = r;
        cn[1].z = 0.0f;
        cn[1].w = 1.0f;
        func_001878E0(&cn[0], m3, &cn[0]);
        func_001878E0(&cn[1], m3, &cn[1]);
        s = g->orb[i].t / 32.0f;
        for (j = 0; j < 4; j++) {
            for (l = 0; l < 4; l++) {
                x = g->orb[i].c[j][l] % 4 * 32;
                y = (g->orb[i].c[j][l] >> 2) * 32;
                ((Uv_b754_01E00080 *)(s32)&spr.uv0)->u = x << 4;
                ((Uv_b754_01E00080 *)(s32)&spr.uv0)->v = y << 4;
                ((Uv_b754_01E00080 *)(s32)&spr.uv1)->u = (x + 32) << 4;
                ((Uv_b754_01E00080 *)(s32)&spr.uv1)->v = (y + 32) << 4;
                func_00187B48(&v, &g->orb[i].v[j][l], s);
                func_00187B00(&v, &v, &g->orb[i].p[l]);
                func_00187B00(&out[0], &cn[0], &v);
                func_00187B00(&out[1], &cn[1], (void *)&v);
                dotr_b_mesh_draw(out, m, &spr, &depth, DOTR_ORDER_DEPTH);
            }
        }
        g->orb[i].t++;
        if (g->orb[i].t > 32) {
            g->orb[i].on = 0;
        }
    }

    if (g->t > 0x100 && g->t < 0x198) {
        n = g->t % 64;
        g->streak[n].on = 1;
        g->streak[n].t = 0;
        func_00187B48((void *)&v, &g->dir, -0.1f);
        func_00187B00(&v, &v, &g->jp[0]);
        g->streak[n].p = v;
        g->streak[n].p.z += 0.0f * g->obj;
        for (l = 0; l < 8; l++) {
            g->streak[n].c[l] = (func_0019A5C8() >> 23) % 8;
            g->streak[n].sc[l] = 0.5 + 0.5f * ((func_0019A5C8() >> 23) % 256) / 256.0f;
            func_00101080(&g->streak[n].v[l], 1.1f);
            h = func_001A6C60(func_001A6C48(g->streak[n].v[l].x, 2.0f) + func_001A6C48(g->streak[n].v[l].y, 2.0f));
            g->streak[n].w[l] = 0.5f + 0.5f * (func_001A6C60(2.0f * func_001A6C48(17.6f, 2.0f)) - h) /
                                           func_001A6C60(2.0f * func_001A6C48(17.6f, 2.0f));
        }
    }

    dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
    dotr_mesh_texels(&spr);
    dotr_mesh_blend(&spr, DOTR_MESH_ADD);
    dotr_mesh_surface(&spr, (unsigned)(g->tex[1]), 1);
    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    f = (f32)func_00101050(0x198 - g->t, 0, 32) / 32.0f;
    for (i = 0; i < 64; i++) {
        if (g->streak[i].on == 0) {
            continue;
        }
        r = 11.0f * (0.8f + 0.2f * g->streak[i].t / 64.0f);
        cn[0].x = -r;
        cn[0].y = -r;
        cn[0].z = 0.0f;
        cn[0].w = 1.0f;
        cn[1].x = r;
        cn[1].y = r;
        cn[1].z = 0.0f;
        cn[1].w = 1.0f;
        func_001878E0(&cn[0], m3, &cn[0]);
        func_001878E0(&cn[1], m3, &cn[1]);
        h = 1.7f * g->streak[i].t / 64.0f;
        b = g->streak[i].t / 64.0f;
        s = 0.3f + 0.7f * g->streak[i].t / 64.0f;
        func_00187B18(&w, &g->tgt, &g->streak[i].p);
        w.x *= b;
        w.y *= b;
        w.z *= h;
        func_00187B00(&w, &w, &g->streak[i].p);
        for (j = 0; j < 8; j++) {
            alpha = (u32)(g->streak[i].w[j] * (f * (80.0f * func_00101020((f32)g->streak[i].t, 8.0f) *
                                                     func_00100FF0((f32)g->streak[i].t, 64.0f, 42.0f))));
            spr.c.r = 0xFF;
            spr.c.g = 0x50;
            spr.c.b = 0x32;
            spr.c.a = alpha;
            spr.c.q = 1.0f;
            x = g->streak[i].c[j] % 4 * 32;
            y = (g->streak[i].c[j] >> 2) * 32;
            ((Uv_b754_01E00080 *)(s32)&spr.uv0)->u = x << 4;
            ((Uv_b754_01E00080 *)(s32)&spr.uv0)->v = y << 4;
            ((Uv_b754_01E00080 *)(s32)&spr.uv1)->u = (x + 32) << 4;
            ((Uv_b754_01E00080 *)(s32)&spr.uv1)->v = (y + 32) << 4;
            func_00187B48(&out[0], &cn[0], g->streak[i].sc[j]);
            func_00187B48(&out[1], &cn[1], g->streak[i].sc[j]);
            func_00187B48(&v, &g->streak[i].v[j], s);
            func_00187B00(&v, &v, &w);
            func_00187B00(&out[0], &out[0], &v);
            func_00187B00(&out[1], &out[1], (void *)&v);
            dotr_b_mesh_draw(out, m, &spr, &depth, DOTR_ORDER_DEPTH);
        }
        g->streak[i].t++;
        if (g->streak[i].t > 64) {
            g->streak[i].on = 0;
        }
    }

    if (g->t > 0x100 && g->t < 0x198) {
        n = g->t % 64;
        g->swirl[n].on = 1;
        g->swirl[n].t = 0;
        func_00187B48((void *)&v, &g->dir, -0.1f);
        func_00187B00(&v, &v, &g->jp[0]);
        g->swirl[n].p = v;
        g->swirl[n].p.z += 0.0f * g->obj;
        for (x = 0; x < 6; x++) {
            g->swirl[n].c[x] = (func_0019A5C8() >> 23) % 4;
            g->swirl[n].ang[x] = (func_0019A5C8() >> 23) % 256 << 16 >> 8;
            func_00101080(&g->swirl[n].v[x], 0.8f);
        }
    }

    dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
    dotr_mesh_texels(&spr);
    dotr_mesh_blend(&spr, DOTR_MESH_ADD);
    dotr_mesh_surface(&spr, g->tex[0], 1);
    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    f = (f32)func_00101050(0x198 - g->t, 0, 32) / 32.0f;
    for (i = 0; i < 64; i++) {
        if (g->swirl[i].on == 0) {
            continue;
        }
        r = 10.0f * (0.8f + 0.2f * g->swirl[i].t / 64.0f);
        cn[0].x = -r;
        cn[0].y = -r;
        cn[0].z = 0.0f;
        cn[0].w = 1.0f;
        cn[1].x = r;
        cn[1].y = r;
        cn[1].z = 0.0f;
        cn[1].w = 1.0f;
        func_001878E0(&cn[0], m3, &cn[0]);
        func_001878E0(&cn[1], m3, &cn[1]);
        a = 1.7f * g->swirl[i].t / 64.0f;
        b = g->swirl[i].t / 64.0f;
        func_00187B18(&w, &g->tgt, &g->swirl[i].p);
        w.x *= b;
        w.y *= b;
        w.z *= a;
        func_00187B00(&w, &w, &g->swirl[i].p);
        alpha = (u32)(f * (160.0f * func_00101020((f32)g->swirl[i].t, 8.0f) *
                           func_00100FF0((f32)g->swirl[i].t, 64.0f, 42.0f)));
        spr.c.r = 0xFF;
        spr.c.g = 0x50;
        spr.c.b = 0x32;
        spr.c.a = alpha;
        spr.c.q = 1.0f;
        for (j = 0; j < 6; j++) {
            k = (g->swirl[i].ang[j] + (g->swirl[i].t << 15 >> 6)) & 0xFFFF;
            r = (0.3f + 0.7f * g->swirl[i].t / 64.0f) * func_0020B550(k);
            x = g->swirl[i].c[j] % 4 * 32;
            y = (g->swirl[i].c[j] >> 2) * 32;
            ((Uv_b754_01E00080 *)(s32)&spr.uv0)->u = x << 4;
            ((Uv_b754_01E00080 *)(s32)&spr.uv0)->v = y << 4;
            ((Uv_b754_01E00080 *)(s32)&spr.uv1)->u = (x + 32) << 4;
            ((Uv_b754_01E00080 *)(s32)&spr.uv1)->v = (y + 32) << 4;
            func_00187B48(&v, &g->swirl[i].v[j], r);
            func_00187B00(&v, &v, &w);
            func_00187B00(&out[0], &cn[0], &v);
            func_00187B00(&out[1], &cn[1], (void *)&v);
            dotr_b_mesh_draw(out, m, &spr, &depth, DOTR_ORDER_DEPTH);
        }
        g->swirl[i].t++;
        if (g->swirl[i].t > 64) {
            g->swirl[i].on = 0;
        }
    }

    if (g->t > 0x128 && g->t < 0x186) {
        n = g->t % 32;
        g->spin[n].on = 1;
        g->spin[n].t = 0;
        func_0020BBB0(&g->spin[n].mat);
        func_00100E00(&g->spin[n].mat, (func_0019A5C8() >> 23) % 256 << 16 >> 8, 1);
        func_00100E00(&g->spin[n].mat, (func_0019A5C8() >> 23) % 256 << 16 >> 8, 0);
        func_00100E00(&g->spin[n].mat, (func_0019A5C8() >> 23) % 256 << 16 >> 8, 2);
    }

    dotr_mesh_begin(&pk, DOTR_MESH_LIT);
    dotr_mesh_blend(&pk, DOTR_MESH_ADD);
    dotr_mesh_surface(&pk, g->tex[2], 1);
    dotr_b_mesh_wrap(&pk,1);
    for (i = 0; i < 32; i++) {
        if (g->spin[i].on == 0) {
            continue;
        }
        r = (32 - g->spin[i].t) / 32.0f;
        pk.v[0].c.r = 0xFF;
        pk.v[0].c.g = 0x17;
        pk.v[0].c.b = 0x10;
        pk.v[0].c.a = 0;
        pk.v[0].c.q = 1.0f;
        pk.v[1].c = pk.v[0].c;
        alpha = (u32)(160.0f * r);
        pk.v[2].c.r = 0xFF;
        pk.v[2].c.g = 0x80;
        pk.v[2].c.b = 0x45;
        pk.v[2].c.a = alpha;
        pk.v[2].c.q = 1.0f;
        pk.v[3].c = pk.v[2].c;
        func_0020EB40(m);
        func_0020C940(m2, 0, 0, &g->tgt);
        func_0020BC00(m2, &g->spin[i].mat);
        k = i % 2 * 2 - 1;
        func_00100E00(m2, k * (g->spin[i].t * 0x37), 0);
        func_00100E00(m2, k * (g->spin[i].t * 0x4D), 1);
        func_00100E00(m2, k * (g->spin[i].t * 0x63), 2);
        s = 0.2f + 0.8f * g->spin[i].t / 32.0f;
        v.x = s;
        v.y = s;
        v.z = 0.0f;
        v.w = 1.0f;
        func_0020CB20(m2, &v);
        func_0020BC00(m, m2);
        u = -1.0f * (g->spin[i].t % 16) / 16.0f;
        u5 = 0.5f + u;
        u1 = 1.0f + u;
        for (j = 0; j < 16; j++) {
            s0 = 8.0f * j / 16.0f;
            h = 8.0f * (j + 1) / 16.0f;
            pk.v[0].s = s0;
            pk.v[0].t = u;
            pk.v[1].s = h;
            pk.v[1].t = u;
            pk.v[2].s = s0;
            pk.v[2].t = u5;
            pk.v[3].s = h;
            pk.v[3].t = u5;
            dotr_b_mesh_draw_corners(&g->rim[j].a, &g->rim[j + 1].a, &g->rim[j].mid, &g->rim[j + 1].mid, m, &pk, &depth, DOTR_ORDER_FRONT_BIAS);
            pk.v[0].s = s0;
            pk.v[0].t = u1;
            pk.v[1].s = h;
            pk.v[1].t = u1;
            pk.v[2].s = s0;
            pk.v[2].t = u5;
            pk.v[3].s = h;
            pk.v[3].t = u5;
            dotr_b_mesh_draw_corners(&g->rim[j].b, &g->rim[j + 1].b, &g->rim[j].mid, &g->rim[j + 1].mid, m, &pk, &depth, DOTR_ORDER_FRONT_BIAS);
        }
        g->spin[i].t++;
        if (g->spin[i].t > 32) {
            g->spin[i].on = 0;
        }
    }

    f = (f32)func_00101050(g->t - 0x128, 0, 32) * (f32)func_00101050(0x1A6 - g->t, 0, 32) / 1024.0f;
    if (f > 0.0f) {
        dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
        dotr_mesh_texels(&spr);
        dotr_mesh_blend(&spr, DOTR_MESH_ADD);
        dotr_mesh_surface(&spr, g->tex[0], 1);
        x = 0;
        ((Uv_b754_01E00080 *)(s32)&spr.uv0)->u = 0x400;
        ((Uv_b754_01E00080 *)(s32)&spr.uv0)->v = x;
        ((Uv_b754_01E00080 *)(s32)&spr.uv1)->u = 0x600;
        ((Uv_b754_01E00080 *)(s32)&spr.uv1)->v = 0x200;
        r = 60.0f;
        cn[0].x = -r;
        cn[0].y = -r;
        cn[0].z = 0.0f;
        cn[0].w = 1.0f;
        cn[1].x = r;
        cn[1].y = r;
        cn[1].z = 0.0f;
        cn[1].w = 1.0f;
        alpha = (u32)(255.0f * f * (0.9f + 0.1f * (g->t % 2)));
        spr.c.r = 0xFF;
        spr.c.g = 0x64;
        spr.c.b = 0x50;
        spr.c.a = alpha;
        spr.c.q = 1.0f;
        func_0020EB40(m);
        func_00187B60(m2, m3, &g->tgt);
        func_0020BC00(m, m2);
        dotr_b_mesh_draw(cn, m, &spr, &depth, DOTR_ORDER_FRONT_BIAS);
    }
    f = (f32)func_00101050(g->t - 0x128, 0, 32) * (f32)func_00101050(0x1A6 - g->t, 0, 32) / 1024.0f;
    if (f > 0.0f) {
        dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
        dotr_mesh_texels(&spr);
        dotr_mesh_blend(&spr, DOTR_MESH_OVER);
        dotr_mesh_surface(&spr, DOTR_MESH_DISPLAY, 1);
        ((Uv_b754_01E00080 *)(s32)&spr.uv0)->u = 0x2A0;
        ((Uv_b754_01E00080 *)(s32)&spr.uv0)->v = 0x1D0;
        ((Uv_b754_01E00080 *)(s32)&spr.uv1)->u = 0x2560;
        ((Uv_b754_01E00080 *)(s32)&spr.uv1)->v = 0x1A30;
        alpha = (u32)(48.0f * f);
        spr.c.r = 0x80;
        spr.c.g = 0x80;
        spr.c.b = 0x80;
        spr.c.a = alpha;
        spr.c.q = 1.0f;
        view_spr.v[0][0] = 1728.0f;
        view_spr.v[0][1] = 1824.0f;
        view_spr.v[0][2] = 0x1.fffffp-1f;
        view_spr.v[1][0] = 2368.0f;
        view_spr.v[1][1] = 2272.0f;
        view_spr.v[1][2] = 0x1.fffffp-1f;
        dotr_b_mesh_submit(&view_spr, &spr, 0);
    }

    func_001F6D00((u8)((func_00101050(0x1C6 - g->t, 0, 32) * (func_00101050(g->t, 0, 32) * -96) >> 10) + 0x80));
    if (g->t == 0x11E) {
        ret = 1;
    } else {
        if (g->t > 0x128 && g->t < 0x1A6) {
            ret = 6;
        }
        if (g->t == 0x1A6) {
            ret = 2;
        }
    }
    g->t++;
    if (g->t > 0x1C6) {
        ret = 8;
    }
    return ret;
}

#pragma optimization_level reset
