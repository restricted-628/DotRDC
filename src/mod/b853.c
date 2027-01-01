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

static void func_01E00080_b853(Fx_b005_01E00080 *o) {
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

static s32 func_01E003A0_b853(Obj_b051_01E003A0 *obj, s32 tex, s32 n) {
    extern Tex_b051_01E003A0 D_01E06E00_b853;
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
    t = D_01E06E00_b853;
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


static s32 func_01E00DF0_b853(Rib_b029_01E02B80 *arg0, s32 id, s32 n) {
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
    extern Uvs_b029_01E02B80 D_01E06E20_b853;
    Uvs_b029_01E02B80 tbl = D_01E06E20_b853;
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

static s32 func_01E018D0_b853(void *arg0, s32 ot, s32 n) {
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

/* shape b132:01E04B00 (ShFx_Afx01), 551 insns, 4 copies: draws n glow entities (0x30 bytes each): projects each one
   on its first frame, then a fan of up to 8 triangles (flag bits of mask) from its screen centre to the corners and
   edge midpoints of a square whose size grows with size and life & 3. The float -> int conversions are (s32)/(u32)
   casts (jal fptosi/fptoui, which block a0/a1 in the warm build). */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b132_01E04B00;

typedef struct {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    u32 pad;
} Uv_b132_01E04B00;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    Uv_b132_01E04B00 uv;
    Xyz_b132_01E04B00 xyz;
} Vtx_b132_01E04B00;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    Vtx_b132_01E04B00 v[4];
    u8 tail[8];
} Pkt_b132_01E04B00;

typedef struct {
    u8 life;
    u8 pad1;
    u8 span;
    u8 pad3[5];
    u8 size;
    u8 blend;
    u8 mask;
    u8 padB;
    Vec4f pos;
    u8 b2, g2, r2, a2;
    u8 b, g, r, a;
    u8 pad24[4];
    Xyz_b132_01E04B00 xy;
} Afx_b132_01E04B00;

/* ot aligned: its spill slot, needed for the match */
static s32 func_01E021E0_b853(Afx_b132_01E04B00 *arg0, s32 ot, s32 n) {
    dotr_mesh_span_t view_pk;
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    extern s32 func_00101770(void *);
    extern void func_00101C80(void *sprite, void *outIn);
    Afx_b132_01E04B00 *e = arg0;
    f32 mat[16];
    u8 td[0x20];
    Pkt_b132_01E04B00 pk;
    f32 depth;
    u8 bl[4];
    s32 i;
    s32 u;
    s32 v;
    s32 j;
    f32 f;

    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        if (e->life == e->span - 1) {
            func_0020EB40(mat);
            if (dotr_b_mesh_samples(&e->pos, mat, &e->xy, &depth, 1, 0) == 0) {
                e->life = 0;
                continue;
            }
            if (func_00101770(&e->xy) == 0) {
                e->life = 0;
                continue;
            }
        }
        u = (s32)(e->xy.x - 27648.0f);
        v = (s32)(e->xy.y - 29184.0f);
        dotr_mesh_begin(&pk, DOTR_MESH_LIT_TRI);
        dotr_mesh_surface(&pk, DOTR_MESH_DISPLAY, 1);
        pk.v[0].r = pk.v[1].r = e->r;
        pk.v[2].r = e->r2;
        pk.v[0].g = pk.v[1].g = e->g;
        pk.v[2].g = e->g2;
        pk.v[0].b = pk.v[1].b = e->b;
        pk.v[2].b = e->b2;
        pk.v[0].q = pk.v[1].q = pk.v[2].q = 1.0f;
        view_pk.v[0][2] = view_pk.v[1][2] = view_pk.v[2][2] = 0x1.fffffep-1f;
        td[5] = e->blend;
        dotr_mesh_blend(&pk, dotr_b_blend(&td));
        dotr_mesh_texels(&pk);
        ((Uv_b132_01E04B00 *)(s32)&pk.v[2].uv)->u = u;
        ((Uv_b132_01E04B00 *)(s32)&pk.v[2].uv)->v = v;
        view_pk.v[2][0] = (e->xy.x) * 0.0625f;
        view_pk.v[2][1] = (e->xy.y) * 0.0625f;
        if (e->life < 8) {
            pk.v[0].a = pk.v[1].a = (e->a >> 3) * e->life;
            pk.v[2].a = (e->a2 >> 3) * e->life;
        } else {
            pk.v[0].a = pk.v[1].a = e->a;
            pk.v[2].a = e->a2;
        }
        f = (e->size + (e->life & 3) * 2) << 4;
        for (j = 0; j < 8; j++) {
            if (!(e->mask & (1 << j))) {
                continue;
            }
            switch (j) {
            case 0:
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->u = 0;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->v = v;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->u = 0;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->v = 0;
                view_pk.v[0][0] = view_pk.v[1][0] = (27648.0f - f) * 0.0625f;
                view_pk.v[0][1] = (e->xy.y) * 0.0625f;
                view_pk.v[1][1] = (29184.0f - f) * 0.0625f;
                break;
            case 1:
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->u = 0;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->v = 0;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->u = u;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->v = 0;
                view_pk.v[0][0] = (27648.0f - f) * 0.0625f;
                view_pk.v[1][0] = (e->xy.x) * 0.0625f;
                view_pk.v[0][1] = view_pk.v[1][1] = (29184.0f - f) * 0.0625f;
                break;
            case 2:
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->u = u;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->v = 0;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->u = 0x2800;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->v = 0;
                view_pk.v[0][0] = (e->xy.x) * 0.0625f;
                view_pk.v[1][0] = (37888.0f + f) * 0.0625f;
                view_pk.v[0][1] = view_pk.v[1][1] = (29184.0f - f) * 0.0625f;
                break;
            case 3:
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->u = 0x2800;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->v = 0;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->u = 0x2800;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->v = v;
                view_pk.v[0][0] = view_pk.v[1][0] = (37888.0f + f) * 0.0625f;
                view_pk.v[0][1] = (29184.0f - f) * 0.0625f;
                view_pk.v[1][1] = (e->xy.y) * 0.0625f;
                break;
            case 4:
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->u = 0x2800;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->v = v;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->u = 0x2800;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->v = 0x1C00;
                view_pk.v[0][0] = view_pk.v[1][0] = (37888.0f + f) * 0.0625f;
                view_pk.v[0][1] = (e->xy.y) * 0.0625f;
                view_pk.v[1][1] = (36352.0f + f) * 0.0625f;
                break;
            case 5:
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->u = 0x2800;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->v = 0x1C00;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->u = u;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->v = 0x1C00;
                view_pk.v[0][0] = (37888.0f + f) * 0.0625f;
                view_pk.v[1][0] = (e->xy.x) * 0.0625f;
                view_pk.v[0][1] = view_pk.v[1][1] = (36352.0f + f) * 0.0625f;
                break;
            case 6:
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->u = u;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->v = 0x1C00;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->u = 0;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->v = 0x1C00;
                view_pk.v[0][0] = (e->xy.x) * 0.0625f;
                view_pk.v[1][0] = (27648.0f - f) * 0.0625f;
                view_pk.v[0][1] = view_pk.v[1][1] = (36352.0f + f) * 0.0625f;
                break;
            case 7:
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->u = 0;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[0].uv)->v = 0x1C00;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->u = 0;
                ((Uv_b132_01E04B00 *)(s32)&pk.v[1].uv)->v = v;
                view_pk.v[0][0] = view_pk.v[1][0] = (27648.0f - f) * 0.0625f;
                view_pk.v[0][1] = (36352.0f + f) * 0.0625f;
                view_pk.v[1][1] = (e->xy.y) * 0.0625f;
                break;
            }
            dotr_b_mesh_submit(&view_pk, &pk, 0);
        }
    }
    return 1;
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

#define DOTR_LOCAL_FADE func_01E02A80_b853
#include "dreamcast/fade_310.inc"
#undef DOTR_LOCAL_FADE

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
static s32 func_01E02F60_b853(Lbb_b005_01E012D0 *arg0, s32 ot, s32 n) {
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

/* OVL_WARM */

/* shape b070:01E03C10, 676 insns, 13 copies: draws n lightning bolts (0x40-byte emitters): func_00102A50 builds the zigzag
   points between two ends (from func_00101BA0 or the emitter's moving ends); each projected segment becomes
   (life & 3) + 1 quads, widened across the shorter screen axis; the corner order rotates with age */

typedef struct {
    f32 x, y, z;
} Vec3_b070_01E03C10;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b070_01E03C10;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b070_01E03C10 xyz;
} Vtx_b070_01E03C10;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b070_01E03C10 v[4];
    u8 tail[0x20];
} Pkt_b070_01E03C10;

typedef struct {
    s32 k0, k1;
    s32 u, w, v, h;
} Tex_b070_01E03C10;

typedef struct {
    s32 n;
    f32 jitter;
    Vec3_b070_01E03C10 a;
    Vec3_b070_01E03C10 b;
    Vec3_b070_01E03C10 *pts;
} Bolt_b070_01E03C10;

typedef struct {
    u8 life;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 mode;
    u8 sel;
    u8 pad7;
    u8 nseg;
    u8 sel0;
    u8 sel1;
    u8 texid;
    u8 texsel;
    u8 wdiv;
    u8 padE[2];
    f32 jitter;
    f32 grow;
    u8 b, g, r, a;
    Vec3_b070_01E03C10 p0;
    Vec3_b070_01E03C10 p1;
    Vec3_b070_01E03C10 vel;
} Emit_b070_01E03C10;

typedef struct W_tmpl_func_01E039A0_b853 {
    Tex_b070_01E03C10 v[2];
} W_tmpl_func_01E039A0_b853;

static s32 func_01E039A0_b853(void *arg0, s32 ot, s32 n) {
    extern void func_00101BA0(void *, void *);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_00102A50(void *);

    Emit_b070_01E03C10 *e = arg0;
    f32 mat[16];
    Bolt_b070_01E03C10 bolt;
    Vec3_b070_01E03C10 pts[17];
    Xyz_b070_01E03C10 s[3];
    Vec4f v;
    Vec3_b070_01E03C10 ab[2];
    extern W_tmpl_func_01E039A0_b853 D_01E06E40_b853;
    W_tmpl_func_01E039A0_b853 tmpl_w = D_01E06E40_b853;
    Pkt_b070_01E03C10 pkt __attribute__((aligned(8)));
    f32 depth[2];
    s32 i;
    void *tex;
    s32 j;
    s32 end;
    s32 k;
    s32 dx;
    s32 dy;
    f32 fdx;
    f32 fdy;
    f32 w;
    u32 c0;
    u32 c1;
    f32 z;

    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        tex = (void *)dotr_b_sheet(5, e->texid);
        if (e->mode != 0) {
            e->sel = e->sel0;
            func_00101BA0(e, &v);
            ab[0].x = v.x;
            ab[0].y = v.y;
            ab[0].z = v.z;
            if (e->flags & 2) {
                ab[1].x = ab[0].x + e->p0.x;
                ab[1].y = ab[0].y + e->p0.y;
                ab[1].z = ab[0].z + e->p0.z;
            } else {
                e->sel = e->sel1;
                func_00101BA0(e, &v);
                ab[1].x = v.x;
                ab[1].y = v.y;
                ab[1].z = v.z;
            }
        } else {
            e->p0.x += e->vel.x;
            e->p0.y += e->vel.y;
            e->p0.z += e->vel.z;
            e->p1.x += e->vel.x;
            e->p1.y += e->vel.y;
            e->p1.z += e->vel.z;
            ab[0] = e->p0;
            ab[1] = e->p1;
        }
        func_0020EB40(mat);
        bolt.n = e->nseg;
        bolt.jitter = e->jitter;
        bolt.pts = pts;
        bolt.a = ab[0];
        bolt.b = ab[1];
        func_00102A50(&bolt);
        dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
        pkt.v[0].r = pkt.v[1].r = pkt.v[2].r = pkt.v[3].r = e->r;
        pkt.v[0].g = pkt.v[1].g = pkt.v[2].g = pkt.v[3].g = e->g;
        pkt.v[0].b = pkt.v[1].b = pkt.v[2].b = pkt.v[3].b = e->b;
        pkt.v[0].q = pkt.v[1].q = pkt.v[2].q = pkt.v[3].q = 1.0f;
        pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = e->a;
        dotr_b_mesh_tile(&pkt, &tmpl_w.v[e->texsel], (unsigned)tex);
        if (!(e->flags & 4) && e->life < bolt.n) {
            j = bolt.n - e->life;
        } else {
            j = 0;
        }
        if ((e->flags & 1) && e->max - e->life < bolt.n) {
            end = e->max - e->life;
        } else {
            end = bolt.n;
        }
        for (; j < end; j++) {
            dotr_mesh_center_t edge[2];
            if (!dotr_b_mesh_center(&pts[j], mat, edge) ||
                !dotr_b_mesh_center(&pts[j + 1], mat, edge + 1)) continue;
            float scale = 1.f / e->wdiv;
            for (k = 0; k < (e->life & 3) + 1; k++) {
                scale += k * (scale * e->grow);
                dotr_b_mesh_bolt(edge, scale, (e->life + j) & 3, e->flags, &pkt);
            }
        }
    }
    return 1;
}

/* shape b238:01E02360, 205 insns, 8 copies: b044:01E03490 (-O2,p) built at -O4,p: run a list of emitters (0x3C bytes each): a held emitter just moves;
   otherwise it takes a particle (0x40 bytes) from its pool, copies its colours/sizes/velocity into it and
   gives it a random offset (rand() % range - range / 2, in hundredths), either as is or as a +/- segment */

typedef struct Col_b238_01E02360 {
    u8 r, g, b, a;
} Col_b238_01E02360;

typedef struct Vec3_b238_01E02360 {
    f32 x, y, z;
} Vec3_b238_01E02360;

typedef struct Em_b238_01E02360 {
    u8 b0;
    u8 b1[2];
    u8 b3;
    u8 flags;
    u8 b5;
    u8 b6;
    u8 b7;
    u8 *pool;
    u8 count;
    u8 bD;
    u8 bE;
    u8 bF;
    u8 b10;
    u8 b11;
    u8 b12[2];
    s32 range;
    f32 f18;
    f32 f1C;
    Col_b238_01E02360 col;
    f32 pos[3];
    Vec3_b238_01E02360 vel;
} Em_b238_01E02360;

typedef struct Part_b238_01E02360 {
    u8 b0[4];
    u8 b4;
    u8 b5;
    u8 b6[2];
    u8 b8;
    u8 b9;
    u8 bA;
    u8 bB;
    u8 bC;
    u8 bD;
    u8 bE[2];
    f32 f10;
    f32 f14;
    Col_b238_01E02360 col;
    f32 a[3];
    f32 b[3];
    Vec3_b238_01E02360 vel;
} Part_b238_01E02360;

static s32 func_01E04430_b853(Em_b238_01E02360 *arg0, s32 arg1, s32 n) {
    extern s32 func_00101C30(void *base, s32 size, s32 count);

    extern void func_00101BA0(void *, void *);
    extern s32 func_0019A5C8(void);
    Em_b238_01E02360 *e = arg0;
    Part_b238_01E02360 *q;
    s32 i;
    s32 k;
    f32 rx;
    f32 ry;
    f32 rz;
    Vec4f tmp;

    for (i = 0; i < n; i++) {
        if (i != 0) {
            e++;
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        if (e->b0 & e->b3) {
            e->pos[0] += e->vel.x;
            e->pos[1] += e->vel.y;
            e->pos[2] += e->vel.z;
            continue;
        }
        k = func_00101C30(e->pool, 0x40, e->count);
        if (k < 0) {
            continue;
        }
        q = (Part_b238_01E02360 *)(e->pool + k * 0x40);
        func_00101AD0(q, e->b11, 0, 0xFF);
        q->b5 = e->b5;
        q->b4 = e->flags;
        q->b9 = e->b6;
        q->b8 = e->bD;
        q->bB = e->bE;
        q->bC = e->bF;
        q->bD = e->b10;
        q->f10 = e->f18;
        q->f14 = e->f1C;
        q->col = e->col;
        q->vel = e->vel;
        if (e->b5) {
            func_00101BA0(e, &tmp);
            e->pos[0] = tmp.x;
            e->pos[1] = tmp.y;
            e->pos[2] = tmp.z;
        }
        rx = ((func_0019A5C8() >> 4) % e->range - (e->range >> 1)) / 100.0f;
        ry = ((func_0019A5C8() >> 4) % e->range - (e->range >> 1)) / 100.0f;
        rz = ((func_0019A5C8() >> 4) % e->range - (e->range >> 1)) / 100.0f;
        if (e->flags & 2) {
            q->a[0] = rx;
            q->a[1] = ry;
            q->a[2] = rz;
        } else {
            q->a[0] = e->pos[0] + rx;
            q->a[1] = e->pos[1] + ry;
            q->a[2] = e->pos[2] + rz;
            q->b[0] = e->pos[0] - rx;
            q->b[1] = e->pos[1] - ry;
            q->b[2] = e->pos[2] - rz;
        }
        if (e->b5 == 0) {
            e->pos[0] += e->vel.x;
            e->pos[1] += e->vel.y;
            e->pos[2] += e->vel.z;
        }
    }
    return 1;
}

/* shape b062:01E020A0 (ShFx_LCyl), 601 insns, 6 copies: draws n cylinder emitters (0x2C bytes each): a ring of up to
   36 points (radius r grown by dr, in the xy, zy or xz plane by mode) swept along each segment of e->pts as textured
   quads, with optional backface cull, scrolling s/t, blink and end fades */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b062_01E020A0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    f32 s, t;
    Xyz_b062_01E020A0 xyz;
} Vtx_b062_01E020A0;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b062_01E020A0 v[4];
    u8 tail[0x20];
} Pkt_b062_01E020A0;

typedef struct {
    f32 x, y, z;
} V3_b062_01E020A0;

typedef struct {
    u8 b, g, r, a;
} Col_b062_01E020A0;

typedef struct {
    u8 life;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 pad5[2];
    u8 seg;
    u8 cnt;
    u8 tex;
    u8 padA;
    u8 mode;
    V3_b062_01E020A0 *pts;
    f32 usize;
    f32 pad14;
    f32 uscale;
    f32 vscale;
    f32 r;
    f32 dr;
    Col_b062_01E020A0 c;
} Cyl_b062_01E020A0;

/* the ?: clamp of nseg and cnt reused for the life span (before it is the count) give the original's spill slots */

static s32 func_01E04770_b853(Cyl_b062_01E020A0 *arg0, s32 ot, s32 n) {
    dotr_mesh_span_t view_pkt = {0};
    extern s32 func_00101AF0(void *);
    extern s32 func_00202BF0(s32, s32);
    extern f32 func_001A6898(f32);
    extern f32 func_001A6A88(f32);


    extern void func_0020EB40(void *);
    extern s32 func_00205440(void *, void *, void *, f32 *);


    extern void func_002075F0(void *, s32, s32);
    f32 mat[16];
    Vec4f ring[37];
    f32 pt[4];
    f32 dir[4];
    f32 dep[4];
    s32 rot[4];
    Pkt_b062_01E020A0 pkt;
    Cyl_b062_01E020A0 *e;
    s32 i;
    s32 tex __attribute__((aligned(16)));
    s32 k;
    s32 cnt;
    s32 nseg;
    s32 j;
    s32 on0;
    s32 on1;
    s32 on2;
    s32 on3;
    f32 a;
    f32 cross;
    f32 step;
    f32 ustep;
    f32 v0;
    f32 u0;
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
        nseg = e->seg;
        nseg = nseg > 36 ? 36 : nseg;
        step = 360.0f / nseg;
        for (j = 0; j < nseg; j++) {
            switch (e->mode & 0x18) {
            case 8:
                a = 3.1415927f * (step * j) / 180.0f;
                ring[j].x = e->r * func_001A6898(a);
                ring[j].y = e->r * func_001A6A88(a);
                ring[j].z = 0.0f;
                break;
            case 0x10:
                a = 3.1415927f * (step * j) / 180.0f;
                ring[j].z = e->r * func_001A6898(a);
                ring[j].y = e->r * func_001A6A88(a);
                ring[j].x = 0.0f;
                break;
            default:
                a = 3.1415927f * (step * j) / 180.0f;
                ring[j].x = e->r * func_001A6898(a);
                ring[j].z = e->r * func_001A6A88(a);
                ring[j].y = 0.0f;
                break;
            }
        }
        ring[nseg] = ring[0];
        ustep = e->usize / nseg;
        cnt = e->max - e->life;
        u0 = e->uscale * cnt;
        if (!(u0 <= 1.0f)) {
            u0 -= (s32)u0;
        }
        v0 = e->vscale * cnt;
        if (!(v0 <= 1.0f)) {
            v0 -= (s32)v0;
        }
        dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
        cnt = e->cnt;
        if ((e->mode & 0x20) && e->max - e->life < cnt) {
            cnt = e->max - e->life;
        }
        for (k = 0; k < cnt; k++) {
            dir[0] = e->pts[k + 1].x - e->pts[k].x;
            dir[1] = e->pts[k + 1].y - e->pts[k].y;
            dir[2] = e->pts[k + 1].z - e->pts[k].z;
            func_00101940(dir, rot);
            func_0020D0E0(dir);
            func_0020EB40(mat);
            for (j = 0; j < nseg; j++) {
                pt[0] = e->pts[k].x + ring[j].x;
                pt[1] = e->pts[k].y + ring[j].y;
                pt[2] = e->pts[k].z + ring[j].z;
                on0 = dotr_mesh_span_project(&view_pkt.v[0], pt, mat, &dep[0], 1);
                pt[0] = e->pts[k].x + ring[j + 1].x;
                pt[1] = e->pts[k].y + ring[j + 1].y;
                pt[2] = e->pts[k].z + ring[j + 1].z;
                on1 = dotr_mesh_span_project(&view_pkt.v[1], pt, mat, &dep[1], 1);
                pt[0] = e->pts[k + 1].x + ring[j].x;
                pt[1] = e->pts[k + 1].y + ring[j].y;
                pt[2] = e->pts[k + 1].z + ring[j].z;
                on2 = dotr_mesh_span_project(&view_pkt.v[2], pt, mat, &dep[2], 1);
                pt[0] = e->pts[k + 1].x + ring[j + 1].x;
                pt[1] = e->pts[k + 1].y + ring[j + 1].y;
                pt[2] = e->pts[k + 1].z + ring[j + 1].z;
                on3 = dotr_mesh_span_project(&view_pkt.v[3], pt, mat, &dep[3], 1);
                if (on0 == 0 || on1 == 0 || on2 == 0 || on3 == 0) {
                    continue;
                }
                if (e->mode & 1) {
                    cross = (view_pkt.v[0][0] - view_pkt.v[2][0]) * (view_pkt.v[3][1] - view_pkt.v[2][1]) -
                            (view_pkt.v[3][0] - view_pkt.v[2][0]) * (view_pkt.v[0][1] - view_pkt.v[2][1]);
                    if (!(cross <= 0.0f)) {
                        break;
                    }
                }
                pkt.v[0].q = 1.0f / dep[0];
                pkt.v[1].q = 1.0f / dep[1];
                pkt.v[2].q = 1.0f / dep[2];
                pkt.v[3].q = 1.0f / dep[3];
                pkt.v[0].s = (u0 + ustep * j) / dep[0];
                pkt.v[0].t = (1.0f + v0) / dep[0];
                pkt.v[1].s = (u0 + ustep * (j + 1)) / dep[1];
                pkt.v[1].t = (1.0f + v0) / dep[1];
                pkt.v[2].s = (u0 + ustep * j) / dep[2];
                pkt.v[2].t = v0 / dep[2];
                pkt.v[3].s = (u0 + ustep * (j + 1)) / dep[3];
                pkt.v[3].t = v0 / dep[3];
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
                if (e->mode & 0x40) {
                    pkt.v[2].a = pkt.v[3].a = 0;
                }
                pkt.v[0].r = pkt.v[1].r = pkt.v[2].r = pkt.v[3].r = e->c.r;
                pkt.v[0].g = pkt.v[1].g = pkt.v[2].g = pkt.v[3].g = e->c.g;
                pkt.v[0].b = pkt.v[1].b = pkt.v[2].b = pkt.v[3].b = e->c.b;
                dotr_mesh_surface(&pkt, (unsigned)tex, 1);
                if (e->flags & 0x80) {
                    z = 0.0f;
                } else {
                    z = (u32)((dep[0] + dep[1] + dep[2] + dep[3]) / 4.0f);
                }
                dotr_b_mesh_submit(&view_pkt, &pkt, (u32)z);
            }
        }
    }
    return 1;
}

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
static s32 func_01E050E0_b853(void *arg0, s32 ot, s32 n) {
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

/* shape b853:01E05820 (b853), 1394 insns, 1 copy: scene manager from the asm in b370:01E062B0's skeleton: rings,
   bolts along a jittered line, a tube of 48 rings */

typedef struct Cam_b853_01E05820 {
    s32 a;
    s32 dir;
    u8 pad8[0xC];
} Cam_b853_01E05820;
typedef struct Emit_b853_01E05820 {
    u8 pad0[4];
    u8 kind;
    u8 on;
    u8 sel;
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
} Emit_b853_01E05820;
typedef struct Wv_b853_01E05820 {
    s16 a;
    s16 b;
} Wv_b853_01E05820;
typedef struct Gus_b853_01E05820 {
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
} Gus_b853_01E05820;
typedef struct Rib_b853_01E05820 {
    u8 age;
    u8 b1;
    u8 life;
    u8 b3;
    u8 flags;
    u8 on;
    u8 sel;
    u8 pad7;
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
    Vec4f pos;
    f32 vel[3];
    u8 pad44[4];
    s32 rot[3];
    u8 pad54[4];
    s32 drot[3];
    u8 pad64[4];
} Rib_b853_01E05820;
typedef struct Flear_b853_01E05820 {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 on;
    u8 sel;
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
    f32 ox, oy, oz;
    u8 pad48[4];
} Flear_b853_01E05820;
typedef struct Vec3_b853_01E05820 {
    f32 x, y, z;
} Vec3_b853_01E05820;
typedef struct Bolt_b853_01E05820 {
    u8 life;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 mode;
    u8 pad6[2];
    u8 nseg;
    u8 sel0;
    u8 sel1;
    u8 texid;
    u8 texsel;
    u8 wdiv;
    u8 padE[2];
    f32 jitter;
    f32 grow;
    u8 b, g, r, a;
    Vec3_b853_01E05820 p0;
    Vec3_b853_01E05820 p1;
    Vec3_b853_01E05820 vel;
} Bolt_b853_01E05820;
typedef struct Em_b853_01E05820 {
    u8 life;
    u8 pad1[3];
    u8 flags;
    u8 on;
    u8 sel;
    u8 b7;
    void *pool;
    u8 count;
    u8 bD;
    u8 bE;
    u8 bF;
    u8 b10;
    u8 b11;
    u8 pad12[2];
    s32 range;
    f32 f18;
    f32 f1C;
    u8 b, g, r, a;
    f32 x, y, z;
    f32 vx, vy, vz;
} Em_b853_01E05820;
typedef struct Fade_b853_01E05820 {
    u8 pad0[4];
    u8 on;
    u8 pad5[3];
} Fade_b853_01E05820;
typedef struct Col_b853_01E05820 {
    u8 b, g, r, a;
} Col_b853_01E05820;
typedef struct Lbb_b853_01E05820 {
    u8 life;
    u8 pad1;
    u8 end;
    u8 pad3;
    u8 flags;
    u8 pad5[2];
    u8 seg;
    u8 tex;
    u8 b9;
    u8 mode;
    u8 padB;
    f32 usize;
    f32 vscale;
    f32 r;
    f32 dr;
    Col_b853_01E05820 c;
    Vec4f pos;
    s32 rot[4];
    s32 drot[4];
} Lbb_b853_01E05820;
typedef struct Ring_b853_01E05820 {
    u8 life;
    u8 pad1[3];
    u8 flags;
    u8 on;
    u8 sel;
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
    Col_b853_01E05820 c0;
    Col_b853_01E05820 c1;
    Vec4f pos;
    s32 rot[4];
    s32 drot[3];
    u8 pad58[4];
} Ring_b853_01E05820;
typedef struct Cyl_b853_01E05820 {
    u8 life;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 pad5[2];
    u8 seg;
    u8 cnt;
    u8 tex;
    u8 bA;
    u8 mode;
    Vec3_b853_01E05820 *pts;
    f32 usize;
    f32 f14;
    f32 uscale;
    f32 vscale;
    f32 r;
    f32 dr;
    Col_b853_01E05820 c;
} Cyl_b853_01E05820;
typedef struct Line_b853_01E05820 {
    s32 n;
    f32 jitter;
    Vec3_b853_01E05820 a;
    Vec3_b853_01E05820 b;
    Vec3_b853_01E05820 *pts;
} Line_b853_01E05820;
typedef struct Scene_b853_01E05820 {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[4];
    u8 pad1C[0x10];
    Cam_b853_01E05820 cam;
    Emit_b853_01E05820 emit;
    Wv_b853_01E05820 wv;
    Gus_b853_01E05820 gus[0x50];
    Rib_b853_01E05820 rib[0x50];
    Flear_b853_01E05820 flear[3];
    Afx_b132_01E04B00 afx;
    Bolt_b853_01E05820 bolt[0x28];
    Em_b853_01E05820 em[8];
    Fade_b853_01E05820 fade;
    Lbb_b853_01E05820 lbb[8];
    Ring_b853_01E05820 ring[4];
    Ring_b853_01E05820 tube[0x30];
    Vec3_b853_01E05820 pts[48];
    Cyl_b853_01E05820 cyl;
    u8 tbl[0x100];
    u8 pad5BFC[4];
} Scene_b853_01E05820;

static s32 func_01E05820_b853(Scene_b853_01E05820 *g, s32 code) {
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

    extern void func_00102A50(void *);

    s32 ot;
    Vec4f v;
    Vec4f w[2];
    Line_b853_01E05820 line;
    Vec3_b853_01E05820 pts[17];
    s32 i;
    s32 k;
    s32 j;
    f32 s;
    f32 dx;
    f32 dy;
    f32 dz;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x5C00);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, &g->cam);
        for (i = 0; i < 4; i++) {
        }
        g->m[0] = func_001F5560(g->unitA, 0x38, 1);
        g->m[1] = func_001F5560(g->unitA, 0xA3, 0);
        g->m[2] = func_001F5560(g->unitA, 0xA4, 0);
        g->m[3] = func_001F5560(g->unitA, 0xA5, 0);
        g->wv.a = 0x50;
        g->wv.b = 0x18A;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 0x2:
        for (i = 0; i < 4; i++) {
            k = func_00101C30(g->ring, 0x5C, 4);
            if (k >= 0) {
                func_00101AD0(&g->ring[k], 0xFF, 0, 0xFF);
                g->ring[k].on = 1;
                g->ring[k].sel = g->m[0];
                g->ring[k].seg = 0x24;
                g->ring[k].mode = 2;
                g->ring[k].texid = 0;
                g->ring[k].sub = 2;
                g->ring[k].bA = 0;
                g->ring[k].bB = 4;
                g->ring[k].radius[0] = 1.2f;
                g->ring[k].radius[1] = 0.8f;
                g->ring[k].c1.b = 0xC0;
                g->ring[k].c1.g = 0xC0;
                g->ring[k].c1.r = 0xC0;
                g->ring[k].c0.b = 0xC0;
                g->ring[k].c0.g = 0xC0;
                g->ring[k].c0.r = 0xC0;
                g->ring[k].c0.a = 0x40;
                g->ring[k].c1.a = 0x60;
                switch (i) {
                case 0:
                    g->ring[k].rot[0] = g->ring[k].rot[1] = g->ring[k].rot[2] = 0;
                    g->ring[k].drot[2] = 0x800;
                    break;
                case 1:
                    g->ring[k].rot[2] = 0x2000;
                    g->ring[k].rot[0] = 0;
                    g->ring[k].rot[1] = 0;
                    g->ring[k].drot[0] = 0x600;
                    break;
                case 2:
                    g->ring[k].rot[2] = 0x4000;
                    g->ring[k].rot[0] = 0;
                    g->ring[k].rot[1] = 0;
                    g->ring[k].drot[1] = 0xA00;
                    break;
                case 3:
                    g->ring[k].rot[2] = 0x6000;
                    g->ring[k].rot[0] = 0;
                    g->ring[k].rot[1] = 0;
                    g->ring[k].drot[0] = -0x600;
                    break;
                }
                g->ring[k].dradius[0] = 0.0f;
                g->ring[k].dradius[1] = 0.0f;
            }
        }
        func_00101AD0(&g->emit, 0xFF, 0, 0xFF);
        g->emit.on = 1;
        g->emit.sel = g->m[0];
        g->emit.kind = 4;
        g->emit.f14 = 1.2f;
        g->emit.f18 = 1.2f;
        g->emit.f1C = 1.0f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 30.0f;
        g->emit.f50 = 2.0f;
        break;
    case 0x50:
        func_00101AD0(&g->flear[0], 0x10, 0, 0xFF);
        g->flear[0].on = 1;
        g->flear[0].sel = g->m[1];
        g->flear[0].flags = 0x81;
        g->flear[0].segs = 9;
        g->flear[0].r = 0x40;
        g->flear[0].g = 0x20;
        g->flear[0].b = 0x80;
        g->flear[0].alpha = 0xF0;
        g->flear[0].ib = 0xF0;
        g->flear[0].ig = 0xF0;
        g->flear[0].ir = 0xF0;
        g->flear[0].radius = 10.0f;
        g->flear[0].grow = 30.0f;
        g->flear[0].width = 4.0f;
        func_00101AD0(&g->flear[1], 0xFF, 0, 0xFF);
        g->flear[1].on = 1;
        g->flear[1].sel = g->m[1];
        g->flear[1].flags = 0x83;
        g->flear[1].segs = 9;
        g->flear[1].r = 0x40;
        g->flear[1].g = 0x20;
        g->flear[1].b = 0x80;
        g->flear[1].alpha = 0xE0;
        g->flear[1].ib = 0xE0;
        g->flear[1].ig = 0xE0;
        g->flear[1].ir = 0xE0;
        g->flear[1].radius = 90.0f;
        g->flear[1].grow = 0.0f;
        func_00101AD0(&g->emit, 0xFF, 0, 0xFF);
        g->emit.on = 1;
        g->emit.sel = g->m[1];
        g->emit.kind = 4;
        g->emit.f14 = 1.2f;
        g->emit.f18 = 1.2f;
        g->emit.f1C = 1.0f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 40.0f;
        g->emit.f50 = 4.0f;
        break;
    case 0xAE:
    case 0x144:
        func_001F5620(g->unitA, g->m[2], &w[0]);
        func_001F5620(g->unitA, g->m[3], &w[1]);
        for (i = 0; i < 12; i++) {
            k = func_00101C30(g->gus, 0x44, 0x50);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x1C, i, 0xFF);
                g->gus[k].flags = (func_0019A5C8() >> 4 & 3) << 4;
                g->gus[k].texkind = 1;
                g->gus[k].page = 1;
                g->gus[k].mode = 2;
                g->gus[k].texmode = 5;
                g->gus[k].b = 0x80;
                g->gus[k].g = 0x80;
                g->gus[k].r = 0x80;
                g->gus[k].a = 0x80;
                g->gus[k].size = 7.0f;
                g->gus[k].grow = 1.9f;
                g->gus[k].gravity = g->gus[k].floor = 0.0f;
                g->gus[k].px = w[0].x;
                g->gus[k].py = w[0].y;
                g->gus[k].pz = w[0].z;
                g->gus[k].vx = 0.8f * (w[1].x - w[0].x) + (f32)((func_0019A5C8() >> 4) % 8 - 4) / 100.0f;
                g->gus[k].vy = 0.8f * (w[1].y - w[0].y) + (f32)((func_0019A5C8() >> 4) % 8 - 4) / 100.0f;
                g->gus[k].vz = 0.8f * (w[1].z - w[0].z) + (f32)((func_0019A5C8() >> 4) % 8 - 4) / 100.0f;
                g->gus[k].ax = -(g->gus[k].vx / 22.0f);
                g->gus[k].ay = -(g->gus[k].vy / 22.0f);
                g->gus[k].az = -(g->gus[k].vz / 22.0f);
            }
        }
        break;
    case 0xBA:
        func_00101AD0(&g->afx, 0x18, 0, 0xFF);
        func_001F5620(g->unitA, g->m[1], &g->afx.pos);
        g->afx.b2 = 0x80;
        g->afx.g2 = 0x80;
        g->afx.r2 = 0x80;
        g->afx.a2 = 0x70;
        g->afx.b = 0x80;
        g->afx.g = 0x80;
        g->afx.r = 0x80;
        g->afx.a = 0x40;
        g->afx.size = 4;
        g->afx.blend = 2;
        g->afx.mask = 0xFF;
        break;
    case 0xC6:
        func_001F5620(g->unitA, g->m[1], &w[0]);
        for (j = 0; j < 4; j++) {
            line.n = 6;
            line.jitter = 0.22f;
            line.pts = pts;
            line.a.x = w[0].x;
            line.a.y = w[0].y;
            line.a.z = w[0].z;
            line.b.x = v.x;
            line.b.y = v.y;
            line.b.z = v.z;
            func_00102A50(&line);
            for (i = 0; i < 6; i++) {
                k = func_00101C30(g->bolt, 0x40, 0x28);
                if (k < 0) {
                    break;
                }
                func_00101AD0(&g->bolt[k], 0x94 - (i * 8 - j), j + i * 8, 0xFF);
                g->bolt[k].mode = 0;
                g->bolt[k].flags = 1;
                g->bolt[k].p0 = pts[i];
                g->bolt[k].p1 = pts[i + 1];
                g->bolt[k].nseg = 0xC;
                g->bolt[k].jitter = 0.4f;
                g->bolt[k].grow = 0.4f;
                g->bolt[k].texid = 2;
                g->bolt[k].wdiv = 6;
                g->bolt[k].texsel = 0;
                g->bolt[k].b = 0xC0;
                g->bolt[k].g = 0xC0;
                g->bolt[k].r = 0xC0;
                g->bolt[k].a = 0x20;
            }
        }
        func_00101AD0(&g->cyl, 0x8C, 0, 0xFF);
        g->cyl.seg = 0xC;
        g->cyl.cnt = 0x2F;
        g->cyl.mode = 0x28;
        g->cyl.tex = 3;
        g->cyl.bA = 2;
        g->cyl.pts = g->pts;
        g->cyl.f14 = 1.0f;
        g->cyl.uscale = 0.0f;
        g->cyl.vscale = 0.3f;
        g->cyl.usize = 1.0f;
        g->cyl.usize = 1.0f;
        g->cyl.r = 0.5f;
        g->cyl.c.r = g->cyl.c.g = g->cyl.c.b = 0x80;
        g->cyl.c.a = 0x60;
        g->cyl.dr = 0.0f;
        func_001F5620(g->unitA, g->m[1], &w[0]);
        w[1] = w[0];
        dx = (v.x - w[0].x) / 48.0f;
        dy = (v.y - w[0].y) / 48.0f;
        dz = (v.z - w[0].z) / 48.0f;
        for (i = 0; i < 0x30; i++) {
            func_00101AD0(&g->tube[i], 0x1C, i, 0xFF);
            g->tube[i].on = 0;
            g->tube[i].seg = 0x18;
            g->tube[i].mode = 2;
            g->tube[i].texid = 0;
            g->tube[i].sub = 2;
            g->tube[i].bA = 0;
            g->tube[i].bB = 4;
            g->tube[i].radius[0] = 0.3f;
            g->tube[i].radius[1] = 0.1f;
            g->tube[i].c0.r = g->tube[i].c0.g = g->tube[i].c0.b = g->tube[i].c1.r = g->tube[i].c1.g = g->tube[i].c1.b = g->tube[i].c0.a = g->tube[i].c1.a = 0x80;
            g->tube[i].rot[0] = 0x4000;
            g->tube[i].rot[1] = g->tube[i].rot[2] = 0;
            g->tube[i].dradius[0] = 0.2f + (f32)((func_0019A5C8() >> 4) % 20 - 10) / 100.0f;
            g->tube[i].dradius[1] = 0.1f + (f32)((func_0019A5C8() >> 4) % 20 - 10) / 100.0f;
            g->pts[i].x = g->tube[i].pos.x = w[0].x + dx * i;
            g->pts[i].y = g->tube[i].pos.y = w[0].y + dy * i;
            g->pts[i].z = g->tube[i].pos.z = w[0].z + dz * i;
        }
        break;
    case 0xFA:
        func_00101AD0(&g->fade, 0x12, 0, 0xFF);
        g->fade.on = 1;
        func_00101AD0(&g->lbb[0], 0x64, 0, 0xFF);
        g->lbb[0].mode = 0xD;
        g->lbb[0].seg = 9;
        g->lbb[0].tex = 3;
        g->lbb[0].b9 = 2;
        g->lbb[0].usize = 5.0f;
        g->lbb[0].vscale = -0.04f;
        g->lbb[0].r = 150.0f;
        g->lbb[0].dr = 0.0f;
        g->lbb[0].pos = v;
        g->lbb[0].c.b = 0x80;
        g->lbb[0].c.g = 0x80;
        g->lbb[0].c.r = 0x80;
        g->lbb[0].c.a = 0x80;
        g->lbb[0].pos = v;
        if (g->cam.dir == 0x8000) {
            g->lbb[0].rot[0] = -0x4000;
            g->lbb[0].pos.z -= g->lbb[0].r;
        } else {
            g->lbb[0].rot[0] = 0x4000;
            g->lbb[0].pos.z += g->lbb[0].r;
        }
        func_00101AD0(&g->flear[2], 0x15E - g->t, 0, 0xFF);
        g->flear[2].on = 0;
        g->flear[2].flags = 0x83;
        g->flear[2].segs = 9;
        g->flear[2].r = 0x60;
        g->flear[2].g = 0x10;
        g->flear[2].b = 0xC0;
        g->flear[2].alpha = 0xC0;
        g->flear[2].ib = 0xC0;
        g->flear[2].ig = 0xC0;
        g->flear[2].ir = 0xC0;
        g->flear[2].radius = 1000.0f;
        g->flear[2].grow = 0.0f;
        g->flear[2].pos = v;
        func_00101AD0(&g->emit, 0x15E - g->t, 0, 0xFF);
        g->emit.on = 0;
        g->emit.kind = 8;
        g->emit.f14 = 1.6f;
        g->emit.f18 = 1.6f;
        g->emit.f1C = 1.6f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 40.0f;
        g->emit.f50 = 6.0f;
        g->emit.pos = v;
        break;
    case 0x148:
        func_00101AD0(&g->fade, 0x18, 0, 0xFF);
        g->fade.on = 0x82;
        break;
    case 0x190:
        return 8;
    }
    if (g->t >= 2 && g->t <= 0x141 && !(g->t & 1)) {
        k = func_00101C30(g->rib, 0x68, 0x50);
        if (k >= 0) {
            func_00101AD0(&g->rib[k], 0x10, 0, 0xFF);
            g->rib[k].flags = 5;
            g->rib[k].scale = 0.3f;
            g->rib[k].width = 8.0f;
            g->rib[k].count = 0x18;
            g->rib[k].on = 1;
            g->rib[k].sel = g->m[0];
            g->rib[k].idx = 0;
            g->rib[k].b5c = 2;
            g->rib[k].frame = 3;
            g->rib[k].k = func_0019A5C8() >> 4;
            g->rib[k].pts = g->tbl;
            g->rib[k].f18 = 1.0f;
            g->rib[k].b1c = 0x80;
            g->rib[k].g1 = 0x80;
            g->rib[k].r1 = 0x80;
            g->rib[k].b0 = 0x80;
            g->rib[k].g0 = 0x80;
            g->rib[k].r0 = 0x80;
            g->rib[k].a0 = 0;
            g->rib[k].a1 = 0x30;
            g->rib[k].drot[0] = (func_0019A5C8() >> 4) & 0x7F;
            g->rib[k].drot[1] = (func_0019A5C8() >> 4) & 0x7F;
            g->rib[k].drot[2] = (func_0019A5C8() >> 4) & 0x7F;
        }
    }
    if (g->t >= 0x50 && g->t <= 0x141 && !(g->t & 1)) {
        k = func_00101C30(g->rib, 0x68, 0x50);
        if (k >= 0) {
            func_00101AD0(&g->rib[k], 0x10, 0, 0xFF);
            g->rib[k].flags = 5;
            if (g->t > 0xBA) {
                g->rib[k].scale = 1.4f;
                g->rib[k].width = 18.0f;
                g->rib[k].count = 0x20;
            } else {
                g->rib[k].scale = 0.6f;
                g->rib[k].width = 8.0f;
                g->rib[k].count = 8;
            }
            g->rib[k].on = 1;
            g->rib[k].sel = g->m[1];
            g->rib[k].idx = 0;
            g->rib[k].b5c = 2;
            g->rib[k].frame = 3;
            g->rib[k].k = func_0019A5C8() >> 4;
            g->rib[k].pts = g->tbl;
            g->rib[k].f18 = 1.0f;
            g->rib[k].b1c = 0x80;
            g->rib[k].g1 = 0x80;
            g->rib[k].r1 = 0x80;
            g->rib[k].b0 = 0x80;
            g->rib[k].g0 = 0x80;
            g->rib[k].r0 = 0x80;
            g->rib[k].a0 = 0x10;
            g->rib[k].a1 = 0x40;
            g->rib[k].drot[0] = (func_0019A5C8() >> 4) & 0x7F;
            g->rib[k].drot[1] = (func_0019A5C8() >> 4) & 0x7F;
            g->rib[k].drot[2] = (func_0019A5C8() >> 4) & 0x7F;
        }
    }
    if (g->t >= 0xFA && g->t <= 0x154) {
        k = func_00101C30(g->rib, 0x68, 0x50);
        if (k >= 0) {
            func_00101AD0(&g->rib[k], 0x10, 0, 0xFF);
            g->rib[k].flags = 0x85;
            g->rib[k].count = 0x19;
            g->rib[k].on = 0;
            g->rib[k].idx = 0;
            g->rib[k].b5c = 2;
            g->rib[k].frame = 4;
            g->rib[k].k = func_0019A5C8() >> 4;
            g->rib[k].pts = g->tbl;
            g->rib[k].f18 = 1.0f;
            g->rib[k].b1c = 0x80;
            g->rib[k].g1 = 0x80;
            g->rib[k].r1 = 0x80;
            g->rib[k].b0 = 0x80;
            g->rib[k].g0 = 0x80;
            g->rib[k].r0 = 0x80;
            g->rib[k].a0 = 0x10;
            g->rib[k].a1 = 0x30;
            g->rib[k].scale = 8.0f;
            g->rib[k].width = 60.0f;
            g->rib[k].pos = v;
            g->rib[k].drot[0] = (func_0019A5C8() >> 4) & 0x7F;
            g->rib[k].drot[1] = (func_0019A5C8() >> 4) & 0x7F;
            g->rib[k].drot[2] = (func_0019A5C8() >> 4) & 0x7F;
        }
    }
    if (g->t >= 0x61 && g->t <= 0x97) {
        for (i = 0; i < 6; i++) {
            k = func_00101C30(g->gus, 0x44, 0x50);
            if (k >= 0) {
                func_001F5620(g->unitA, g->m[1], &w[0]);
                s = 16.0f + (f32)((func_0019A5C8() >> 4) % 6 * 200 - 600) / 100.0f;
                func_00101AD0(&g->gus[k], (u8)(s32)s, 0, 0xFF);
                g->gus[k].flags = 0x40;
                g->gus[k].texkind = 0;
                g->gus[k].page = 2;
                g->gus[k].mode = 4;
                g->gus[k].texmode = 0;
                g->gus[k].a = 0x80;
                g->gus[k].b = 0x80;
                g->gus[k].g = 0x80;
                g->gus[k].r = 0x80;
                g->gus[k].size = 19.0f;
                g->gus[k].grow = -0.5f;
                g->gus[k].gravity = g->gus[k].floor = 0.0f;
                w[1].x = (f32)((func_0019A5C8() >> 4) % 8 * 200 - 800) / 100.0f;
                w[1].y = (f32)((func_0019A5C8() >> 4) % 8 * 200 - 800) / 100.0f;
                w[1].z = (f32)((func_0019A5C8() >> 4) % 8 * 200 - 800) / 100.0f;
                g->gus[k].px = w[0].x + w[1].x;
                g->gus[k].py = w[0].y + w[1].y;
                g->gus[k].pz = w[0].z + w[1].z;
                g->gus[k].vx = -(w[1].x / s);
                g->gus[k].vy = -(w[1].y / s);
                g->gus[k].vz = -(w[1].z / s);
                g->gus[k].ax = g->gus[k].ay = g->gus[k].az = 0.0f;
            }
        }
    }
    func_01E00080_b853((Fx_b005_01E00080 *)&g->emit);
    dotr_blackout_frame16(&g->wv, g->t);
    func_01E003A0_b853((Obj_b051_01E003A0 *)g->flear, ot, 3);
    func_01E00DF0_b853((Rib_b029_01E02B80 *)g->rib, ot, 0x50);
    func_01E021E0_b853(&g->afx, ot, 1);
    func_01E018D0_b853(g->gus, ot, 0x50);
    func_01E02A80_b853(&g->fade, ot);
    func_01E04430_b853((Em_b238_01E02360 *)g->em, ot, 8);
    func_01E039A0_b853(g->bolt, ot, 0x28);
    func_01E02F60_b853((Lbb_b005_01E012D0 *)g->lbb, ot, 8);
    func_01E04770_b853((Cyl_b062_01E020A0 *)&g->cyl, ot, 1);
    func_01E050E0_b853(g->ring, ot, 4);
    func_01E050E0_b853(g->tube, ot, 0x30);
    if (g->t >= 0xFA && g->t <= 0x15A) {
        return 6;
    }
    switch (g->t) {
    case 0xF0:
        return 1;
    case 0x15B:
        return 2;
    }
    return 0;
}
