#include "common.h"
#include "dreamcast/c400_draw.h"
#include "dreamcast/campaign_clock.h"
#include "dreamcast/c400_ftrv.h"
_Static_assert(sizeof(Vec4f) == 4 * sizeof(f32), "C400 float lanes");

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

    extern void func_00100E00(void *, s32, s32);
    extern void func_002075F0(void *, s32, s32);
    s32 ret;
    s32 i;
    s32 k;
    s32 a;
    s32 s;
    f32 r;
    f32 f;
    f32 al;
#ifndef DOTR_C400_DIRECT_XY
    Vec4f q[4];
#endif
    _Alignas(8) f32 m[4][4];
#ifndef DOTR_C400_DIRECT_XY
    Vec4f off;
#endif

    ret = 0;
    if (code >= 0) {
        func_00195108(g, 0x2D50);
        g->flag = 0;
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
    if (*(s8 *)(CAMPAIGN_WORK_ADDR + 0x62) == 2 && g->flag == 0) {
        g->flag = 1;
    }
    unsigned ticks = dotr_opening_draw_ticks(code);
advance_cloud:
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
    f = func_00100FF0((f32)g->flag, 160.0f, 64.0f);
    func_0020BBB0(m);
    func_00100E00(m, (g->t * 3) << 8, 2);
    for (i = 0; i < 6; i++) {
        if (g->slot[i].used != 0) {
            al = f * func_0020B550((g->slot[i].t << 15) / 6);
            r = 0.4f + 0.7f * (f32)g->slot[i].t / 6.0f;
            for (k = 0; k < 128; k++) {
                a = (u32)((f32)g->slot[i].col[k].a * al);
                if (!a) continue;
                s = (s32)(170.0f * (0.4f + 0.6f * (f32)g->slot[i].t / 6.0f) * g->slot[i].sc[k]);
#ifdef DOTR_C400_DIRECT_XY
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
                dotr_c400_transform_quad(q, m, &off);
                dotr_c400_quad_t quad;
                quad.cell = g->slot[i].kind[k];
                quad.brightness = g->slot[i].col[k].c;
                quad.opacity = a;
                for (unsigned corner = 0; corner < 4; ++corner) {
                    quad.x[corner] = q[corner].x;
                    quad.y[corner] = q[corner].y;
                }
                dotr_campaign_c400_append_quad(&quad);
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
