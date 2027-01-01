#include "common.h"
#include "dreamcast/c_mesh.h"
/* Overlay BSS: borrowed scene word written before the synchronous model shot. */
static s32 D_01E03D00_b066;
#include "dreamcast/model_snapshot.h"

static void *func_01E036B0_b066(void *);
static void *func_01E03BE0_b066(void *);

/* shape b066:01E00080 (b066), 3465 insns, 1 copy (-O3,p): scene effect: flash, ring warps and shard/spark/mote
   sprites on the target and attacker */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b066_01E00080;

typedef struct {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    u32 pad;
} Uv_b066_01E00080;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Rgbaq_b066_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Rgbaq_b066_01E00080 c;
    Xyz_b066_01E00080 v[2];
    u64 tail;
} Flat_b066_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Rgbaq_b066_01E00080 c;
    Uv_b066_01E00080 uv0;
    Xyz_b066_01E00080 p0;
    Uv_b066_01E00080 uv1;
    Xyz_b066_01E00080 p1;
    u64 pad38;
    u64 tex0;
    u64 tex1;
    u64 tail;
} Spr_b066_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    struct {
        Rgbaq_b066_01E00080 c;
        Uv_b066_01E00080 uv;
        Xyz_b066_01E00080 p;
    } v[3];
    u64 pad58;
    u64 tex0;
    u64 tex1;
    u64 tail;
} Tri_b066_01E00080;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Rgbaq_b066_01E00080 c;
    struct {
        Uv_b066_01E00080 uv;
        Xyz_b066_01E00080 p;
    } v[4];
    u8 tail[0x20];
} Tex_b066_01E00080;

typedef struct {
    f32 m[4][4];
} Mtx_b066_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    s32 life[32];
    s32 ang[32];
    f32 size[32];
    u8 pad188[8];
    Vec4f pos;
    Vec4f v[32];
} Shard_b066_01E00080;


typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 c[6][1];
    u8 pad0E[2];
    Vec4f pos[6];
    Vec4f v[6][1];
    Vec4f dir[6];
    s32 cnt;
    u8 pad134[0xC];
} Spark_b066_01E00080;

typedef struct {
    u8 on;
    u8 pad1[3];
    s32 t;
    u8 c[6][1];
    u8 pad0E[2];
    Vec4f pos[6][1];
    Vec4f v[6][1];
} Mote_b066_01E00080;

typedef struct {
    s32 t;
    s32 unitA;
    s32 unitB;
    s32 obj;
    s32 tex[6];
    u8 pad28[8];
    Vec4f posA;
    Vec4f scrA;
    Vec4f tgt;
    Vec4f posB;
    Vec4f scrB;
    s32 jn[6];
    u8 pad98[8];
    Vec4f jp[6];
    u8 on;
    u8 pad101[3];
    s32 t1;
    u8 pad108[8];
    Vec4f grid[17][17];
    u8 on3;
    u8 pad1321[3];
    s32 t3;
    u8 on4;
    u8 pad1329[3];
    s32 t4;
    u8 on5;
    u8 pad1331[3];
    s32 t5;
    u8 pad1338[8];
    Shard_b066_01E00080 shard[4];
    u8 on7;
    u8 pad21C1[3];
    s32 t7;
    u8 pad21C8[8];
    Spark_b066_01E00080 spark[64];
    Mote_b066_01E00080 mote[64][2];
} Scene_b066_01E00080;

#pragma optimization_level 3

static s32 func_01E00080_b066(s32 arg0, s32 code) {
    dotr_mesh_span_t view_flat;
    dotr_mesh_span_t view_tri;
    dotr_mesh_span_t view_spr;
    Scene_b066_01E00080 *g = (Scene_b066_01E00080 *)arg0;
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
    extern s64 func_00208D00(s32 mode);
    extern s32 func_002086D0(void *, s64);

    extern s32 func_00208CB0(void *, s64);
    extern s32 func_002087A0(void *prim, s32 frame);
    extern void func_0020EB40(void *);
    extern void func_0020BBB0(void *);
    extern void func_0020BC00(void *, void *);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern s32 func_00205630(void *, void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    extern s32 func_00207F60(void);
    extern void func_00207FD0(s32, s32, s32);
    extern void func_00208460(void);
    extern s32 func_00209E50(void);
    extern void func_00208800(s32, s32, void *, void *);


    extern void func_001F6D00(s32);
    extern void b066_01E036B0();
    extern void b066_01E03BE0();
    extern s32 D_01E03D00_b066;
    extern Vec4f D_28B960[];
    extern u8 D_0030FF00[];
    s32 ret;
    s32 q;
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
    f32 m[4][4];
    f32 m2[4][4];
    f32 m3[4][4];
    Vec4f cn[4];
    Vec4f out[4];
    Vec4f v;
    Vec4f w;
    Flat_b066_01E00080 flat __attribute__((aligned(8)));
    Spr_b066_01E00080 spr __attribute__((aligned(8)));
    Tri_b066_01E00080 tri __attribute__((aligned(8)));
    Tex_b066_01E00080 tx __attribute__((aligned(8)));
    Xyz_b066_01E00080 xyz;
    f32 depth;

    ret = 0;
    ot = 0;
    if (code >= 0) {
        func_00195108(g, 0xD9D0);
        g->t = 0;
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        g->obj = func_00100D00(g->unitA);
        g->tex[0] = dotr_b_sheet(5, 0);
        g->tex[1] = dotr_b_sheet(5, 1);
        g->tex[2] = dotr_b_sheet(5, 2);
        g->tex[3] = dotr_b_sheet(5, 3);
        g->tex[4] = dotr_b_sheet(5, 4);
        g->tex[5] = dotr_b_sheet(5, 5);
        func_001F5F90(g->unitB, &g->tgt);
        g->jn[0] = func_001F5560(g->unitA, 0x2B, 1);
        g->jn[1] = func_001F5560(g->unitA, 0x2D, 0);
        g->jn[2] = func_001F5560(g->unitA, 0x2E, 0);
        g->jn[3] = func_001F5560(g->unitA, 0x32, 0);
        g->jn[4] = func_001F5560(g->unitA, 0x34, 0);
        g->jn[5] = func_001F5560(g->unitA, 0x35, 0);
        g->on = 0;
        for (j = 0; j < 17; j++) {
            h = 50.0f * func_0020B480((j << 15) >> 4);
            r = func_001A6C60(func_001A6C48(50.0f, 2.0f) - func_001A6C48(h, 2.0f));
            for (k = 0; k < 17; k++) {
                g->grid[j][k].x = r * func_0020B550((k << 16) >> 4);
                g->grid[j][k].y = h;
                g->grid[j][k].z = r * func_0020B480((k << 16) >> 4);
                g->grid[j][k].w = 1.0f;
            }
        }
        g->on3 = 0;
        g->on4 = 0;
        g->on5 = 0;
        for (x = 0; x < 4; x++) {
            g->shard[x].on = 0;
        }
        i = 0;
        g->on7 = i;
        for (i = 0; i < 64; i++) {
            g->spark[i].on = 0;
            g->spark[i].cnt = 0;
        }
        for (i = 0; i < 64; i++) {
            for (j = 0; j < 2; j++) {
                g->mote[i][j].on = 0;
            }
        }
        return 0;
    }
    func_00205CA0(m3);
    func_001F53C0(1, g->unitA, &g->posA);
    func_001F53C0(1, g->unitB, &g->posB);
    for (k = 0; k < 6; k++) {
        func_001F5620(g->unitA, g->jn[k], &g->jp[k]);
    }
    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    dotr_b_mesh_anchor(&g->posA, m, &g->scrA, &depth);
    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    dotr_b_mesh_anchor(&g->tgt, m, &g->scrB, &depth);

    if (g->t == 0x130) {
        g->on4 = 1;
        g->t4 = 0;
    }
    if (g->on4 == 1) {
        if (g->t4 == 0x1E) {
            g->on3 = 0;
            g->on = 0;
        }
        dotr_mesh_begin(&flat, DOTR_MESH_RECT);
        dotr_mesh_blend(&flat, DOTR_MESH_ADD);
        alpha = (u32)(128.0f * (func_00101020((f32)g->t4, 30.0f) *
                                (1.0f - func_00100D50(func_00101050(g->t4 - 0x32, 0, 0x40), 0x40, 1))));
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
        if (g->t4 > 0x72) {
            g->on4 = 0;
        }
    }

    if (g->t == 0x130) {
        g->on3 = 1;
        g->t3 = 0;
    }
    if (g->on3 == 1) {
        dotr_mesh_begin(&tri, DOTR_MESH_LIT_TRI);
        dotr_mesh_texels(&tri);
        dotr_mesh_blend(&tri, DOTR_MESH_OVER);
        dotr_mesh_surface(&tri, DOTR_MESH_DISPLAY, 1);
        alpha = (u32)(128.0f * func_00101020((f32)g->t3, 20.0f));
        tri.v[0].c.r = 0x80;
        tri.v[0].c.g = 0x80;
        tri.v[0].c.b = 0x80;
        tri.v[0].c.a = alpha;
        tri.v[0].c.q = 1.0f;
        tri.v[1].c = tri.v[0].c;
        tri.v[2].c = tri.v[0].c;
        for (i = 0; i < 1; i++) {
            f = 1.0f + 0.1f * (1 - i);
            for (k = 0; k < 8; k++) {
                x = (s32)g->scrB.x;
                y = (s32)g->scrB.y;
                ((Uv_b066_01E00080 *)(s32)&tri.v[0].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tri.v[0].uv)->v = y << 4;
                x = (s32)D_28B960[k].x;
                y = (s32)D_28B960[k].y;
                ((Uv_b066_01E00080 *)(s32)&tri.v[1].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tri.v[1].uv)->v = y << 4;
                x = (s32)D_28B960[k + 1].x;
                y = (s32)D_28B960[k + 1].y;
                ((Uv_b066_01E00080 *)(s32)&tri.v[2].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tri.v[2].uv)->v = y << 4;
                func_00187B18((void *)&out[0], &D_28B960[k], (void *)&g->scrB);
                func_00187B18(&out[1], &D_28B960[k + 1], &g->scrB);
                func_00187B48(&out[0], &out[0], f);
                func_00187B48(&out[1], &out[1], f);
                func_00187B00(&out[0], &out[0], &g->scrB);
                func_00187B00(&out[1], &out[1], &g->scrB);
                x = (s32)g->scrB.x;
                y = (s32)g->scrB.y;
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
        g->t3++;
        if (g->t3 > 0x1E) {
            g->on3 = 0;
        }
    }

    if (g->t > 0xD1 && g->t < 0x14E && g->t % 2 == 0) {
        g->on5 = 1;
        g->t5 = 0;
    }
    if (g->on5 == 1) {
        dotr_mesh_begin(&tri, DOTR_MESH_LIT_TRI);
        dotr_mesh_texels(&tri);
        dotr_mesh_blend(&tri, DOTR_MESH_OVER);
        buf = dotr_b_mesh_group_begin();
        dotr_mesh_surface(&tri, DOTR_MESH_DISPLAY, 1);
        alpha = (u32)(32.0f * (f32)(1 - g->t5));
        tri.v[0].c.r = 0xFF;
        tri.v[0].c.g = 0xFF;
        tri.v[0].c.b = 0xFF;
        tri.v[0].c.a = alpha;
        tri.v[0].c.q = 1.0f;
        tri.v[1].c = tri.v[0].c;
        tri.v[2].c = tri.v[0].c;
        for (i = 0; i < 4; i++) {
            f = 1.0f + 0.1f * (i + 1) / 4.0f;
            for (j = 0; j < 8; j++) {
                x = (s32)g->scrB.x;
                y = (s32)g->scrB.y;
                ((Uv_b066_01E00080 *)(s32)&tri.v[0].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tri.v[0].uv)->v = y << 4;
                x = (s32)D_28B960[j].x;
                y = (s32)D_28B960[j].y;
                ((Uv_b066_01E00080 *)(s32)&tri.v[1].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tri.v[1].uv)->v = y << 4;
                x = (s32)D_28B960[j + 1].x;
                y = (s32)D_28B960[j + 1].y;
                ((Uv_b066_01E00080 *)(s32)&tri.v[2].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tri.v[2].uv)->v = y << 4;
                func_00187B18((void *)&out[0], &D_28B960[j], (void *)&g->scrB);
                func_00187B18(&out[1], &D_28B960[j + 1], &g->scrB);
                func_00187B48(&out[0], &out[0], f);
                func_00187B48(&out[1], &out[1], f);
                func_00187B00(&out[0], &out[0], &g->scrB);
                func_00187B00(&out[1], &out[1], &g->scrB);
                x = (s32)g->scrB.x;
                y = (s32)g->scrB.y;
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
        if (g->t5 > 1) {
            g->on5 = 0;
        }
    }

    if (g->t > 0xD1 && g->t < 0x14E) {
        n = g->t % 4;
        g->shard[n].on = 1;
        g->shard[n].t = 0;
        for (i = 0; i < 32; i++) {
            g->shard[n].life[i] = (s32)(4.0f * (0.3f + 0.7f * ((func_0019A5C8() >> 23) % 256) / 256.0f));
            g->shard[n].size[i] = 5.0f * (0.3f + 0.7f * ((func_0019A5C8() >> 23) % 256) / 256.0f);
            g->shard[n].ang[i] = (func_0019A5C8() >> 23) % 256 << 16 >> 8;
            g->shard[n].pos = g->posB;
            func_00101080(&g->shard[n].v[i], 2.5f);
        }
    }

    dotr_mesh_begin(&tx, DOTR_MESH_SHEET);
    dotr_mesh_texels(&tx);
    dotr_mesh_blend(&tx, DOTR_MESH_ADD);
    dotr_mesh_surface(&tx, (unsigned)(g->tex[0]), 1);
    dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
    dotr_mesh_texels(&spr);
    dotr_mesh_blend(&spr, DOTR_MESH_ADD);
    dotr_mesh_surface(&spr, (unsigned)(g->tex[3]), 1);
    for (i = 0; i < 4; i++) {
        if (g->shard[i].on == 0) {
            continue;
        }
        for (n = 0; n < 32; n++) {
            if (g->shard[i].t <= g->shard[i].life[n]) {
            h = 128.0f * func_0020B480((g->shard[i].t << 14) / g->shard[i].life[n]);
            alpha = (u32)h;
            tx.c.r = 0x80;
            tx.c.g = 0x80;
            tx.c.b = 0xFF;
            tx.c.a = alpha;
            tx.c.q = 1.0f;
            alpha = (u32)h;
            spr.c.r = 0x80;
            spr.c.g = 0x80;
            spr.c.b = 0x80;
            spr.c.a = alpha;
            spr.c.q = 1.0f;
            x = n % 4 % 2 * 32;
            y = n % 4 / 2 * 64;
            ((Uv_b066_01E00080 *)(s32)&tx.v[0].uv)->u = x << 4;
            ((Uv_b066_01E00080 *)(s32)&tx.v[0].uv)->v = y << 4;
            ((Uv_b066_01E00080 *)(s32)&tx.v[1].uv)->u = (x + 32) << 4;
            ((Uv_b066_01E00080 *)(s32)&tx.v[1].uv)->v = y << 4;
            ((Uv_b066_01E00080 *)(s32)&tx.v[2].uv)->u = x << 4;
            ((Uv_b066_01E00080 *)(s32)&tx.v[2].uv)->v = (y + 64) << 4;
            ((Uv_b066_01E00080 *)(s32)&tx.v[3].uv)->u = (x + 32) << 4;
            ((Uv_b066_01E00080 *)(s32)&tx.v[3].uv)->v = (y + 64) << 4;
            x = n % 8 % 4 * 32;
            y = (n % 8 >> 2) * 32;
            ((Uv_b066_01E00080 *)(s32)&spr.uv0)->u = x << 4;
            ((Uv_b066_01E00080 *)(s32)&spr.uv0)->v = y << 4;
            ((Uv_b066_01E00080 *)(s32)&spr.uv1)->u = (x + 32) << 4;
            ((Uv_b066_01E00080 *)(s32)&spr.uv1)->v = (y + 32) << 4;
            r = g->shard[i].size[n];
            h = 0.5f * r * func_0020B550((g->shard[i].t << 14) / g->shard[i].life[n]);
            cn[0].x = -r + h;
            cn[0].y = 2.0f * (-r - h);
            cn[0].z = 0.0f;
            cn[0].w = 1.0f;
            cn[1].x = r + h;
            cn[1].y = 2.0f * (-r - h);
            cn[1].z = 0.0f;
            cn[1].w = 1.0f;
            cn[2].x = -r - h;
            cn[2].y = 2.0f * (r + h);
            cn[2].z = 0.0f;
            cn[2].w = 1.0f;
            cn[3].x = r - h;
            cn[3].y = 2.0f * (r + h);
            cn[3].z = 0.0f;
            cn[3].w = 1.0f;
            func_0020EB40(m);
            func_00187B00(&v, &g->shard[i].v[n], &g->shard[i].pos);
            func_00187B60(m2, m3, &v);
            func_00100E00(m2, g->shard[i].ang[n], 2);
            func_0020BC00(m, m2);
            {
                dotr_mesh_span_t screen;
                if (dotr_mesh_prepare(&screen, cn, m, &tx, &depth) == 1) {
                    dotr_mesh_surface(&tx, (unsigned)(g->tex[0]), 1);
                    dotr_b_mesh_submit(&screen, &tx, 0);
                    dotr_mesh_surface(&tx, g->tex[2], 1);
                    dotr_b_mesh_submit(&screen, &tx, 0);
                }
            }
            r = 1.5f * g->shard[i].size[n];
            cn[0].x = -r;
            cn[0].y = -r;
            cn[0].z = 0.0f;
            cn[0].w = 1.0f;
            cn[1].x = r;
            cn[1].y = r;
            cn[1].z = 0.0f;
            cn[1].w = 1.0f;
            func_0020EB40(m);
            func_00187B48(&v, &g->shard[i].v[n], -0.8f * (0.8f + 0.2f * g->shard[i].t / (f32)g->shard[i].life[n]));
            func_00187B00(&v, &v, &g->shard[i].pos);
            func_00187B60(m2, m3, &v);
            func_0020BC00(m, m2);
            dotr_b_mesh_draw(cn, m, &spr, &depth, DOTR_ORDER_ZERO);
            }
        }
        g->shard[i].t++;
        if (g->shard[i].t > 4) {
            g->shard[i].on = 0;
        }
    }

    if (g->t > 0x91 && g->t < 0x10E) {
        n = g->t % 64;
        g->spark[n].on = 1;
        g->spark[n].t = 0;
        for (i = 0; i < 6; i++) {
            g->spark[n].pos[i] = g->jp[i];
            func_00187B18(&g->spark[n].dir[i], &g->posB, &g->spark[n].pos[i]);
            for (k = 0; k < 1; k++) {
                g->spark[n].c[i][k] = (func_0019A5C8() >> 23) % 8;
                func_00101080(&g->spark[n].v[i][k], 2.0f);
            }
        }
    }

    dotr_mesh_begin(&tx, DOTR_MESH_SHEET);
    dotr_mesh_texels(&tx);
    dotr_mesh_blend(&tx, DOTR_MESH_ADD);
    dotr_mesh_surface(&tx, g->tex[4], 1);
    dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
    dotr_mesh_texels(&spr);
    dotr_mesh_blend(&spr, DOTR_MESH_ADD);
    dotr_mesh_surface(&spr, g->tex[3], 1);
    for (i = 0; i < 64; i++) {
        if (g->spark[i].on == 0) {
            continue;
        }
        q = -1;
        if (g->spark[i].t % 17 == 0) {
            q = g->spark[i].cnt;
            g->spark[i].cnt++;
            if (g->spark[i].cnt >= 2) {
                g->spark[i].cnt = 0;
            }
            g->mote[i][q].on = 1;
            g->mote[i][q].t = 0;
        }
        h = 128.0f * ((0.5f + 0.5f * (g->spark[i].t % 2)) *
                      (func_00101020((f32)g->spark[i].t, 4.0f) * func_00100FF0((f32)g->spark[i].t, 4.0f, 60.0f)));
        alpha = (u32)h;
        tx.c.r = 0x80;
        tx.c.g = 0x80;
        tx.c.b = 0x80;
        tx.c.a = alpha;
        tx.c.q = 1.0f;
        alpha = (u32)h;
        spr.c.r = 0x80;
        spr.c.g = 0x80;
        spr.c.b = 0x80;
        spr.c.a = alpha;
        spr.c.q = 1.0f;
        a = g->spark[i].t / 64.0f;
        s = 0.3f + 0.7f * a;
        for (j = 0; j < 6; j++) {
            func_00187B48(&w, &g->spark[i].dir[j], a);
            for (n = 0; n < 1; n++) {
                func_00187B48(&v, &g->spark[i].v[j][n], s);
                func_00187B00(&v, &v, &g->spark[i].pos[j]);
                func_00187B00(&v, &v, &w);
                k = (func_0019A5C8() >> 23) % 8;
                x = k % 4 * 32;
                y = (k >> 2) * 32;
                ((Uv_b066_01E00080 *)(s32)&tx.v[0].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tx.v[0].uv)->v = y << 4;
                ((Uv_b066_01E00080 *)(s32)&tx.v[1].uv)->u = (x + 32) << 4;
                ((Uv_b066_01E00080 *)(s32)&tx.v[1].uv)->v = y << 4;
                ((Uv_b066_01E00080 *)(s32)&tx.v[2].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tx.v[2].uv)->v = (y + 32) << 4;
                ((Uv_b066_01E00080 *)(s32)&tx.v[3].uv)->u = (x + 32) << 4;
                ((Uv_b066_01E00080 *)(s32)&tx.v[3].uv)->v = (y + 32) << 4;
                x = g->spark[i].c[j][n] % 4 * 32;
                y = (g->spark[i].c[j][n] >> 2) * 32;
                ((Uv_b066_01E00080 *)(s32)&spr.uv0)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&spr.uv0)->v = y << 4;
                ((Uv_b066_01E00080 *)(s32)&spr.uv1)->u = (x + 32) << 4;
                ((Uv_b066_01E00080 *)(s32)&spr.uv1)->v = (y + 32) << 4;
                r = 2.0f;
                cn[0].x = -r;
                cn[0].y = -r;
                cn[0].z = 0.0f;
                cn[0].w = 1.0f;
                cn[1].x = r;
                cn[1].y = -r;
                cn[1].z = 0.0f;
                cn[1].w = 1.0f;
                cn[2].x = -r;
                cn[2].y = r;
                cn[2].z = 0.0f;
                cn[2].w = 1.0f;
                cn[3].x = r;
                cn[3].y = r;
                cn[3].z = 0.0f;
                cn[3].w = 1.0f;
                func_0020EB40(m);
                func_00187B60(m2, m3, &v);
                func_00100E00(m2, (func_0019A5C8() >> 23) % 256 << 16 >> 8, 2);
                func_0020BC00(m, m2);
                dotr_b_mesh_draw(cn, m, &tx, &depth, DOTR_ORDER_ZERO);
                r = 2.5f;
                cn[0].x = -r;
                cn[0].y = -r;
                cn[0].z = 0.0f;
                cn[0].w = 1.0f;
                cn[1].x = r;
                cn[1].y = r;
                cn[1].z = 0.0f;
                cn[1].w = 1.0f;
                func_0020EB40(m);
                func_00187B60(m2, m3, &v);
                func_0020BC00(m, m2);
                dotr_b_mesh_draw(cn, m, &spr, &depth, DOTR_ORDER_ZERO);
                if (q != -1) {
                    g->mote[i][q].c[j][n] = (func_0019A5C8() >> 23) % 4;
                    g->mote[i][q].pos[j][n] = v;
                    func_00101080(&g->mote[i][q].v[j][n], 0.5f);
                }
            }
        }
        g->spark[i].t++;
        if (g->spark[i].t > 0x40) {
            g->spark[i].on = 0;
        }
    }

    dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
    dotr_mesh_texels(&spr);
    dotr_mesh_blend(&spr, DOTR_MESH_ADD);
    dotr_mesh_surface(&spr, g->tex[5], 1);
    func_0020EB40(m);
    func_0020BBB0(m2);
    func_0020BC00(m, m2);
    for (i = 0; i < 64; i++) {
        for (j = 0; j < 2; j++) {
            if (g->mote[i][j].on == 0) {
                continue;
            }
            alpha = (u32)(255.0f * func_0020B480((g->mote[i][j].t << 15) >> 5));
            spr.c.r = 0xC8;
            spr.c.g = 0x50;
            spr.c.b = 0xE4;
            spr.c.a = alpha;
            spr.c.q = 1.0f;
            r = 2.0f;
            a = g->mote[i][j].t / 32.0f;
            cn[0].x = -r;
            cn[0].y = -r;
            cn[0].z = 0.0f;
            cn[0].w = 1.0f;
            s = -30.0f * a;
            cn[1].x = r;
            cn[1].y = r;
            cn[1].z = 0.0f;
            cn[1].w = 1.0f;
            func_001878E0(&cn[0], m3, &cn[0]);
            func_001878E0(&cn[1], m3, &cn[1]);
            for (k = 0; k < 6; k++) {
                for (l = 0; l < 1; l++) {
                    x = g->mote[i][j].c[k][l] % 2 * 64;
                    y = (g->mote[i][j].c[k][l] >> 1) * 64;
                    ((Uv_b066_01E00080 *)(s32)&spr.uv0)->u = x << 4;
                    ((Uv_b066_01E00080 *)(s32)&spr.uv0)->v = y << 4;
                    ((Uv_b066_01E00080 *)(s32)&spr.uv1)->u = (x + 64) << 4;
                    ((Uv_b066_01E00080 *)(s32)&spr.uv1)->v = (y + 64) << 4;
                    func_00187B48(&v, &g->mote[i][j].v[k][l], a);
                    func_00187B00(&v, &v, &g->mote[i][j].pos[k][l]);
                    v.y += s;
                    func_00187B00(&out[0], &cn[0], &v);
                    func_00187B00(&out[1], &cn[1], (void *)&v);
                    dotr_b_mesh_draw(out, m, &spr, &depth, DOTR_ORDER_ZERO);
                }
            }
            g->mote[i][j].t++;
            if (g->mote[i][j].t > 0x20) {
                g->mote[i][j].on = 0;
            }
        }
    }

    if (g->t == 0x2D) {
        g->on7 = 1;
        g->t7 = 0;
    }
    if (g->on7 == 1) {
        dotr_mesh_begin(&tri, DOTR_MESH_LIT_TRI);
        dotr_mesh_texels(&tri);
        dotr_mesh_blend(&tri, DOTR_MESH_ADD);
        buf = dotr_b_mesh_group_begin();
        dotr_b_mesh_shot(&tri, g->unitA, 1);
        alpha = (0x30 - g->t7) * 128 / 48;
        tri.v[0].c.r = 0x40;
        tri.v[0].c.g = 0xFF;
        tri.v[0].c.b = 0x40;
        tri.v[0].c.a = alpha;
        tri.v[0].c.q = 1.0f;
        tri.v[1].c = tri.v[0].c;
        tri.v[2].c = tri.v[0].c;
        r = func_00100D50(g->t7, 0x30, 1);
        for (i = 0; i < 3; i++) {
            f = 1.0f + 0.5f * r * (i + 1) / 3.0f;
            for (j = 0; j < 8; j++) {
                x = (s32)g->scrA.x;
                y = (s32)g->scrA.y;
                ((Uv_b066_01E00080 *)(s32)&tri.v[0].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tri.v[0].uv)->v = y << 4;
                x = (s32)D_28B960[j].x;
                y = (s32)D_28B960[j].y;
                ((Uv_b066_01E00080 *)(s32)&tri.v[1].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tri.v[1].uv)->v = y << 4;
                x = (s32)D_28B960[j + 1].x;
                y = (s32)D_28B960[j + 1].y;
                ((Uv_b066_01E00080 *)(s32)&tri.v[2].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tri.v[2].uv)->v = y << 4;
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
        g->t7++;
        if (g->t7 > 0x30) {
            i = 0;
        g->on7 = i;
        }
    }

    if (g->t == 0x19) {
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
        D_01E03D00_b066 = (s32)g;
        dotr_b_mesh_shot(&tri, -1, 1);
        dotr_b_mesh_post(func_01E036B0_b066);
        a = func_00101020((f32)g->t1, 100.0f) * func_00100FF0((f32)g->t1, 4350.0f, 4250.0f);
        e = func_00101020((f32)g->t1, 100.0f) * func_00100FF0((f32)g->t1, 4350.0f, 4250.0f);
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
                ((Uv_b066_01E00080 *)(s32)&tri.v[0].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tri.v[0].uv)->v = y << 4;
                x = (s32)D_28B960[j].x;
                y = (s32)D_28B960[j].y;
                ((Uv_b066_01E00080 *)(s32)&tri.v[1].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tri.v[1].uv)->v = y << 4;
                x = (s32)D_28B960[j + 1].x;
                y = (s32)D_28B960[j + 1].y;
                ((Uv_b066_01E00080 *)(s32)&tri.v[2].uv)->u = x << 4;
                ((Uv_b066_01E00080 *)(s32)&tri.v[2].uv)->v = y << 4;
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
        if (g->t1 > 0x10FE) {
            g->on = 0;
        }
    }

    if (g->t > 0xD1 && g->t < 0x14E && g->t % 2 == 0) {
        dotr_mesh_begin(&spr, DOTR_MESH_SPRITE);
        dotr_mesh_texels(&spr);
        dotr_mesh_blend(&spr, DOTR_MESH_OVER);
        buf = dotr_b_mesh_group_begin();
        D_01E03D00_b066 = (s32)g;
        dotr_b_mesh_shot(&spr, g->unitB, 1);
        dotr_b_mesh_post(func_01E03BE0_b066);
        spr.c.r = 0x80;
        spr.c.g = 0x80;
        spr.c.b = 0x80;
        spr.c.a = 0x80;
        spr.c.q = 1.0f;
        ((Uv_b066_01E00080 *)(s32)&spr.uv0)->u = 0;
        ((Uv_b066_01E00080 *)(s32)&spr.uv0)->v = 0;
        ((Uv_b066_01E00080 *)(s32)&spr.uv1)->u = 0x2800;
        ((Uv_b066_01E00080 *)(s32)&spr.uv1)->v = 0x1C00;
        view_spr.v[0][0] = 1728.0f;
        view_spr.v[0][1] = 1824.0f;
        view_spr.v[0][2] = 0x1.fffffp-1f;
        view_spr.v[1][0] = 2368.0f;
        view_spr.v[1][1] = 2272.0f;
        view_spr.v[1][2] = 0x1.fffffp-1f;
        dotr_b_mesh_submit(&view_spr, &spr, 0);
        dotr_b_mesh_group_at(buf, 0);
    }

    if (g->t > 0xD1 && g->t < 0x14E) {
        if (g->t % 2 == 1) {
            dotr_mesh_begin(&flat, DOTR_MESH_RECT);
            dotr_mesh_blend(&flat, DOTR_MESH_OVER);
            flat.c.r = 0xD0;
            flat.c.g = 0xAA;
            flat.c.b = 0xFF;
            flat.c.a = 0x2D;
            flat.c.q = 1.0f;
            view_flat.v[0][0] = 1728.0f;
            view_flat.v[0][1] = 1824.0f;
            view_flat.v[0][2] = 0x1.fffffp-1f;
            view_flat.v[1][0] = 2368.0f;
            view_flat.v[1][1] = 2272.0f;
            view_flat.v[1][2] = 0x1.fffffp-1f;
            dotr_b_mesh_submit(&view_flat, &flat, 0xFFFFFF);
        }
    }

    func_001F6D00((u8)((func_00101050(0x1C0 - g->t, 0, 0x40) * (func_00101050(g->t, 0, 0x40) * -96) >> 12) + 0x80));
    if (g->t == 0xC7) {
        ret = 1;
    } else {
        if (g->t > 0xD1 && g->t < 0x14E) {
            ret = 6;
        }
        if (g->t == 0x14E) {
            ret = 3;
        }
    }
    g->t++;
    if (g->t > 0x1C0) {
        ret = 8;
    }
    return ret;
}

#pragma optimization_level reset

/* shape b066:01E036B0, 329 insns: b217:01E02FD0 with a darker backdrop (0x20) and the grid tinted cyan (0x80, 0xFF,
   0xFF), grid at object +0x110 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b066_01E036B0;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Xyz_b066_01E036B0 v[2];
    u64 tail;
} Flat_b066_01E036B0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Rgbaq_b066_01E036B0;

typedef struct {
    Rgbaq_b066_01E036B0 c;
    f32 s, t;
    Xyz_b066_01E036B0 p;
} Tv_b066_01E036B0;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Tv_b066_01E036B0 v[4];
    u8 tail[0x20];
} Tex_b066_01E036B0;

typedef struct {
    u8 pad0[0x14];
    void *texture;
    u8 pad18[0x18];
    u8 pos[0x10];
    u8 pad40[0xD0];
    Vec4f grid[17][17];
} Obj_b066_01E036B0;

extern s32 D_01E03D00_b066;

static DOTR_MODEL_RESULT func_01E036B0_b066(void *buf) {
    dotr_mesh_span_t view_flat;
    extern void *func_00209F70(void *, u32);
    extern s64 func_00208D00(s32 mode);

    extern void func_00187B60(void *, void *, void *);
    extern void func_00100E00(void *, s32, s32);
    extern s32 func_00100BA0(void *, void *, void *, void *, void *, void *, f32 *);
    Obj_b066_01E036B0 *o __attribute__((aligned(16)));
    s32 i __attribute__((aligned(16)));
    f32 m[4][4];
    f32 m2[4][4];
    Flat_b066_01E036B0 flat __attribute__((aligned(8)));
    Tex_b066_01E036B0 pk __attribute__((aligned(8)));
    f32 depth;
    void *p;
    s32 j;
    f32 t0;
    f32 t1;
    f32 s0;
    f32 s1;

    o = (void *)D_01E03D00_b066;
    dotr_mesh_begin(&flat, DOTR_MESH_RECT);
    dotr_mesh_blend(&flat, DOTR_MESH_DARK);
    flat.r = 0x20;
    flat.g = 0x20;
    flat.b = 0x20;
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
    dotr_mesh_surface(&pk, (unsigned)o->texture, 1);
    dotr_b_mesh_wrap(&pk,1);
    func_0020EB40(m);
    func_0020BBB0(m2);
    func_00187B60(m2, m2, o->pos);
    func_00100E00(m2, (func_0019A5C8() >> 23) % 256 << 16 >> 8, 0);
    func_00100E00(m2, (func_0019A5C8() >> 23) % 256 << 16 >> 8, 1);
    func_00100E00(m2, (func_0019A5C8() >> 23) % 256 << 16 >> 8, 2);
    func_0020BC00(m, m2);
    pk.v[0].c.r = 0x80;
    pk.v[0].c.g = 0xFF;
    pk.v[0].c.b = 0xFF;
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

static DOTR_MODEL_RESULT func_01E03BE0_b066(void *arg0) {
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
