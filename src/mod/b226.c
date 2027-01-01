#include "common.h"

/* shape b226:01E00080 (b226), 1760 insns, 1 copy: b226 scene manager (b578:01E00080's family): setup clears the
   0x3D00 scene, takes both units, three textures, the target and joint 0x63, seeds a 17x17 phase table; at frame 0x50
   fires a burst along the target line drawing a rippled 17x17 cone grid as 16x16 textured quads with a puff trail, a
   16-spark ring and a 64-sprite wave; frames 0x1D..0x45 spawn 32 rising 8-sprite sparks; returns 1 / 6 / 2 / 8 at
   0x81 / 0x8C..0x10A / 0x10B / >0x10C */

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
} Burst_b226_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 c[4];
    u8 padC[4];
    Vec4f p;
    Vec4f v[4];
} Puff_b226_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 c[16];
    u8 pad18[8];
    Vec4f p;
    Vec4f v[16];
} Ring_b226_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 c[64];
    u8 pad48[8];
    Vec4f v[64];
} Wave_b226_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 c[8];
    Vec4f p;
    Vec4f v[8];
} Spark_b226_01E00080;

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
    Burst_b226_01E00080 burst[1];
    Puff_b226_01E00080 puff[1][1][32];
    Ring_b226_01E00080 ring[1];
    s32 nwave;
    u8 pad24A4[0xC];
    Wave_b226_01E00080 wave[1];
    Spark_b226_01E00080 spark[32];
} Scene_b226_01E00080;

static s32 func_01E00080_b226(s32 arg0, s32 code) {
    Scene_b226_01E00080 *g = (Scene_b226_01E00080 *)arg0;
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
    u8 alpha2;
    f32 a;
    f32 d;
    f32 r;
    f32 s;
    f32 h;
    f32 w;
    Ring_b226_01E00080 *rw;
    Ring_b226_01E00080 *rbase;
    f32 m[4][4];
    f32 m2[4][4];
    f32 m3[4][4];
    Vec4f cn[2];
    Vec4f out[2];
    Vec4f v;
    Vec4f v2;

    ret = 0;
    if (code >= 0) {
        func_00195108(g, 0x3D00);
        g->t = 0;
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        g->obj = func_00100D00(g->unitA);
        g->m0 = func_001F5560(g->unitA, 0x63, 1);
        func_001F5F90(g->unitB, &g->tgt);
        g->nburst = 0;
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
        for (i = 0; i < 1; i++) {
            g->wave[i].on = 0;
        }
        for (i = 0; i < 32; i++) {
            g->spark[i].on = 0;
        }
        return 0;
    }
    func_00205CA0(m3);
    func_001F5620(g->unitA, g->m0, &g->pos0);
    g->pos0.z += 0.0f * g->obj;
    if (g->t == 0x50) {
        n = g->nburst;
        g->burst[n].on = 1;
        g->burst[n].t = 0;
        g->burst[n].base = g->pos0;
        func_00187B18(&g->burst[n].dir, &g->tgt, &g->pos0);
        n = g->nburst;
        rbase = g->ring;
        rw = &rbase[n];
        rw->on = 1;
        rw->t = 0;
        g->ring[n].p = g->pos0;
        for (j = 0; j < 16; j++) {
            g->ring[n].c[j] = (func_0019A5C8() >> 23) % 8;
            func_00101080(&g->ring[n].v[j], 0.7f);
        }
        g->nburst++;
        if (g->nburst >= 1) {
            g->nburst = 0;
        }
    }

    for (i = 0; i < 1; i++) {
        if (g->burst[i].on == 0) {
            continue;
        }
        func_0020EB40(m);
        func_00187B48(&v, &g->burst[i].dir, g->burst[i].t / 59.0f);
        v.y += 40.0f * func_0020B550(((g->burst[i].t << 15) / 59) & 0xFFFF);
        func_00187B48(&v2, &g->burst[i].dir, (g->burst[i].t + 1) / 59.0f);
        v2.y += 40.0f * func_0020B550((((g->burst[i].t + 1) << 15) / 59) & 0xFFFF);
        func_00187B18(&v2, &v2, &v);
        ang = -(s32)(65536.0f * (func_001A6C18(v2.y, v2.z) / 6.2831855f)) & 0xFFFF;
        func_0020BBB0(g->burst[i].mat);
        func_00100E00(g->burst[i].mat, ang, 0);
        func_00187B00(&v, &v, &g->burst[i].base);
        func_00187B60(m2, g->burst[i].mat, &v);
        func_0020BC00(m, m2);
        for (k = 0; k < 17; k++) {
            a = 4.0f * func_0020B480((k << 15) >> 4);
            d = func_001A6C60(func_001A6C48(4.0f, 2.0f) - func_001A6C48(a, 2.0f));
            for (j = 0; j < 17; j++) {
                x = (g->phase[k][j] - g->burst[i].t * 0x457) & 0xFFFF;
                y = ((i << 16) + (k % 8 << 16 >> 3) + (j % 8 << 16 >> 3) - g->burst[i].t * 0x8AE) & 0xFFFF;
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
        dotr_ripple_grid(g->grid, m, w, DOTR_RIPPLE_RGBA(0x37, 0xFF, 0xDC, 150));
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
        if (g->burst[i].t > 59) {
            g->burst[i].on = 0;
            n = g->nwave;
            g->wave[n].on = 1;
            g->wave[n].t = 0;
            for (j = 0; j < 64; j++) {
                g->wave[n].c[j] = (func_0019A5C8() >> 23) % 8;
                func_00101080(&g->wave[n].v[j], 1.7f);
            }
            g->nwave++;
            if (g->nwave >= 1) {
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
                alpha = (32 - g->puff[i][j][k].t) * 90 >> 5;
                s = 0.2f + 0.8f * g->puff[i][j][k].t / 32.0f;
                for (q = 0; q < 4; q++) {
                    x = g->puff[i][j][k].c[q] % 4 * 32;
                    y = (g->puff[i][j][k].c[q] >> 2) * 32;
                    func_00187B48(&v, &g->puff[i][j][k].v[q], s);
                    func_00187B00(&v, &v, &g->puff[i][j][k].p);
                    func_00187B00(&out[0], &cn[0], &v);
                    func_00187B00(&out[1], &cn[1], (void *)&v);
                    dotr_ripple_sprite(out, m, x, y, DOTR_RIPPLE_PUFF,
                                       DOTR_RIPPLE_RGBA(0x1C, 0x80, 0x6E, alpha));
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
        alpha = (64 - g->ring[i].t) << 7 >> 6;
        s = 0.2f + 0.8f * func_00100D50(g->ring[i].t, 0x40, 1);
        for (q = 0; q < 16; q++) {
            x = g->ring[i].c[q] % 4 * 32;
            y = (g->ring[i].c[q] >> 2) * 32;
            func_00187B48(&v, &g->ring[i].v[q], s);
            func_00187B00(&v, &v, &g->ring[i].p);
            func_00187B00(&out[0], &cn[0], &v);
            func_00187B00(&out[1], &cn[1], (void *)&v);
            dotr_ripple_sprite(out, m, x, y, DOTR_RIPPLE_SPARK,
                               DOTR_RIPPLE_RGBA(0x1C, 0x80, 0x6E, alpha));
        }
        g->ring[i].t++;
        if (g->ring[i].t > 64) {
            g->ring[i].on = 0;
        }
    }

    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    for (i = 0; i < 1; i++) {
        if (g->wave[i].on == 0) {
            continue;
        }
        r = 13.0f * (0.6f + 0.4f * g->wave[i].t / 128.0f);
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
        alpha = (128 - g->wave[i].t) * 128 >> 7;
        alpha2 = (128 - g->wave[i].t) * 100 >> 7;
        s = 0.2f + 0.8f * func_00100D50(g->wave[i].t, 0x80, 1);
        q = 0;
        h = 50.0f * (g->wave[i].t / 128.0f);
        for (; q < 64; q++) {
            x = g->wave[i].c[q] % 4 * 32;
            y = (g->wave[i].c[q] >> 2) * 32;
            func_00187B48(&v, &g->wave[i].v[q], s);
            func_00187B00(&v, &v, &g->tgt);
            func_00187B00(&out[0], &cn[0], &v);
            func_00187B00(&out[1], &cn[1], (void *)&v);
            dotr_ripple_sprite(out, m, x, y, DOTR_RIPPLE_PUFF,
                               DOTR_RIPPLE_RGBA(0x1C, 0x80, 0x6E, alpha));
            v.y += h;
            func_00187B00(&out[0], &cn[0], &v);
            func_00187B00(&out[1], &cn[1], (void *)&v);
            dotr_ripple_sprite(out, m, x, y, DOTR_RIPPLE_SPARK,
                               DOTR_RIPPLE_RGBA(0x1C, 0x80, 0x6E, alpha2));
        }
        g->wave[i].t++;
        if (g->wave[i].t > 128) {
            g->wave[i].on = 0;
        }
    }

    if (g->t > 0x1C && g->t < 0x46) {
        n = g->t;
        n %= 32;
        g->spark[n].on = 1;
        g->spark[n].t = 0;
        g->spark[n].p = g->pos0;
        for (j = 0; j < 8; j++) {
            g->spark[n].c[j] = (func_0019A5C8() >> 23) % 8;
            func_00101080(&g->spark[n].v[j], 0.4f);
        }
    }

    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    for (i = 0; i < 32; i++) {
        if (g->spark[i].on == 0) {
            continue;
        }
        alpha = (u32)(100.0f * func_0020B480((g->spark[i].t << 14) >> 5));
        r = 2.0f * (0.3f + 0.7f * func_00100D50(g->spark[i].t, 0x20, 1));
        cn[0].x = r;
        cn[0].y = r;
        cn[0].z = 0.0f;
        cn[0].w = 1.0f;
        cn[1].x = -r;
        cn[1].y = -r;
        cn[1].z = 0.0f;
        cn[1].w = 1.0f;
        func_001878E0(&cn[0], m3, &cn[0]);
        func_001878E0(&cn[1], m3, &cn[1]);
        s = 0.3f + 0.7f * g->spark[i].t / 32.0f;
        h = g->spark[i].t / 32.0f;
        for (q = 0; q < 8; q++) {
            x = g->spark[i].c[q] % 4 * 32;
            y = (g->spark[i].c[q] >> 2) * 32;
            func_00187B48(&v, &g->spark[i].v[q], s);
            v.y += 5.0f * h;
            v.z += -5.0f * h * g->obj;
            func_00187B00(&v, &v, &g->spark[i].p);
            func_00187B00(&out[0], &cn[0], &v);
            func_00187B00(&out[1], &cn[1], (void *)&v);
            dotr_ripple_sprite(out, m, x, y, DOTR_RIPPLE_SPARK,
                               DOTR_RIPPLE_RGBA(0x37, 0xFF, 0xDC, alpha));
        }
        g->spark[i].t++;
        if (g->spark[i].t > 32) {
            g->spark[i].on = 0;
        }
    }

    if (g->t == 0x81) {
        ret = 1;
    } else {
        if (g->t > 0x8B && g->t < 0x10B) {
            ret = 6;
        }
        if (g->t == 0x10B) {
            ret = 2;
        }
    }
    g->t++;
    if (g->t > 0x10C) {
        ret = 8;
    }
    return ret;
}
