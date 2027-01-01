#include "common.h"
#include "dreamcast/c_mesh.h"

#define B758_CALL_00080(a0) func_01E00080_b758((void *)(a0))
#define B758_CALL_00880(a0,a1,a2) func_01E00880_b758((void *)(a0),(s32)(a1),(s32)(a2))
#define B758_CALL_012D0(a0,a1,a2) func_01E012D0_b758((void *)(a0),(s32)(a1),(s32)(a2))
#define B758_CALL_01DB0(a0,a1,a2) func_01E01DB0_b758((void *)(a0),(s32)(a1),(s32)(a2))
#define B758_CALL_026B0(a0,a1,a2) func_01E026B0_b758((void *)(a0),(s32)(a1),(s32)(a2))
#define B758_CALL_02FC0(a0,a1,a2) func_01E02FC0_b758((void *)(a0),(s32)(a1),(s32)(a2))
#define B758_CALL_03700(a0,a1,a2) func_01E03700_b758((void *)(a0),(s32)(a1),(s32)(a2))
#define B758_CALL_03E40(a0,a1,a2) func_01E03E40_b758((void *)(a0),(s32)(a1),(s32)(a2))
#define B758_CALL_04880(a0,a1,a2) func_01E04880_b758((void *)(a0),(s32)(a1),(u16)(a2))

typedef struct {
    f32 x, y, z, w;
} Vec_b005_01E00080;

typedef struct {
    u8 count;
    u8 pad01;
    u8 length;
    u8 mask;
    u8 mode;
    u8 pad05[0xB];
    u8 light[0x10];
    Vec_b005_01E00080 pos;
    u8 pad30[8];
    f32 value;
    u8 pad3C[4];
    Vec_b005_01E00080 vel;
    f32 base;
} Fx_b005_01E00080;

static void func_01E00080_b758(Fx_b005_01E00080 *o) {
    u8 phase;
    u8 mask;
    u8 rest;
    u8 count;
    f32 step;
    u8 length;
    s32 on;

    if (func_00101AF0(o) == 0) {
        return;
    }
    o->pos.x += o->vel.x;
    o->pos.y += o->vel.y;
    o->pos.z += o->vel.z;
    func_00101BA0(o, (void *)&o->pos);
    count = o->count;
    mask = o->mask;
    length = o->length;
    phase = count & mask;
    rest = length - count;
    if (mask == 0xFF) {
        step = o->base / length;
    } else {
        step = o->base / (mask + 1);
    }
    on = 1;
    switch (o->mode & 0xF) {
    case 1:
        o->value = step * phase;
        break;
    case 2:
        if (mask == 0xFF) {
            if (rest < length >> 1) {
                o->value = 2.0f * step * rest;
            } else {
                o->value = 2.0f * step * count;
            }
        } else {
            if (phase < mask >> 1) {
                o->value = 2.0f * step * (mask - phase);
            } else {
                o->value = 2.0f * step * phase;
            }
        }
        break;
    case 4:
        o->value = o->base;
        if (o->count & 1) {
            o->value *= 0.5f;
        }
        break;
    case 8:
        if (count & 1) {
            on = 0;
        }
    default:
        o->value = o->base;
        break;
    }
    if (on == 0 || o->count == 0) {
        func_001F6C10(0);
    } else {
        func_001F6C10((s32)o->light);
    }
}

/* OVL_WARM: compile warm (DK_WARM=1, after a runtime-helper call as in the original many-files-per-run build).
   Its float -> int casts are MWCC runtime calls: fptosi = 0x001A22C0, fptoui = 0x001A23B0 (link names). */

/* shape b029:01E026A0, 310 insns, 35 copies: full-screen fade quad (4 vertices); its alpha follows the emitter's counter */

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
} Hdr_b029_01E026A0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Vtx_b029_01E026A0;

typedef struct {
    Hdr_b029_01E026A0 h;
    Vtx_b029_01E026A0 v[4];
    u8 tail[8];
} Pkt_b029_01E026A0;

typedef struct {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
} Obj_b029_01E026A0;

#define DOTR_LOCAL_FADE func_01E003A0_b758
#include "dreamcast/fade_310.inc"
#undef DOTR_LOCAL_FADE

/* shape b051:01E003A0 (ShFx_Flear01), 660 insns, 39 copies (-O3,p): draws each emitter of a list as a glowing ring: a
   fan of segs*4 triangles from the centre colour out to the edge colour, and unless flag 1 a textured band along the
   edge (two quads per slice); the radius grows each frame; the source of shape b035:01E00410, built here at -O3 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b051_01E003A0;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
} Hdr_b051_01E003A0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    Xyz_b051_01E003A0 xyz;
} Vtx1_b051_01E003A0;

typedef struct {
    Hdr_b051_01E003A0 h;
    Vtx1_b051_01E003A0 v[3];
    u8 tail[8];
} Pkt1_b051_01E003A0;

typedef struct {
    u64 st;
    Xyz_b051_01E003A0 xyz;
} Vtx2_b051_01E003A0;

typedef struct {
    Hdr_b051_01E003A0 h;
    u8 r, g, b, a;
    f32 q;
    Vtx2_b051_01E003A0 v[4];
    u8 tail[0x20];
} Pkt2_b051_01E003A0;

typedef struct {
    f32 x, y, z, w;
} V4_b051_01E003A0;

typedef struct {
    s32 id;
    u8 kind;
    u8 pad05[3];
    s32 w[4];
} Tex_b051_01E003A0;

typedef struct {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 pad5[2];
    u8 segs;
    u8 b, g, r;
    u8 padB;
    u8 ib, ig, ir;
    u8 alpha;
    f32 radius;
    f32 grow;
    f32 width;
    V4_b051_01E003A0 pos;
    V4_b051_01E003A0 vel;
    V4_b051_01E003A0 org;
} Obj_b051_01E003A0;

#pragma optimization_level 3

static s32 func_01E00880_b758(Obj_b051_01E003A0 *obj, s32 tex, s32 n) {
    extern Tex_b051_01E003A0 D_01E05F00_b758;
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_00101AF0(void *);
    extern void func_00101BA0(void *, void *);
    extern void func_0020EB40(void *);
    extern void func_0020C940(void *, void *, void *, void *);
    extern void func_0020BC00(void *, void *);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern s32 func_00101600(void *);
    extern f32 func_001018E0(f32, f32);
    extern s32 func_002086D0(void *, s64);

    extern f32 func_001A6898(f32);
    extern f32 func_001A6A88(f32);
    extern void func_002075F0(void *, s32, s32);
    Obj_b051_01E003A0 *o; /* a copy of obj: needed for the match (register order) */
    s32 k;
    s32 h __attribute__((aligned(16))); /* aligned: its spill slot, needed for the match */
    f32 m0[16];
    f32 m1[16];
    V4_b051_01E003A0 org;
    Tex_b051_01E003A0 t;
    Xyz_b051_01E003A0 scr;
    Pkt1_b051_01E003A0 p1 __attribute__((aligned(8)));
    Pkt2_b051_01E003A0 p2 __attribute__((aligned(8)));
    f32 depth;
    s32 i;
    s32 segs;
    f32 zf;
    f32 px;
    f32 py;
    f32 x;
    f32 y;
    f32 step;
    f32 r;
    f32 w;
    f32 v;
    f32 a;
    u8 d;

    o = obj;
    t = D_01E05F00_b758;
    h = dotr_b_sheet(t.id, t.kind);
    for (k = 0; k < n; k++) {
        if (k != 0) {
            o++;
        }
        if (func_00101AF0(o) == 0) {
            continue;
        }
        o->pos.x += o->vel.x;
        o->pos.y += o->vel.y;
        o->pos.z += o->vel.z;
        o->radius += o->grow;
        org = o->org;
        segs = o->segs;
        segs = segs > 9 ? 9 : segs; /* this form for the match */
        func_00101BA0(o, &o->pos);
        func_0020EB40(m1);
        func_0020C940(m0, NULL, NULL, &o->pos);
        func_0020BC00(m1, m0);
        dotr_mesh_center_t center;
        if (!dotr_b_mesh_center(&org, m1, &center)) continue;
        r = func_001018E0(o->radius, center.w) * (1.0f / 16);
        w = func_001018E0(o->width, center.w) * (1.0f / 16);
        dotr_mesh_begin(&p1, DOTR_MESH_TRI);
        p1.v[0].r = o->ir;
        p1.v[1].r = p1.v[2].r = o->r;
        p1.v[0].g = o->ig;
        p1.v[1].g = p1.v[2].g = o->g;
        p1.v[0].b = o->ib;
        p1.v[1].b = p1.v[2].b = o->b;
        p1.v[0].q = p1.v[1].q = p1.v[2].q = 1.0f;
        if (o->flags & 8) {
            dotr_mesh_blend(&p1, DOTR_MESH_DARK);
        } else {
            dotr_mesh_blend(&p1, DOTR_MESH_ADD);
        }
        dotr_mesh_begin(&p2, DOTR_MESH_SHEET);
        p2.r = o->r;
        p2.g = o->g;
        p2.b = o->b;
        p2.q = 1.0f;
        dotr_b_mesh_tile(&p2, &t, (unsigned)h);
        p1.v[0].a = o->alpha;
        p2.a = o->alpha >> 1;
        p1.v[1].a = p1.v[2].a = 0;
        if (!(o->flags & 0x40)) {
            if (o->cur < 8) {
                p1.v[0].a = (o->alpha >> 3) * o->cur;
                p2.a = (o->alpha >> 4) * o->cur;
            } else {
                d = o->max - o->cur;
                if (d < 8) {
                    p1.v[0].a = (o->alpha >> 3) * d;
                    p2.a = (o->alpha >> 4) * d;
                }
            }
        }
        if (o->cur & 1) {
            if (o->flags & 2) {
                if (p1.v[0].a > 0x10) {
                    p1.v[0].a -= 0x10;
                }
            }
            if (o->flags & 4) {
                if (p1.v[0].a > 0) {
                    p1.v[0].a >>= 1;
                }
            }
        }
        dotr_b_mesh_halo(&center, r, w, segs, o->flags, &p1, &p2);
    }
    return 1;
}

/* OVL_WARM */

/* shape b029:01E02B80, 696 insns, 37 copies: update and draw ribbon emitters (0x68 bytes each, may turn toward a
   target object); each segment is projected and drawn as a quad from the emitter's origin, widened on screen */

typedef struct Uvs_b029_01E02B80 {
    s32 kind;
    u8 tex;
    u8 b5;
    u16 pad6;
    s32 u0, v0, u1, v1;
} Uvs_b029_01E02B80;

typedef struct Rib_b029_01E02B80 {
    u8 age;
    u8 b1;
    u8 life;
    u8 b3;
    u8 flags;
    u8 b5[3];
    u8 count;
    u8 k;
    u8 idx;
    u8 b5c;
    u8 frame;
    u8 hold;
    u8 target;
    u8 padF;
    u8 *pts;
    f32 scale;
    f32 f18;
    f32 width;
    u8 b0, g0, r0, a0;
    u8 b1c, g1, r1, a1;
    f32 pos[3];
    u8 pad34[4];
    f32 vel[3];
    u8 pad44[4];
    s32 rot[3];
    u8 pad54[4];
    s32 drot[3];
    u8 pad64[4];
} Rib_b029_01E02B80;

typedef struct Xyz_b029_01E02B80 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Xyz_b029_01E02B80;

typedef struct Vtx_b029_01E02B80 {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b029_01E02B80 xyz;
} Vtx_b029_01E02B80;

typedef struct Pk_b029_01E02B80 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Vtx_b029_01E02B80 v[4];
    u8 pad70[0x20];
} Pk_b029_01E02B80;


static s32 func_01E012D0_b758(Rib_b029_01E02B80 *arg0, s32 id, s32 n) {
    extern s32 func_00205440(void *point, void *matrix, void *out, f32 *outW);
    extern void func_00101BA0(void *, void *);
    extern void func_001020B0(void *, s32, u32);

    extern void func_0020C940(void *dst, void *p1, void *p2, void *p3);
    extern void func_0020BC00(void *dst, void *src);

    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    Rib_b029_01E02B80 *p = arg0;
    s32 i __attribute__((aligned(16)));
    s32 life __attribute__((aligned(16)));
    s32 j __attribute__((aligned(16)));
    s32 tex;
    u8 k;
    s32 dx;
    s32 dy;
    f32 h;
    f32 ang;
    f32 zf;
    f32 x;
    f32 lf;
    f32 half;
    f32 y;
    f32 z;
    f32 b;
    f32 rad;

    f32 m2[4][4];
    f32 m[4][4];
    Xyz_b029_01E02B80 s[2];
    f32 v[4];
    Vec4f d;
    Vec4f tgt;
    extern Uvs_b029_01E02B80 D_01E05F20_b758;
    Uvs_b029_01E02B80 tbl = D_01E05F20_b758;
    Uvs_b029_01E02B80 uvs;
    Pk_b029_01E02B80 pk __attribute__((aligned(8)));
    f32 depth[2];

    for (i = 0; i < n; i++) {
        if (i != 0) {
            p++;
        }
        if (func_00101AF0(p) == 0) {
            continue;
        }
        if (p->flags & 4) {
            tex = dotr_b_sheet(5, p->idx);
            uvs.b5 = p->b5c;
            dotr_b_mesh_frame(&uvs, p->frame, 0);
        } else {
            tex = dotr_b_sheet(tbl.kind, tbl.tex);
            uvs = tbl;
        }
        if (!(p->flags & 2)) {
            uvs.v0 -= 0x10;
            uvs.v1 -= 0x10;
        }
        ang = 0.0f;
        k = p->k;
        if (p->age < p->hold) {
            life = p->life - p->hold;
        } else {
            life = p->life - p->age;
        }
        p->pos[0] += p->vel[0];
        p->pos[1] += p->vel[1];
        p->pos[2] += p->vel[2];
        p->rot[0] += p->drot[0];
        p->rot[1] += p->drot[1];
        p->rot[2] += p->drot[2];
        func_00101BA0(p, p->pos);
        if (p->flags & 8) {
            func_001F5620(func_001F53A0(), p->target, &tgt);
            d.x = tgt.x - p->pos[0];
            d.y = tgt.y - p->pos[1];
            d.z = tgt.z - p->pos[2];
            func_00101940(&d, p->rot);
        }
        func_0020EB40(m);
        func_0020C940(m2, 0, p->rot, p->pos);
        func_0020BC00(m, m2);
        dotr_mesh_begin(&pk, DOTR_MESH_LIT);
        pk.v[0].r = pk.v[1].r = p->r0;
        pk.v[2].r = pk.v[3].r = p->r1;
        pk.v[0].g = pk.v[1].g = p->g0;
        pk.v[2].g = pk.v[3].g = p->g1;
        pk.v[0].b = pk.v[1].b = p->b0;
        pk.v[2].b = pk.v[3].b = p->b1c;
        pk.v[0].q = pk.v[1].q = pk.v[2].q = pk.v[3].q = 1.0f;
        if (p->age < 8 && !(p->flags & 0x40)) {
            pk.v[0].a = pk.v[1].a = pk.v[2].a = (p->a0 >> 3) * p->age;
            pk.v[3].a = (p->a1 >> 3) * p->age;
        } else {
            pk.v[0].a = pk.v[1].a = pk.v[2].a = p->a0;
            pk.v[3].a = p->a1;
        }
        dotr_b_mesh_tile(&pk, &uvs, (unsigned)(tex));
        v[0] = v[1] = v[2] = 0.0f;
        dotr_mesh_center_t edge[2];
        if (!dotr_b_mesh_center(v, m, &edge[1])) continue;
        for (j = 0; j < p->count; j++) {
            if (p->flags & 1) {
                x = p->scale * (f32)(p->pts[k] - p->pts[k + 1]) / 255.0f;
                y = p->scale * (f32)(p->pts[k + 2] - p->pts[k + 3]) / 255.0f;
                z = p->scale * (f32)(p->pts[k + 4] - p->pts[k + 5]) / 255.0f;
                k += 6;
            } else {
                ang += 17.0f;
                if (!(ang <= 360.0f)) {
                    ang -= 360.0f;
                }
                b = p->f18 * (f32)(u32)p->pts[k++] / 255.0f;
                rad = 3.1415927f * ang / 180.0f;
                x = b * func_001A6898(rad);
                z = b * func_001A6A88(rad);
                half = p->scale / 2.0f;
                y = half + half * ((f32)(u32)p->pts[k++] / 255.0f);
            }
            lf = (f32)life;
            v[0] = x * lf;
            v[1] = y * lf;
            v[2] = z * lf;
            if (!dotr_b_mesh_center(v, m, edge)) continue;
            h = func_001018E0(p->width, edge[0].w) * (1.0f / 16);
            dotr_b_mesh_ray(edge, h, p->flags, &pk);
        }
    }
    return 1;
}

/* OVL_WARM */

#define ABS_b040_01E03E90(x) ((x) >= 0.0f ? (x) : -(x))

typedef struct {
    f32 x, y, z, w;
} Vec_b040_01E03E90;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b040_01E03E90;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b040_01E03E90 p;
} Vtx_b040_01E03E90;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b040_01E03E90 v[4];
    u8 tail[0x20];
} Pkt_b040_01E03E90;

typedef struct {
    s32 id;
    u8 kind;
    u8 pad05[0x13];
} Tex_b040_01E03E90;

typedef struct {
    u8 life;
    u8 pad01;
    u8 total;
    u8 pad03;
    u8 flags;
    u8 pad05[3];
    u8 b, g, r;
    u8 pad0B;
    u8 b2, g2, r2, a;
    f32 len;
    f32 width;
    f32 angle;
    f32 spin;
    Vec_b040_01E03E90 pos;
    Vec_b040_01E03E90 vel;
    Vec_b040_01E03E90 point;
} Beam_b040_01E03E90;

extern Tex_b040_01E03E90 D_01E05F40_b758;

static s32 func_01E01DB0_b758(Beam_b040_01E03E90 *o, s32 target, s32 count) {
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_00101AF0(void *);
    extern void func_00101BA0(void *, void *);
    extern void func_0020EB40(void *);

    extern void func_0020BC00(void *, void *);

    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern s32 func_00101600(void *);
    extern f32 func_001018E0(f32, f32);
    extern f32 func_001A6898(f32);
    extern f32 func_001A6A88(f32);
    extern void func_002075F0(void *, s32, s32);
    s32 i;
    s32 h __attribute__((aligned(16)));
    s32 j;
    u8 k;
    f32 zd;
    f32 dy;
    f32 dx;
    f32 len;
    f32 r1;
    f32 w;
    f32 t;
    f32 m2[16];
    f32 m1[16];
    Vec_b040_01E03E90 pt;
    Tex_b040_01E03E90 tex;
    Xyz_b040_01E03E90 q;
    Pkt_b040_01E03E90 pkt __attribute__((aligned(8)));
    f32 dep;

    tex = D_01E05F40_b758;
    h = dotr_b_sheet(tex.id, tex.kind);
    for (i = 0; i < count; i++) {
        if (i != 0) {
            o++;
        }
        if (func_00101AF0(o) == 0) {
            continue;
        }
        o->pos.x += o->vel.x;
        o->pos.y += o->vel.y;
        o->pos.z += o->vel.z;
        o->angle += o->spin;
        pt = o->point;
        func_00101BA0(o, &o->pos);
        func_0020EB40(m1);
        func_0020C940(m2, 0, 0, &o->pos);
        func_0020BC00(m1, m2);
        dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
        pkt.v[0].r = 0;
        pkt.v[1].r = pkt.v[2].r = o->r;
        pkt.v[0].g = 0;
        pkt.v[1].g = pkt.v[2].g = o->g;
        pkt.v[0].b = 0;
        pkt.v[1].b = pkt.v[2].b = o->b;
        pkt.v[3].r = o->r2;
        pkt.v[3].g = o->g2;
        pkt.v[3].b = o->b2;
        pkt.v[0].q = pkt.v[1].q = pkt.v[2].q = pkt.v[3].q = 1.0f;
        dotr_b_mesh_tile(&pkt, &tex, (unsigned)h);
        if (o->life >= 8 || (o->flags & 0x40)) {
            pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = o->a;
        } else {
            pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = (o->a >> 3) * o->life;
        }
        pkt.v[0].a = 0;
        dotr_mesh_center_t center;
        if (!dotr_b_mesh_center(&pt, m1, &center)) continue;
        r1 = func_001018E0(o->len, center.w) * (1.0f / 16);
        w = func_001018E0(o->width, center.w) * (1.0f / 16);
        len = r1;
        if (!(o->flags & 0x40)) {
            if (!(o->flags & 1)) {
                k = o->total - o->life;
                if (k < 8) {
                    len = r1 * (0.125f * k);
                }
            }
            if (o->life < 8) {
                len = r1 * (0.125f * o->life);
            }
        }
        dotr_b_mesh_star(&center, len, w, o->angle, o->flags, &pkt);
    }
    return 1;
}

/* shape b601:01E003A0 (ShFx_Gus2), 579 insns, 30 copies (-O3,p): moves and draws n spark emitters (0x44 bytes each):
   velocity, gravity, floor bounce, size growth, optional follow; each live one is one camera-facing square of its
   size around its projected point, with one of four texture corner orders picked by flags & 0x30.; the source of
   shape b061:01E01170, built here at -O3 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b601_01E003A0;

typedef struct {
    u64 uv;
    Xyz_b601_01E003A0 xyz;
} Vtx_b601_01E003A0;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Vtx_b601_01E003A0 v[4];
    u8 tail[0x20];
} Pkt_b601_01E003A0;

typedef struct {
    s32 id;
    u8 kind;
    u8 page;
    u8 pad06[0x12];
} Tex_b601_01E003A0;

typedef struct {
    u8 life;
    u8 pad01;
    u8 max;
    u8 pad03;
    u8 flags;
    u8 follow;
    u8 pad06[2];
    u8 texkind;
    u8 mode;
    u8 texmode;
    u8 page;
    u8 b, g, r, a;
    f32 size;
    f32 grow;
    f32 gravity;
    f32 floor;
    f32 px, py, pz;
    f32 vx, vy, vz;
    f32 ax, ay, az;
} Spark_b601_01E003A0;

#pragma optimization_level 3

/* ot aligned: its spill slot, needed for the match */

static s32 func_01E026B0_b758(void *arg0, s32 ot, s32 n) {
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_00101AF0(void *);
    extern void func_00101BA0(void *, void *);
    extern void func_0020EB40(void *);
    extern s32 func_001022D0(u32 kind, s32 frame);
    extern void func_001020B0(void *, s32, u32);

    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern s32 func_00101600(void *);
    extern f32 func_001018E0(f32, f32);
    extern void func_002075F0(void *, s32, s32);
    f32 mat[16];
    Vec4f pt;
    Vec4f tmp;
    Tex_b601_01E003A0 td;
    Pkt_b601_01E003A0 pkt __attribute__((aligned(8)));
    Xyz_b601_01E003A0 scr;
    f32 depth;
    Spark_b601_01E003A0 *e;
    s32 i;
    s32 tex;
    s32 mode;
    s32 d;
    f32 s;
    f32 zf;

    e = arg0;
    for (i = 0; i < n; i++) {
        if (i != 0) {
            e = (Spark_b601_01E003A0 *)((u8 *)e + 0x44);
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        tex = dotr_b_sheet(5, e->texkind);
        e->vx += e->ax;
        e->vy += e->ay + e->gravity;
        e->vz += e->az;
        e->px += e->vx;
        e->py += e->vy;
        e->pz += e->vz;
        e->size += e->grow;
        if (e->py < e->floor) {
            e->py = e->floor;
            if (e->flags & 2) {
                e->vy = -(0.7f * e->vy);
            }
        }
        if (e->follow != 0) {
            func_00101BA0(e, &tmp);
            e->px = tmp.x;
            e->py = tmp.y;
            e->pz = tmp.z;
        }
        pt.x = e->px;
        pt.y = e->py;
        pt.z = e->pz;
        func_0020EB40(mat);
        dotr_mesh_begin(&pkt, DOTR_MESH_SHEET);
        pkt.r = e->r;
        pkt.g = e->g;
        pkt.b = e->b;
        pkt.q = 1.0f;
        d = e->max - e->life;
        mode = e->mode;
        if (e->flags & 1) {
            mode = (u8)func_001022D0(e->texmode, d);
            if (e->flags & 4) {
                e->flags &= 0xCF;
                e->flags |= ((func_0019A5C8() >> 4) & 3) << 4;
            }
        }
        td.page = e->page;
        dotr_b_mesh_frame(&td, mode, e->texmode);
        dotr_b_mesh_tile(&pkt, &td, (unsigned)tex);
        pkt.a = e->a;
        if (!(e->flags & 0x40) && e->life < 16) {
            pkt.a = (e->a >> 4) * e->life;
        }
        dotr_mesh_center_t center;
        if (dotr_b_mesh_center(&pt, mat, &center)) {
            s = func_001018E0(e->size, center.w) * (1.0f / 16);
            dotr_b_mesh_square(&center, s, e->flags, &pkt);
        }
    }
    return 1;
}
#pragma optimization_level reset

/* shape b715:01E003A0 (ShFx_RingTX), 461 insns, 18 copies (-O3,p): n ring emitters (0x5C bytes each): an inner and an
   outer circle of up to 36 points (radii growing each frame) joined into textured quads; texture rect from
   func_001020B0, mode 1 = no clamp and s scaled by e->scale, mode 2 = a 1-texel column in the middle; far z with
   flags & 0x80; the source of shape b603:01E039B0, built here at -O3 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b715_01E003A0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    f32 s, t;
    Xyz_b715_01E003A0 xyz;
} Vtx_b715_01E003A0;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b715_01E003A0 v[4];
    u8 tail[0x20];
} Pkt_b715_01E003A0;

typedef struct {
    s32 id;
    u8 sub;
    u8 b5;
    u8 pad6[2];
    s32 u, w, v, h;
} Tex_b715_01E003A0;

typedef struct {
    u8 b, g, r, a;
} Col_b715_01E003A0;

typedef struct {
    u8 life;
    u8 pad1[3];
    u8 flags;
    u8 pad5[2];
    u8 seg;
    u8 texid;
    u8 sub;
    u8 bA;
    u8 bB;
    u8 mode;
    u8 padD[3];
    f32 radius[2];
    f32 dradius[2];
    f32 scale;
    Col_b715_01E003A0 c0;
    Col_b715_01E003A0 c1;
    Vec4f pos;
    s32 rot[4];
    s32 drot[3];
    u8 pad58[4];
} Emit_b715_01E003A0;

#pragma optimization_level 3

/* ot aligned: its spill slot, needed for the match */
static s32 func_01E02FC0_b758(void *arg0, s32 ot, s32 n) {
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_0020BC00(void *, void *);
    extern void func_00101BA0(void *, void *);
    extern void func_001020B0(void *, s32, u32);
    extern void func_00102210(s32, f32 *, f32 *);
    f32 mat2[16];
    f32 mat[16];
    Vec4f ring[2][37];
    f32 depth[4];
    Tex_b715_01E003A0 td;
    Pkt_b715_01E003A0 pkt;
    f32 sw;
    f32 sh;
    u8 bl[4];
    Emit_b715_01E003A0 *e;
    s32 i;
    s32 tex;
    s32 nseg;
    s32 k;
    s32 r;
    f32 step;
    f32 z;

    e = arg0;
    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        tex = dotr_b_sheet(5, e->texid);
        e->radius[0] += e->dradius[0];
        e->radius[1] += e->dradius[1];
        e->rot[0] += e->drot[0];
        e->rot[1] += e->drot[1];
        e->rot[2] += e->drot[2];
        if (e->seg > 36) {
            nseg = 36;
        } else {
            nseg = e->seg;
        }
        step = 360.0f / nseg;
        for (r = 0; r < 2; r++) {
            for (k = 0; k < nseg; k++) {
                ring[r][k].x = e->radius[r] * func_001A6898(3.1415927f * (step * k) / 180.0f);
                ring[r][k].z = e->radius[r] * func_001A6A88(3.1415927f * (step * k) / 180.0f);
                ring[r][k].y = 0.0f;
            }
        }
        ring[0][nseg] = ring[0][0];
        ring[1][nseg] = ring[1][0];
        func_00101BA0(e, &e->pos);
        func_0020EB40(mat);
        func_0020C940(mat2, NULL, e->rot, &e->pos);
        func_0020BC00(mat, mat2);
        dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
        pkt.v[0].r = pkt.v[1].r = e->c0.r;
        pkt.v[2].r = pkt.v[3].r = e->c1.r;
        pkt.v[0].g = pkt.v[1].g = e->c0.g;
        pkt.v[2].g = pkt.v[3].g = e->c1.g;
        pkt.v[0].b = pkt.v[1].b = e->c0.b;
        pkt.v[2].b = pkt.v[3].b = e->c1.b;
        td.b5 = e->sub;
        dotr_b_mesh_frame(&td, e->bB, e->bA);
        func_00102210(e->bA, &sw, &sh);
        switch (e->mode & 3) {
        case 1:
            dotr_b_mesh_wrap(&pkt,1);
            sw *= e->scale;
            break;
        case 2:
            td.u = td.u + ((td.w - td.u) >> 1);
            td.w = td.u + 1;
        default:
            dotr_b_bounds(&pkt, &td);
            break;
        }
        if (e->life < 8) {
            pkt.v[0].a = pkt.v[1].a = e->life * (e->c0.a >> 3);
            pkt.v[2].a = pkt.v[3].a = e->life * (e->c1.a >> 3);
        } else {
            pkt.v[0].a = pkt.v[1].a = e->c0.a;
            pkt.v[2].a = pkt.v[3].a = e->c1.a;
        }
        for (k = 0; k < nseg; k++) {
            dotr_mesh_span_t strip;
            if (dotr_b_mesh_strip(&strip, &ring[0][k], &ring[0][k + 1], &ring[1][k], &ring[1][k + 1],
                mat, &pkt, depth)) {
                pkt.v[0].s = td.u / sw;
                pkt.v[0].t = td.v / sh;
                pkt.v[1].s = td.w / sw;
                pkt.v[1].t = td.v / sh;
                pkt.v[2].s = td.u / sw;
                pkt.v[2].t = td.h / sh;
                pkt.v[3].s = td.w / sw;
                pkt.v[3].t = td.h / sh;
                dotr_mesh_blend(&pkt, dotr_b_blend(&td));
                dotr_mesh_surface(&pkt, (unsigned)tex, 1);
                if (e->flags & 0x80) {
                    dotr_mesh_span_depth(&strip, 4, 0xFFFFFE);
                    z = 0.0f;
                } else {
                    z = (depth[0] + depth[1] + depth[2] + depth[3]) / 4.0f;
                }
                dotr_b_mesh_submit(&strip, &pkt, (u32)z);
            }
        }
    }
    return 1;
}
#pragma optimization_level reset

/* shape b172:01E02F30 (ShFx_Mgc01), 464 insns, 2 copies: n 3x3 grid quads (0x44-byte emitters): spin and grow unless
   flag 4, project a 3x3 grid (x, z in -size, 0, size) through the emitter's rotation, then draw the four textured
   corner quads whose points all project; far z with flags & 0x80 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b172_01E02F30;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    f32 s, t;
    Xyz_b172_01E02F30 xyz;
} Vtx_b172_01E02F30;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b172_01E02F30 v[4];
    u8 tail[0x20];
} Pkt_b172_01E02F30;

typedef struct {
    s32 id;
    u8 sub;
    u8 b5;
    u8 pad6[2];
    s32 u, w, v, h;
} Tex_b172_01E02F30;

typedef struct {
    u8 life;
    u8 pad1[3];
    u8 flags;
    u8 follow;
    u8 pad6[2];
    u8 texid;
    u8 bA;
    u8 bB;
    u8 sub;
    f32 size;
    f32 grow;
    u8 b, g, r, a;
    s32 rot[4];
    s32 drot[3];
    u8 pad34[4];
    f32 x, y, z;
} Obj_b172_01E02F30;

/* ot aligned: its spill slot, needed for the match */
static s32 func_01E03700_b758(Obj_b172_01E02F30 *arg0, s32 ot, s32 n) {
    dotr_mesh_span_t view_pkt;
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_0020BC00(void *, void *);
    extern void func_00101BA0(void *, void *);
    extern void func_001020B0(void *, s32, u32);
    s32 i;
    s32 tex;
    f32 mat2[16];
    f32 mat[16];
    Vec4f pos;
    Vec4f a;
    Xyz_b172_01E02F30 xy[9];
    f32 depth[9];
    Tex_b172_01E02F30 td;
    s32 ok[9];
    Pkt_b172_01E02F30 pkt __attribute__((aligned(8)));
    u8 bl[4];
    Obj_b172_01E02F30 *e;
    s32 k;
    s32 c0, c1, c2, c3;
    f32 z;
    f32 q1, q2, q3;

    e = arg0;
    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        tex = dotr_b_sheet(5, e->texid);
        if ((e->flags & 4) == 0) {
            e->rot[0] += e->drot[0];
            e->rot[1] += e->drot[1];
            e->rot[2] += e->drot[2];
            e->size += e->grow;
        }
        pos.x = e->x;
        pos.y = e->y;
        pos.z = e->z;
        if (e->follow) {
            func_00101BA0(e, &pos);
        }
        func_0020EB40(mat);
        func_0020C940(mat2, NULL, e->rot, &pos);
        func_0020BC00(mat, mat2);
        a.y = 0.0f;
        for (k = 0; k < 9; k++) {
            switch (k) {
            case 0:
                a.x = a.z = -e->size;
                break;
            case 1:
                a.x = 0.0f;
                a.z = -e->size;
                break;
            case 2:
                a.x = e->size;
                a.z = -e->size;
                break;
            case 3:
                a.x = -e->size;
                a.z = 0.0f;
                break;
            case 4:
                a.x = a.z = 0.0f;
                break;
            case 5:
                a.x = e->size;
                a.z = 0.0f;
                break;
            case 6:
                a.x = -e->size;
                a.z = e->size;
                break;
            case 7:
                a.x = 0.0f;
                a.z = e->size;
                break;
            case 8:
                a.x = a.z = e->size;
                break;
            }
            ok[k] = dotr_b_mesh_samples(&a, mat, &xy[k], &depth[k], 1, 0);
        }
        dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
        pkt.v[0].r = pkt.v[1].r = pkt.v[2].r = pkt.v[3].r = e->r;
        pkt.v[0].g = pkt.v[1].g = pkt.v[2].g = pkt.v[3].g = e->g;
        pkt.v[0].b = pkt.v[1].b = pkt.v[2].b = pkt.v[3].b = e->b;
        td.b5 = e->sub;
        dotr_b_mesh_frame(&td, e->bB, e->bA);
        if (e->life < 8) {
            pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = (e->a >> 3) * e->life;
        } else {
            pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = e->a;
        }
        for (k = 0; k < 4; k++) {
            switch (k) {
            case 0:
                c0 = 0;
                c1 = 1;
                c2 = 3;
                c3 = 4;
                break;
            case 1:
                c0 = 2;
                c1 = 1;
                c2 = 5;
                c3 = 4;
                break;
            case 2:
                c0 = 6;
                c1 = 7;
                c2 = 3;
                c3 = 4;
                break;
            case 3:
                c0 = 8;
                c1 = 7;
                c2 = 5;
                c3 = 4;
                break;
            }
            if (ok[c0] == 0 || ok[c1] == 0 || ok[c2] == 0 || ok[c3] == 0) {
                continue;
            }
            view_pkt.v[0][0] = xy[c0].x * 0.0625f;
            view_pkt.v[0][1] = xy[c0].y * 0.0625f;
            view_pkt.v[0][2] = xy[c0].z * 0x1p-24f;
            view_pkt.v[1][0] = xy[c1].x * 0.0625f;
            view_pkt.v[1][1] = xy[c1].y * 0.0625f;
            view_pkt.v[1][2] = xy[c1].z * 0x1p-24f;
            view_pkt.v[2][0] = xy[c2].x * 0.0625f;
            view_pkt.v[2][1] = xy[c2].y * 0.0625f;
            view_pkt.v[2][2] = xy[c2].z * 0x1p-24f;
            view_pkt.v[3][0] = xy[c3].x * 0.0625f;
            view_pkt.v[3][1] = xy[c3].y * 0.0625f;
            view_pkt.v[3][2] = xy[c3].z * 0x1p-24f;
            if (e->flags & 0x80) {
                view_pkt.v[0][2] = view_pkt.v[1][2] = view_pkt.v[2][2] = view_pkt.v[3][2] = 0x1.fffffcp-1f;
                z = 0.0f;
            } else {
                z = (depth[c0] + depth[c1] + depth[c2] + depth[c3]) / 4.0f;
            }
            view_pkt.v[0][0] = (xy[c0].x) * 0.0625f;
            view_pkt.v[1][0] = (xy[c1].x) * 0.0625f;
            view_pkt.v[2][0] = (xy[c2].x) * 0.0625f;
            view_pkt.v[3][0] = (xy[c3].x) * 0.0625f;
            view_pkt.v[0][1] = (xy[c0].y) * 0.0625f;
            view_pkt.v[1][1] = (xy[c1].y) * 0.0625f;
            view_pkt.v[2][1] = (xy[c2].y) * 0.0625f;
            view_pkt.v[3][1] = (xy[c3].y) * 0.0625f;
            pkt.v[0].q = 1.0f / depth[c0];
            q1 = 1.0f / depth[c1];
            q2 = 1.0f / depth[c2];
            q3 = 1.0f / depth[c3];
            pkt.v[1].q = q1;
            pkt.v[2].q = q2;
            pkt.v[3].q = q3;
            pkt.v[0].s = 0.0f;
            pkt.v[0].t = 0.0f;
            pkt.v[1].s = q1;
            pkt.v[1].t = 0.0f;
            pkt.v[2].s = 0.0f;
            pkt.v[2].t = q2;
            pkt.v[3].s = q3;
            pkt.v[3].t = q3;
            dotr_b_bounds(&pkt, &td);
            dotr_mesh_blend(&pkt, dotr_b_blend(&td));
            dotr_mesh_surface(&pkt, (unsigned)tex, 1);
            dotr_b_mesh_submit(&view_pkt, &pkt, (u32)z);
        }
    }
    return 1;
}

/* shape b005:01E012D0 (ShFx_Lbb), 655 insns, 8 copies (-O3,p): draws n ball emitters (0x50 bytes each): a half
   circle of 2*seg+1 points (seg up to 9, radius r grown by dr) turned round y in 4*seg steps as textured quads, with
   optional backface cull, s/t flips by life, blink and end fades */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b005_01E012D0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    f32 s, t;
    Xyz_b005_01E012D0 xyz;
} Vtx_b005_01E012D0;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b005_01E012D0 v[4];
    u8 tail[0x20];
} Pkt_b005_01E012D0;

typedef struct {
    u8 b, g, r, a;
} Col_b005_01E012D0;

typedef struct {
    u8 life;
    u8 pad1;
    u8 end;
    u8 pad3;
    u8 flags;
    u8 pad5[2];
    u8 seg;
    u8 tex;
    u8 pad9;
    u8 mode;
    u8 padB;
    f32 usize;
    f32 vscale;
    f32 r;
    f32 dr;
    Col_b005_01E012D0 c;
    Vec4f pos;
    s32 rot[4];
    s32 drot[4];
} Lbb_b005_01E012D0;

#pragma optimization_level 3
/* ot aligned: its spill slot, needed for the match */
static s32 func_01E03E40_b758(Lbb_b005_01E012D0 *arg0, s32 ot, s32 n) {
    dotr_mesh_span_t view_pkt = {0};
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_0020BC00(void *, void *);
    extern void func_00101BA0(void *, void *);
    f32 mat2[16];
    f32 mat[16];
    Vec4f v[4];
    Vec4f pts[20];
    _Alignas(16) float row[20][4] = {0};
    s32 vis[20];
    f32 dep[20];
    f32 rm[16];
    s32 rot[4];
    Pkt_b005_01E012D0 pkt;
    _Alignas(16) float prev[4] = {0};
    f32 depth;
    Lbb_b005_01E012D0 *e;
    s32 j;
    s32 m;
    s32 on;
    s32 nseg;
    s32 pon;
    s32 i;
    s32 tex __attribute__((aligned(16)));
    s32 k;
    s32 dang;
    s32 ang;
    f32 step;
    f32 a;
    f32 ustep;
    f32 vstep;
    f32 v0;
    f32 pdep;
    f32 cross;
    DOTR_MESH_DEPTH z;
    u8 al;

    e = arg0;
    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        tex = dotr_b_sheet(5, e->tex);
        e->r += e->dr;
        e->rot[0] += e->drot[0];
        e->rot[1] += e->drot[1];
        e->rot[2] += e->drot[2];
        nseg = e->seg;
        if (nseg > 9) {
            nseg = 9;
        }
        step = 90.0f / nseg;
        func_00101BA0(e, &e->pos);
        func_0020EB40(mat);
        func_0020C940(mat2, NULL, e->rot, &e->pos);
        func_0020BC00(mat, mat2);
        for (m = 1; m < nseg + 1; m++) {
            a = 3.1415927f * (step * m) / 180.0f;
            pts[nseg + m].x = pts[nseg - m].x = e->r * func_001A6898(a);
            pts[nseg + m].y = e->r * func_001A6A88(a);
            pts[nseg - m].y = -pts[nseg + m].y;
            pts[nseg - m].z = 0.0f;
            pts[nseg + m].z = 0.0f;
        }
        pts[nseg].x = e->r;
        pts[nseg].z = 0.0f;
        pts[nseg].y = 0.0f;
        rot[2] = 0;
        rot[0] = 0;
        dang = 0x10000 / (nseg * 4);
        ustep = e->usize / (nseg * 4);
        m = nseg * 2;
        vstep = e->usize / m;
        v0 = e->vscale * (e->end - e->life);
        if (e->mode & 4) {
            m = nseg;
        }
        for (k = 0, ang = 0; k < nseg * 4 + 1; k++) {
            if (k == (nseg * 4)) {
                rot[1] = 0;
            } else {
                rot[1] = ang;
            }
            func_0020C630(rm, rot);
            for (j = 0; j < m + 1; j++) {
                dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
                func_0020CDD0(v, rm, &pts[j]);
                on = dotr_mesh_span_project(&view_pkt.v[0], v, mat, &depth, 1);
                __builtin_memcpy(view_pkt.v[1], row[j], sizeof view_pkt.v[1]);
                __builtin_memcpy(view_pkt.v[2], prev, sizeof view_pkt.v[2]);
                if (j) __builtin_memcpy(view_pkt.v[3], row[j - 1], sizeof view_pkt.v[3]);
                while (k != 0 && j != 0) {
                    if (on == 0 || pon == 0 || vis[j] == 0 || vis[j - 1] == 0) {
                        break;
                    }
                    if (e->mode & 1) {
                        if (j == 1) {
                            cross = (view_pkt.v[1][0] - view_pkt.v[0][0]) * (view_pkt.v[2][1] - view_pkt.v[0][1]) -
                                    (view_pkt.v[2][0] - view_pkt.v[0][0]) * (view_pkt.v[1][1] - view_pkt.v[0][1]);
                        } else {
                            cross = (view_pkt.v[0][0] - view_pkt.v[2][0]) * (view_pkt.v[3][1] - view_pkt.v[2][1]) -
                                    (view_pkt.v[3][0] - view_pkt.v[2][0]) * (view_pkt.v[0][1] - view_pkt.v[2][1]);
                        }
                        if (!(cross <= 0.0f)) {
                            goto next;
                        }
                    }
                    pkt.v[0].q = 1.0f / depth;
                    pkt.v[1].q = 1.0f / dep[j];
                    pkt.v[2].q = 1.0f / pdep;
                    pkt.v[3].q = 1.0f / dep[j - 1];
                    pkt.v[0].s = ustep * k / depth;
                    pkt.v[0].t = (v0 + vstep * j) / depth;
                    pkt.v[1].s = ustep * (k - 1) / dep[j];
                    pkt.v[1].t = (v0 + vstep * j) / dep[j];
                    pkt.v[2].s = ustep * k / pdep;
                    pkt.v[2].t = (v0 + vstep * (j - 1)) / pdep;
                    pkt.v[3].s = ustep * (k - 1) / dep[j - 1];
                    pkt.v[3].t = (v0 + vstep * (j - 1)) / dep[j - 1];
                    if (e->mode & 8) {
                        switch (e->life & 3) {
                        case 3:
                            pkt.v[0].s = (1.0f - pkt.v[0].s * depth) / depth;
                            pkt.v[1].s = (1.0f - pkt.v[1].s * dep[j]) / dep[j];
                            pkt.v[2].s = (1.0f - pkt.v[2].s * pdep) / pdep;
                            pkt.v[3].s = (1.0f - pkt.v[3].s * dep[j - 1]) / dep[j - 1];
                            break;
                        case 1:
                            pkt.v[0].t = (1.0f - pkt.v[0].t * depth) / depth;
                            pkt.v[1].t = (1.0f - pkt.v[1].t * dep[j]) / dep[j];
                            pkt.v[2].t = (1.0f - pkt.v[2].t * pdep) / pdep;
                            pkt.v[3].t = (1.0f - pkt.v[3].t * dep[j - 1]) / dep[j - 1];
                            break;
                        case 2:
                            pkt.v[0].s = (1.0f - pkt.v[0].s * depth) / depth;
                            pkt.v[1].s = (1.0f - pkt.v[1].s * dep[j]) / dep[j];
                            pkt.v[2].s = (1.0f - pkt.v[2].s * pdep) / pdep;
                            pkt.v[3].s = (1.0f - pkt.v[3].s * dep[j - 1]) / dep[j - 1];
                            pkt.v[0].t = (1.0f - pkt.v[0].t * depth) / depth;
                            pkt.v[1].t = (1.0f - pkt.v[1].t * dep[j]) / dep[j];
                            pkt.v[2].t = (1.0f - pkt.v[2].t * pdep) / pdep;
                            pkt.v[3].t = (1.0f - pkt.v[3].t * dep[j - 1]) / dep[j - 1];
                            break;
                        }
                    }
                    dotr_b_mesh_wrap(&pkt,1);
                    dotr_mesh_blend(&pkt, DOTR_MESH_ADD);
                    if (!(e->flags & 0x40) && e->life < 8) {
                        al = (e->c.a >> 3) * e->life;
                    } else {
                        al = e->c.a;
                    }
                    if ((e->mode & 2) && (e->life & 1)) {
                        pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = 0;
                    } else {
                        pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = al;
                    }
                    if (e->mode & 4) {
                        if (j == nseg - 1) {
                            pkt.v[0].a = pkt.v[1].a = al >> 1;
                        }
                        if (j == nseg) {
                            pkt.v[0].a = pkt.v[1].a = 0;
                            pkt.v[2].a = pkt.v[3].a = al >> 1;
                        }
                    }
                    pkt.v[0].r = pkt.v[1].r = pkt.v[2].r = pkt.v[3].r = e->c.r;
                    pkt.v[0].g = pkt.v[1].g = pkt.v[2].g = pkt.v[3].g = e->c.g;
                    pkt.v[0].b = pkt.v[1].b = pkt.v[2].b = pkt.v[3].b = e->c.b;
                    dotr_mesh_surface(&pkt, (unsigned)tex, 1);
                    if (e->flags & 0x80) {
                        z = 0.0f;
                    } else {
                        z = (u32)((depth + pdep + dep[j] + dep[j - 1]) / 4.0f);
                    }
                    dotr_b_mesh_submit(&view_pkt, &pkt, (u32)z);
                    break;
                }
            next:
                if (j != 0) {
                    __builtin_memcpy(row[j - 1], prev, sizeof prev);
                    dep[j - 1] = pdep;
                    vis[j - 1] = pon;
                }
                __builtin_memcpy(prev, view_pkt.v[0], sizeof prev);
                pdep = depth;
                pon = on;
            }
            __builtin_memcpy(row[j - 1], view_pkt.v[0], sizeof prev);
            vis[j - 1] = on;
            dep[j - 1] = depth;
            ang += dang;
        }
    }
    return 1;
}
#pragma optimization_level reset

/* shape b029:01E05AA0 (ShFx_ReqBlur), 286 insns, 10 copies: a flat textured screen quad shown between frames
   start..end, fading in over the first fade frames and out over the last 2 x fade; corners from the object (x16,
   offset to the screen centre). The original's far-depth chain writes corner 1 twice and never corner 2 */

typedef struct {
    u16 start;
    u16 end;
    u8 pad4;
    u8 fade;
    u8 tex;
    u8 pad7;
    f32 level;
    s32 x[4];
    s32 y[4];
    u8 b, g, r;
} Obj_b029_01E05AA0;

typedef struct {
    s16 n;
    u16 nreg;
    s32 pad4;
    u64 regs;
} Hdr_b029_01E05AA0;

typedef struct {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    u32 pad4;
} Uv_b029_01E05AA0;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b029_01E05AA0;

typedef struct {
    Hdr_b029_01E05AA0 h;
    struct {
        u8 r, g, b, a;
        f32 q;
        Uv_b029_01E05AA0 uv;
        Xyz_b029_01E05AA0 xyz;
    } v[4];
    u8 tail[0x20];
} Pk_b029_01E05AA0;

typedef struct {
    u8 pad0[5];
    u8 tex;
    u8 pad6[0x12];
} Tex_b029_01E05AA0;

static s32 func_01E04880_b758(Obj_b029_01E05AA0 *obj, s32 dst, u16 frame) {
    Tex_b029_01E05AA0 tex;
    Pk_b029_01E05AA0 pk __attribute__((aligned(8)));
    u8 o[4];
    u8 a;
    s32 d;

    if (frame >= obj->start && frame <= obj->end) {
        dotr_mesh_begin(&pk, DOTR_MESH_LIT);
        dotr_mesh_surface(&pk, DOTR_MESH_DISPLAY, 1);
        pk.v[0].r = pk.v[1].r = pk.v[2].r = pk.v[3].r = obj->r;
        pk.v[0].g = pk.v[1].g = pk.v[2].g = pk.v[3].g = obj->g;
        pk.v[0].b = pk.v[1].b = pk.v[2].b = pk.v[3].b = obj->b;
        pk.v[0].q = pk.v[1].q = pk.v[2].q = pk.v[3].q = 1.0f;
        d = frame - obj->start;
        a = obj->fade * 16;
        if (d < obj->fade) {
            a = d * 16;
        }
        if (obj->end - frame < obj->fade * 2) {
            a = (obj->end - frame) * 8;
        }
        pk.v[0].a = pk.v[1].a = pk.v[2].a = pk.v[3].a = a;
        tex.tex = obj->tex;
        dotr_mesh_blend(&pk, dotr_b_blend(&tex));
        dotr_b_mesh_feedback(&pk, obj->x, obj->y, (unsigned)obj->level);
    }
    return 1;
}

/* shape b758:01E04D00 (b758), 1129 insns, 1 copy: the b758 scene manager, written from the asm in b040:01E06E20's -O4
   form: code >= 0 clears the scene, takes both units and four joints; else counts the frame, tracks joint 1 and a
   point 1.2x past it toward joint 2; 100 eight magic circles, 160 the big flare, four balls and the emitter, 360
   spins the balls, 392 the fade, 396/397 move the balls, a second flare and the blur quad, 500 ends; while on, gusts
   burst from the point (random rotation), a ray and the balls follow it; two gust streams from joints 3 and 2; steps
   every effect; returns 6 on frames 400..420, 1/2 on frames 390/421 */

typedef struct {
    f32 x, y, z;
} Vec3f_b758_01E04D00;

typedef struct {
    s32 v[17];
} Tbl_b758_01E04D00;

typedef struct {
    s32 a;
    s32 dir;
    u8 pad8[0xC];
} Cam_b758_01E04D00;

typedef struct {
    u8 pad0[4];
    u8 on;
    u8 b5;
    u8 b6;
    u8 pad7[0xD];
    f32 f14;
    f32 f18;
    f32 f1C;
    Vec4f pos;
    f32 f30;
    f32 f34;
    u8 pad38[0x18];
    f32 f50;
    u8 pad54[0xC];
} Emit_b758_01E04D00;

typedef struct {
    u8 pad0[4];
    u8 on;
    u8 pad5[3];
} Fade_b758_01E04D00;

typedef struct {
    u8 life;
    u8 pad01;
    u8 total;
    u8 pad03;
    u8 flags;
    u8 on;
    u8 m;
    u8 pad07;
    u8 segments;
    u8 index;
    u8 texkind;
    u8 texpage;
    u8 texmode;
    u8 pad0D[3];
    s8 *table;
    f32 size;
    f32 radius;
    f32 width;
    u8 b0, g0, r0, a0;
    u8 b1, g1, r1, a1;
    Vec4f pos;
    Vec4f vel;
    s32 rot[4];
    s32 spin[4];
} Ray_b758_01E04D00;

typedef struct {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 on;
    u8 m;
    u8 segs;
    u8 b, g, r;
    u8 padB;
    u8 ib, ig, ir;
    u8 alpha;
    f32 radius;
    f32 grow;
    f32 width;
    Vec4f pos;
    Vec4f vel;
    f32 ox, oy, oz, ow;
} Flear_b758_01E04D00;

typedef struct {
    u8 pad[0x50];
} Beam_b758_01E04D00;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 pad5[3];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 c[4];
    f32 f10;
    f32 f14;
    f32 f18;
    f32 f1C;
    f32 x;
    f32 y;
    f32 z;
    f32 f2C;
    f32 f30;
    f32 f34;
    f32 f38;
    f32 f3C;
    f32 f40;
} Gus_b758_01E04D00;

typedef struct {
    u8 pad[0x5C];
} Ring_b758_01E04D00;

typedef struct {
    u8 life;
    u8 pad1[3];
    u8 b4;
    u8 b5;
    u8 pad6[2];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    f32 size;
    f32 grow;
    u8 c[4];
    u8 pad18[4];
    f32 f1C;
    u8 pad20[0x18];
    Vec3f_b758_01E04D00 pos;
} Mgc_b758_01E04D00;

typedef struct {
    u8 life;
    u8 pad1[6];
    u8 b7;
    u8 b8;
    u8 b9;
    u8 bA;
    u8 padB;
    f32 f0C;
    f32 f10;
    f32 f14;
    f32 f18;
    u8 c[4];
    Vec4f pos;
    s32 ang;
    u8 pad34[0x14];
    s32 spin;
    u8 pad4C[4];
} Lbb_b758_01E04D00;

typedef struct {
    u16 start;
    u16 end;
    u8 pad4;
    u8 b5;
    u8 b6;
    u8 pad7;
    f32 size;
    s32 x[4];
    s32 y[4];
    u8 c[4];
} Quad_b758_01E04D00;

typedef struct {
    s32 v[4];
} Rot_b758_01E04D00;

typedef struct {
    f32 m[4][4];
} Mtx_b758_01E04D00;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m0;
    s32 m1;
    s32 m2;
    s32 m3;
    u8 pad1C[0x10];
    Cam_b758_01E04D00 cam;
    Emit_b758_01E04D00 emit;
    s16 wv[2];
    Fade_b758_01E04D00 fade;
    Ray_b758_01E04D00 ray[0x3C];
    Flear_b758_01E04D00 flear[0x10];
    Flear_b758_01E04D00 big;
    Beam_b758_01E04D00 beam[8];
    Gus_b758_01E04D00 gus[0xC8];
    Ring_b758_01E04D00 ring[8];
    Mgc_b758_01E04D00 mgc[8];
    Lbb_b758_01E04D00 lbb[4];
    Quad_b758_01E04D00 quad;
    Vec4f base;
    Vec4f mid;
    Vec4f pos;
    s32 on;
    s8 tbl[0x100];
    u8 pad5D5C[4];
} Scene_b758_01E04D00;

static s32 func_01E04D00_b758(Scene_b758_01E04D00 *g, s32 code) {
    extern u8 *func_00207500(void);
    extern void * func_00198948(void *dst, s32 c, u32 n);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F6160(s32 id, void *out);
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_001F5560(s32, s32, s32);
    extern void func_00102330(s8 *out, s32 count);
    extern s32 func_001F5F90(s32, void *);
    extern s32 func_001F5620(s32, s32, void *);

    extern s32 func_00101C30(void *, s32, s32);
    extern s32 func_0019A5C8(void);

    extern void func_0020C940(void *, void *, void *, void *);
    extern void func_0020CDD0(void *, void *, void *);
    extern Tbl_b758_01E04D00 D_01E05F60_b758;


    s32 a;
    Vec4f v;
    Vec4f w[2];
    Tbl_b758_01E04D00 tbl;
    f32 s;
    s32 i;
    s32 k;
    s32 ot;

    ot = 0;
    tbl = D_01E05F60_b758;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x5D60);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, &g->cam);
        for (i = 0; i < 4; i++) {
        }
        g->m0 = func_001F5560(g->unitA, 1, 1);
        g->m1 = func_001F5560(g->unitA, 0x35, 0);
        g->m2 = func_001F5560(g->unitA, 0x3E, 0);
        g->m3 = func_001F5560(g->unitA, 0x55, 0);
        g->wv[0] = 2;
        g->wv[1] = 0x1EE;
        g->on = 0;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    func_001F5620(g->unitA, g->m1, &g->base);
    func_001F5620(g->unitA, g->m2, &w[0]);
    g->mid.x = g->base.x + 1.2f * (w[0].x - g->base.x);
    g->mid.y = g->base.y + 1.2f * (w[0].y - g->base.y);
    g->mid.z = g->base.z + 1.2f * (w[0].z - g->base.z);
    switch (g->t) {
    case 0x64:
        g->pos = g->mid;
        for (i = 0; i < 8; i++) {
            func_00101AD0(&g->mgc[i], 0xFF, (u8)i, 0xFF);
            g->mgc[i].b5 = 0;
            g->mgc[i].b4 = 0;
            g->mgc[i].b8 = 3;
            g->mgc[i].b9 = 5;
            g->mgc[i].bB = 2;
            g->mgc[i].bA = 0;
            g->mgc[i].size = 1.0f + 0.2f * i;
            g->mgc[i].grow = 1.8f;
            g->mgc[i].c[0] = 0x80;
            g->mgc[i].c[1] = 0x80;
            g->mgc[i].c[2] = 0x80;
            g->mgc[i].c[3] = 0x10;
            g->mgc[i].f1C = 0.0f;
            g->mgc[i].pos.x = g->base.x;
            g->mgc[i].pos.y = g->base.y;
            g->mgc[i].pos.z = g->base.z;
        }
        break;
    case 0xA0:
        g->on = 1;
        func_00101AD0(&g->big, 0xFF, 0, 0xFF);
        g->big.flags = 0x83;
        g->big.ir = g->big.ig = g->big.ib = g->big.alpha = 0xC0;
        g->big.r = 0x60;
        g->big.g = 0x60;
        g->big.b = 0;
        g->big.segs = 9;
        g->big.radius = 400.0f;
        g->big.grow = 0.0f;
        g->big.ox = g->big.oy = g->big.oz = 0.0f;
        g->big.on = 0;
        for (i = 0; i < 4; i++) {
            func_00101AD0(&g->lbb[i], 0xFF, (u8)(i + 8), 0xFF);
            g->lbb[i].bA = 1;
            g->lbb[i].b7 = 9;
            g->lbb[i].b8 = 2;
            g->lbb[i].b9 = 2;
            g->lbb[i].f0C = 5.0f;
            g->lbb[i].f10 = 0.01f;
            g->lbb[i].f14 = 0.0f;
            g->lbb[i].f18 = 0.0f;
            g->lbb[i].c[0] = 0x80;
            g->lbb[i].c[1] = 0x80;
            g->lbb[i].c[2] = 0x80;
            g->lbb[i].c[3] = 0;
        }
        func_00101AD0(&g->emit, 0xDE, 0, 0xFF);
        g->emit.b5 = 1;
        g->emit.b6 = g->m3;
        g->emit.on = 4;
        g->emit.f14 = 1.8f;
        g->emit.f18 = 1.2f;
        g->emit.f1C = 1.0f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 40.0f;
        g->emit.f50 = 6.0f;
        break;
    case 0x168:
        for (i = 0; i < 4; i++) {
            if (g->cam.dir == 0x8000) {
                g->lbb[i].spin = 0x600;
            } else {
                g->lbb[i].spin = -0x600;
            }
        }
        break;
    case 0x188:
        func_00101AD0(&g->fade, 0x10, 0, 0xFF);
        g->fade.on = 1;
        break;
    case 0x18C:
        g->pos = v;
        for (i = 0; i < 4; i++) {
            g->lbb[i].f14 = 40.0f;
            g->lbb[i].c[3] = 0x30;
        }
        if (g->cam.dir == 0x8000) {
            g->pos.z -= 40.0f;
        } else {
            g->pos.z += 40.0f;
        }
        break;
    case 0x18D:
        g->on = 0;
        func_00101AD0(&g->big, 0x10, 0, 0xFF);
        g->big.flags = 0x81;
        g->big.ir = g->big.ig = g->big.ib = g->big.alpha = 0xC0;
        g->big.r = 0x60;
        g->big.g = 0x60;
        g->big.b = 0;
        g->big.segs = 9;
        g->big.radius = 900.0f;
        g->big.grow = 0.0f;
        g->big.ox = g->big.oy = g->big.oz = 0.0f;
        g->big.on = 0;
        g->big.pos = v;
        g->quad.start = g->t;
        g->quad.end = 0x1B8;
        g->quad.b5 = 7;
        g->quad.b6 = 2;
        g->quad.size = 0.0f;
        g->quad.x[0] = g->quad.x[2] = -8;
        g->quad.x[1] = g->quad.x[3] = 8;
        g->quad.y[0] = g->quad.y[1] = -8;
        g->quad.y[2] = g->quad.y[3] = 8;
        g->quad.c[0] = g->quad.c[1] = g->quad.c[2] = 0x80;
        break;
    case 0x1F4:
        return 8;
    }
    if (g->t >= 0x6D && g->t < 0x75) {
        g->mgc[g->t - 0x6D].b4 = 4;
    }
    if (g->t >= 0x75 && g->t < 0x81) {
        for (i = 0; i < 8; i++) {
            g->mgc[i].c[3] += 3;
        }
    }
    if (g->lbb[0].life != 0 && g->t < 0x18C) {
        for (i = 0; i < 4; i++) {
            g->lbb[i].c[3] = tbl.v[(g->t - 0xAA) & 0xF] * 2 + 0x10;
        }
    }
    if (g->on != 0) {
        for (i = 0; i < 8; i++) {
            k = func_00101C30(g->gus, 0x44, 0xC8);
            if (k >= 0) {
                Mtx_b758_01E04D00 m;
                Vec4f in;
                Rot_b758_01E04D00 r;

                s = 12.0f + (f32)((func_0019A5C8() >> 4) % 3 * 200 - 300) / 100.0f;
                func_00101AD0(&g->gus[k], (u8)(s32)s, 0, 0xFF);
                g->gus[k].b4 = 0;
                g->gus[k].b8 = 0;
                g->gus[k].bB = 2;
                g->gus[k].b9 = (func_0019A5C8() >> 4) + 2 & 3;
                g->gus[k].bA = 0;
                g->gus[k].c[2] = g->gus[k].c[1] = g->gus[k].c[0] = g->gus[k].c[3] = 0x80;
                g->gus[k].f10 = 20.0f;
                g->gus[k].f14 = 0.0f;
                g->gus[k].f18 = g->gus[k].f1C = 0.0f;
                r.v[0] = func_0019A5C8() >> 4 & 0xFFFF;
                r.v[1] = func_0019A5C8() >> 4 & 0xFFFF;
                r.v[2] = func_0019A5C8() >> 4 & 0xFFFF;
                func_0020C940(&m, NULL, &r, NULL);
                in.z = 0.0f;
                in.x = 0.0f;
                in.y = 8.0f + (f32)((func_0019A5C8() >> 4) % 7 * 200 - 700) / 100.0f;
                func_0020CDD0(&w[1], &m, &in);
                g->gus[k].x = g->pos.x + w[1].x;
                g->gus[k].y = g->pos.y + w[1].y;
                g->gus[k].z = g->pos.z + w[1].z;
                g->gus[k].f2C = -(w[1].x / s);
                g->gus[k].f30 = -(w[1].y / s);
                g->gus[k].f34 = -(w[1].z / s);
                g->gus[k].f38 = g->gus[k].f3C = g->gus[k].f40 = 0.0f;
            }
        }
        k = func_00101C30(g->ray, 0x68, 0x3C);
        if (k >= 0) {
            func_00101AD0(&g->ray[k], 0xC, 0, 0xFF);
            g->ray[k].flags = 5;
            g->ray[k].size = 2.5f;
            g->ray[k].width = 20.0f;
            g->ray[k].segments = 8;
            g->ray[k].on = 0;
            g->ray[k].pos = g->pos;
            g->ray[k].texkind = 0;
            g->ray[k].texpage = 2;
            g->ray[k].texmode = 3;
            g->ray[k].index = func_0019A5C8() >> 4;
            g->ray[k].table = g->tbl;
            g->ray[k].radius = 1.0f;
            g->ray[k].r0 = g->ray[k].g0 = g->ray[k].b0 = g->ray[k].r1 = g->ray[k].g1 = g->ray[k].b1 = 0x80;
            g->ray[k].a0 = 0;
            g->ray[k].a1 = 0x30;
            g->ray[k].spin[0] = func_0019A5C8() >> 4 & 0x7F;
            g->ray[k].spin[1] = func_0019A5C8() >> 4 & 0x7F;
            g->ray[k].spin[2] = func_0019A5C8() >> 4 & 0x7F;
        }
        g->big.pos = g->pos;
        for (i = 0; i < 4; i++) {
            if (g->lbb[i].f14 <= 10.0f) {
                g->lbb[i].f14 += 0.3f;
            }
            if (g->t >= 0x145) {
                if (g->cam.dir == 0x8000) {
                    if (g->lbb[i].ang < 0x4000) {
                        g->lbb[i].ang += 0x200;
                    }
                } else {
                    if (g->lbb[i].ang > -0x4000) {
                        g->lbb[i].ang -= 0x200;
                    }
                }
            }
            g->lbb[i].pos = g->pos;
        }
        if (g->t >= 0xC8 && g->pos.y < 70.0f) {
            g->pos.y += 0.3f;
        }
    }
    if (g->t >= 0x8C && g->t < 0x186) {
        for (i = 0; i < 8; i++) {
            k = func_00101C30(g->gus, 0x44, 0x96);
            if (k >= 0) {
                Mtx_b758_01E04D00 m;
                Vec4f in;
                Rot_b758_01E04D00 r;

                func_001F5620(g->unitA, g->m3, &w[0]);
                s = 12.0f + (f32)((func_0019A5C8() >> 4) % 2 * 200 - 200) / 100.0f;
                func_00101AD0(&g->gus[k], (u8)(s32)s, 0, 0xFF);
                g->gus[k].b4 = 0x41;
                g->gus[k].b8 = 0;
                g->gus[k].bB = 2;
                g->gus[k].b9 = (func_0019A5C8() >> 4) + 2 & 3;
                g->gus[k].bA = 0;
                g->gus[k].c[2] = g->gus[k].c[1] = g->gus[k].c[0] = g->gus[k].c[3] = 0x80;
                g->gus[k].f10 = 15.0f;
                g->gus[k].f14 = -0.5f;
                g->gus[k].f18 = g->gus[k].f1C = 0.0f;
                r.v[0] = func_0019A5C8() >> 4 & 0xFFFF;
                r.v[1] = func_0019A5C8() >> 4 & 0xFFFF;
                r.v[2] = func_0019A5C8() >> 4 & 0xFFFF;
                func_0020C940(&m, NULL, &r, NULL);
                in.z = 0.0f;
                in.x = 0.0f;
                a = func_0019A5C8() >> 4 & 0xFF;
                in.y = (f32)(a - (func_0019A5C8() >> 4 & 0xFF)) / 50.0f;
                func_0020CDD0(&w[1], &m, &in);
                g->gus[k].x = w[0].x + w[1].x;
                g->gus[k].y = w[0].y + w[1].y;
                g->gus[k].z = w[0].z + w[1].z;
                g->gus[k].f2C = -(w[1].x / s);
                g->gus[k].f30 = -(w[1].y / s);
                g->gus[k].f34 = -(w[1].z / s);
                g->gus[k].f38 = g->gus[k].f3C = g->gus[k].f40 = 0.0f;
            }
        }
    }
    if ((g->t >= 0x5A && g->t < 0x64) || (g->t >= 0x1B3 && g->t < 0x1E0)) {
        for (i = 0; i < 8; i++) {
            k = func_00101C30(g->gus, 0x44, 0x96);
            if (k >= 0) {
                Mtx_b758_01E04D00 m;
                Vec4f in;
                Rot_b758_01E04D00 r;
                s32 b;

                func_001F5620(g->unitA, g->m2, &w[0]);
                s = 14.0f + (f32)((func_0019A5C8() >> 4) % 2 * 200 - 200) / 100.0f;
                func_00101AD0(&g->gus[k], (u8)(s32)s, 0, 0xFF);
                g->gus[k].b4 = 0x41;
                g->gus[k].b8 = 0;
                g->gus[k].bB = 2;
                g->gus[k].b9 = (func_0019A5C8() >> 4) + 2 & 3;
                g->gus[k].bA = 0;
                g->gus[k].c[2] = g->gus[k].c[1] = g->gus[k].c[0] = g->gus[k].c[3] = 0x80;
                g->gus[k].f10 = 15.0f;
                g->gus[k].f14 = -0.5f;
                g->gus[k].f18 = g->gus[k].f1C = 0.0f;
                r.v[0] = func_0019A5C8() >> 4 & 0xFFFF;
                r.v[1] = func_0019A5C8() >> 4 & 0xFFFF;
                r.v[2] = func_0019A5C8() >> 4 & 0xFFFF;
                func_0020C940(&m, NULL, &r, NULL);
                in.z = 0.0f;
                in.x = 0.0f;
                b = func_0019A5C8() >> 4 & 0xFF;
                in.y = (f32)(b - (func_0019A5C8() >> 4 & 0xFF)) / 40.0f;
                func_0020CDD0(&w[1], &m, &in);
                g->gus[k].x = w[0].x;
                g->gus[k].y = w[0].y;
                g->gus[k].z = w[0].z;
                g->gus[k].f2C = w[1].x / s;
                g->gus[k].f30 = w[1].y / s;
                g->gus[k].f34 = w[1].z / s;
                g->gus[k].f38 = g->gus[k].f3C = g->gus[k].f40 = 0.0f;
            }
        }
    }
    B758_CALL_00080(&g->emit);
    dotr_blackout_frame16(g->wv, g->t);
    func_01E003A0_b758(&g->fade, ot);
    B758_CALL_00880(g->flear, ot, 0x10);
    B758_CALL_00880(&g->big, ot, 1);
    B758_CALL_012D0(g->ray, ot, 0x3C);
    B758_CALL_026B0(g->gus, ot, 0xC8);
    B758_CALL_01DB0(g->beam, ot, 8);
    B758_CALL_02FC0(g->ring, ot, 8);
    B758_CALL_03700(g->mgc, ot, 8);
    B758_CALL_03E40(g->lbb, ot, 4);
    B758_CALL_04880(&g->quad, ot, g->t);
    if (g->t >= 0x190 && g->t < 0x1A5) {
        return 6;
    }
    switch (g->t) {
    case 0x186:
        return 1;
    case 0x1A5:
        return 2;
    }
    return 0;
}
