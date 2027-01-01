#include "common.h"

/* shape b474:01E00080 (b474), 1375 insns, 1 copy: b474 module main: bursts from the joint to the target draw a
   rippling 17x17 strip mesh with puffs, rings and waves */

#include "dreamcast/battle_ripple.h"

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    s32 n;
    u8 padC[4];
    Vec4f base;
    Vec4f dir;
    f32 mat[4][4];
} Burst_b474_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 c[4];
    u8 padC[4];
    Vec4f p;
    Vec4f v[4];
} Puff_b474_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 c[16];
    u8 pad18[8];
    Vec4f p;
    Vec4f v[16];
} Ring_b474_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 c[128];
    u8 pad88[8];
    Vec4f v[128];
} Wave_b474_01E00080;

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
    Vec4f grid[17][17];
    s32 phase[17][17];
    u8 pad16E4[0xC];
    Burst_b474_01E00080 burst[1];
    Puff_b474_01E00080 puff[1][1][32];
    Ring_b474_01E00080 ring[1];
    s32 nwave;
    u8 pad2494[0xC];
    Wave_b474_01E00080 wave[3];
} Scene_b474_01E00080;

static s32 func_01E00080_b474(s32 arg0, s32 code) {
    Scene_b474_01E00080 *g = (Scene_b474_01E00080 *)arg0;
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
    u8 alpha;
    f32 a;
    f32 d;
    f32 z;
    f32 r;
    f32 s;
    f32 h;
    f32 w;
    Vec4f *pd;
    f32 m[4][4];
    f32 m2[4][4];
    f32 m3[4][4];
    Vec4f cn[2];
    Vec4f out[2];
    Vec4f v;

    ret = 0;
    if (code >= 0) {
        func_00195108(g, 0x3E50);
        g->t = 0;
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        g->obj = func_00100D00(g->unitA);
        g->m0 = func_001F5560(g->unitA, 0x29, 1);
        func_001F5F90(g->unitB, &g->tgt);
        for (i = 0; i < 17; i++) {
            for (j = 0; j < 16; j++) {
                g->phase[i][j] = (func_0019A5C8() >> 23) % 256 << 16 >> 8;
            }
            g->phase[i][16] = g->phase[i][0];
        }
        for (i = 0; i < 1; i++) {
            g->burst[i].on = 0;
            g->burst[i].n = 0;
        }
        for (i = 0; i < 1; i++) {
            for (j = 0; j < 1; j++) {
                for (k = 0; k < 32; k++) {
                    g->puff[i][j][k].on = 0;
                }
            }
        }
        for (i = 0; i < 1; i++) {
            g->ring[i].on = 0;
        }
        g->nwave = 0;
        for (i = 0; i < 3; i++) {
            g->wave[i].on = 0;
        }
        return 0;
    }
    func_00205CA0(m3);
    func_001F5620(g->unitA, g->m0, &g->pos0);
    if (g->t == 0x50 || g->t == 0xB8 || g->t == 0x11B) {
        g->burst[0].on = 1;
        g->burst[0].t = 0;
        g->burst[0].base = g->pos0;
        func_00187B18(pd = &g->burst[0].dir, (void *)&g->tgt, (void *)&g->pos0);
        func_00100E40(g->burst[0].mat, pd);
        g->ring[0].on = 1;
        g->ring[0].t = 0;
        g->ring[0].p = g->pos0;
        for (j = 0; j < 16; j++) {
            g->ring[0].c[j] = (func_0019A5C8() >> 23) % 8;
            func_00101080(&g->ring[0].v[j], 0.5f);
        }
    }

    for (i = 0; i < 1; i++) {
        if (g->burst[i].on == 0) {
            continue;
        }
        func_0020EB40(m);
        func_00187B48(&v, &g->burst[i].dir, g->burst[i].t / 51.0f);
        func_00187B00(&v, &v, &g->burst[i].base);
        func_00187B60(m2, g->burst[i].mat, &v);
        func_0020BC00(m, m2);
        for (k = 0; k < 17; k++) {
            a = 4.0f * func_0020B480((k << 15) >> 4);
            d = func_001A6C60(func_001A6C48(4.0f, 2.0f) - func_001A6C48(a, 2.0f));
            for (j = 0; j < 17; j++) {
                x = (g->phase[k][j] - g->burst[i].t * 0xD05) & 0xFFFF;
                y = ((k % 8 << 16 >> 3) + (j % 8 << 16 >> 3) - g->burst[i].t * 0x15B3) & 0xFFFF;
                r = 1.0f + 0.15f * func_0020B550(x);
                r = d * (r + 0.15f * func_0020B550(y));
                y = (j << 16) >> 4;
                g->grid[k][j].x = r * func_0020B550(y);
                g->grid[k][j].y = r * func_0020B480(y);
                g->grid[k][j].z = 2.0f * (-2.0f + a);
                g->grid[k][j].w = 1.0f;
            }
        }
        w = -1.0f * (g->burst[i].t % 16) / 16.0f;
        dotr_ripple_grid(g->grid, m, w, DOTR_RIPPLE_RGBA(0x6C, 0xFF, 0x80, 255));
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
        if (g->burst[i].t > 51) {
            g->burst[i].on = 0;
            n = g->nwave;
            g->wave[n].on = 1;
            g->wave[n].t = 0;
            for (j = 0; j < 128; j++) {
                g->wave[n].c[j] = (func_0019A5C8() >> 23) % 8;
                func_00101080(&g->wave[n].v[j], 1.7f);
            }
            g->nwave++;
            if (g->nwave >= 3) {
                g->nwave = 0;
            }
        }
    }

    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    for (i = 0; i < 1; i++) {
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
                alpha = (32 - g->puff[i][j][k].t) * 64 >> 5;
                s = 0.2f + 0.8f * g->puff[i][j][k].t / 32.0f;
                for (q = 0; q < 4; q++) {
                    x = g->puff[i][j][k].c[q] % 4 * 32;
                    y = (g->puff[i][j][k].c[q] >> 2) * 32;
                    func_00187B48(&v, &g->puff[i][j][k].v[q], s);
                    func_00187B00(&v, &v, &g->puff[i][j][k].p);
                    func_00187B00(&out[0], &cn[0], &v);
                    func_00187B00(&out[1], &cn[1], (void *)&v);
                    dotr_ripple_sprite(out, m, x, y, DOTR_RIPPLE_PUFF,
                                       DOTR_RIPPLE_RGBA(0x6C, 0xFF, 0x80, alpha));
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
    for (i = 0; i < 1; i++) {
        if (g->ring[i].on == 0) {
            continue;
        }
        r = 8.0f * (0.6f + 0.4f * g->ring[i].t / 64.0f);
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
                               DOTR_RIPPLE_RGBA(0xC8, 0xFF, 0xDC, alpha));
        }
        g->ring[i].t++;
        if (g->ring[i].t > 64) {
            g->ring[i].on = 0;
        }
    }

    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    for (i = 0; i < 3; i++) {
        if (g->wave[i].on == 0) {
            continue;
        }
        r = 13.0f * (0.6f + 0.4f * g->wave[i].t / 134.0f);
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
        alpha = (134 - g->wave[i].t) * 48 / 134;
        s = 0.2f + 0.8f * func_00100D50(g->wave[i].t, 0x86, 1);
        q = 0;
        h = 50.0f * (g->wave[i].t / 134.0f);
        for (; q < 128; q++) {
            x = g->wave[i].c[q] % 4 * 32;
            y = (g->wave[i].c[q] >> 2) * 32;
            func_00187B48(&v, &g->wave[i].v[q], s);
            func_00187B00(&v, &v, &g->tgt);
            func_00187B00(&out[0], &cn[0], &v);
            func_00187B00(&out[1], &cn[1], (void *)&v);
            dotr_ripple_sprite(out, m, x, y, DOTR_RIPPLE_PUFF,
                               DOTR_RIPPLE_RGBA(0x82, 0xFF, 0x96, alpha));
            v.y += h;
            func_00187B00(&out[0], &cn[0], &v);
            func_00187B00(&out[1], &cn[1], (void *)&v);
            dotr_ripple_sprite(out, m, x, y, DOTR_RIPPLE_SPARK,
                               DOTR_RIPPLE_RGBA(0x82, 0xFF, 0x96, alpha));
        }
        g->wave[i].t++;
        if (g->wave[i].t > 134) {
            g->wave[i].on = 0;
        }
    }

    if (g->t == 0x79 || g->t == 0xE1 || g->t == 0x144) {
        ret = 1;
    } else {
        if (g->t > 0x83 && g->t <= 0xC5) {
            ret = 6;
        }
        if (g->t > 0xEB && g->t <= 0x12D) {
            ret = 6;
        }
        if (g->t > 0x14E && g->t <= 0x190) {
            ret = 6;
        }
        if (g->t == 0xC6 || g->t == 0x12E) {
            ret = 7;
        }
        if (g->t == 0x191) {
            ret = 2;
        }
    }
    g->t++;
    if (g->t > 0x1D4) {
        ret = 8;
    }
    return ret;
}
