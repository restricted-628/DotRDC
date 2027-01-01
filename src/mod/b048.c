#include "common.h"

/* shape b048:01E00080 (b048), 1582 insns, 1 copy: b048 scene manager (b204:01E00080's form with frame-list spawns):
   setup clears the 0xCB10 scene, takes both units, three textures, the target and joint 0x1D, seeds a 17x17 phase
   table; at frames 0x95 / 0xBA / 0xD8 / 0xF6 / 0x10D fires a burst (length 64) from the joint toward a jittered
   target drawing a rippled 17x17 cone grid as 16x16 textured quads with a puff trail, a 16-spark ring and a 64-sprite
   wave left at the burst's end point; returns 1 / 6 / 2 / 8 at 0xCB / 0xD6..0x18C / 0x18D / >0x18E; the ring spawn
   header takes (void)n */

#include "dreamcast/battle_ripple.h"

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    s32 n;
    s32 len;
    Vec4f base;
    Vec4f dir;
    f32 mat[4][4];
} Burst_b048_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 c[4];
    u8 padC[4];
    Vec4f p;
    Vec4f v[4];
} Puff_b048_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 c[16];
    u8 pad18[8];
    Vec4f p;
    Vec4f v[16];
} Ring_b048_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 c[64];
    u8 pad48[8];
    Vec4f p;
    Vec4f v[64];
} Wave_b048_01E00080;

typedef struct {
    s32 t;
    s32 unitA;
    s32 unitB;
    s32 obj;
    s32 tex[3];
    u8 pad1C[4];
    Vec4f tgt;
    s32 m0;
    u8 pad34[0xC];
    Vec4f pos0;
    s32 nburst;
    u8 pad54[0xC];
    Vec4f grid[17][17];
    s32 phase[17][17];
    u8 pad16E4[0xC];
    Burst_b048_01E00080 burst[10];
    Puff_b048_01E00080 puff[10][1][32];
    Ring_b048_01E00080 ring[10];
    s32 nwave;
    u8 pad8404[0xC];
    Wave_b048_01E00080 wave[10];
} Scene_b048_01E00080;

static s32 func_01E00080_b048(s32 arg0, s32 code) {
    Scene_b048_01E00080 *g = (Scene_b048_01E00080 *)arg0;
    extern void func_00195108(void *, s32);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_00100D00(s32);
    extern s32 func_001F5F90(s32, void *);
    extern s32 func_001F5560(s32, s32, s32);
    extern s32 func_0019A5C8(void);
    extern f32 func_0020B550(s32);
    extern f32 func_0020B480(s32);
    extern void func_00205CA0(void *);
    extern s32 func_001F5620(s32, s32, void *);
    extern void func_00187B18(void *v0, void *v1, void *v2);
    extern void func_00100E00(void *, s32, s32);
    extern f32 func_001A6C18(f32, f32);
    extern void func_00101080(void *, f32);
    extern void func_0020EB40(void *);
    extern void func_0020BBB0(void *);
    extern void func_0020BC00(void *, void *);
    extern void func_00187B60(void *, void *, void *);
    extern void func_00187B48(void *, void *, f32);
    extern void func_00187B00(void *, void *, void *);
    extern void func_001878E0(void *, void *, void *);
    s32 ret;
    s32 i;
    s32 j;
    s32 k;
    s32 q;
    s32 n;
    s32 y;
    s32 x;
    s32 ang;
    u8 alpha;
    f32 a;
    f32 d;
    f32 r;
    f32 s;
    f32 h;
    f32 w;
    f32 m[4][4];
    f32 m2[4][4];
    f32 m3[4][4];
    Vec4f cn[2];
    Vec4f out[2];
    Vec4f v;
    Vec4f v2;
    Vec4f v3;

    ret = 0;
    if (code >= 0) {
        func_00195108(g, 0xCB10);
        g->t = 0;
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        g->obj = func_00100D00(g->unitA);
        g->m0 = func_001F5560(g->unitA, 0x1D, 1);
        func_001F5F90(g->unitB, &g->tgt);
        g->nburst = 0;
        for (i = 0; i < 17; i++) {
            for (j = 0; j < 16; j++) {
                g->phase[i][j] = (func_0019A5C8() >> 23) % 256 << 16 >> 8;
            }
            g->phase[i][16] = g->phase[i][0];
        }
        for (i = 0; i < 10; i++) {
            g->burst[i].on = 0;
            g->burst[i].n = 0;
        }
        for (i = 0; i < 10; i++) {
            for (j = 0; j < 1; j++) {
                for (k = 0; k < 32; k++) {
                    g->puff[i][j][k].on = 0;
                }
            }
        }
        for (i = 0; i < 10; i++) {
            g->ring[i].on = 0;
        }
        g->nwave = 0;
        for (i = 0; i < 10; i++) {
            g->wave[i].on = 0;
        }
        return 0;
    }
    func_00205CA0(m3);
    func_001F5620(g->unitA, g->m0, &g->pos0);
    g->pos0.z += 0.0f * g->obj;
    if (g->t == 0x95 || g->t == 0xBA || g->t == 0xD8 || g->t == 0xF6 || g->t == 0x10D) {
        n = g->nburst;
        g->burst[n].on = 1;
        g->burst[n].t = 0;
        g->burst[n].base = g->pos0;
        func_00101080(&v, 1.0f);
        func_00187B00(&v, &v, &g->tgt);
        func_00187B18(&g->burst[n].dir, &v, &g->pos0);
        n = g->nburst;
        (void)n;
        g->ring[n].on = 1;
        g->ring[n].t = 0;
        g->ring[n].p = g->pos0;
        for (j = 0; j < 16; j++) {
            g->ring[n].c[j] = (func_0019A5C8() >> 23) % 8;
            func_00101080(&g->ring[n].v[j], 0.7f);
        }
        g->nburst++;
        if (g->nburst >= 10) {
            g->nburst = 0;
        }
    }

    for (i = 0; i < 10; i++) {
        if (g->burst[i].on == 0) {
            continue;
        }
        func_0020EB40(m);
        func_00187B48(&v, &g->burst[i].dir, (f32)g->burst[i].t / 64.0f);
        v.y += 20.0f * func_0020B550(((g->burst[i].t << 15) >> 6) & 0xFFFF);
        func_00187B48(&v2, &g->burst[i].dir, (f32)(g->burst[i].t + 1) / 64.0f);
        v2.y += 20.0f * func_0020B550((((g->burst[i].t + 1) << 15) >> 6) & 0xFFFF);
        func_00187B18(&v2, &v2, &v);
        ang = -(s32)(65536.0f * (func_001A6C18(v2.y, v2.z) / 6.2831855f)) & 0xFFFF;
        func_0020BBB0(g->burst[i].mat);
        func_00100E00(g->burst[i].mat, ang, 0);
        func_00187B00(&v, &v, &g->burst[i].base);
        func_00187B60(m2, g->burst[i].mat, &v);
        v3 = v;
        func_0020BC00(m, m2);
        for (k = 0; k < 17; k++) {
            a = 4.0f * func_0020B480((k << 15) >> 4);
            d = func_001A6C60(func_001A6C48(4.0f, 2.0f) - func_001A6C48(a, 2.0f));
            for (j = 0; j < 17; j++) {
                x = (g->phase[k][j] - g->burst[i].t * 0x457) & 0xFFFF;
                y = ((i << 16) / 10 + (k % 8 << 16 >> 3) + (j % 8 << 16 >> 3) - g->burst[i].t * 0x8AE) & 0xFFFF;
                r = 1.0f + 0.1f * func_0020B550(x);
                r = d * (r + 0.1f * func_0020B550(y));
                y = (j << 16) >> 4;
                g->grid[k][j].x = r * func_0020B550(y);
                g->grid[k][j].y = r * func_0020B480(y);
                g->grid[k][j].z = 2.0f * (-2.0f + a);
                g->grid[k][j].w = 1.0f;
            }
        }
        w = -1.0f * (g->burst[i].t % 24) / 24.0f;
        dotr_ripple_grid(g->grid, m, w, DOTR_RIPPLE_RGBA(0xFF, 0xDC, 0x64, 150));
        n = g->burst[i].n;
        g->burst[i].n++;
        if (g->burst[i].n >= 32) {
            g->burst[i].n = 0;
        }
        g->puff[i][0][n].on = 1;
        g->puff[i][0][n].t = 0;
        g->puff[i][0][n].p = v;
        for (j = 0; j < 4; j++) {
            g->puff[i][0][n].c[j] = (func_0019A5C8() >> 23) % 8;
            func_00101080(&g->puff[i][0][n].v[j], 0.8f);
        }
        g->burst[i].t++;
        if (g->burst[i].t > 64) {
            g->burst[i].on = 0;
            n = g->nwave;
            g->wave[n].on = 1;
            g->wave[n].t = 0;
            g->wave[n].p = v3;
            for (j = 0; j < 64; j++) {
                g->wave[n].c[j] = (func_0019A5C8() >> 23) % 8;
                func_00101080(&g->wave[n].v[j], 1.7f);
            }
            g->nwave++;
            if (g->nwave >= 10) {
                g->nwave = 0;
            }
        }
    }

    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    for (i = 0; i < 10; i++) {
        for (j = 0; j < 1; j++) {
            for (k = 0; k < 32; k++) {
                if (g->puff[i][j][k].on == 0) {
                    continue;
                }
                r = 10.0f * (0.6f + 0.4f * g->puff[i][j][k].t / 32.0f);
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
                alpha = (32 - g->puff[i][j][k].t) * 80 >> 5;
                s = 0.2f + 0.8f * g->puff[i][j][k].t / 32.0f;
                for (q = 0; q < 4; q++) {
                    x = g->puff[i][j][k].c[q] % 4 * 32;
                    y = (g->puff[i][j][k].c[q] >> 2) * 32;
                    func_00187B48(&v, &g->puff[i][j][k].v[q], s);
                    func_00187B00(&v, &v, &g->puff[i][j][k].p);
                    func_00187B00(&out[0], &cn[0], &v);
                    func_00187B00(&out[1], &cn[1], (void *)&v);
                    dotr_ripple_sprite(out, m, x, y, DOTR_RIPPLE_PUFF,
                                       DOTR_RIPPLE_RGBA(0xFF, 0xDC, 0x64, alpha));
                }
                g->puff[i][j][k].t++;
                if (g->puff[i][j][k].t > 32) {
                    g->puff[i][j][k].on = 0;
                }
            }
        }
    }

    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    for (i = 0; i < 10; i++) {
        if (g->ring[i].on == 0) {
            continue;
        }
        r = 10.0f * (0.6f + 0.4f * g->ring[i].t / 64.0f);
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
        alpha = (64 - g->ring[i].t) << 6 >> 6;
        s = 0.2f + 0.8f * func_00100D50(g->ring[i].t, 0x40, 1);
        for (q = 0; q < 16; q++) {
            x = g->ring[i].c[q] % 4 * 32;
            y = (g->ring[i].c[q] >> 2) * 32;
            func_00187B48(&v, &g->ring[i].v[q], s);
            func_00187B00(&v, &v, &g->ring[i].p);
            func_00187B00(&out[0], &cn[0], &v);
            func_00187B00(&out[1], &cn[1], (void *)&v);
            dotr_ripple_sprite(out, m, x, y, DOTR_RIPPLE_SPARK,
                               DOTR_RIPPLE_RGBA(0xFF, 0xDC, 0x64, alpha));
        }
        g->ring[i].t++;
        if (g->ring[i].t > 64) {
            g->ring[i].on = 0;
        }
    }

    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    for (i = 0; i < 10; i++) {
        if (g->wave[i].on == 0) {
            continue;
        }
        r = 13.0f * (0.6f + 0.4f * g->wave[i].t / 64.0f);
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
        alpha = (64 - g->wave[i].t) * 50 >> 6;
        s = 0.2f + 0.8f * func_00100D50(g->wave[i].t, 0x40, 1);
        h = g->wave[i].t / 64.0f;
        for (q = 0; q < 64; q++) {
            x = g->wave[i].c[q] % 4 * 32;
            y = (g->wave[i].c[q] >> 2) * 32;
            func_00187B48(&v, &g->wave[i].v[q], s);
            func_00187B00(&v, &v, &g->wave[i].p);
            func_00187B00(&out[0], &cn[0], &v);
            func_00187B00(&out[1], &cn[1], (void *)&v);
            dotr_ripple_sprite(out, m, x, y, DOTR_RIPPLE_PUFF,
                               DOTR_RIPPLE_RGBA(0xFF, 0xDC, 0x64, alpha));
            v.y += 50.0f * h;
            func_00187B00(&out[0], &cn[0], &v);
            func_00187B00(&out[1], &cn[1], (void *)&v);
            dotr_ripple_sprite(out, m, x, y, DOTR_RIPPLE_SPARK,
                               DOTR_RIPPLE_RGBA(0xFF, 0xDC, 0x64, alpha));
        }
        g->wave[i].t++;
        if (g->wave[i].t > 64) {
            g->wave[i].on = 0;
        }
    }

    if (g->t == 0xCB) {
        ret = 1;
    } else {
        if (g->t > 0xD5 && g->t < 0x18D) {
            ret = 6;
        }
        if (g->t == 0x18D) {
            ret = 2;
        }
    }
    g->t++;
    if (g->t > 0x18E) {
        ret = 8;
    }
    return ret;
}
