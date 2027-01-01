#include "common.h"
#include "dreamcast/map_effect_draw.h"
#include "campaign.h"

/* shape c402:01E00080 (c402), 811 insns, 1 copy: campaign-map sparkle burst: code >= 0 fills all six slots (ages
   6..1) with 128 random sprites (frame, size, grey, alpha, xy offset); else refills the next slot each tick and draws
   every live slot's sprites as GS sprites (a 32x32 texture cell per frame, 14-bit UVs) on a turning matrix, growing and fading
   over 6 ticks; returns 8 when the campaign event step is 3 and the cinema state is 2 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_c402_01E00080;

typedef struct {
    u16 u : 14;
    u16 u_pad : 2;
    u16 v : 14;
    u16 v_pad : 2;
} Uv_c402_01E00080;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Rgbaq_c402_01E00080;

typedef struct {
    u64 uv;
    Xyz_c402_01E00080 p;
} Sv_c402_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Rgbaq_c402_01E00080 c;
    Sv_c402_01E00080 v[4];
    u8 tail[0x20];
} Spr_c402_01E00080;

typedef struct {
    u8 c;
    u8 a;
} Col_c402_01E00080;

typedef struct {
    u8 used;
    u8 pad1[3];
    s32 t;
    u8 kind[128];
    f32 sc[128];
    Col_c402_01E00080 col[128];
    s32 xy[128][2];
} Slot_c402_01E00080;

typedef struct {
    s32 t;
    void *tex0;
    void *tex1;
    void *tex2;
    s32 next;
    Slot_c402_01E00080 slot[6];
} Ctx_c402_01E00080;

static s32 func_01E00080_c402(s32 arg0, s32 code) {
    Ctx_c402_01E00080 *g = (Ctx_c402_01E00080 *)arg0;
    extern void func_00195108(void *, s32);

    extern void func_00100E00(void *, s32, s32);
    extern void func_002075F0(void *, s32, s32);
    s32 ret;
    u8 *ot __attribute__((aligned(8)));
    s32 i;
    s32 j;
    s32 k;
    s32 a;
    s32 s;
    s32 x;
    s32 y;
    f32 r;
    f32 f;
    f32 al;
    Vec4f q[4];
    f32 m[4][4];
    Vec4f off;
    Spr_c402_01E00080 pk __attribute__((aligned(8)));

    ret = 0;
    if (code >= 0) {
        func_00195108(g, 0x2D50);
        g->t = 0;
        g->next = 0;
        for (i = 0; i < 6; i++) {
            g->slot[i].used = 0;
        }
        for (k = 0; k < 6; k++) {
            a = g->next++;
            if (g->next >= 6) {
                g->next = 0;
            }
            g->slot[a].used = 1;
            g->slot[a].t = 6 - k;
            for (i = 0; i < 128; i++) {
                g->slot[a].kind[i] = (func_0019A5C8() >> 23) % 8;
                g->slot[a].sc[i] = 0.4f + 0.6f * (f32)((func_0019A5C8() >> 23) % 256) / 256.0f;
                g->slot[a].col[i].c = (u32)(255.0f * (0.9f + 0.1f * (f32)((func_0019A5C8() >> 23) % 256) / 256.0f));
                g->slot[a].col[i].a = (u32)(128.0f * (0.3f + 0.7f * (f32)((func_0019A5C8() >> 23) % 256) / 256.0f));
                g->slot[a].xy[i][0] = (s32)(-490.0f + 980.0f * (f32)((func_0019A5C8() >> 23) % 256) / 256.0f);
                g->slot[a].xy[i][1] = (s32)(-490.0f + 980.0f * (f32)((func_0019A5C8() >> 23) % 256) / 256.0f);
            }
        }
        return 0;
    }
    a = g->next++;
    if (g->next >= 6) {
        g->next = 0;
    }
    g->slot[a].used = 1;
    g->slot[a].t = 0;
    for (k = 0; k < 128; k++) {
        g->slot[a].kind[k] = (func_0019A5C8() >> 23) % 8;
        g->slot[a].sc[k] = 0.4f + 0.6f * (f32)((func_0019A5C8() >> 23) % 256) / 256.0f;
        g->slot[a].col[k].c = (u32)(255.0f * (1.0f + 0.0f * (f32)((func_0019A5C8() >> 23) % 256) / 256.0f));
        g->slot[a].col[k].a = (u32)(128.0f * (0.3f + 0.7f * (f32)((func_0019A5C8() >> 23) % 256) / 256.0f));
        g->slot[a].xy[k][0] = (s32)(-490.0f + 980.0f * (f32)((func_0019A5C8() >> 23) % 256) / 256.0f);
        g->slot[a].xy[k][1] = (s32)(-490.0f + 980.0f * (f32)((func_0019A5C8() >> 23) % 256) / 256.0f);
    }
    f = func_00101020((f32)g->t, 96.0f);
    func_0020BBB0(m);
    func_00100E00(m, (g->t * 3) << 8, 2);
    for (i = 0; i < 6; i++) {
        if (g->slot[i].used != 0) {
            al = f * func_0020B550((g->slot[i].t << 15) / 6);
            r = 0.4f + 0.7f * (f32)(6 - g->slot[i].t) / 6.0f;
            for (k = 0; k < 128; k++) {
                a = (u32)((f32)g->slot[i].col[k].a * al);
                s = (s32)(170.0f * (0.4f + 0.6f * (f32)(6 - g->slot[i].t) / 6.0f) * g->slot[i].sc[k]);
                dotr_map_c402_mote(m,g->slot[i].xy[k][0]*r,g->slot[i].xy[k][1]*r,
                                   s,g->slot[i].kind[k],g->slot[i].col[k].c,a);
            }
            g->slot[i].t++;
            if (g->slot[i].t > 6) {
                g->slot[i].used = 0;
            }
        }
    }
    g->t++;
    if (campaignWork.eventStep == 3 && campaignWork.cinemaState == 2) {
        ret = 8;
    }
    return ret;
}
