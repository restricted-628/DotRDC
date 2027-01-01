#include "common.h"
#include "dreamcast/c_mesh.h"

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

static void func_01E00080_b444(Fx_b005_01E00080 *o) {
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


static s32 func_01E003A0_b444(Rib_b029_01E02B80 *arg0, s32 id, s32 n) {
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
    extern Uvs_b029_01E02B80 D_01E05680_b444;
    Uvs_b029_01E02B80 tbl = D_01E05680_b444;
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

static s32 func_01E00E80_b444(Obj_b051_01E003A0 *obj, s32 tex, s32 n) {
    extern Tex_b051_01E003A0 D_01E056A0_b444;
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
    t = D_01E056A0_b444;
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

/* shape b172:01E012E0 (ShFx_Afx04), 897 insns, 20 copies: draws n flare entities (0x38 bytes each): moves
   each by its velocity, projects a point 5 units above it (towards the camera, flipped by flags & 1) for the depth
   and the entity itself for the centre; one packet set up on the first live entity; then for cnt rings (scale grows
   with the ring) a fan of up to 8 triangles (flag bits of mask) from the screen centre to the corners and edge
   midpoints, like ShFx_Afx01 */

#include "dreamcast/battle_flare.h"

typedef struct {
    f32 x, y, z;
} V3_b172_01E012E0;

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
    V3_b172_01E012E0 pos;
    f32 pad24;
    V3_b172_01E012E0 vel;
    f32 pad34;
} Afx_b172_01E012E0;

static s32 func_01E018D0_b444(Afx_b172_01E012E0 *arg0, s32 ot, s32 n) {
    _Static_assert(sizeof(*arg0) == 0x38 && __builtin_offsetof(__typeof__(*arg0), pos) == 0x18,
                   "Afx04 work record");
    (void)ot;
    return dotr_battle_flare_draw(arg0, n);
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

#define DOTR_LOCAL_FADE func_01E026E0_b444
#include "dreamcast/fade_310.inc"
#undef DOTR_LOCAL_FADE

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

static s32 func_01E02BC0_b444(void *arg0, s32 ot, s32 n) {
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
static s32 func_01E034D0_b444(void *arg0, s32 ot, s32 n) {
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

/* shape b444:01E03C10 (ShFx_Redeye2), 533 insns, 1 copy: red-eye streak: tracks the emitter's trail points in a pool,
   fits a spline and draws the strip */

typedef struct {
    f32 x, y, z;
} Vec3_b444_01E03C10;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b444_01E03C10;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b444_01E03C10 xyz;
} Vtx_b444_01E03C10;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b444_01E03C10 v[4];
    u8 tail[0x20];
} Pkt_b444_01E03C10;

typedef struct {
    s32 k0, k1;
    s32 u, w, v, h;
} Tex_b444_01E03C10;

typedef struct {
    Tex_b444_01E03C10 v[2];
} Tmpl_b444_01E03C10;

typedef struct {
    u8 life;
    u8 pad1[3];
    f32 x;
    f32 y;
    f32 z;
} Rec_b444_01E03C10;

typedef struct {
    s32 n;
    f32 x[8];
    f32 y[8];
    f32 z[8];
    Vec4f pts[28];
    u8 pad[0xC];
} Spl_b444_01E03C10;

typedef struct {
    u8 life;
    u8 pad1[4];
    u8 on;
    u8 sel;
    u8 pad7;
    Rec_b444_01E03C10 *pool;
    s16 ids[9];
    u8 kind;
    u8 n;
    u8 texid;
    u8 sel0;
    u8 sel1;
    u8 maxseg;
    u8 pad24[4];
    f32 th;
    f32 width;
    f32 depth;
    u8 b, g, r, a;
    Vec3_b444_01E03C10 off;
    u8 pad44[4];
} Emit_b444_01E03C10;

static s32 func_01E03C10_b444(void *arg0, s32 ot, s32 n) {
    dotr_mesh_span_t view_pkt;
    extern void func_00101BA0(void *, void *);
    extern s32 func_00205440(void *, void *, void *, f32 *);

    extern s32 func_00101C30(void *, s32, s32);

    Emit_b444_01E03C10 *e = arg0;
    Rec_b444_01E03C10 *pool = e->pool;
    f32 mat[16];
    Spl_b444_01E03C10 spl;
    Vec4f pos;
    extern Tmpl_b444_01E03C10 D_01E056C0_b444;
    Tmpl_b444_01E03C10 tmpl = D_01E056C0_b444;
    Vec4f pos2;
    Vec4f dir;
    Vec4f cam;
    Xyz_b444_01E03C10 scr;
    Pkt_b444_01E03C10 pkt __attribute__((aligned(8)));
    f32 depth;
    s32 i;
    s32 idx;
    s32 k;
    void *tex;
    s32 m;
    Rec_b444_01E03C10 *r;
    f32 a;
    f32 hw;
    f32 as;

    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        e->on = 1;
        e->sel = e->sel0;
        func_00101BA0(e, &pos);
        pos.x += e->off.x;
        pos.y += e->off.y;
        pos.z += e->off.z;
        cam = *(Vec4f *)func_001FAD10(0);
        e->sel = e->sel1;
        func_00101BA0(e, &pos2);
        dir.x = pos.x - pos2.x;
        dir.y = pos.y - pos2.y;
        dir.z = pos.z - pos2.z;
        func_0020D070(&dir.x);
        func_0020D070(&cam.x);
        if (func_0020D1A0(&dir.x, &cam.x) > e->th) {
            for (k = 0; k < e->n; k++) {
                if (e->ids[k] >= 0) {
                    (r = &pool[e->ids[k]])->life = 0;
                    e->ids[k] = -1;
                }
            }
            continue;
        }
        func_0020EB40(mat);
        for (k = e->n; k > 0; k--) {
            if (e->ids[k - 1] >= 0) {
                (r = &pool[e->ids[k - 1]])->life = e->life;
            }
            e->ids[k] = e->ids[k - 1];
        }
        if (e->ids[e->n] >= 0) {
            pool[e->ids[e->n]].life = 0;
            e->ids[e->n] = -1;
        }
        if (e->life == 0) {
            continue;
        }
        idx = func_00101C30(pool, 0x10, e->kind);
        if (idx >= 0) {
            e->ids[0] = idx;
            r = &pool[e->ids[0]];
            if (dotr_b_mesh_samples(&pos, mat, &scr, &depth, 1, 0)) {
                func_00101B40(r, e->life, 0);
                r->x = scr.x;
                r->y = scr.y;
                r->z = func_0017B340(scr.z);
                e->depth = depth;
            } else {
                e->ids[0] = -1;
            }
        } else {
            e->ids[0] = -1;
        }
        spl.n = 0;
        for (k = 0; k < e->n; k++) {
            if (e->ids[k] >= 0) {
                r = &pool[e->ids[k]];
                spl.x[spl.n] = r->x;
                spl.y[spl.n] = r->y;
                spl.z[spl.n] = 0.0f;
                if (spl.n != 0) {
                    if (func_001A6C60((spl.x[spl.n - 1] - r->x) * (spl.x[spl.n - 1] - r->x) +
                                      (spl.y[spl.n - 1] - r->y) * (spl.y[spl.n - 1] - r->y)) > 32.0f) {
                        spl.n++;
                    }
                } else {
                    spl.n++;
                }
            }
        }
        if (spl.n < 3) {
            m = 2;
            spl.pts[0].x = spl.x[0];
            spl.pts[0].y = spl.y[0];
            spl.pts[0].z = spl.z[0];
        } else {
            func_00102550(&spl);
            m = (spl.n - 1) * 4;
        }
        if (e->maxseg < m) {
            m = e->maxseg;
        }
        tex = (void *)dotr_b_sheet(5, e->texid);
        dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
        pkt.v[0].r = pkt.v[1].r = pkt.v[2].r = pkt.v[3].r = e->r;
        pkt.v[0].g = pkt.v[1].g = pkt.v[2].g = pkt.v[3].g = e->g;
        pkt.v[0].b = pkt.v[1].b = pkt.v[2].b = pkt.v[3].b = e->b;
        pkt.v[0].q = pkt.v[1].q = pkt.v[2].q = pkt.v[3].q = 1.0f;
        if (e->life < 8) {
            a = (f32)e->life * (f32)(u32)e->a / 8.0f;
        } else {
            a = (u32)e->a;
        }
        as = a / m;
        view_pkt.v[0][2] = view_pkt.v[2][2] = view_pkt.v[1][2] = view_pkt.v[3][2] = 0x1.fffffep-1f;
        hw = e->width / (e->depth / 256.0f);
        for (k = 0; k < m - 1; k++) {
            dotr_b_mesh_tile(&pkt, &tmpl, (unsigned)tex);
            view_pkt.v[0][0] = view_pkt.v[2][0] = (spl.pts[k].x - hw) * 0.0625f;
            view_pkt.v[1][0] = view_pkt.v[3][0] = (spl.pts[k].x + hw) * 0.0625f;
            view_pkt.v[0][1] = view_pkt.v[1][1] = (spl.pts[k].y - hw) * 0.0625f;
            view_pkt.v[2][1] = view_pkt.v[3][1] = (spl.pts[k].y + hw) * 0.0625f;
            pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = (u32)(as * (f32)(m - k));
            dotr_b_mesh_submit(&view_pkt, &pkt, 0);
            scr.x = (u32)spl.pts[k].x;
            scr.y = (u32)spl.pts[k].y;
        }
    }
    return 1;
}

/* shape b444:01E04470 (b444), 1152 insns, 1 copy: b444 scene manager, b229:01E03C10's form with a sixth joint and the
   red-eye emitter: code >= 0 clears the 0x8D10 scene, takes both units, the camera and six joints, sets the wave (2,
   0xBA) and the table; else counts the frame: 16 the red-eye trail (joints 5 and 4, 40 records), 19 the afx, 20 200
   gusts at joint 4 (68 and 128 add 120 rising ones first), 103 the fade, four rings, the needle, the flare and 120
   gusts, 192 ends; frames 21..68 ten gusts a frame at joint 4; afx alpha climbs by 2 to 0x80; 6 from 103 to 131, 1 at
   93, 2 at 100 */

typedef struct {
    u8 count;
    u8 pad1;
    u8 len;
    u8 mask;
    u8 mode;
    u8 b5;
    u8 pad6[0xE];
    f32 sx, sy, sz;
    Vec4f pos;
    f32 f70;
    f32 f74;
    u8 pad78[0x18];
    f32 f90;
    u8 pad94[0xC];
} Fx_b444_01E04470;

typedef struct {
    s16 a;
    s16 b;
} Wv_b444_01E04470;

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
} Afx_b444_01E04470;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 b5;
    u8 pad6;
    u8 segs;
    u8 b8;
    u8 b9;
    u8 bA;
    u8 padB;
    u8 c[4];
    f32 radius;
    f32 grow;
    u8 pad18[4];
    Vec4f pos;
    u8 pad2C[0x20];
} Flear_b444_01E04470;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 b5;
    u8 pad6[2];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 bC;
    u8 padD[3];
    s8 *tbl;
    f32 f14;
    f32 f18;
    f32 f1C;
    u8 c20[4];
    u8 c24[4];
    Vec4f pos;
    u8 pad38[0x20];
    s32 w58;
    s32 w5C;
    s32 w60;
    u8 pad64[4];
} Rib_b444_01E04470;

typedef struct {
    u8 pad0[4];
    u8 b4;
    u8 pad5[2];
    u8 b7;
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 bC;
    u8 padD[3];
    f32 f10;
    f32 f14;
    f32 f18;
    f32 f1C;
    f32 f20;
    u8 c24[4];
    u8 c28[4];
    Vec4f pos;
    s32 w3C;
    s32 w40;
    s32 w44;
    u8 pad48[0x14];
} Ring_b444_01E04470;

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
    u8 pad38[0xC];
} Gus_b444_01E04470;

typedef struct {
    u8 pad0[4];
    u8 flags;
    u8 pad5[3];
} Fade_b444_01E04470;

typedef struct {
    u8 life;
    u8 pad1[3];
    f32 x;
    f32 y;
    f32 z;
} Rec_b444_01E04470;

typedef struct {
    u8 life;
    u8 pad1[4];
    u8 on;
    u8 sel;
    u8 pad7;
    Rec_b444_01E04470 *pool;
    s16 ids[9];
    u8 kind;
    u8 n;
    u8 texid;
    u8 sel0;
    u8 sel1;
    u8 maxseg;
    u8 pad24[4];
    f32 th;
    f32 width;
    f32 depth;
    u8 c[4];
    u8 pad38[0x10];
} Red_b444_01E04470;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[6];
    u8 pad24[8];
    u8 cam[0x14];
    Fx_b444_01E04470 fx;
    Wv_b444_01E04470 wv;
    Rib_b444_01E04470 rib;
    Flear_b444_01E04470 flear;
    Afx_b444_01E04470 afx;
    Ring_b444_01E04470 ring[8];
    Gus_b444_01E04470 gus[0x1F4];
    Fade_b444_01E04470 fade;
    Red_b444_01E04470 red;
    Rec_b444_01E04470 pool[40];
    s8 tbl[0x100];
} Scene_b444_01E04470;

static s32 func_01E04470_b444(Scene_b444_01E04470 *g, s32 code) {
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


    s32 ot = 0;
    Vec4f v;
    Vec4f w;
    s32 i;
    s32 k;

    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x8D10);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, g->cam);
        for (i = 0; i < 5; i++) {
        }
        g->m[0] = func_001F5560(g->unitA, 0x14, 1);
        g->m[1] = func_001F5560(g->unitA, 0x12, 0);
        g->m[2] = func_001F5560(g->unitA, 0x2B, 0);
        g->m[3] = func_001F5560(g->unitA, 1, 0);
        g->m[4] = func_001F5560(g->unitA, 0x1B, 0);
        g->m[5] = func_001F5560(g->unitA, 0x1A, 0);
        g->wv.a = 2;
        g->wv.b = 0xBA;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    func_001F5620(g->unitA, g->m[4], &w);
    switch (g->t) {
    case 0x10:
        func_00101AD0(&g->red, 0xC8, 0, 0xFF);
        g->red.on = 1;
        g->red.sel0 = g->m[5];
        g->red.sel1 = g->m[4];
        g->red.pool = g->pool;
        g->red.kind = 0x28;
        g->red.n = 4;
        g->red.maxseg = 8;
        g->red.texid = 4;
        g->red.width = 50.0f;
        g->red.th = 0.57f;
        g->red.c[0] = 0x80;
        g->red.c[1] = 0x80;
        g->red.c[2] = 0x80;
        g->red.c[3] = 0x60;
        for (i = 0; i < g->red.n + 1; i++) {
            g->red.ids[i] = -1;
        }
        g->red.depth = -1.0f;
        break;
    case 0x44:
    case 0x80:
        for (i = 0; i < 0x78; i++) {
            k = func_00101C30(g->gus, 0x44, 0x1F4);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x24, func_0019A5C8() >> 4 & 7, 0xFF);
                g->gus[k].b4 = (func_0019A5C8() >> 4 & 3) << 4;
                g->gus[k].b8 = 2;
                g->gus[k].bB = 2;
                g->gus[k].bA = 0;
                g->gus[k].b9 = (func_0019A5C8() >> 4) + 4 & 7;
                g->gus[k].c[3] = 0x80;
                g->gus[k].c[0] = 0x80;
                g->gus[k].c[1] = 0x80;
                g->gus[k].c[2] = 0x80;
                g->gus[k].f10 = 150.0f + (f32)((func_0019A5C8() >> 4) % 30 * 200 - 3000) / 100.0f;
                g->gus[k].f14 = 5.0f;
                g->gus[k].f18 = -0.09f;
                g->gus[k].f1C = 0.0f;
                g->gus[k].x = w.x;
                g->gus[k].y = w.y;
                g->gus[k].z = w.z;
                g->gus[k].f2C = (f32)((func_0019A5C8() >> 4) % 150 - 75) / 100.0f;
                g->gus[k].f30 = 1.0f + (f32)((func_0019A5C8() >> 4) % 150 - 75) / 100.0f;
                g->gus[k].f34 = (f32)((func_0019A5C8() >> 4) % 150 - 75) / 100.0f;
            }
        }
    case 0x14:
        for (i = 0; i < 200; i++) {
            k = func_00101C30(g->gus, 0x44, 0x1F4);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x18, func_0019A5C8() >> 4 & 7, 0xFF);
                g->gus[k].b4 = (func_0019A5C8() >> 4 & 3) << 4;
                switch (i & 7) {
                case 0:
                case 1:
                    g->gus[k].b8 = 2;
                    g->gus[k].c[3] = 0x80;
                    g->gus[k].c[0] = 0x80;
                    g->gus[k].c[1] = 0x80;
                    g->gus[k].c[2] = 0x80;
                    g->gus[k].f10 = 180.0f + (f32)((func_0019A5C8() >> 4) % 40 * 200 - 4000) / 100.0f;
                    g->gus[k].f14 = 0.0f;
                    break;
                default:
                    g->gus[k].b8 = 1;
                    g->gus[k].c[2] = 0x80;
                    g->gus[k].c[1] = 0xA0;
                    g->gus[k].c[0] = 0xC0;
                    g->gus[k].c[3] = 0x40;
                    g->gus[k].f10 = 40.0f + (f32)((func_0019A5C8() >> 4) % 40 * 200 - 4000) / 100.0f;
                    g->gus[k].f14 = 3.0f + (f32)((func_0019A5C8() >> 4) % 2 * 200 - 200) / 100.0f;
                    break;
                }
                g->gus[k].bB = 2;
                g->gus[k].bA = 0;
                g->gus[k].b9 = func_0019A5C8() >> 4 & 7;
                g->gus[k].f18 = g->gus[k].f1C = 0.0f;
                g->gus[k].x = w.x + (f32)((func_0019A5C8() >> 4) % 3000 - 1500) / 100.0f;
                g->gus[k].y = w.y + (f32)((func_0019A5C8() >> 4) % 3000 - 1500) / 100.0f;
                g->gus[k].z = w.z;
                g->gus[k].f30 = 0.9f + (f32)((func_0019A5C8() >> 4) % 100 - 50) / 100.0f;
                g->gus[k].f2C = (f32)((func_0019A5C8() >> 4) % 60 - 30) / 100.0f;
            }
        }
        break;
    case 0x13:
        func_00101AD0(&g->afx, 0x39, 0, 0xFF);
        g->afx.b4 = 0x80;
        g->afx.b9 = 2;
        g->afx.bA = 0xFF;
        g->afx.b8 = 0x10;
        g->afx.bB = 8;
        g->afx.unit = g->unitA;
        g->afx.c14[2] = 0x20;
        g->afx.c14[1] = 0x20;
        g->afx.c14[0] = 0x80;
        g->afx.c14[3] = 0x10;
        g->afx.c10[2] = 0x40;
        g->afx.c10[1] = 0x40;
        g->afx.c10[0] = 0xF0;
        g->afx.c10[3] = 0;
        g->afx.b5 = 1;
        g->afx.b6 = g->m[3];
        break;
    case 0x67:
        func_00101AD0(&g->fade, 0xC, 0, 0xFF);
        g->fade.flags = 1;
        for (k = 0; k < 4; k++) {
            func_00101AD0(&g->ring[k], 0x20, (u8)(k * 2), 0xFF);
            g->ring[k].b4 = 0;
            g->ring[k].b7 = 0x24;
            g->ring[k].bC = 1;
            g->ring[k].b8 = 3;
            g->ring[k].b9 = 2;
            g->ring[k].bA = 6;
            g->ring[k].bB = 0;
            g->ring[k].f10 = 1.0f;
            g->ring[k].f14 = 0.0f;
            g->ring[k].f18 = 2.0f;
            g->ring[k].f1C = 1.0f;
            g->ring[k].f20 = 0.5f;
            g->ring[k].c28[0] = 0x80;
            g->ring[k].c28[1] = 0x80;
            g->ring[k].c28[2] = 0x80;
            g->ring[k].c24[0] = 0x80;
            g->ring[k].c24[1] = 0x80;
            g->ring[k].c24[2] = 0x80;
            g->ring[k].c24[3] = 0;
            g->ring[k].c28[3] = 0x40;
            g->ring[k].pos = v;
            g->ring[k].w3C = 0x4000;
        }
        func_00101AD0(&g->rib, 0x1C, 0, 0xFF);
        g->rib.flags = 5;
        g->rib.f14 = 2.0f;
        g->rib.f1C = 40.0f;
        g->rib.b5 = 0;
        g->rib.bA = 4;
        g->rib.bB = 2;
        g->rib.bC = 4;
        g->rib.b8 = 0x8C;
        g->rib.b9 = func_0019A5C8() >> 4;
        g->rib.tbl = g->tbl;
        g->rib.f18 = 1.0f;
        g->rib.c20[0] = 0x80;
        g->rib.c20[1] = 0x80;
        g->rib.c20[2] = 0x80;
        g->rib.c24[0] = 0x80;
        g->rib.c24[1] = 0x80;
        g->rib.c24[2] = 0x80;
        g->rib.c20[3] = 0x10;
        g->rib.c24[3] = 0x60;
        g->rib.pos = v;
        g->rib.w58 = 0x40;
        g->rib.w5C = 0x80;
        g->rib.w60 = 0x100;
        func_00101AD0(&g->flear, 0x20, 0, 0xFF);
        g->flear.b5 = 0;
        g->flear.flags = 0x81;
        g->flear.segs = 9;
        g->flear.c[3] = 0xC0;
        g->flear.c[0] = 0xC0;
        g->flear.c[1] = 0xC0;
        g->flear.c[2] = 0xC0;
        g->flear.bA = 0xC0;
        g->flear.b9 = 0x40;
        g->flear.b8 = 0;
        g->flear.grow = 0.0f;
        g->flear.radius = 800.0f;
        g->flear.pos = v;
        for (i = 0; i < 0x78; i++) {
            k = func_00101C30(g->gus, 0x44, 0x1F4);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x24, func_0019A5C8() >> 4 & 7, 0xFF);
                g->gus[k].b4 = (func_0019A5C8() >> 4 & 3) << 4;
                g->gus[k].b8 = 4;
                g->gus[k].bB = 2;
                g->gus[k].bA = 0;
                g->gus[k].b9 = (func_0019A5C8() >> 4) + 4 & 7;
                g->gus[k].c[3] = 0x80;
                g->gus[k].c[0] = 0x80;
                g->gus[k].c[1] = 0x80;
                g->gus[k].c[2] = 0x80;
                g->gus[k].f10 = 80.0f + (f32)((func_0019A5C8() >> 4) % 20 * 200 - 2000) / 100.0f;
                g->gus[k].f14 = 2.0f;
                g->gus[k].f18 = -0.09f;
                g->gus[k].f1C = 0.0f;
                g->gus[k].x = v.x;
                g->gus[k].y = v.y;
                g->gus[k].z = v.z;
                g->gus[k].f2C = (f32)((func_0019A5C8() >> 4) % 150 - 75) / 100.0f;
                g->gus[k].f30 = 1.0f + (f32)((func_0019A5C8() >> 4) % 150 - 75) / 100.0f;
                g->gus[k].f34 = (f32)((func_0019A5C8() >> 4) % 150 - 75) / 100.0f;
            }
        }
        func_00101AD0(&g->fx, 0x20, 0, 0xFF);
        g->fx.b5 = 0;
        g->fx.mode = 1;
        g->fx.sx = 1.0f;
        g->fx.sy = 1.5f;
        g->fx.sz = 2.0f;
        g->fx.f70 = 0.0f;
        g->fx.f74 = 80.0f;
        g->fx.f90 = 6.0f;
        g->fx.pos = v;
        break;
    case 0xC0:
        return 8;
    }
    if (g->t > 0x14 && g->t < 0x45) {
        func_001F5620(g->unitA, g->m[4], &w);
        for (i = 0; i < 10; i++) {
            k = func_00101C30(g->gus, 0x44, 0x1F4);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x1C, 0, 0xFF);
                g->gus[k].b4 = (func_0019A5C8() >> 4 & 3) << 4;
                switch (i & 7) {
                case 0:
                case 1:
                    g->gus[k].b8 = 2;
                    g->gus[k].c[3] = 0x80;
                    g->gus[k].c[0] = 0x80;
                    g->gus[k].c[1] = 0x80;
                    g->gus[k].c[2] = 0x80;
                    g->gus[k].f10 = 180.0f + (f32)((func_0019A5C8() >> 4) % 40 * 200 - 4000) / 100.0f;
                    g->gus[k].f14 = 0.0f;
                    break;
                default:
                    g->gus[k].b8 = 1;
                    g->gus[k].c[2] = 0x80;
                    g->gus[k].c[1] = 0xA0;
                    g->gus[k].c[0] = 0xC0;
                    g->gus[k].c[3] = 0x40;
                    g->gus[k].f10 = 30.0f + (f32)((func_0019A5C8() >> 4) % 20 * 200 - 2000) / 100.0f;
                    g->gus[k].f14 = 4.0f + (f32)((func_0019A5C8() >> 4) % 2 * 200 - 200) / 100.0f;
                    break;
                }
                g->gus[k].bB = 2;
                g->gus[k].bA = 0;
                g->gus[k].b9 = func_0019A5C8() >> 4 & 7;
                g->gus[k].f18 = g->gus[k].f1C = 0.0f;
                g->gus[k].x = w.x + (f32)((func_0019A5C8() >> 4) % 700 - 350) / 100.0f;
                g->gus[k].y = w.y + (f32)((func_0019A5C8() >> 4) % 700 - 350) / 100.0f;
                g->gus[k].z = w.z + (f32)((func_0019A5C8() >> 4) % 700 - 350) / 100.0f;
                g->gus[k].f30 = 0.3f + (f32)((func_0019A5C8() >> 4) % 50 - 25) / 100.0f;
                g->gus[k].f2C = (f32)((func_0019A5C8() >> 4) % 60 - 30) / 100.0f;
            }
        }
    }
    if (g->afx.state > 0 && g->afx.c10[3] < 0x80) {
        g->afx.c10[3] += 2;
    }
    func_01E00080_b444((Fx_b005_01E00080 *)&g->fx);
    dotr_blackout_frame16(&g->wv, g->t);
    func_01E026E0_b444(&g->fade, ot);
    func_01E03C10_b444(&g->red, ot, 1);
    func_01E003A0_b444((Rib_b029_01E02B80 *)&g->rib, ot, 1);
    func_01E00E80_b444((Obj_b051_01E003A0 *)&g->flear, ot, 1);
    func_01E018D0_b444((Afx_b172_01E012E0 *)&g->afx, ot, 1);
    func_01E034D0_b444(g->ring, ot, 8);
    func_01E02BC0_b444(g->gus, ot, 0x1F4);
    if (g->t >= 0x67 && g->t < 0x84) {
        return 6;
    }
    switch (g->t) {
    case 0x5D:
        return 1;
    case 0x64:
        return 2;
    }
    return 0;
}
