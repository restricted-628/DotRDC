#include "common.h"
#include "dreamcast/c_mesh.h"
/* Overlay BSS: borrowed scene word written before the synchronous model shot. */
static s32 D_01E03380_b182;
#include "dreamcast/model_snapshot.h"

static void *func_01E02CD0_b182(void *);
static void *func_01E03240_b182(void *);

/* shape b182:01E00080 (b182), 2833 insns, 1 copy (-O3,p): b182 scene manager (written from the asm with b472/b729
   idioms): setup clears the 0x41C0 scene, takes both units, five textures (the last 4:0xF), the target and joints 0xE
   / 0x16, builds a 17x17 sphere grid and a 17-step fade table; every frame both units' points, joint-target matrices
   and screen points; at 0xAB a 0x20-frame white flash and a 0x96-frame twin joint glow, on even frames of 0xAC..0x13F
   a render-to-texture zoom (4 scaled screen sprites), on 0xAC..0x13F 16-slot 2x3 waving ribbon fans from the joints
   and 8-slot 16-shard bursts at the target, from 0x40 a 0x100-frame radial blur drawn through func_01E02CD0 (the
   sphere) and on even frames a func_01E03240 grey backdrop, at 0x1C a 16-frame 3-layer blur, the screen tint; returns
   1 / 6 / 3 / 8 at 0xA1 / 0xAC..0x13F / 0x140 / >0x160 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b182_01E00080;

typedef struct {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    u32 pad;
} Uv_b182_01E00080;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Rgbaq_b182_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Rgbaq_b182_01E00080 c;
    Xyz_b182_01E00080 v[2];
    u64 tail;
} Flat_b182_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Rgbaq_b182_01E00080 c;
    Uv_b182_01E00080 uv0;
    Xyz_b182_01E00080 p0;
    Uv_b182_01E00080 uv1;
    Xyz_b182_01E00080 p1;
    u64 pad38;
    u64 tex0;
    u64 tex1;
    u64 tail;
} Spr_b182_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    struct {
        Rgbaq_b182_01E00080 c;
        f32 s, t;
        Xyz_b182_01E00080 p;
    } v[4];
    u8 tail[0x20];
} Quad_b182_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    struct {
        Rgbaq_b182_01E00080 c;
        Uv_b182_01E00080 uv;
        Xyz_b182_01E00080 p;
    } v[3];
    u64 pad58;
    u64 tex0;
    u64 tex1;
    u64 tail;
} Tri_b182_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Rgbaq_b182_01E00080 c;
    struct {
        Uv_b182_01E00080 uv;
        Xyz_b182_01E00080 p;
    } v[4];
    u8 tail[0x20];
} Tex_b182_01E00080;

typedef struct {
    f32 m[4][4];
} Mtx_b182_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    s32 life[2][3];
    f32 w[2][3];
    f32 len[2][3];
    f32 amp[2][3];
    u8 pad68[8];
    Mtx_b182_01E00080 m[2][3];
} Fan_b182_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    s32 life[16];
    s32 ang[16];
    f32 size[16];
    u8 padC8[8];
    Vec4f pos;
    Vec4f v[16];
} Shard_b182_01E00080;

typedef struct {
    s32 t;
    s32 unitA;
    s32 unitB;
    s32 obj;
    s32 tex[5];
    u8 pad24[0xC];
    Vec4f posA;
    Vec4f scrA;
    Vec4f tgt;
    Vec4f posB;
    Vec4f scrB;
    s32 jn[2];
    u8 pad88[8];
    Vec4f jp[2];
    Mtx_b182_01E00080 mat[2];
    u8 on;
    u8 pad131[3];
    s32 t1;
    u8 pad138[8];
    Vec4f grid[17][17];
    u8 on2;
    u8 pad1351[3];
    s32 t2;
    u8 col[17][4];
    u8 pad139C[4];
    Fan_b182_01E00080 fan[16];
    u8 on3;
    u8 pad32A1[3];
    s32 t3;
    u8 on4;
    u8 pad32A9[3];
    s32 t4;
    Shard_b182_01E00080 shard[8];
    u8 on5;
    u8 pad41B1[3];
    s32 t5;
    u8 pad41B8[8];
} Scene_b182_01E00080;

#pragma optimization_level 3

static s32 func_01E00080_b182(s32 arg0, s32 code) {
    dotr_mesh_span_t view_flat;
    dotr_mesh_span_t view_tri;
    dotr_mesh_span_t view_spr;
    Scene_b182_01E00080 *g = (Scene_b182_01E00080 *)arg0;
    extern u8 *func_00207500(void);
    extern void func_00195108(void *, s32);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_00100D00(s32);
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_001F5F90(s32, void *);
    extern s32 func_001F53C0(s32 what, s32 unit, void *out);
    extern s32 func_001F5560(s32, s32, s32);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_0019A5C8(void);
    extern f32 func_0020B550(s32);
    extern f32 func_0020B480(s32);
    extern f32 func_001A6C48(f32, f32);
    extern f32 func_001A6C60(f32);
    extern void func_00205CA0(void *);

    extern void func_00100E00(void *, s32, s32);
    extern f32 func_00100D50(s32, s32, s32);
    extern s32 func_00101050(s32, s32, s32);
    extern f32 func_00101020(f32, f32);
    extern f32 func_00100FF0(f32, f32, f32);
    extern void func_00101080(void *, f32);
    extern void func_00187B18(void *, void *, void *);
    extern void func_00187B00(void *, void *, void *);
    extern void func_00187B48(void *, void *, f32);
    extern void func_00187B60(void *, void *, void *);
    extern void func_001878E0(void *, void *, void *);
    extern void func_0020C940(void *, void *, void *, void *);
    extern s64 func_00208D00(s32 mode);
    extern s32 func_002086D0(void *, s64);

    extern s32 func_00208CB0(void *, s64);
    extern void func_0020EB40(void *);
    extern void func_0020BBB0(void *);
    extern void func_0020BC00(void *, void *);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern s32 func_00205630(void *, void *, void *, void *, f32 *);
    extern s32 func_002058D0(void *, void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    extern s32 func_00207F60(void);
    extern void func_00207FD0(s32, s32, s32);
    extern void func_00208460(void);
    extern s32 func_00209E50(void);
    extern void func_00208800(s32, s32, void *, void *);


    extern void func_001F6D00(s32);
    extern void b182_01E02CD0();
    extern void b182_01E03240();
    extern s32 D_01E03380_b182;
    extern Vec4f D_28B960[];
    extern u8 D_0030FF00[];
    s32 ret;
    s32 ph;
    s32 ot;
    s32 buf;
    s32 i;
    s32 j;
    s32 k;
    s32 l;
    s32 n;
    s32 x;
    s32 y;
    u8 alpha;
    u8 a2;
    f32 r;
    f32 s;
    f32 h;
    f32 a;
    f32 e;
    f32 f;
    f32 s0;
    f32 s1;
    f32 t0;
    f32 t1;
    f32 x0;
    f32 x1;
    f32 w;
    f32 z0;
    f32 z1;
    f32 m[4][4];
    f32 m2[4][4];
    f32 m3[4][4];
    Vec4f cn[4];
    Vec4f out[4];
    Vec4f v;
    Flat_b182_01E00080 flat __attribute__((aligned(8)));
    Spr_b182_01E00080 spr __attribute__((aligned(8)));
    Quad_b182_01E00080 pk __attribute__((aligned(8)));
    Tri_b182_01E00080 tri __attribute__((aligned(8)));
    Tex_b182_01E00080 tx __attribute__((aligned(8)));
    Xyz_b182_01E00080 xyz;
    f32 depth;

    ret = 0;
    ot = 0;
    if (code >= 0) {
        func_00195108(g, 0x41C0);
        g->t = 0;
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        g->obj = func_00100D00(g->unitA);
        g->tex[0] = dotr_b_sheet(5, 0);
        g->tex[1] = dotr_b_sheet(5, 1);
        g->tex[2] = dotr_b_sheet(5, 2);
        g->tex[3] = dotr_b_sheet(5, 3);
        g->tex[4] = dotr_b_sheet(4, 0xF);
        func_001F5F90(g->unitB, &g->tgt);
        g->jn[0] = func_001F5560(g->unitA, 0xE, 1);
        g->jn[1] = func_001F5560(g->unitA, 0x16, 0);
        g->on = 0;
        for (j = 0; j < 17; j++) {
            h = 30.0f * func_0020B480((j << 15) >> 4);
            r = func_001A6C60(func_001A6C48(30.0f, 2.0f) - func_001A6C48(h, 2.0f));
            for (k = 0; k < 17; k++) {
                g->grid[j][k].x = r * func_0020B550((k << 16) >> 4);
                g->grid[j][k].y = h;
                g->grid[j][k].z = r * func_0020B480((k << 16) >> 4);
                g->grid[j][k].w = 1.0f;
            }
        }
        g->on2 = 0;
        g->t2 = 0;
        for (i = 0; i < 17; i++) {
            f = (f32)i / 16.0f;
            a = 128.0f * (1.0f - f);
            s = a + 128.0f * f;
            g->col[i][0] = (u32)s;
            g->col[i][1] = (u32)s;
            g->col[i][2] = (u32)s;
            g->col[i][3] = (u32)a;
        }
        for (i = 0; i < 16; i++) {
            g->fan[i].on = 0;
        }
        g->on3 = 0;
        g->on4 = 0;
        for (i = 0; i < 8; i++) {
            g->shard[i].on = 0;
        }
        g->on5 = 0;
        return 0;
    }
    func_00205CA0(m3);
    func_001F53C0(1, g->unitA, &g->posA);
    func_001F53C0(1, g->unitB, &g->posB);
    for (i = 0; i < 2; i++) {
        func_001F5620(g->unitA, g->jn[i], &g->jp[i]);
        func_00187B18(&v, &g->jp[i], &g->posB);
        func_00100E40(&g->mat[i], &v);
    }
    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    dotr_b_mesh_anchor(&g->posA, m, &g->scrA, &depth);
    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    dotr_b_mesh_anchor(&g->tgt, m, &g->scrB, &depth);

    if (g->t == 0xAB) {
        g->on4 = 1;
        g->t4 = 0;
    }
    if (g->on4 == 1) {
        dotr_mesh_begin(&flat, DOTR_MESH_RECT);
        dotr_mesh_blend(&flat, DOTR_MESH_OVER);
        alpha = (u32)(128.0f * ((f32)(0x20 - g->t4) / 32.0f));
        flat.c.r = 0xFF;
        flat.c.g = 0xFF;
        flat.c.b = 0xFF;
        flat.c.a = alpha;
        flat.c.q = 1.0f;
        view_flat.v[0][0] = 1728.0f;
        view_flat.v[0][1] = 1824.0f;
        view_flat.v[0][2] = 0x1.fffffp-1f;
        view_flat.v[1][0] = 2368.0f;
        view_flat.v[1][1] = 2272.0f;
        view_flat.v[1][2] = 0x1.fffffp-1f;
        dotr_b_mesh_submit(&view_flat, &flat, 0);
        g->t4++;
        if (g->t4 > 0x20) {
            g->on4 = 0;
        }
    }

    if (g->t > 0xAB && g->t < 0x140 && g->t % 2 == 0) {
        g->on3 = 1;
        g->t3 = 0;
    }
    if (g->on3 == 1) {
        dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
        dotr_mesh_texels(&spr);
        dotr_mesh_blend(&spr, DOTR_MESH_OVER);
        buf = dotr_b_mesh_group_begin();
        dotr_mesh_surface(&spr, DOTR_MESH_DISPLAY, 1);
        alpha = (u32)(32.0f * (f32)(1 - g->t3));
        spr.c.r = 0xFF;
        spr.c.g = 0xFF;
        spr.c.b = 0xFF;
        spr.c.a = alpha;
        spr.c.q = 1.0f;
        ((Uv_b182_01E00080 *)(s32)&spr.uv0)->u = 0;
        ((Uv_b182_01E00080 *)(s32)&spr.uv0)->v = 0;
        ((Uv_b182_01E00080 *)(s32)&spr.uv1)->u = 0x2800;
        ((Uv_b182_01E00080 *)(s32)&spr.uv1)->v = 0x1C00;
        for (i = 0; i < 4; i++) {
            f = 1.0f + 0.1f * (i + 1) / 4.0f;
            j = (s32)(320.0f * f);
            x = (s32)(224.0f * f);
            view_spr.v[0][0] = 2048 - j;
            view_spr.v[0][1] = 2048 - x;
            view_spr.v[0][2] = 0x1.fffffp-1f;
            view_spr.v[1][0] = j + 2048;
            view_spr.v[1][1] = x + 2048;
            view_spr.v[1][2] = 0x1.fffffp-1f;
            dotr_b_mesh_submit(&view_spr, &spr, 0);
        }
        dotr_b_mesh_group_at(buf, 0);
        g->t3++;
        if (g->t3 > 1) {
            g->on3 = 0;
        }
    }

    if (g->t == 0xAB) {
        g->on2 = 1;
        g->t2 = 0;
    }
    w = func_00101020((f32)g->t2, 16.0f) * func_00100FF0((f32)g->t2, 149.0f, 133.0f);
    if (g->on2 == 1) {
        dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
        dotr_mesh_texels(&spr);
        dotr_mesh_surface(&spr, (unsigned)(g->tex[4]), 1);
        dotr_mesh_blend(&spr, DOTR_MESH_ADD);
        r = 3.0f;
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
        ((Uv_b182_01E00080 *)(s32)&spr.uv0)->u = 0xB10;
        ((Uv_b182_01E00080 *)(s32)&spr.uv0)->v = 0x610;
        ((Uv_b182_01E00080 *)(s32)&spr.uv1)->u = 0xCF0;
        ((Uv_b182_01E00080 *)(s32)&spr.uv1)->v = 0x7F0;
        for (i = 0; i < 2; i++) {
            if (i == 0) {
                alpha = (u32)(255.0f * (0.7f + 0.3f * (g->t2 % 2)) * w);
                spr.c.r = 0x40;
                spr.c.g = 0x40;
                spr.c.b = 0xFF;
                spr.c.a = alpha;
                spr.c.q = 1.0f;
            } else {
                alpha = (u32)(255.0f * (0.7f + 0.3f * (g->t2 % 2)) * w);
                spr.c.r = 0xFF;
                spr.c.g = 0x40;
                spr.c.b = 0x40;
                spr.c.a = alpha;
                spr.c.q = 1.0f;
            }
            func_0020EB40(m);
            func_0020BBB0(m2);
            func_00187B60(m2, m2, &g->jp[i]);
            func_0020BC00(m, m2);
            dotr_b_mesh_draw(cn, m, &spr, &depth, DOTR_ORDER_FRONT_BIAS);
        }
        g->t2++;
        if (g->t2 > 0x95) {
            g->on2 = 0;
        }
    }

    if (g->t > 0xAB && g->t < 0x140) {
        n = g->t % 16;
        g->fan[n].on = 1;
        g->fan[n].t = 0;
        for (i = 0; i < 2; i++) {
            for (j = 0; j < 3; j++) {
                g->fan[n].life[i][j] = (s32)(16.0f * (0.7f + 0.3f * ((func_0019A5C8() >> 23) % 256) / 256.0f));
                g->fan[n].w[i][j] = 5.0f * (0.5f + 0.5f * ((func_0019A5C8() >> 23) % 256 + 1) / 256.0f);
                g->fan[n].len[i][j] = -300.0f * (0.7f + 0.3f * ((func_0019A5C8() >> 23) % 256 + 1) / 256.0f);
                g->fan[n].amp[i][j] = 25.0f * (0.5f + 0.5f * ((func_0019A5C8() >> 23) % 256 + 1) / 256.0f);
                func_0020BBB0(&g->fan[n].m[i][j]);
                func_00100E00(&g->fan[n].m[i][j], ((func_0019A5C8() >> 23) % 256 * 0x71C >> 8) - 0x38E, 1);
                func_00100E00(&g->fan[n].m[i][j], ((func_0019A5C8() >> 23) % 256 * 0x71C >> 8) - 0x38E, 0);
                func_00100E00(&g->fan[n].m[i][j], (j << 16) / 3, 2);
            }
        }
    }

    dotr_mesh_begin(&pk, DOTR_MESH_LIT);
    dotr_mesh_blend(&pk, DOTR_MESH_ADD);
    for (i = 0; i < 16; i++) {
        if (g->fan[i].on == 0) {
            continue;
        }
        for (j = 0; j < 2; j++) {
            if (j == 0) {
                dotr_mesh_surface(&pk, (unsigned)(g->tex[2]), 1);
            } else {
                dotr_mesh_surface(&pk, (unsigned)(g->tex[3]), 1);
            }
            for (k = 0; k < 3; k++) {
                if (g->fan[i].t > g->fan[i].life[j][k]) {
                    continue;
                }
                func_0020EB40(m);
                func_0020C940(m2, NULL, NULL, &g->jp[j]);
                func_0020BC00(m2, &g->mat[j]);
                func_0020BC00(m2, &g->fan[i].m[j][k]);
                func_0020BC00(m, m2);
                h = 1.0f - func_00100D50(g->fan[i].t, g->fan[i].life[j][k], 1);
                e = (32.0f * (k % 4)) / 128.0f;
                z0 = 0.25f + e;
                ph = i * 0xD05 + j * 0x115C + k * 0x15B3;
                for (l = 0; l < 16; l++) {
                    z1 = 1.0f + (1.0f - h);
                    alpha = (u32)(w * (g->col[l][3] * h));
                    a2 = (u32)(w * (g->col[l + 1][3] * h));
                    pk.v[0].c.r = g->col[l][0];
                    pk.v[0].c.g = g->col[l][1];
                    pk.v[0].c.b = g->col[l][2];
                    pk.v[0].c.a = alpha;
                    pk.v[0].c.q = 1.0f;
                    pk.v[2].c.r = g->col[l + 1][0];
                    pk.v[2].c.g = g->col[l + 1][1];
                    pk.v[2].c.b = g->col[l + 1][2];
                    pk.v[2].c.a = a2;
                    pk.v[2].c.q = 1.0f;
                    pk.v[1].c = pk.v[0].c;
                    pk.v[3].c = pk.v[2].c;
                    t0 = (128.0f * (l % 3) / 3.0f) / 128.0f;
                    t1 = (128.0f * (l % 3 + 1) / 3.0f) / 128.0f;
                    pk.v[0].s = e;
                    pk.v[0].t = t0;
                    pk.v[1].s = z0;
                    pk.v[1].t = t0;
                    pk.v[2].s = e;
                    pk.v[2].t = t1;
                    pk.v[3].s = z0;
                    pk.v[3].t = t1;
                    s0 = l / 16.0f;
                    s1 = (l + 1) / 16.0f;
                    r = g->fan[i].len[j][k] * s0;
                    a = g->fan[i].w[j][k] * h;
                    f = g->fan[i].len[j][k] * s1;
                    x0 = s0 * (z1 * (g->fan[i].amp[j][k] * func_0020B550((ph + ((l << 17) >> 4)) & 0xFFFF)));
                    x1 = s1 * (z1 * (g->fan[i].amp[j][k] * func_0020B550((ph + (((l + 1) << 17) >> 4)) & 0xFFFF)));
                    cn[0].x = x0;
                    cn[0].y = -a + x0;
                    cn[0].z = r;
                    cn[0].w = 1.0f;
                    cn[1].x = x0;
                    cn[1].y = a + x0;
                    cn[1].z = r;
                    cn[1].w = 1.0f;
                    cn[2].x = x1;
                    cn[2].y = -a + x1;
                    cn[2].z = f;
                    cn[2].w = 1.0f;
                    cn[3].x = x1;
                    cn[3].y = a + x1;
                    cn[3].z = f;
                    cn[3].w = 1.0f;
                    dotr_b_mesh_draw(cn, m, &pk, &depth, DOTR_ORDER_ZERO);
                }
            }
        }
        g->fan[i].t++;
        if (g->fan[i].t > 16) {
            g->fan[i].on = 0;
        }
    }

    if (g->t > 0xAB && g->t < 0x140) {
        n = g->t % 8;
        g->shard[n].on = 1;
        g->shard[n].t = 0;
        for (k = 0; k < 16; k++) {
            g->shard[n].life[k] = (s32)(8.0f * (0.3f + 0.7f * ((func_0019A5C8() >> 23) % 256) / 256.0f));
            g->shard[n].size[k] = 10.0f * (0.3f + 0.7f * ((func_0019A5C8() >> 23) % 256) / 256.0f);
            g->shard[n].ang[k] = (func_0019A5C8() >> 23) % 256 << 16 >> 8;
            g->shard[n].pos = g->posB;
            func_00101080(&g->shard[n].v[k], 1.5f);
        }
    }

    dotr_mesh_begin(&tx, DOTR_MESH_SHEET);
    dotr_mesh_texels(&tx);
    dotr_mesh_blend(&tx, DOTR_MESH_ADD);
    dotr_mesh_surface(&tx, g->tex[4], 1);
    dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
    dotr_mesh_texels(&spr);
    dotr_mesh_blend(&spr, DOTR_MESH_ADD);
    dotr_mesh_surface(&spr, g->tex[4], 1);
    for (i = 0; i < 8; i++) {
        if (g->shard[i].on == 0) {
            continue;
        }
        for (k = 0; k < 16; k++) {
            if (g->shard[i].t <= g->shard[i].life[k]) {
            h = func_0020B480((g->shard[i].t << 14) / g->shard[i].life[k]);
            if (k % 2 == 0) {
                alpha = (u32)(64.0f * h);
                tx.c.r = 0xFF;
                tx.c.g = 0x40;
                tx.c.b = 0x40;
                tx.c.a = alpha;
                tx.c.q = 1.0f;
                alpha = (u32)(255.0f * h);
                spr.c.r = 0xFF;
                spr.c.g = 0x40;
                spr.c.b = 0x40;
                spr.c.a = alpha;
                spr.c.q = 1.0f;
            } else {
                alpha = (u32)(64.0f * h);
                tx.c.r = 0x40;
                tx.c.g = 0x40;
                tx.c.b = 0xFF;
                tx.c.a = alpha;
                tx.c.q = 1.0f;
                alpha = (u32)(255.0f * h);
                spr.c.r = 0x40;
                spr.c.g = 0x40;
                spr.c.b = 0xFF;
                spr.c.a = alpha;
                spr.c.q = 1.0f;
            }
            x = k % 4 % 2 * 0x3B + 0xA;
            y = k % 4 / 2 * 64 + 0x80;
            ((Uv_b182_01E00080 *)(s32)&tx.v[0].uv)->u = x << 4;
            ((Uv_b182_01E00080 *)(s32)&tx.v[0].uv)->v = y << 4;
            ((Uv_b182_01E00080 *)(s32)&tx.v[1].uv)->u = (x + 0x3B) << 4;
            ((Uv_b182_01E00080 *)(s32)&tx.v[1].uv)->v = y << 4;
            ((Uv_b182_01E00080 *)(s32)&tx.v[2].uv)->u = x << 4;
            ((Uv_b182_01E00080 *)(s32)&tx.v[2].uv)->v = (y + 0x40) << 4;
            ((Uv_b182_01E00080 *)(s32)&tx.v[3].uv)->u = (x + 0x3B) << 4;
            ((Uv_b182_01E00080 *)(s32)&tx.v[3].uv)->v = (y + 0x40) << 4;
            ((Uv_b182_01E00080 *)(s32)&spr.uv0)->u = 0xB00;
            ((Uv_b182_01E00080 *)(s32)&spr.uv0)->v = 0x600;
            ((Uv_b182_01E00080 *)(s32)&spr.uv1)->u = 0xD00;
            ((Uv_b182_01E00080 *)(s32)&spr.uv1)->v = 0x800;
            r = g->shard[i].size[k];
            h = 0.5f * r * func_0020B550((g->shard[i].t << 14) / g->shard[i].life[k]);
            cn[0].x = -r + h;
            cn[0].y = -r - h;
            cn[0].z = 0.0f;
            cn[0].w = 1.0f;
            cn[1].x = r + h;
            cn[1].y = -r - h;
            cn[1].z = 0.0f;
            cn[1].w = 1.0f;
            cn[2].x = -r - h;
            cn[2].y = r + h;
            cn[2].z = 0.0f;
            cn[2].w = 1.0f;
            cn[3].x = r - h;
            cn[3].y = r + h;
            cn[3].z = 0.0f;
            cn[3].w = 1.0f;
            func_0020EB40(m);
            func_00187B00(&v, &g->shard[i].v[k], &g->shard[i].pos);
            func_00187B60(m2, m3, &v);
            func_00100E00(m2, g->shard[i].ang[k], 2);
            func_0020BC00(m, m2);
            dotr_b_mesh_draw(cn, m, &tx, &depth, DOTR_ORDER_FRONT_BIAS);
            r = 0.05f * g->shard[i].size[k];
            cn[0].x = -r;
            cn[0].y = -r;
            cn[0].z = 0.0f;
            cn[0].w = 1.0f;
            cn[1].x = r;
            cn[1].y = r;
            cn[1].z = 0.0f;
            cn[1].w = 1.0f;
            func_0020EB40(m);
            func_00187B48(&v, &g->shard[i].v[k], -1.0f * (0.8f + 0.2f * g->shard[i].t / (f32)g->shard[i].life[k]));
            func_00187B00(&v, &v, &g->shard[i].pos);
            func_00187B60(m2, m3, &v);
            func_0020BC00(m, m2);
            dotr_b_mesh_draw(cn, m, &spr, &depth, DOTR_ORDER_FRONT_BIAS);
            }
        }
        g->shard[i].t++;
        if (g->shard[i].t > 8) {
            g->shard[i].on = 0;
        }
    }

    if (g->t == 0x40) {
        g->on = 1;
        g->t1 = 0;
    }
    if (g->on == 1) {
        func_0020EB40(m);
        func_0020BBB0(m2);
        func_0020BC00(m, m2);
        v.x = 0.0f;
        v.y = 0.0f;
        v.z = 0.0f;
        v.w = 1.0f;
        v.y = g->posA.y;
        dotr_b_mesh_samples(&v, m, &xyz, &depth, 1, 0);
        dotr_mesh_begin(&tri, DOTR_MESH_LIT_TRI);
        dotr_mesh_texels(&tri);
        dotr_mesh_blend(&tri, DOTR_MESH_OVER);
        buf = dotr_b_mesh_group_begin();
        D_01E03380_b182 = (s32)g;
        dotr_b_mesh_shot(&tri, -1, 1);
        dotr_b_mesh_post(func_01E02CD0_b182);
        a = func_00101020((f32)g->t1, 16.0f) * func_00100FF0((f32)g->t1, 256.0f, 240.0f);
        e = func_00101020((f32)g->t1, 16.0f) * func_00100FF0((f32)g->t1, 256.0f, 240.0f);
        for (i = 0; i < 1; i++) {
            alpha = (u32)(128.0f * a);
            a2 = (u32)(128.0f * e);
            tri.v[0].c.r = 0x80;
            tri.v[0].c.g = 0x80;
            tri.v[0].c.b = 0x80;
            tri.v[0].c.a = alpha;
            tri.v[0].c.q = 1.0f;
            tri.v[1].c.r = 0x80;
            tri.v[1].c.g = 0x80;
            tri.v[1].c.b = 0x80;
            tri.v[1].c.a = a2;
            tri.v[1].c.q = 1.0f;
            tri.v[2].c = tri.v[1].c;
            for (j = 0; j < 8; j++) {
                x = (s32)g->scrA.x;
                y = (s32)g->scrA.y;
                ((Uv_b182_01E00080 *)(s32)&tri.v[0].uv)->u = x << 4;
                ((Uv_b182_01E00080 *)(s32)&tri.v[0].uv)->v = y << 4;
                x = (s32)D_28B960[j].x;
                y = (s32)D_28B960[j].y;
                ((Uv_b182_01E00080 *)(s32)&tri.v[1].uv)->u = x << 4;
                ((Uv_b182_01E00080 *)(s32)&tri.v[1].uv)->v = y << 4;
                x = (s32)D_28B960[j + 1].x;
                y = (s32)D_28B960[j + 1].y;
                ((Uv_b182_01E00080 *)(s32)&tri.v[2].uv)->u = x << 4;
                ((Uv_b182_01E00080 *)(s32)&tri.v[2].uv)->v = y << 4;
                func_00187B18((void *)&out[0], &D_28B960[j], (void *)&g->scrA);
                func_00187B18(&out[1], &D_28B960[j + 1], &g->scrA);
                func_00187B48((void *)&out[0], &out[0], 1.0f);
                func_00187B48(&out[1], &out[1], 1.0f);
                func_00187B00(&out[0], &out[0], &g->scrA);
                func_00187B00(&out[1], &out[1], &g->scrA);
                x = (s32)g->scrA.x;
                y = (s32)g->scrA.y;
                view_tri.v[0][0] = x + 1728;
                view_tri.v[0][1] = y + 1824;
                view_tri.v[0][2] = 0x1.fffffp-1f;
                x = (s32)out[0].x;
                y = (s32)out[0].y;
                view_tri.v[1][0] = x + 1728;
                view_tri.v[1][1] = y + 1824;
                view_tri.v[1][2] = 0x1.fffffp-1f;
                x = (s32)out[1].x;
                y = (s32)out[1].y;
                view_tri.v[2][0] = x + 1728;
                view_tri.v[2][1] = y + 1824;
                view_tri.v[2][2] = 0x1.fffffp-1f;
                dotr_b_mesh_submit(&view_tri, &tri, 0);
            }
        }
        dotr_b_mesh_group_at(buf, 0);
        g->t1++;
        if (g->t1 > 0x100) {
            g->on = 0;
        }
    }

    if (g->t > 0xAB && g->t < 0x140 && g->t % 2 == 0) {
        dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
        dotr_mesh_texels(&spr);
        dotr_mesh_blend(&spr, DOTR_MESH_OVER);
        buf = dotr_b_mesh_group_begin();
        D_01E03380_b182 = (s32)g;
        dotr_b_mesh_shot(&spr, g->unitB, 1);
        dotr_b_mesh_post(func_01E03240_b182);
        spr.c.r = 0x80;
        spr.c.g = 0x80;
        spr.c.b = 0x80;
        spr.c.a = 0x80;
        spr.c.q = 1.0f;
        ((Uv_b182_01E00080 *)(s32)&spr.uv0)->u = 0;
        ((Uv_b182_01E00080 *)(s32)&spr.uv0)->v = 0;
        ((Uv_b182_01E00080 *)(s32)&spr.uv1)->u = 0x2800;
        ((Uv_b182_01E00080 *)(s32)&spr.uv1)->v = 0x1C00;
        view_spr.v[0][0] = 1728.0f;
        view_spr.v[0][1] = 1824.0f;
        view_spr.v[0][2] = 0x1.fffffp-1f;
        view_spr.v[1][0] = 2368.0f;
        view_spr.v[1][1] = 2272.0f;
        view_spr.v[1][2] = 0x1.fffffp-1f;
        dotr_b_mesh_submit(&view_spr, &spr, 0);
        dotr_b_mesh_group_at(buf, 0);
    }

    if (g->t == 0x1C) {
        g->on5 = 1;
        g->t5 = 0;
    }
    if (g->on5 == 1) {
        dotr_mesh_begin(&tri, DOTR_MESH_LIT_TRI);
        dotr_mesh_texels(&tri);
        dotr_mesh_blend(&tri, DOTR_MESH_ADD);
        buf = dotr_b_mesh_group_begin();
        dotr_b_mesh_shot(&tri, g->unitA, 1);
        alpha = (0x10 - g->t5) * 128 >> 4;
        tri.v[0].c.r = 0xFF;
        tri.v[0].c.g = 0xFF;
        tri.v[0].c.b = 0xFF;
        tri.v[0].c.a = 0;
        tri.v[0].c.q = 1.0f;
        tri.v[1].c.r = 0xFF;
        tri.v[1].c.g = 0xFF;
        tri.v[1].c.b = 0xFF;
        tri.v[1].c.a = alpha;
        tri.v[1].c.q = 1.0f;
        tri.v[2].c = tri.v[1].c;
        r = 0.5f * func_00100D50(g->t5, 0x10, 1);
        for (i = 0; i < 3; i++) {
            f = 1.0f + r * (i + 1) / 3.0f;
            for (j = 0; j < 8; j++) {
                x = (s32)g->scrA.x;
                y = (s32)g->scrA.y;
                ((Uv_b182_01E00080 *)(s32)&tri.v[0].uv)->u = x << 4;
                ((Uv_b182_01E00080 *)(s32)&tri.v[0].uv)->v = y << 4;
                x = (s32)D_28B960[j].x;
                y = (s32)D_28B960[j].y;
                ((Uv_b182_01E00080 *)(s32)&tri.v[1].uv)->u = x << 4;
                ((Uv_b182_01E00080 *)(s32)&tri.v[1].uv)->v = y << 4;
                x = (s32)D_28B960[j + 1].x;
                y = (s32)D_28B960[j + 1].y;
                ((Uv_b182_01E00080 *)(s32)&tri.v[2].uv)->u = x << 4;
                ((Uv_b182_01E00080 *)(s32)&tri.v[2].uv)->v = y << 4;
                func_00187B18((void *)&out[0], &D_28B960[j], (void *)&g->scrA);
                func_00187B18(&out[1], &D_28B960[j + 1], &g->scrA);
                func_00187B48(&out[0], &out[0], f);
                func_00187B48(&out[1], &out[1], f);
                func_00187B00(&out[0], &out[0], &g->scrA);
                func_00187B00(&out[1], &out[1], &g->scrA);
                x = (s32)g->scrA.x;
                y = (s32)g->scrA.y;
                view_tri.v[0][0] = x + 1728;
                view_tri.v[0][1] = y + 1824;
                view_tri.v[0][2] = 0x1.fffffp-1f;
                x = (s32)out[0].x;
                y = (s32)out[0].y;
                view_tri.v[1][0] = x + 1728;
                view_tri.v[1][1] = y + 1824;
                view_tri.v[1][2] = 0x1.fffffp-1f;
                x = (s32)out[1].x;
                y = (s32)out[1].y;
                view_tri.v[2][0] = x + 1728;
                view_tri.v[2][1] = y + 1824;
                view_tri.v[2][2] = 0x1.fffffp-1f;
                dotr_b_mesh_submit(&view_tri, &tri, 0);
            }
        }
        dotr_b_mesh_group_at(buf, 0);
        g->t5++;
        if (g->t5 > 16) {
            g->on5 = 0;
        }
    }

    func_001F6D00((u8)((func_00101050(0x160 - g->t, 0, 32) * (func_00101050(g->t, 0, 32) * -96) >> 10) + 0x80));
    if (g->t == 0xA1) {
        ret = 1;
    } else {
        if (g->t > 0xAB && g->t < 0x140) {
            ret = 6;
        }
        if (g->t == 0x140) {
            ret = 3;
        }
    }
    g->t++;
    if (g->t > 0x160) {
        ret = 8;
    }
    return ret;
}

#pragma optimization_level reset

/* shape b182:01E02CD0 (Gb182_GenAuraTex), 345 insns, 1 copy (-O3,p): b217:01E02FD0 at -O3 with two textures picked by
   the object mode parity and the grid at 0x140: draw a grey backdrop rect, then the 17x17 point grid as 16x16
   textured quads under the camera matrix times the object position and a random tilt */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b182_01E02CD0;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Xyz_b182_01E02CD0 v[2];
    u64 tail;
} Flat_b182_01E02CD0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Rgbaq_b182_01E02CD0;

typedef struct {
    Rgbaq_b182_01E02CD0 c;
    f32 s, t;
    Xyz_b182_01E02CD0 p;
} Tv_b182_01E02CD0;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Tv_b182_01E02CD0 v[4];
    u8 tail[0x20];
} Tex_b182_01E02CD0;

typedef struct {
    s32 mode;
    u8 pad4[0xC];
    void *tex0;
    void *tex1;
    u8 pad18[0x18];
    u8 pos[0x10];
    u8 pad40[0x100];
    Vec4f grid[17][17];
} Obj_b182_01E02CD0;

extern s32 D_01E03380_b182;

#pragma optimization_level 3

static DOTR_MODEL_RESULT func_01E02CD0_b182(void *buf) {
    dotr_mesh_span_t view_flat;
    extern void *func_00209F70(void *, u32);
    extern s64 func_00208D00(s32 mode);

    extern void func_00187B60(void *, void *, void *);
    extern void func_00100E00(void *, s32, s32);
    extern s32 func_00100BA0(void *, void *, void *, void *, void *, void *, f32 *);
    Obj_b182_01E02CD0 *o __attribute__((aligned(16)));
    s32 i __attribute__((aligned(16)));
    f32 m[4][4];
    f32 m2[4][4];
    Flat_b182_01E02CD0 flat __attribute__((aligned(8)));
    Tex_b182_01E02CD0 pk __attribute__((aligned(8)));
    f32 depth;
    void *p;
    s32 j;
    f32 t0;
    f32 t1;
    f32 s0;
    f32 s1;

    o = (void *)D_01E03380_b182;
    dotr_mesh_begin(&flat, DOTR_MESH_RECT);
    dotr_mesh_blend(&flat, DOTR_MESH_DARK);
    flat.r = 0x40;
    flat.g = 0x40;
    flat.b = 0x40;
    flat.a = 0x80;
    flat.q = 1.0f;
    view_flat.v[0][0] = 1727.5f;
    view_flat.v[0][1] = 1823.5f;
    view_flat.v[0][2] = 0x1.fffffp-1f;
    view_flat.v[1][0] = 2367.5f;
    view_flat.v[1][1] = 2271.5f;
    view_flat.v[1][2] = 0x1.fffffp-1f;
    dotr_b_mesh_submit(&view_flat, &flat, 0);
    dotr_mesh_begin(&pk, DOTR_MESH_LIT);
    dotr_mesh_blend(&pk, DOTR_MESH_ADD);
    if (o->mode % 2 == 0) {
        dotr_mesh_surface(&pk, (unsigned)o->tex0, 1);
    } else {
        dotr_mesh_surface(&pk, (unsigned)o->tex1, 1);
    }
    dotr_b_mesh_wrap(&pk,1);
    func_0020EB40(m);
    func_0020BBB0(m2);
    func_00187B60(m2, m2, o->pos);
    func_00100E00(m2, (func_0019A5C8() >> 23) % 256 << 16 >> 8, 0);
    func_00100E00(m2, (func_0019A5C8() >> 23) % 256 << 16 >> 8, 1);
    func_00100E00(m2, (func_0019A5C8() >> 23) % 256 << 16 >> 8, 2);
    func_0020BC00(m, m2);
    pk.v[0].c.r = 0x80;
    pk.v[0].c.g = 0x80;
    pk.v[0].c.b = 0x80;
    pk.v[0].c.a = 0x80;
    pk.v[0].c.q = 1.0f;
    pk.v[1].c = pk.v[0].c;
    pk.v[2].c = pk.v[0].c;
    pk.v[3].c = pk.v[0].c;
    for (i = 0; i < 16; i++) {
        t0 = (f32)(i % 4) / 4.0f;
        t1 = (f32)(i % 4 + 1) / 4.0f;
        for (j = 0; j < 16; j++) {
            s0 = (f32)(j % 4) / 4.0f;
            s1 = (f32)(j % 4 + 1) / 4.0f;
            pk.v[0].s = s0;
            pk.v[0].t = t0;
            pk.v[1].s = s1;
            pk.v[1].t = t0;
            pk.v[2].s = s0;
            pk.v[2].t = t1;
            pk.v[3].s = s1;
            pk.v[3].t = t1;
            dotr_b_mesh_draw_corners(&o->grid[i][j], &o->grid[i][j + 1], &o->grid[i + 1][j], &o->grid[i + 1][j + 1], m, &pk, &depth, DOTR_ORDER_FRONT_BIAS);
        }
    }
    return NULL;
}

#pragma optimization_level reset

/* shape b066:01E03BE0, 69 insns, 8 copies: one flat GS sprite (RGBAQ, XYZ2, XYZ2) in grey 0x80, drawn between two
   func_00209F70 calls (mask 0xFF000000 on, then off) */

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
} Hdr_b066_01E03BE0;

typedef struct {
    Hdr_b066_01E03BE0 h;
    u8 r, g, b, a;
    f32 q;
    u64 x0 : 16;
    u64 y0 : 16;
    u64 z0 : 24;
    u64 f0 : 8;
    u64 x1 : 16;
    u64 y1 : 16;
    u64 z1 : 24;
    u64 f1 : 8;
} Pkt_b066_01E03BE0;

static DOTR_MODEL_RESULT func_01E03240_b182(void *arg0) {
    dotr_mesh_span_t view_p;

    Pkt_b066_01E03BE0 p;
    void *ctx;

    dotr_mesh_begin(&p, DOTR_MESH_RECT);
    dotr_mesh_blend(&p, DOTR_MESH_DIFFERENCE);
    p.r = 0x80;
    p.g = 0x80;
    p.b = 0x80;
    p.a = 0xFF;
    p.q = 1.0f;
    view_p.v[0][0] = 1727.5f;
    view_p.v[0][1] = 1823.5f;
    view_p.v[0][2] = 0x1.fffffp-1f;
    view_p.v[1][0] = 2367.5f;
    view_p.v[1][1] = 2271.5f;
    view_p.v[1][2] = 0x1.fffffp-1f;
    dotr_b_mesh_submit(&view_p, &p, 0);
    return NULL;
}
