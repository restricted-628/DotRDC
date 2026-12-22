#include "common.h"
#if defined(DOTR_DREAMCAST) && defined(DOTR_C400_NATIVE_DRAW)
#include "dreamcast/c400_draw.h"
#include "dreamcast/campaign_clock.h"
#define C400_NATIVE_DRAW 1
#endif
#if defined(C400_NATIVE_DRAW) && defined(DOTR_C400_DIRECT_XY)
#define C400_DIRECT_XY 1
#endif
#if defined(DOTR_DREAMCAST) && (defined(DOTR_C400_FTRV) || defined(C400_DIRECT_XY))
#include "dreamcast/c400_ftrv.h"
_Static_assert(sizeof(Vec4f) == 4 * sizeof(f32), "C400 float lanes");
#endif
#ifdef DOTR_DCO_PILOT_MEMBER
extern s8 dotr_dco_c400_campaign_phase(void);
#endif

/* shape c400:01E00080 (c400), 822 insns, 1 copy: campaign-map sparkle burst (c402:01E00080's form with a
   countdown flag): code >= 0 fills all six slots (ages 6..1) with 128 random sprites; else, once the campaign byte
   0x62 is 2, starts a flag counter, refills the next slot each tick and draws every live slot's sprites as GS sprites
   on a turning matrix, alpha scaled by the flag's ramp (func_00100FF0 160..64), growing and fading over 6 ticks;
   returns 8 once the flag passes 160 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_c400_01E00080;

typedef struct {
    u16 u : 14;
    u16 u_pad : 2;
    u16 v : 14;
    u16 v_pad : 2;
} Uv_c400_01E00080;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Rgbaq_c400_01E00080;

typedef struct {
    u64 uv;
    Xyz_c400_01E00080 p;
} Sv_c400_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Rgbaq_c400_01E00080 c;
    Sv_c400_01E00080 v[4];
    u8 tail[0x20];
} Spr_c400_01E00080;

typedef struct {
    u8 c;
    u8 a;
} Col_c400_01E00080;

typedef struct {
    u8 used;
    u8 pad1[3];
    s32 t;
    u8 kind[128];
    f32 sc[128];
    Col_c400_01E00080 col[128];
    s32 xy[128][2];
} Slot_c400_01E00080;

typedef struct {
    s32 flag;
    s32 t;
    void *tex0;
    void *tex1;
    void *tex2;
    s32 next;
    Slot_c400_01E00080 slot[6];
} Ctx_c400_01E00080;

static s32 func_01E00080_c400(s32 arg0, s32 code) {
    Ctx_c400_01E00080 *g = (Ctx_c400_01E00080 *)arg0;
    extern void func_00195108(void *, s32);
    DOTR_PS2_IMPORT(extern void *func_00202BF0(s32, s32);)
    extern void func_00100E00(void *, s32, s32);
    extern void func_002075F0(void *, s32, s32);
    s32 ret;
#ifndef C400_NATIVE_DRAW
    u8 *ot __attribute__((aligned(8)));
#endif
    s32 i;
#if !defined(C400_DIRECT_XY) && (!defined(DOTR_DREAMCAST) || !defined(DOTR_C400_FTRV))
    s32 j;
#endif
    s32 k;
    s32 a;
    s32 s;
#ifndef C400_NATIVE_DRAW
    s32 x;
    s32 y;
#endif
    f32 r;
    f32 f;
    f32 al;
#ifndef C400_DIRECT_XY
    Vec4f q[4];
#endif
#if defined(DOTR_DREAMCAST) && defined(DOTR_C400_FTRV)
    _Alignas(8) f32 m[4][4];
#else
    f32 m[4][4];
#endif
#ifndef C400_DIRECT_XY
    Vec4f off;
#endif
#ifndef C400_NATIVE_DRAW
    Spr_c400_01E00080 pk __attribute__((aligned(8)));
#endif

    ret = 0;
#ifndef C400_NATIVE_DRAW
    ot = ExGetMyOT();
#endif
    if (code >= 0) {
        func_00195108(g, 0x2D50);
        g->flag = 0;
        g->t = 0;
#ifndef C400_NATIVE_DRAW
        g->tex0 = (void *)func_00202BF0(8, 0x18);
        g->tex1 = (void *)func_00202BF0(8, 0x19);
        g->tex2 = (void *)func_00202BF0(8, 0x1A);
#endif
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
#ifdef DOTR_DCO_PILOT_MEMBER
    if (dotr_dco_c400_campaign_phase() == 2 && g->flag == 0) {
#else
    if (*(s8 *)(CAMPAIGN_WORK_ADDR + 0x62) == 2 && g->flag == 0) {
#endif
        g->flag = 1;
    }
#ifdef C400_NATIVE_DRAW
    unsigned ticks = dotr_opening_draw_ticks(code);
advance_cloud:
#endif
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
#ifndef C400_NATIVE_DRAW
    ((Spr_c400_01E00080 *)(s32)&pk)->flags = 0x24;
    ((Spr_c400_01E00080 *)(s32)&pk)->size = 9;
    ((Spr_c400_01E00080 *)(s32)&pk)->regs = ((u64)4 << 32) | 0x24242421;
    ((Spr_c400_01E00080 *)(s32)&pk)->pad4 = 0;
    ((Spr_c400_01E00080 *)(s32)&pk)->flags |= 0x800;
    func_00208700(&pk, g->tex1, 1);
    func_002086D0(&pk, func_00208D00(0));
    func_00208CB0(&pk, 0);
#endif
#ifdef C400_NATIVE_DRAW
    /* Preserve the spawn sequence and RNG on late frames. Only project
     * the final visible population; intermediate states never hit the TA. */
    if (ticks > 1) {
        for (i = 0; i < 6; i++)
            if (g->slot[i].used && ++g->slot[i].t > 6)
                g->slot[i].used = 0;
        g->t++;
        if (g->flag && ++g->flag > 160)
            return 8;
        --ticks;
        goto advance_cloud;
    }
#endif
    f = func_00100FF0((f32)g->flag, 160.0f, 64.0f);
    func_0020BBB0(m);
    func_00100E00(m, (g->t * 3) << 8, 2);
    for (i = 0; i < 6; i++) {
        if (g->slot[i].used != 0) {
            al = f * func_0020B550((g->slot[i].t << 15) / 6);
            r = 0.4f + 0.7f * (f32)g->slot[i].t / 6.0f;
            for (k = 0; k < 128; k++) {
                a = (u32)((f32)g->slot[i].col[k].a * al);
#ifdef C400_NATIVE_DRAW
                if (!a) continue;
#endif
#ifndef C400_NATIVE_DRAW
                pk.c.r = g->slot[i].col[k].c;
                pk.c.g = g->slot[i].col[k].c;
                pk.c.b = g->slot[i].col[k].c;
                pk.c.a = a;
                pk.c.q = 1.0f;
                s = (s32)(170.0f * (0.4f + 0.6f * (f32)g->slot[i].t / 6.0f) * g->slot[i].sc[k]);
                x = g->slot[i].kind[k] % 4 * 32;
                y = (g->slot[i].kind[k] >> 2) * 32;
                ((Uv_c400_01E00080 *)(s32)&pk.v[0].uv)->u = x << 4;
                ((Uv_c400_01E00080 *)(s32)&pk.v[0].uv)->v = y << 4;
                ((Uv_c400_01E00080 *)(s32)&pk.v[1].uv)->u = (x + 32) << 4;
                ((Uv_c400_01E00080 *)(s32)&pk.v[1].uv)->v = y << 4;
                ((Uv_c400_01E00080 *)(s32)&pk.v[2].uv)->u = x << 4;
                ((Uv_c400_01E00080 *)(s32)&pk.v[2].uv)->v = (y + 32) << 4;
                ((Uv_c400_01E00080 *)(s32)&pk.v[3].uv)->u = (x + 32) << 4;
                ((Uv_c400_01E00080 *)(s32)&pk.v[3].uv)->v = (y + 32) << 4;
#else
                s = (s32)(170.0f * (0.4f + 0.6f * (f32)g->slot[i].t / 6.0f) * g->slot[i].sc[k]);
#endif
#ifdef C400_DIRECT_XY
                dotr_c400_quad_t quad;
                dotr_c400_pack_xy(&quad, m, (f32)s,
                                  (f32)g->slot[i].xy[k][0] * r,
                                  (f32)g->slot[i].xy[k][1] * r);
                quad.cell = g->slot[i].kind[k];
                quad.brightness = g->slot[i].col[k].c;
                quad.opacity = a;
                dotr_campaign_c400_append_quad(&quad);
#else
                off.x = (f32)g->slot[i].xy[k][0] * r;
                off.y = (f32)g->slot[i].xy[k][1] * r;
                off.z = 0.0f;
                off.w = 1.0f;
                q[0].x = -s;
                q[0].y = -s;
                q[0].z = 0.0f;
                q[0].w = 1.0f;
                q[1].x = s;
                q[1].y = -s;
                q[1].z = 0.0f;
                q[1].w = 1.0f;
                q[2].x = -s;
                q[2].y = s;
                q[2].z = 0.0f;
                q[2].w = 1.0f;
                q[3].x = s;
                q[3].y = s;
                q[3].z = 0.0f;
                q[3].w = 1.0f;
#if defined(DOTR_DREAMCAST) && defined(DOTR_C400_FTRV)
                dotr_c400_transform_quad(q, m, &off);
#else
                for (j = 0; j < 4; j++) {
                    func_00187B00(&q[j], &q[j], &off);
                    func_001878E0(&q[j], m, &q[j]);
                }
#endif
#ifdef C400_NATIVE_DRAW
                dotr_c400_quad_t quad;
                quad.cell = g->slot[i].kind[k];
                quad.brightness = g->slot[i].col[k].c;
                quad.opacity = a;
                for (unsigned corner = 0; corner < 4; ++corner) {
                    quad.x[corner] = (s16)((s32)(((u32)(s32)q[corner].x + 0x800u) & 0xfffu) - 0x800);
                    quad.y[corner] = (s16)((s32)(((u32)(s32)q[corner].y + 0x800u) & 0xfffu) - 0x800);
                }
                dotr_campaign_c400_append_quad(&quad);
#else
                x = (s32)q[0].x;
                y = (s32)q[0].y;
                pk.v[0].p.x = (x + 0x800) << 4;
                pk.v[0].p.y = (y + 0x800) << 4;
                pk.v[0].p.z = 0xFFFFF7;
                pk.v[0].p.f = 0;
                x = (s32)q[1].x;
                y = (s32)q[1].y;
                pk.v[1].p.x = (x + 0x800) << 4;
                pk.v[1].p.y = (y + 0x800) << 4;
                pk.v[1].p.z = 0xFFFFF7;
                pk.v[1].p.f = 0;
                x = (s32)q[2].x;
                y = (s32)q[2].y;
                pk.v[2].p.x = (x + 0x800) << 4;
                pk.v[2].p.y = (y + 0x800) << 4;
                pk.v[2].p.z = 0xFFFFF7;
                pk.v[2].p.f = 0;
                x = (s32)q[3].x;
                y = (s32)q[3].y;
                pk.v[3].p.x = (x + 0x800) << 4;
                pk.v[3].p.y = (y + 0x800) << 4;
                pk.v[3].p.z = 0xFFFFF7;
                pk.v[3].p.f = 0;
                func_002075F0(&pk, (s32)(ot), 0);
#endif
#endif
            }
            g->slot[i].t++;
            if (g->slot[i].t > 6) {
                g->slot[i].used = 0;
            }
        }
    }
    g->t++;
    if (g->flag > 0) {
        g->flag++;
    }
    if (g->flag > 0xA0) {
        ret = 8;
    }
    return ret;
}
