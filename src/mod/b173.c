#include "common.h"
#include "dreamcast/c_mesh.h"

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */

/* shape b010:01E00080, 226 insns, 89 copies: move an emitter (pos += vel) and set its level from the blend mode */

typedef struct Obj_b010_01E00080 {
    u8 b0;
    u8 b1;
    u8 b2;
    u8 b3;
    u8 b4;
    u8 pad5[0xB];
    u8 f10[0x10];
    Vec4f pos;
    u8 pad30[8];
    f32 level;
    u8 pad3C[4];
    Vec4f vel;
    f32 base;
} Obj_b010_01E00080;

#pragma optimization_level 2

static void func_01E00080_b173(Obj_b010_01E00080 *o) {
    extern s32 func_00101AF0(void *timerIn);
    extern void func_00101BA0(void *, void *);
    extern void func_001F6C10(s32 value);
    u8 d;
    u8 e;
    u8 a;
    s32 on;
    u8 n;
    f32 k;
    u8 m;

    if (func_00101AF0(o) == 0) {
        return;
    }
    o->pos.x += o->vel.x;
    o->pos.y += o->vel.y;
    o->pos.z += o->vel.z;
    func_00101BA0(o, &o->pos);
    a = o->b0;
    m = o->b3;
    d = a & m;
    n = o->b2;
    e = n - a;
    if (m == 0xFF) {
        k = o->base / n;
    } else {
        k = o->base / (m + 1);
    }
    on = 1;
    switch (o->b4 & 0xF) {
    case 1:
        o->level = k * d;
        break;
    case 2:
        if (m == 0xFF) {
            if (e < n >> 1) {
                k = 2.0f * k;
                o->level = k * e;
            } else {
                k = 2.0f * k;
                o->level = k * a;
            }
        } else {
            if (d < m >> 1) {
                k = 2.0f * k;
                o->level = k * (m - d);
            } else {
                k = 2.0f * k;
                o->level = k * d;
            }
        }
        break;
    case 4:
        o->level = o->base;
        if (o->b0 & 1) {
            o->level *= 0.5f;
        }
        break;
    case 8:
        if (a & 1) {
            on = 0;
        }
    default:
        o->level = o->base;
        break;
    }
    if (on == 0 || o->b0 == 0) {
        func_001F6C10(0);
    } else {
        func_001F6C10((s32)(o->f10));
    }
}
#pragma optimization_level reset

/* shape b035:01E00410 (ShFx_Flear01), 736 insns, 89 copies (-O2,p): draws each emitter of a list as a glowing ring: a
   fan of segs*4 triangles from the centre colour out to the edge colour, and unless flag 1 a textured band along the
   edge (two quads per slice); the radius grows each frame */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b035_01E00410;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
} Hdr_b035_01E00410;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    Xyz_b035_01E00410 xyz;
} Vtx1_b035_01E00410;

typedef struct {
    Hdr_b035_01E00410 h;
    Vtx1_b035_01E00410 v[3];
    u8 tail[8];
} Pkt1_b035_01E00410;

typedef struct {
    u64 st;
    Xyz_b035_01E00410 xyz;
} Vtx2_b035_01E00410;

typedef struct {
    Hdr_b035_01E00410 h;
    u8 r, g, b, a;
    f32 q;
    Vtx2_b035_01E00410 v[4];
    u8 tail[0x20];
} Pkt2_b035_01E00410;

typedef struct {
    f32 x, y, z, w;
} V4_b035_01E00410;

typedef struct {
    s32 id;
    u8 kind;
    u8 pad05[3];
    s32 w[4];
} Tex_b035_01E00410;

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
    V4_b035_01E00410 pos;
    V4_b035_01E00410 vel;
    V4_b035_01E00410 org;
} Obj_b035_01E00410;

#pragma optimization_level 2

static s32 func_01E00410_b173(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E05E80_b173;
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
    Obj_b035_01E00410 *o; /* a copy of obj: needed for the match (register order) */
    s32 k;
    s32 h __attribute__((aligned(16))); /* aligned: its spill slot, needed for the match */
    f32 m0[16];
    f32 m1[16];
    V4_b035_01E00410 org;
    Tex_b035_01E00410 t;
    Xyz_b035_01E00410 scr;
    Pkt1_b035_01E00410 p1 __attribute__((aligned(8)));
    Pkt2_b035_01E00410 p2 __attribute__((aligned(8)));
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
    t = D_01E05E80_b173;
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

#pragma optimization_level reset

/* shape b532:01E00080 (ShFx_Ndl), 737 insns, 73 copies (-O2,p): a needle beam: per emitter a strip of quads from a
   point out along a table-driven path (or a circle of growing radius), each quad turned to face its direction; the
   source of shape b011:01E04380, built here at -O2 */

#define ABS_b532_01E00080(x) ((x) >= 0 ? (x) : -(x))

typedef struct {
    f32 x, y, z, w;
} Vec_b532_01E00080;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b532_01E00080;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b532_01E00080 p;
} Vtx_b532_01E00080;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b532_01E00080 v[4];
    u8 tail[0x20];
} Pkt_b532_01E00080;

typedef struct {
    s32 id;
    u8 kind;
    u8 page;
    u8 pad06[6];
    s32 u;
    u8 pad10[4];
    s32 v;
} Tex_b532_01E00080;

typedef struct {
    u8 step;
    u8 pad01;
    u8 total;
    u8 pad03;
    u8 flags;
    u8 pad05[3];
    u8 segments;
    u8 index;
    u8 texkind;
    u8 texpage;
    u8 texmode;
    u8 delay;
    u8 target;
    u8 pad0F;
    u8 *table;
    f32 size;
    f32 radius;
    f32 width;
    u8 b0, g0, r0, a0;
    u8 b1, g1, r1, a1;
    Vec_b532_01E00080 pos;
    Vec_b532_01E00080 vel;
    s32 rot[4];
    s32 spin[4];
} Ray_b532_01E00080;

extern Tex_b532_01E00080 D_01E05EA0_b173;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E00F90_b173(Ray_b532_01E00080 *obj, s32 target, s32 count) {
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_00101AF0(void *);
    extern void func_001020B0(void *, s32, u32);
    extern void func_00101BA0(void *, void *);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);

    extern void func_0020EB40(void *);

    extern void func_0020BC00(void *, void *);

    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern s32 func_00101600(void *);
    extern f32 func_001018E0(f32, f32);
    extern f32 func_001A6898(f32);
    extern f32 func_001A6A88(f32);
    extern void func_002075F0(void *, s32, s32);
    Ray_b532_01E00080 *o;
    s32 i;
    u8 idx;
    s32 j;
    s32 span;
    s32 texture;
    f32 w;
    f32 zd;
    f32 y;
    f32 angle;
    f32 x;
    f32 r;
    f32 z;
    f32 step;
    f32 m2[16];
    f32 m1[16];
    Xyz_b532_01E00080 xy[2];
    Vec_b532_01E00080 pt;
    Vec_b532_01E00080 d;
    Vec_b532_01E00080 tmp;
    Tex_b532_01E00080 tex0;
    Tex_b532_01E00080 tex;
    Pkt_b532_01E00080 pkt __attribute__((aligned(8)));
    f32 dep[2];

    o = obj;
    tex0 = D_01E05EA0_b173;
    for (i = 0; i < count; i++) {
        if (i != 0) {
            o++;
        }
        if (func_00101AF0(o) == 0) {
            continue;
        }
        if (o->flags & 4) {
            texture = dotr_b_sheet(5, o->texkind);
            tex.page = o->texpage;
            dotr_b_mesh_frame(&tex, o->texmode, 0);
        } else {
            texture = dotr_b_sheet(tex0.id, tex0.kind);
            tex = tex0;
        }
        if (!(o->flags & 2)) {
            tex.u -= 0x10;
            tex.v -= 0x10;
        }
        idx = o->index;
        step = 17.0f;
        angle = 0.0f;
        if (o->step < o->delay) {
            span = o->total - o->delay;
        } else {
            span = o->total - o->step;
        }
        o->pos.x += o->vel.x;
        o->pos.y += o->vel.y;
        o->pos.z += o->vel.z;
        o->rot[0] += o->spin[0];
        o->rot[1] += o->spin[1];
        o->rot[2] += o->spin[2];
        func_00101BA0(o, &o->pos);
        if (o->flags & 8) {
            func_001F5620(func_001F53A0(), o->target, &tmp);
            d.x = tmp.x - o->pos.x;
            d.y = tmp.y - o->pos.y;
            d.z = tmp.z - o->pos.z;
            func_00101940(&d, o->rot);
        }
        func_0020EB40(m1);
        func_0020C940(m2, 0, o->rot, &o->pos);
        func_0020BC00(m1, m2);
        dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
        pkt.v[0].r = pkt.v[1].r = o->r0;
        pkt.v[2].r = pkt.v[3].r = o->r1;
        pkt.v[0].g = pkt.v[1].g = o->g0;
        pkt.v[2].g = pkt.v[3].g = o->g1;
        pkt.v[0].b = pkt.v[1].b = o->b0;
        pkt.v[2].b = pkt.v[3].b = o->b1;
        pkt.v[0].q = pkt.v[1].q = pkt.v[2].q = pkt.v[3].q = 1.0f;
        if (o->step <= 7 && !(o->flags & 0x40)) {
            pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = (o->a0 >> 3) * o->step;
            pkt.v[3].a = (o->a1 >> 3) * o->step;
        } else {
            pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = o->a0;
            pkt.v[3].a = o->a1;
        }
        dotr_b_mesh_tile(&pkt, &tex, (unsigned)texture);
        pt.x = pt.y = pt.z = 0.0f;
        dotr_mesh_center_t edge[2];
        if (!dotr_b_mesh_center(&pt, m1, &edge[1])) continue;
        for (j = 0; j < o->segments; j++) {
            if (o->flags & 1) {
                x = o->size * (o->table[idx] - o->table[idx + 1]) / 255.0f;
                y = o->size * (o->table[idx + 2] - o->table[idx + 3]) / 255.0f;
                z = o->size * (o->table[idx + 4] - o->table[idx + 5]) / 255.0f;
                idx += 6;
            } else {
                angle += step;
                if (!(angle <= 360.0f)) {
                    angle -= 360.0f;
                }
                r = o->radius * o->table[idx] / 255.0f;
                idx++;
                x = r * func_001A6898(3.1415927f * angle / 180.0f);
                z = r * func_001A6A88(3.1415927f * angle / 180.0f);
                y = o->size / 2.0f;
                y += y * (o->table[idx] / 255.0f);
                idx++;
            }
            pt.x = x * span;
            pt.y = y * span;
            pt.z = z * span;
            if (!dotr_b_mesh_center(&pt, m1, &edge[0])) continue;
            w = func_001018E0(o->width, edge[0].w) * (1.0f / 16);
            dotr_b_mesh_ray(edge, w, o->flags, &pkt);
        }
    }
    return 1;
}
#pragma optimization_level reset

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */

/* shape b010:01E05740, 337 insns, 56 copies: full-screen fade quad (4 vertices); its alpha follows the emitter's counter */

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
} Hdr_b010_01E05740;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Vtx_b010_01E05740;

typedef struct {
    Hdr_b010_01E05740 h;
    Vtx_b010_01E05740 v[4];
    u8 tail[8];
} Pkt_b010_01E05740;

typedef struct {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
} Obj_b010_01E05740;

#pragma optimization_level 2

#define DOTR_LOCAL_FADE func_01E01B20_b173
#include "dreamcast/fade_337.inc"
#undef DOTR_LOCAL_FADE
#pragma optimization_level reset

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */
/* OVL_WARM: compile warm (its (u32) cast is jal fptoui, func_001A23B0) */

/* shape b173:01E02070, 569 insns, 7 copies: the -O2 twin of b051:01E00DF0 (squares inline, not hoisted): draws n shell emitters (0x54 bytes each, family of b059:01E00440 / b032:01E02820):
   a half circle of up to 2*9 segments of radius b, and two arched rows above it (heights sqrt(a^2 (1 - x^2/b^2)) and
   the same for the radius 80% of the way from b to a), optionally spun by e->ang; each segment is two untextured
   gouraud quads (outer arch to inner arch, then the base circle to the inner arch's lower edge). */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b173_01E02070;

typedef struct {
    u8 r, g, b, a;
    s32 pad4;
    Xyz_b173_01E02070 xyz;
} Vtx_b173_01E02070;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b173_01E02070 v[4];
    u8 tail[8];
} Pkt_b173_01E02070;

typedef struct {
    u8 b, g, r, a;
} Col_b173_01E02070;

typedef struct {
    u8 life;
    u8 pad1;
    u8 span;
    u8 pad3;
    u8 flags;
    u8 pad5[2];
    u8 seg;
    Col_b173_01E02070 c0;
    Col_b173_01E02070 c1;
    f32 r;
    f32 k;
    f32 dr;
    s32 ang;
    s32 dang;
    Vec4f pos;
    Vec4f vel;
    Vec4f rot;
} Emit_b173_01E02070;

#pragma optimization_level 2

static s32 func_01E02070_b173(void *arg0, s32 ot, s32 n) {
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_0020BC00(void *, void *);
    extern void func_00101BA0(void *, void *);
    extern void func_0020CDD0(void *, void *, void *);
    f32 mat2[16];
    f32 mat[16];
    f32 rmat[16];
    Vec4f pts[3][19];
    Vec4f tmp;
    s32 rv[4];
    f32 depth[4];
    Emit_b173_01E02070 *e;
    s32 i;
    s32 j;
    s32 nseg;
    f32 step;
    f32 sn;
    f32 cs;
    f32 x;
    f32 rm;
    f32 ra;
    f32 dep;
    f32 ang;
    f32 rb;
    Pkt_b173_01E02070 pkt __attribute__((aligned(8)));

    e = arg0;
    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        e->pos.x += e->vel.x;
        e->pos.y += e->vel.y;
        e->pos.z += e->vel.z;
        e->r += e->dr;
        e->ang += e->dang;
        if (e->seg > 9) {
            nseg = 9;
        } else {
            nseg = e->seg;
        }
        step = 90.0f / nseg;
        if (e->k < 1.0f) {
            ra = e->r;
            rb = ra * e->k;
        } else {
            rb = e->r;
            ra = rb * e->k;
        }
        rm = rb + 0.8f * (ra - rb);
        if (e->ang != 0) {
            rv[0] = rv[2] = 0;
            rv[1] = e->ang;
            func_0020C940(rmat, NULL, rv, NULL);
        }
        for (j = 0; j < nseg * 2 + 1; j++) {
            ang = 3.1415927f * (step * j) / 180.0f;
            sn = func_001A6A88(ang);
            cs = func_001A6898(ang);
            x = rb * cs;
            pts[0][j].x = x;
            pts[0][j].y = rb * sn;
            pts[0][j].z = 0.0f;
            pts[1][j].x = x;
            pts[1][j].y = func_001A6C60(ra * ra * (1.0f - x * x / (rb * rb)));
            pts[1][j].z = 0.0f;
            pts[2][j].x = x;
            pts[2][j].y = func_001A6C60(rm * rm * (1.0f - x * x / (rb * rb)));
            pts[2][j].z = 0.0f;
            if (e->ang != 0) {
                func_0020CDD0(&tmp, rmat, &pts[0][j]);
                pts[0][j] = tmp;
                func_0020CDD0(&tmp, rmat, &pts[1][j]);
                pts[1][j] = tmp;
                func_0020CDD0(&tmp, rmat, &pts[2][j]);
                pts[2][j] = tmp;
            }
        }
        dotr_mesh_begin(&pkt, DOTR_MESH_COLOR);
        dotr_mesh_blend(&pkt, DOTR_MESH_ADD);
        pkt.v[2].a = pkt.v[3].a = e->c1.a;
        pkt.v[0].a = pkt.v[1].a = e->c0.a;
        if (!(e->flags & 0x40) && e->life < 8) {
            pkt.v[2].a = pkt.v[3].a = (e->c1.a >> 3) * e->life;
            pkt.v[0].a = pkt.v[1].a = (e->c0.a >> 3) * e->life;
        }
        if ((e->flags & 1) && e->span - e->life < 8) {
            pkt.v[2].a = pkt.v[3].a = (e->c1.a >> 3) * (e->span - e->life + 1);
            pkt.v[0].a = pkt.v[1].a = (e->c0.a >> 3) * (e->span - e->life + 1);
        }
        pkt.v[0].r = pkt.v[1].r = e->c0.r;
        pkt.v[2].r = pkt.v[3].r = e->c1.r;
        pkt.v[0].g = pkt.v[1].g = e->c0.g;
        pkt.v[2].g = pkt.v[3].g = e->c1.g;
        pkt.v[0].b = pkt.v[1].b = e->c0.b;
        pkt.v[2].b = pkt.v[3].b = e->c1.b;
        func_00101BA0(e, &e->pos);
        func_0020EB40(mat);
        func_0020C940(mat2, NULL, &e->rot, &e->pos);
        func_0020BC00(mat, mat2);
        for (j = 0; j < nseg * 2; j++) {
            dotr_mesh_span_t strip;
            if (dotr_b_mesh_strip(&strip, &pts[1][j], &pts[1][j + 1], &pts[2][j], &pts[2][j + 1],
                mat, &pkt, depth)) {
                if (e->flags & 0x80) {
                    dotr_mesh_span_depth(&strip, 4, 0xFFFFFE);
                    dep = 0.0f;
                } else {
                    dep = (depth[0] + depth[1] + depth[2] + depth[3]) / 4.0f;
                }
                dotr_b_mesh_submit(&strip, &pkt, (u32)dep);
                if (dotr_b_mesh_strip(&strip, &pts[0][j], &pts[0][j + 1], NULL, NULL, mat, &pkt, depth)) {
                    if (e->flags & 0x80) {
                        dotr_mesh_span_depth(&strip, 4, 0xFFFFFE);
                        dep = 0.0f;
                    } else {
                        dep = (depth[0] + depth[1] + depth[2] + depth[3]) / 4.0f;
                    }
                    dotr_b_mesh_submit(&strip, &pkt, (u32)dep);
                }
            }
        }
    }
    return 1;
}
#pragma optimization_level reset

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */
/* OVL_WARM: compile warm (its (u32) cast is jal fptoui, func_001A23B0) */

/* shape b095:01E02120, 345 insns, 17 copies: draws n billboards (0x3C-byte emitters): a quad that shrinks with age
   and grows along y, turned by the emitter's rotation at its position, perspective STQ, texture frame from
   func_001020B0, blend from func_00101C80 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b095_01E02120;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    f32 s, t;
    Xyz_b095_01E02120 xyz;
} Vtx_b095_01E02120;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b095_01E02120 v[4];
    u8 tail[0x20];
} Pkt_b095_01E02120;

typedef struct {
    u8 pad0[5];
    u8 b5;
    u8 pad6[2];
    s32 u, w, v, h;
} Tex_b095_01E02120;

typedef struct {
    u8 life;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 pad5[3];
    u8 texid;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 b, g, r, a;
    f32 r0;
    f32 w0;
    f32 dw;
    Vec4f rot;
    Vec4f pos;
} Emit_b095_01E02120;

#pragma optimization_level 2

static s32 func_01E02960_b173(void *arg0, s32 ot, s32 n) {
    extern void func_001020B0(void *, s32, u32);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_0020BC00(void *, void *);
    extern void func_00101BA0(void *, void *);
    f32 mat[16];
    f32 mat2[16];
    Vec4f c[4];
    f32 depth[4];
    Tex_b095_01E02120 td;
    Pkt_b095_01E02120 pkt __attribute__((aligned(8)));
    u8 bl[4];
    Emit_b095_01E02120 *e;
    s32 i;
    void *tex;
    s32 d;
    f32 r0;
    f32 h;
    f32 w;
    s32 life;
    f32 q1;
    f32 q2;
    f32 q3;
    f32 z;

    e = arg0;
    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        tex = (void *)dotr_b_sheet(5, e->texid);
        d = e->max - e->life;
        r0 = e->r0;
        h = r0 - d * (r0 / e->max);
        w = e->w0 + e->dw * d;
        c[0].z = c[1].z = c[2].z = c[3].z = 0.0f;
        c[0].x = c[2].x = -h;
        c[1].x = c[3].x = h;
        c[0].y = c[1].y = -w;
        c[2].y = c[3].y = w;
        func_00101BA0(e, &e->pos);
        func_0020EB40(mat);
        func_0020C940(mat2, NULL, &e->rot, &e->pos);
        func_0020BC00(mat, mat2);
        dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
        pkt.v[0].r = pkt.v[1].r = pkt.v[2].r = pkt.v[3].r = e->r;
        pkt.v[0].g = pkt.v[1].g = pkt.v[2].g = pkt.v[3].g = e->g;
        pkt.v[0].b = pkt.v[1].b = pkt.v[2].b = pkt.v[3].b = e->b;
        life = e->life;
        if (!(e->flags & 0x40) && life < 8) {
            pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = (e->a >> 3) * life;
        } else {
            pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = e->a;
        }
        dotr_mesh_span_t strip;
        if (dotr_b_mesh_strip(&strip, &c[0], &c[1], &c[2], &c[3],
            mat, &pkt, depth)) {
            td.b5 = e->bB;
            dotr_b_mesh_frame(&td, e->bA, e->b9);
            pkt.v[0].s = 0.0f;
            pkt.v[0].t = 0.0f;
            pkt.v[1].s = 1.0f;
            pkt.v[1].t = 0.0f;
            pkt.v[2].s = 0.0f;
            pkt.v[2].t = 1.0f;
            pkt.v[3].s = 1.0f;
            pkt.v[3].t = 1.0f;
            dotr_b_bounds(&pkt, &td);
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
    return 1;
}
#pragma optimization_level reset

/* OVL_WARM */

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */

/* shape b010:01E04D20, 646 insns, 49 copies: update and draw a pool of particles (0x44 bytes each): move,
   floor bounce, colour and frame, project, then one textured sprite whose corners follow the flip bits */

typedef struct Part_b010_01E04D20 {
    u8 age;
    u8 b1;
    u8 life;
    u8 b3;
    u8 flags;
    u8 follow;
    u8 b6[2];
    u8 tex;
    u8 frame;
    u8 anim;
    u8 bB;
    u8 r, g, b, a;
    f32 size;
    f32 grow;
    f32 grav;
    f32 floor;
    f32 pos[3];
    f32 vel[3];
    f32 acc[3];
} Part_b010_01E04D20;

typedef struct Xyz_b010_01E04D20 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
    u64 reg;
} Xyz_b010_01E04D20;

typedef struct Pk_b010_01E04D20 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b010_01E04D20 v[4];
    u64 pad60[3];
} Pk_b010_01E04D20;

typedef struct Buf_b010_01E04D20 {
    u64 tag;
    Pk_b010_01E04D20 pk;
} Buf_b010_01E04D20;

typedef struct Uvs_b010_01E04D20 {
    u8 b0[5];
    u8 b5;
    u8 pad6[0x12];
} Uvs_b010_01E04D20;

typedef struct Scr_b010_01E04D20 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Scr_b010_01E04D20;


#pragma optimization_level 2

static s32 func_01E02ED0_b173(Part_b010_01E04D20 *arg0, s32 id, s32 n) {
    extern void func_001020B0(void *, s32, u32);

    extern s32 func_00205440(void *point, void *matrix, void *out, f32 *outW);
    extern void func_00101BA0(void *, void *);
    Part_b010_01E04D20 *p = arg0;
    s32 i;
    s32 tex;
    s32 life;
    s32 frame;
    f32 half;
    f32 zf;
    u16 c;

    f32 m[4][4];
    Vec4f pos;
    Vec4f tmp;
    Uvs_b010_01E04D20 uvs;
    Pk_b010_01E04D20 pk __attribute__((aligned(8)));
    Scr_b010_01E04D20 scr;
    f32 depth;

    for (i = 0; i < n; i++) {
        if (i != 0) {
            p++;
        }
        if (func_00101AF0(p) == 0) {
            continue;
        }
        tex = dotr_b_sheet(5, p->tex);
        p->vel[0] += p->acc[0];
        p->vel[1] += p->acc[1] + p->grav;
        p->vel[2] += p->acc[2];
        p->pos[0] += p->vel[0];
        p->pos[1] += p->vel[1];
        p->pos[2] += p->vel[2];
        p->size += p->grow;
        if (p->pos[1] < p->floor) {
            p->pos[1] = p->floor;
            if (p->flags & 2) {
                p->vel[1] = -(0.7f * p->vel[1]);
            }
        }
        if (p->follow != 0) {
            func_00101BA0(p, &tmp);
            p->pos[0] = tmp.x;
            p->pos[1] = tmp.y;
            p->pos[2] = tmp.z;
        }
        pos.x = p->pos[0];
        pos.y = p->pos[1];
        pos.z = p->pos[2];
        func_0020EB40(m);
        dotr_mesh_begin(&pk, DOTR_MESH_SHEET);
        pk.r = p->b;
        pk.g = p->g;
        pk.b = p->r;
        pk.q = 1.0f;
        life = p->life - p->age;
        frame = p->frame;
        if (p->flags & 1) {
            frame = (u8)func_001022D0(p->anim, life);
            if (p->flags & 4) {
                p->flags &= 0xCF;
                p->flags |= (u8)(((func_0019A5C8() >> 4) & 3) << 4);
            }
        }
        uvs.b5 = p->bB;
        dotr_b_mesh_frame(&uvs, frame, p->anim);
        dotr_b_mesh_tile(&pk, &uvs, (unsigned)tex);
        pk.a = p->a;
        if (!(p->flags & 0x40) && p->age < 0x10) {
            pk.a = (p->a >> 4) * p->age;
        }
        dotr_mesh_center_t center;
        if (!dotr_b_mesh_center(&pos, m, &center)) continue;
        half = func_001018E0(p->size, center.w) * (1.0f / 16);
        dotr_b_mesh_square(&center, half, p->flags, &pk);
    }
    return 1;
}
#pragma optimization_level reset

/* shape b010:01E02000 (ShFx_Afx04), 903 insns, 15 copies (-O2,p): the -O2 build of b172:01E012E0 (ShFx_Afx04): draws
   n flare entities with a fan of up to 8 triangles per ring */

#include "dreamcast/battle_flare.h"

typedef struct {
    f32 x, y, z;
} V3_b010_01E02000;

typedef struct {
    u8 life;
    u8 pad1;
    u8 span;
    u8 pad3;
    u8 flags;
    u8 pad5[3];
    u8 scale;
    u8 blend;
    u8 mask;
    u8 len;
    s32 obj;
    u8 b2, g2, r2, a2;
    u8 b, g, r, a;
    V3_b010_01E02000 pos;
    f32 pad24;
    V3_b010_01E02000 vel;
    f32 pad34;
} Afx_b010_01E02000;

#pragma optimization_level 2

/* ot aligned: its spill slot, needed for the match */
static s32 func_01E038F0_b173(Afx_b010_01E02000 *arg0, s32 ot, s32 n) {
    _Static_assert(sizeof(*arg0) == 0x38 && __builtin_offsetof(__typeof__(*arg0), pos) == 0x18,
                   "Afx04 work record");
    (void)ot;
    return dotr_battle_flare_draw(arg0, n);
}
#pragma optimization_level reset

/* shape b099:01E04C30 (ShFx_ReqBlur), 310 insns, 7 copies (-O2,p): ShFx_ReqBlur, -O2 build of b029:01E05AA0: a flat
   textured screen quad shown between frames start..end, fading in over the first fade frames and out over the last 2
   x fade; corners from the object (x16, offset to the screen centre) */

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
} Obj_b099_01E04C30;

typedef struct {
    s16 n;
    u16 nreg;
    s32 pad4;
    u64 regs;
} Hdr_b099_01E04C30;

typedef struct {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    u32 pad4;
} Uv_b099_01E04C30;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b099_01E04C30;

typedef struct {
    Hdr_b099_01E04C30 h;
    struct {
        u8 r, g, b, a;
        f32 q;
        Uv_b099_01E04C30 uv;
        Xyz_b099_01E04C30 xyz;
    } v[4];
    u8 tail[0x20];
} Pk_b099_01E04C30;

typedef struct {
    u8 pad0[5];
    u8 tex;
    u8 pad6[0x12];
} Tex_b099_01E04C30;

#pragma optimization_level 2

static s32 func_01E04710_b173(Obj_b099_01E04C30 *obj, s32 dst, u16 frame) {
    Tex_b099_01E04C30 tex;
    Pk_b099_01E04C30 pk __attribute__((aligned(8)));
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
#pragma optimization_level reset

/* shape b173:01E04BF0 (b173), 1158 insns, 1 copy (-O2,p): b173 scene manager (-O2), in b608:01E05920's form: code
   -3/-2 returns 8; code >= 0 clears the scene, takes both units, the camera and three joints; else counts the frame:
   2 the screen quad (2..250) and the afx (alpha from the 17-step table), 90 the light, 256 ends; every third frame
   70..200 a 20-point arc from joint 0 to the target becomes a flying shell; each live shell follows its arc and at
   its end bursts into three billboards, a flare, a needle and 25 puffs; returns 6 on 90..222, 1/2 on frames 80/87 */

typedef struct {
    s32 a;
    s32 dir;
    u8 pad8[0xC];
} Cam_b173_01E04BF0;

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
} Emit_b173_01E04BF0;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 pad5[3];
    u8 b8, b9, bA, bB;
    u8 c[4];
    f32 f10;
    f32 f14;
    f32 f18;
    f32 f1C;
    f32 x, y, z;
    f32 f2C;
    f32 f30;
    f32 f34;
    u8 pad38[0xC];
} Gus_b173_01E04BF0;

typedef struct {
    u8 pad0[4];
    u8 on;
    u8 pad5[3];
} Fade_b173_01E04BF0;

typedef struct {
    u8 life;
    u8 pad1[3];
    u8 flags;
    u8 b5;
    u8 pad6;
    u8 segs;
    u8 b, g, r;
    u8 padB;
    u8 ib, ig, ir;
    u8 alpha;
    f32 radius;
    f32 grow;
    f32 width;
    Vec4f pos;
    u8 pad2C[0x10];
    f32 ox, oy, oz;
    u8 pad48[4];
} Orb_b173_01E04BF0;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 b5;
    u8 pad6[2];
    u8 b8, b9, bA, bB;
    u8 c[4];
    f32 f10;
    f32 f14;
    f32 f18;
    u8 pad1C[8];
    s32 rot;
    u8 pad28[4];
    Vec4f pos;
} Ring_b173_01E04BF0;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 b5;
    u8 pad6[2];
    u8 segments;
    u8 index;
    u8 texkind;
    u8 texpage;
    u8 texmode;
    u8 padD[3];
    s8 *table;
    f32 size;
    f32 radius;
    f32 width;
    u8 b0, g0, r0, a0;
    u8 b1, g1, r1, a1;
    Vec4f pos;
    u8 pad38[0x20];
    s32 s58;
    s32 s5C;
    s32 s60;
    u8 pad64[4];
} Ray_b173_01E04BF0;

typedef struct {
    u8 b, g, r, a;
} Col_b173_01E04BF0;

typedef struct {
    u8 life;
    u8 pad1;
    u8 total;
    u8 pad3;
    u8 flags;
    u8 b5;
    u8 pad6;
    u8 seg;
    Col_b173_01E04BF0 c0;
    Col_b173_01E04BF0 c1;
    f32 r;
    f32 k;
    f32 dr;
    s32 ang;
    s32 dang;
    Vec4f pos;
    f32 vx, vy, vz;
    u8 pad40[4];
    Vec4f rot;
} Snb_b173_01E04BF0;

typedef struct {
    f32 x, y, z;
} Vec3_b173_01E04BF0;

typedef struct {
    s32 n;
    f32 r;
    f32 ang;
    f32 fC;
    Vec3_b173_01E04BF0 a;
    Vec3_b173_01E04BF0 b;
    Vec3_b173_01E04BF0 *pts;
} Arc_b173_01E04BF0;

typedef struct {
    u8 state;
    u8 pad1[3];
    u8 b4;
    u8 b5;
    u8 b6;
    u8 pad7;
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    s32 unit;
    u8 c10[4];
    u8 c14[4];
    u8 pad18[0x20];
} Afx_b173_01E04BF0;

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
    u8 c[3];
    u8 pad2F;
} Quad_b173_01E04BF0;

typedef struct {
    s32 v[17];
} Tbl_b173_01E04BF0;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[3];
    u8 pad18[0x14];
    Cam_b173_01E04BF0 cam;
    Emit_b173_01E04BF0 emit;
    Gus_b173_01E04BF0 gus[0x190];
    Fade_b173_01E04BF0 fade;
    Orb_b173_01E04BF0 flear[0x1E];
    Ring_b173_01E04BF0 ring[0x3C];
    Ray_b173_01E04BF0 ray[0x1E];
    Snb_b173_01E04BF0 snb[0x1E];
    Vec3_b173_01E04BF0 pts[0x1E][20];
    Afx_b173_01E04BF0 afx;
    Quad_b173_01E04BF0 quad;
    s8 tbl[0x100];
} Scene_b173_01E04BF0;

#pragma optimization_level 2

static s32 func_01E04BF0_b173(Scene_b173_01E04BF0 *g, s32 code) {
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

    extern void func_00102F20(void *);

    extern Tbl_b173_01E04BF0 D_01E05EC0_b173;
    s32 ot = 0;
    Tbl_b173_01E04BF0 tbl = D_01E05EC0_b173;
    s32 i;
    s32 k;
    s32 j;
    s32 n;
    Vec4f v;
    Vec4f w[3]; /* only w[0] is used; the frame keeps all three slots */
    Arc_b173_01E04BF0 arc;
    f32 d[3];
    f32 e[3];

    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0xB570);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, &g->cam);
        for (i = 0; i < 4; i++) {
        }
        g->m[0] = func_001F5560(g->unitA, 0xC, 1);
        g->m[1] = func_001F5560(g->unitA, 0xA, 0);
        g->m[2] = func_001F5560(g->unitA, 0xB, 0);
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 2:
        g->quad.start = 2;
        g->quad.end = 0xFA;
        g->quad.b5 = 6;
        g->quad.b6 = 1;
        g->quad.size = 16.0f;
        g->quad.x[0] = g->quad.x[2] = -12;
        g->quad.x[1] = g->quad.x[3] = 12;
        g->quad.y[0] = g->quad.y[1] = -12;
        g->quad.y[2] = g->quad.y[3] = 12;
        g->quad.c[2] = 0x70;
        g->quad.c[1] = 0x70;
        g->quad.c[0] = 0x70;
        func_00101AD0(&g->afx, 0xE0, 0, 0xFF);
        g->afx.b4 = 0x80;
        g->afx.b9 = 1;
        g->afx.bA = 0xFF;
        g->afx.b8 = 0;
        g->afx.bB = 1;
        g->afx.unit = g->unitA;
        g->afx.c14[2] = 0x80;
        g->afx.c14[1] = 0x80;
        g->afx.c14[0] = 0x80;
        g->afx.c14[3] = 0x20;
        g->afx.c10[2] = 0x80;
        g->afx.c10[1] = 0x80;
        g->afx.c10[0] = 0x80;
        g->afx.c10[3] = 0x20;
        g->afx.b5 = 1;
        g->afx.b6 = g->m[1];
        break;
    case 0x5A:
        func_00101AD0(&g->emit, 0x98, 0, 0xFF);
        g->emit.b5 = 0;
        g->emit.on = 4;
        g->emit.f14 = 1.8f;
        g->emit.f18 = 1.0f;
        g->emit.f1C = 1.3f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 80.0f;
        g->emit.f50 = 4.0f;
        g->emit.pos = v;
        break;
    case 0x100:
        return 8;
    }
    if (g->afx.state > 0) {
        g->afx.c10[3] = tbl.v[(g->t - 0x10) & 0xF] * 2;
    }
    if (g->t >= 0x46 && g->t < 0xC9 && g->t % 3 == 0) {
        k = func_00101C30(g->snb, 0x54, 0x1E);
        if (k >= 0) {
            func_001F5620(g->unitA, g->m[0], &w[0]);
            arc.n = 0x14;
            arc.r = 20.0f + (f32)((func_0019A5C8() >> 4) % 15 * 200 - 1500) / 100.0f;
            arc.ang = (f32)((func_0019A5C8() >> 4) % 180 * 200 - 18000) / 100.0f;
            arc.pts = g->pts[k];
            arc.a.x = w[0].x;
            arc.a.y = w[0].y;
            arc.a.z = w[0].z;
            arc.b.x = v.x + (f32)((func_0019A5C8() >> 4) % 15 * 200 - 1500) / 100.0f;
            arc.b.y = v.y + (f32)((func_0019A5C8() >> 4) % 15 * 200 - 1500) / 100.0f;
            arc.b.z = v.z + (f32)((func_0019A5C8() >> 4) % 10 * 200 - 1000) / 100.0f;
            func_00102F20(&arc);
            func_00101AD0(&g->snb[k], 0x14, 0, 0xFF);
            g->snb[k].flags = 0xC0;
            g->snb[k].b5 = 0;
            g->snb[k].seg = 6;
            g->snb[k].c1.r = 0x20;
            g->snb[k].c1.g = 0x80;
            g->snb[k].c1.b = 0xC0;
            g->snb[k].c1.a = 0x20;
            g->snb[k].c0.b = 0xF0;
            g->snb[k].c0.g = 0xF0;
            g->snb[k].c0.r = 0xF0;
            g->snb[k].c0.a = 0x60;
            g->snb[k].r = 8.0f;
            g->snb[k].k = 1.8f;
            g->snb[k].dr = 0.0f;
            g->snb[k].ang = 0;
            g->snb[k].dang = func_0019A5C8() >> 4 & 0x3FF;
            g->snb[k].pos.x = g->pts[k][0].x;
            g->snb[k].pos.y = g->pts[k][0].y;
            g->snb[k].pos.z = g->pts[k][0].z;
            g->snb[k].vx = 0.0f;
            g->snb[k].vy = 0.0f;
            g->snb[k].vz = 0.0f;
            d[0] = g->pts[k][1].x - g->snb[k].pos.x;
            d[1] = g->pts[k][1].y - g->snb[k].pos.y;
            d[2] = g->pts[k][1].z - g->snb[k].pos.z;
            func_00101940(d, &g->snb[k].rot);
        }
    }
    for (i = 0; i < 0x1E; i++) {
        if (g->snb[i].life > 0) {
            n = g->snb[i].total - g->snb[i].life;
            g->snb[i].pos.x = g->pts[i][n].x;
            g->snb[i].pos.y = g->pts[i][n].y;
            g->snb[i].pos.z = g->pts[i][n].z;
            if (n != 0x13) {
                e[0] = g->pts[i][n + 1].x - g->snb[i].pos.x;
                e[1] = g->pts[i][n + 1].y - g->snb[i].pos.y;
                e[2] = g->pts[i][n + 1].z - g->snb[i].pos.z;
                func_00101940(e, &g->snb[i].rot);
            } else {
                g->snb[i].life = 0;
                w[0].x = g->pts[i][19].x;
                w[0].y = g->pts[i][19].y;
                w[0].z = g->pts[i][19].z;
                for (j = 0; j < 3; j++) {
                    k = func_00101C30(g->ring, 0x3C, 0x3C);
                    if (k >= 0) {
                        func_00101AD0(&g->ring[k], 0xE, 0, 0xFF);
                        g->ring[k].b5 = 0;
                        g->ring[k].flags = 0x80;
                        g->ring[k].b8 = 2;
                        g->ring[k].bA = 0;
                        g->ring[k].b9 = 6;
                        g->ring[k].bB = 2;
                        g->ring[k].c[3] = 0x80;
                        g->ring[k].c[0] = 0x80;
                        g->ring[k].c[1] = 0x80;
                        g->ring[k].c[2] = 0x80;
                        g->ring[k].pos = w[0];
                        g->ring[k].pos.y += -1.5f + 1.5f * j;
                        g->ring[k].f10 = 1.5f;
                        g->ring[k].f14 = 1.0f;
                        if (j == 1) {
                            g->ring[k].f18 = 5.0f;
                        } else {
                            g->ring[k].f18 = 4.0f;
                        }
                        g->ring[k].rot = g->snb[i].ang;
                        if (g->cam.dir != 0x8000) {
                            g->ring[k].rot *= -1.0f;
                        }
                    }
                }
                k = func_00101C30(g->flear, 0x4C, 0x1E);
                if (k >= 0) {
                    func_00101AD0(&g->flear[k], 0x12, 0, 0xFF);
                    g->flear[k].b5 = 0;
                    g->flear[k].flags = 0x80;
                    g->flear[k].segs = 9;
                    g->flear[k].radius = 200.0f;
                    g->flear[k].grow = 25.0f;
                    g->flear[k].ib = 0x80;
                    g->flear[k].ig = 0x80;
                    g->flear[k].ir = 0x80;
                    g->flear[k].r = 0x80;
                    g->flear[k].g = 0x20;
                    g->flear[k].b = 0x60;
                    g->flear[k].alpha = 0xC0;
                    g->flear[k].ox = g->flear[k].oy = g->flear[k].oz = 0.0f;
                    g->flear[k].pos = w[0];
                    g->flear[k].width = 15.0f;
                }
                k = func_00101C30(g->ray, 0x68, 0x1E);
                if (k >= 0) {
                    func_00101AD0(&g->ray[k], 0x10, 0, 0xFF);
                    g->ray[k].flags = 5;
                    g->ray[k].size = 5.0f;
                    g->ray[k].width = 40.0f;
                    g->ray[k].b5 = 0;
                    g->ray[k].texkind = 0;
                    g->ray[k].texpage = 2;
                    g->ray[k].texmode = 3;
                    g->ray[k].segments = 0x28;
                    g->ray[k].index = func_0019A5C8() >> 4;
                    g->ray[k].table = g->tbl;
                    g->ray[k].radius = 1.0f;
                    g->ray[k].b1 = 0x80;
                    g->ray[k].g1 = 0x80;
                    g->ray[k].r1 = 0x80;
                    g->ray[k].b0 = 0x80;
                    g->ray[k].g0 = 0x80;
                    g->ray[k].r0 = 0x80;
                    g->ray[k].a0 = 0;
                    g->ray[k].a1 = 0x80;
                    g->ray[k].pos = w[0];
                    g->ray[k].s58 = 0x40;
                    g->ray[k].s5C = 0x80;
                    g->ray[k].s60 = 0x100;
                }
                for (j = 0; j < 25; j++) {
                    k = func_00101C30(g->gus, 0x44, 0x190);
                    if (k >= 0) {
                        func_00101AD0(&g->gus[k], 0x20, func_0019A5C8() >> 4 & 7, 0xFF);
                        g->gus[k].b4 = 0;
                        g->gus[k].b8 = 0;
                        g->gus[k].bB = 2;
                        g->gus[k].bA = 0;
                        g->gus[k].b9 = 3;
                        g->gus[k].c[3] = 0x80;
                        g->gus[k].c[0] = 0x80;
                        g->gus[k].c[1] = 0x80;
                        g->gus[k].c[2] = 0x80;
                        g->gus[k].f10 = 90.0f + (f32)((func_0019A5C8() >> 4) % 30 * 200 - 3000) / 100.0f;
                        g->gus[k].f14 = -0.4f;
                        g->gus[k].f18 = -0.06f;
                        g->gus[k].f1C = 0.0f;
                        g->gus[k].x = w[0].x;
                        g->gus[k].y = w[0].y;
                        g->gus[k].z = w[0].z;
                        g->gus[k].f2C = (f32)((func_0019A5C8() >> 4) % 210 - 105) / 100.0f;
                        g->gus[k].f30 = 0.8f + (f32)((func_0019A5C8() >> 4) % 210 - 105) / 100.0f;
                        g->gus[k].f34 = (f32)((func_0019A5C8() >> 4) % 210 - 105) / 100.0f;
                    }
                }
            }
        }
    }
    func_01E00080_b173((Obj_b010_01E00080 *)&g->emit);
    func_01E01B20_b173(&g->fade, ot);
    func_01E00F90_b173((Ray_b532_01E00080 *)g->ray, ot, 1);
    func_01E00410_b173((Obj_b035_01E00410 *)g->flear, ot, 0x1E);
    func_01E02070_b173(g->snb, ot, 0x1E);
    func_01E02960_b173(g->ring, ot, 0x3C);
    func_01E02ED0_b173((Part_b010_01E04D20 *)g->gus, ot, 0x190);
    func_01E038F0_b173((Afx_b010_01E02000 *)&g->afx, ot, 1);
    func_01E04710_b173((Obj_b099_01E04C30 *)&g->quad, ot, g->t);
    if (g->t >= 0x5A && g->t < 0xDF) {
        return 6;
    }
    switch (g->t) {
    case 0x50:
        return 1;
    case 0x57:
        return 2;
    }
    return 0;
}

#pragma optimization_level reset
