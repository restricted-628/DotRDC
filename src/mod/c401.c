#include "common.h"
#include "dreamcast/c401_draw.h"
#include "dreamcast/campaign_clock.h"
#define DOTR_C401_NATIVE 1
#include "dreamcast/c401_ribbon_ftrv.h"

/* shape c401:01E00080 (c401), 731 insns, 1 copy: flash and ribbon draw: the draw loop's counter is set right after
   the per-slot fraction */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_c401_01E00080;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Rgbaq_c401_01E00080;

typedef struct {
    Rgbaq_c401_01E00080 c;
    f32 s, t;
    Xyz_c401_01E00080 p;
} Tv_c401_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Tv_c401_01E00080 v[4];
    u8 tail[0x20];
} Tex_c401_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Rgbaq_c401_01E00080 c;
    Xyz_c401_01E00080 v[2];
    u64 tail;
} Spr_c401_01E00080;

typedef struct {
    f32 w;
    f32 c[3];
    Vec4f pos;
    f32 near;
    f32 far;
    f32 k;
    /* The receiver copies 48 bytes, not just the eleven authored floats. */
    f32 unused;
} Light_c401_01E00080;

typedef struct {
    u8 used;
    u8 pad1[3];
    s32 t;
    u8 pad8[8];
    Vec4f pos;
    Vec4f dir;
    f32 len;
    f32 a[32];
    f32 b[32];
    u8 pad184[0xC];
    f32 mat[32][4][4];
} Slot_c401_01E00080;

typedef struct {
    s32 t;
    s32 t2;
    void *tex0;
    void *tex1;
    void *tex2;
    u8 pad14[0xC];
    Vec4f pos;
    Vec4f target;
    s32 next;
    u8 pad44[0xC];
    Slot_c401_01E00080 slot[1];
    u8 flash;
    u8 pad991[3];
    s32 flash_t;
    u8 light;
    u8 pad999[3];
    s32 light_t;
} Ctx_c401_01E00080;


static s32 func_01E00080_c401(s32 arg0, s32 code) {
    Ctx_c401_01E00080 *g = (Ctx_c401_01E00080 *)arg0;
    extern void func_00195108(void *, s32);

    extern void func_002075F0(void *, s32, s32);

    extern void func_00100E00(void *, s32, s32);
    extern void func_0020BC00(void *, void *);
    s32 ret;
    s32 i;
    s32 j;
    s32 k;
    s32 n;
    s32 a;
    Vec4f *p;
    f32 u0;
    f32 u1;
    f32 al;
    f32 sc;
    f32 sw;
    f32 w;
    f32 f;
    f32 t0;
    f32 t1;
    _Alignas(8) f32 mt[4][4];
    f32 mt2[4][4];
    Light_c401_01E00080 l;
    Tex_c401_01E00080 pk __attribute__((aligned(8)));

    ret = 0;
    if (code >= 0) {
        func_00195108(g, 0x9A0);
        g->t = 0;
        g->t2 = 0;
        g->pos.x = 0.0f;
        g->pos.y = 800.0f;
        g->pos.z = 0.0f;
        g->pos.w = 1.0f;
        g->target.x = 0.0f;
        g->target.y = 0.0f;
        g->target.z = 0.0f;
        g->target.w = 1.0f;
        g->next = 0;
        for (i = 0; i < 1; i++) {
            g->slot[i].used = 0;
        }
        g->flash = 0;
        g->light = 0;
        return 0;
    }
    unsigned ticks = dotr_opening_draw_ticks(code);
advance_lightning:
    if (g->t == 0x20) {
        g->flash = 1;
        g->flash_t = 0;
    }
    if (g->flash == 1) {
        if (ticks == 1)
            dotr_campaign_c401_flash((u32)(128.0f * ((f32)(0x30 - g->flash_t) / 48.0f)));
        g->flash_t++;
        if (g->flash_t > 0x30) {
            g->flash = 0;
        }
    }
    if (g->t == 0x1F) {
        g->light = 1;
        g->light_t = 0;
    }
    if (g->light == 1) {
        l.c[0] = 100.0f;
        l.c[1] = 100.0f;
        l.c[2] = 100.0f;
        l.w = 1.0f;
        l.pos.x = 0.0f;
        l.pos.y = 20.0f;
        l.pos.z = 0.0f;
        l.pos.w = 1.0f;
        l.near = 10.0f;
        l.far = 500.0f;
        l.k = (f32)(0x30 - g->light_t) / 48.0f;
        _Static_assert(sizeof(l)==48 && __builtin_offsetof(Light_c401_01E00080,k)==40,
                       "camera light ABI");
        l.unused = 0;
        SzView_SetPointLight(0, 7, (s32)&l);
        g->light_t++;
        if (g->light_t > 0x30) {
            g->light = 0;
            func_001F9940(0, 7, 0);
        }
    }
    if (g->t == 0x10) {
        g->slot[a = g->next].used = 1;
        g->slot[a].t = 0;
        g->slot[a].pos = g->pos;
        func_00187B18(&g->slot[a].dir, &g->target, &g->slot[a].pos);
        g->slot[a].len = func_001A6C60(func_001A6C48(g->slot[a].dir.x, 2.0f) + func_001A6C48(g->slot[a].dir.y, 2.0f) +
                                       func_001A6C48(g->slot[a].dir.z, 2.0f));
        for (i = 0; i < 32; i++) {
            g->slot[a].a[i] = 40.0f * (0.5f + 0.5f * (f32)((s32)(func_0019A5C8() >> 23) % 256) / 256.0f);
            g->slot[a].b[i] = 15.0f * (0.5f + 0.5f * (f32)((s32)(func_0019A5C8() >> 23) % 256) / 256.0f);
            func_00100E40(g->slot[a].mat[i], (f32 *)&g->slot[a].dir);
            func_00100E00(g->slot[a].mat[i], (((s32)(func_0019A5C8() >> 23) % 256) << 16) >> 8, 2);
        }
        g->next++;
        if (g->next > 0) {
            g->next = 0;
        }
    }
    /* Cross flash/light and random spawn boundaries on the same clock as
     * the camera. Do not build discarded ribbons or submit extra flashes. */
    if (ticks > 1) {
        if (g->slot[0].used && ++g->slot[0].t > 0x40)
            g->slot[0].used = 0;
        g->t2++;
        if (++g->t > 0x70)
            return 8;
        --ticks;
        goto advance_lightning;
    }
    ((Tex_c401_01E00080 *)(s32)&pk)->flags = 0x34;
    ((Tex_c401_01E00080 *)(s32)&pk)->size = 0xC;
    ((Tex_c401_01E00080 *)(s32)&pk)->regs = ((u64)0x4214 << 32) | 0x21421421;
    ((Tex_c401_01E00080 *)(s32)&pk)->pad4 = 0;
    for (i = 0; i < 1; i++) {
        if (g->slot[i].used != 0) {
            n = (s32)(32.0f * func_00101020((f32)g->slot[i].t, 16.0f));
            if (n > 32) {
                n = 32;
            }
            /* Every ribbon uses the same authored height curve. */
            f32 height[33];
            if (n > 0) {
                for (k = 0; k <= n; ++k)
                    height[k] = 400.0f * (1.0f - func_00100D50(k, 0x20, 2));
            }
            f = (f32)(0x40 - g->slot[i].t) / 64.0f;
            j = 0;
            p = &g->slot[i].pos;
            al = 100.0f * f;
            sc = 0.5f + 0.5f * f;
            sw = 1.0f + 0.5f * (1.0f - f);
            for (; j < 32; j++) {
                func_0020EB40(mt);
                func_00187B60(mt2, g->slot[i].mat[j], p);
                func_0020BC00(mt, mt2);
                u0 = 32.0f * (f32)(j % 4) / 128.0f;
                k = 0;
                if (k < n) {
                    u1 = 0.25f + u0;
                    dotr_c401_ribbon_vertex_t ribbon[2 * (DOTR_C401_RIBBON_SEGMENTS + 1)];
                    const s32 phase = i * 0x15B3 + j * 0x411A;
                    w = g->slot[i].a[j] * sc;
                    for (s32 edge = 0; edge <= n; ++edge) {
                        const f32 x = sw * (g->slot[i].b[j] * func_0020B480((u16)((edge << 12) + phase)));
                        const f32 z = g->slot[i].len * (f32)edge / 32.0f;
                        ribbon[2 * edge] = (dotr_c401_ribbon_vertex_t){.position = {x, -w + height[edge], z, 1.0f}};
                        ribbon[2 * edge + 1] = (dotr_c401_ribbon_vertex_t){.position = {x, w + height[edge], z, 1.0f}};
                    }
                    dotr_c401_project_ribbon(ribbon, 2 * (n + 1), mt);
                    do {
                    const dotr_c401_ribbon_vertex_t *vertices = &ribbon[2 * k];
                    if (!vertices[0].screen.q || !vertices[1].screen.q ||
                        !vertices[2].screen.q || !vertices[3].screen.q)
                        continue;
                    a = (u32)(al * (f32)k / 32.0f);
                    pk.v[0].c.r = 0x80;
                    pk.v[0].c.g = 0x80;
                    pk.v[0].c.b = 0x80;
                    pk.v[0].c.a = a;
                    pk.v[0].c.q = 1.0f;
                    pk.v[1].c = pk.v[0].c;
                    a = (u32)(al * (f32)(k + 1) / 32.0f);
                    pk.v[2].c.r = 0x80;
                    pk.v[2].c.g = 0x80;
                    pk.v[2].c.b = 0x80;
                    pk.v[2].c.a = a;
                    pk.v[2].c.q = 1.0f;
                    pk.v[3].c = pk.v[2].c;
                    if (k == n - 1) {
                        pk.v[2].c.r = 0x80;
                        pk.v[2].c.g = 0x80;
                        pk.v[2].c.b = 0x80;
                        pk.v[2].c.a = 0;
                        pk.v[2].c.q = 1.0f;
                        pk.v[3].c = pk.v[2].c;
                    }
                    t0 = 128.0f * (f32)((k + j) % 8) / 8.0f / 128.0f;
                    t1 = 128.0f * (f32)((k + j) % 8 + 1) / 8.0f / 128.0f;
                    pk.v[0].s = u0;
                    pk.v[0].t = t0;
                    pk.v[1].s = u1;
                    pk.v[1].t = t0;
                    pk.v[2].s = u0;
                    pk.v[2].t = t1;
                    pk.v[3].s = u1;
                    pk.v[3].t = t1;
                    dotr_c401_ribbon_quad_t quad;
                    for (unsigned v = 0; v < 4; ++v) {
                        quad.x[v] = vertices[v].screen.x;
                        quad.y[v] = vertices[v].screen.y;
                        quad.reciprocal_w[v] = vertices[v].screen.q;
                    }
                    quad.ribbon = j;
                    quad.edge = k;
                    quad.alpha_start = pk.v[0].c.a;
                    quad.alpha_end = pk.v[2].c.a;
                    dotr_campaign_c401_ribbon(&quad);
                    } while (++k < n);
                }
            }
            g->slot[i].t++;
            if (g->slot[i].t > 0x40) {
                g->slot[i].used = 0;
            }
        }
    }
    g->t2++;
    g->t++;
    if (g->t > 0x70) {
        ret = 8;
    }
    return ret;
}
