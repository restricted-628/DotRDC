#include "common.h"
#ifdef DOTR_C404_NATIVE
#include "dreamcast/map_effect_draw.h"
#endif

/* shape c404:01E00080 (c404), 329 insns, 1 copy: whole-module draw: code >= 0 clears 64 slots of 8 sprite quads; else
   from tick 13 to 67 fills slot t % 64 with 8 random cells and offsets, then draws every live slot growing and fading
   over 64 ticks; returns 8 after tick 132 */

typedef struct {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    u32 pad4;
} Uv_c404_01E00080;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_c404_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Uv_c404_01E00080 uv0;
    Xyz_c404_01E00080 p0;
    Uv_c404_01E00080 uv1;
    Xyz_c404_01E00080 p1;
    u8 tail[0x20];
} Spr_c404_01E00080;

typedef struct {
    Vec4f pos;
    u8 pad10[0x24];
} Pos_c404_01E00080;

typedef struct {
    u8 used;
    s32 t;
    u8 kind[8];
    Vec4f pos[8];
} Slot_c404_01E00080;

typedef struct {
    s32 t;
    void *tex0;
    void *tex1;
    void *tex2;
    Vec4f pos;
    Slot_c404_01E00080 slot[64];
} Ctx_c404_01E00080;

#ifdef DOTR_DREAMCAST_MODULE
/* Exact authored alpha for slot ages 0 through 64. Spawn sets age zero
 * and the slot is retired before an age above 64 reaches this draw. */
static const u8 c404_fade_alpha[65] = {
    0, 6, 12, 18, 24, 31, 37, 43, 48, 54, 60, 65, 71, 76, 81, 85,
    90, 94, 98, 102, 106, 109, 112, 115, 118, 120, 122, 124, 125, 126, 127, 127,
    128,
    127, 127, 126, 125, 124, 122, 120, 118, 115, 112, 109, 106, 102, 98, 94, 90,
    85, 81, 76, 71, 65, 60, 54, 48, 43, 37, 31, 24, 18, 12, 6, 0,
};
#endif

static s32 func_01E00080_c404(s32 arg0, s32 code) {
    extern void func_00195108(void *, s32);
    DOTR_PS2_IMPORT(extern void *func_00202BF0(s32, s32);)
    extern Pos_c404_01E00080 D_00298BA0[];
    extern u8 D_0030FF00[];
    extern void func_00205CA0(void *);
    extern void func_00101080(void *, f32);
    extern f32 func_00100D50(s32, s32, s32);
    DOTR_PS2_IMPORT(extern void func_00187B48(f32, void *, void *);)
    extern void func_00187B00(void *, void *, void *);
    extern void func_001878E0(void *, void *, void *);
    extern s32 func_00205630(void *, void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    extern void func_0020BC00(void *, void *);
    s32 ret;
    u8 *ot;
    s32 i;
    s32 j;
    s32 l;
    s32 n;
    s32 u;
    s32 w;
    s32 x;
    s32 y;
    u8 al;
    f32 f;
    f32 sc;
    f32 m[4][4];
    f32 m2[4][4];
    f32 m3[4][4];
    Vec4f v[2];
    Vec4f out[2];
    Vec4f c;
    Spr_c404_01E00080 pk __attribute__((aligned(8)));
    f32 depth;
    Ctx_c404_01E00080 *g = (Ctx_c404_01E00080 *)arg0;

    ret = 0;
#ifndef DOTR_C404_NATIVE
    ot = ExGetMyOT();
#endif
    if (code >= 0) {
        func_00195108(g, 0x2420);
        g->t = 0;
#ifndef DOTR_C404_NATIVE
        g->tex0 = (void *)func_00202BF0(8, 0x18);
        g->tex1 = (void *)func_00202BF0(8, 0x19);
        g->tex2 = (void *)func_00202BF0(8, 0x1A);
#endif
        g->pos = D_00298BA0[code].pos;
        g->pos.y += 5.0f;
        for (i = 0; i < 64; i++) {
            g->slot[i].used = 0;
        }
        return 0;
    }
    func_00205CA0(m3);
    if (g->t > 12 && g->t < 68) {
        n = g->t % 64;
        (void)n;
        g->slot[n].used = 1;
        g->slot[n].t = 0;
        for (i = 0; i < 8; i++) {
            g->slot[n].kind[i] = (func_0019A5C8() >> 23) % 8;
#ifdef DOTR_DREAMCAST_MODULE
            GSet_RandVector(&g->slot[n].pos[i], 0.7f);
#else
            func_00101080(0.7f, &g->slot[n].pos[i]);
#endif
            g->slot[n].pos[i].y *= 0.5f;
        }
    }
#ifndef DOTR_C404_NATIVE
    ((Spr_c404_01E00080 *)(s32)&pk)->flags = 0x26;
    ((Spr_c404_01E00080 *)(s32)&pk)->size = 5;
    ((Spr_c404_01E00080 *)(s32)&pk)->regs = 0x42421;
    ((Spr_c404_01E00080 *)(s32)&pk)->pad4 = 0;
    ((Spr_c404_01E00080 *)(s32)&pk)->flags |= 0x800;
    func_002086D0(&pk, func_00208D00(0));
    func_00208700(&pk, g->tex1, 1);
    func_00208CB0(&pk, 5);
#endif
    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    for (i = 0; i < 64; i++) {
        if (g->slot[i].used != 0) {
            sc = 3.0f * (0.8f + 0.2f * (f32)g->slot[i].t / 64.0f);
            v[0].x = -sc;
            v[0].y = -sc;
            v[0].z = 0.0f;
            v[0].w = 1.0f;
            v[1].x = sc;
            v[1].y = sc;
            v[1].z = 0.0f;
            v[1].w = 1.0f;
            func_001878E0(&v[0], m3, &v[0]);
            func_001878E0(&v[1], m3, &v[1]);
#ifdef DOTR_DREAMCAST_MODULE
            al = c404_fade_alpha[g->slot[i].t];
#else
            al = (u32)(128.0f * func_0020B550((g->slot[i].t << 15) >> 6));
#endif
#ifndef DOTR_C404_NATIVE
            pk.r = 0x9E;
            pk.g = 0x8A;
            pk.b = 0x50;
            pk.a = al;
            pk.q = 1.0f;
#endif
            f = func_00100D50(g->slot[i].t, 0x40, 1);
            for (l = 0; l < 8; l++) {
#ifndef DOTR_C404_NATIVE
                u = g->slot[i].kind[l] % 4;
                w = g->slot[i].kind[l] / 4;
                x = u * 32;
                y = w * 32;
                ((Uv_c404_01E00080 *)(s32)&pk.uv0)->u = x << 4;
                ((Uv_c404_01E00080 *)(s32)&pk.uv0)->v = y << 4;
                ((Uv_c404_01E00080 *)(s32)&pk.uv1)->u = (x + 32) << 4;
                ((Uv_c404_01E00080 *)(s32)&pk.uv1)->v = (y + 32) << 4;
#endif
#ifdef DOTR_DREAMCAST_MODULE
                sceVu0ScaleVector(&c, &g->slot[i].pos[l], f);
#else
                func_00187B48(f, &c, &g->slot[i].pos[l]);
#endif
                func_00187B00(&c, &c, &g->pos);
                func_00187B00(&out[0], &v[0], &c);
                func_00187B00(&out[1], &v[1], (Vec4f *)&c);
#ifdef DOTR_C404_NATIVE
                dotr_map_c404_glow(m,out,g->slot[i].kind[l],al);
#else
                if (func_00205630(out, D_0030FF00, m, &pk, &depth) == 1) {
                    func_002075F0(&pk, (s32)(ot), 0);
                }
#endif
            }
            g->slot[i].t++;
            if (g->slot[i].t > 64) {
                g->slot[i].used = 0;
            }
        }
    }
    g->t++;
    if (g->t > 132) {
        ret = 8;
    }
    return ret;
}
