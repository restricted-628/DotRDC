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

static void func_01E00080_b387(Obj_b010_01E00080 *o) {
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

/* OVL_CFLAGS: -O2,p -sdatathreshold 0 -relax_pointers */
/* OVL_WARM */

/* shape b387:01E00410, 1018 insns, 3 copies: comet emitters (0x44 bytes each): the head position (optionally following the
   owner) is pushed into a ring of pool entries; the history is either used as is (flag 4 of b24) or run through
   the spline; a head sprite is drawn at the first point, then a ribbon of quads between consecutive projected
   points (stopping at the first point that fails to project), widths from the depth, alpha fading along the tail. */

typedef struct {
    s32 n;
    f32 x[8];
    f32 y[8];
    f32 z[8];
    Vec4f out[28];
} Spline_b387_01E00410;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b387_01E00410;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b387_01E00410 p;
} Vtx_b387_01E00410;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b387_01E00410 v[4];
    u8 tail[0x20];
} Pkt_b387_01E00410;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    struct {
        u64 tc;
        Xyz_b387_01E00410 p;
    } v[4];
    u8 tail[0x20];
} Spr_b387_01E00410;

typedef struct {
    u8 pad0[5];
    u8 page;
    u8 pad6[2];
    s32 u, w, v, h;
} Tex_b387_01E00410;

typedef struct {
    u8 life;
    u8 pad1[3];
    f32 x, y, z;
} Part_b387_01E00410;

typedef struct {
    u8 life;
    u8 pad1;
    u8 max;
    u8 mask;
    u8 flags;
    u8 follow;
    u8 pad6[2];
    Part_b387_01E00410 *parts;
    s16 slot[9];
    u8 count;
    u8 texid;
    u8 b20;
    u8 page;
    u8 frame;
    u8 frame2;
    u8 b24;
    u8 pad25[3];
    s32 type;
    f32 size;
    f32 width;
    u8 b, g, r, a;
    f32 pos[3];
} Comet_b387_01E00410;

#pragma optimization_level 2

static s32 func_01E00410_b387(void *arg0, s32 ot, s32 n) {
    dotr_mesh_span_t view_spr;
    dotr_mesh_span_t view_pkt;
    extern s32 func_00101AF0(void *);
    extern s32 func_00202BF0(s32, s32);
    extern void func_0020EB40(void *);
    extern void func_00101BA0(void *, void *);
    extern s32 func_00101C30(void *, s32, s32);

    extern s32 func_00102550(void *);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern s32 func_00101600(void *);
    extern f32 func_001018E0(f32, f32);
    extern void func_001020B0(void *, s32, u32);


    extern void func_002075F0(void *, s32, s32);
    f32 mat[16];
    Spline_b387_01E00410 sp;
    Vec4f t;
    Xyz_b387_01E00410 q[2];
    Tex_b387_01E00410 td;
    Pkt_b387_01E00410 pkt;
    Spr_b387_01E00410 spr;
    f32 dz[2];
    Comet_b387_01E00410 *e;
    Part_b387_01E00410 *pool;
    s32 i;
    s32 k;
    s32 m;
    Part_b387_01E00410 *p;
    void *tex;
    s32 ok;
    s32 pok;
    s32 fr;
    s32 idx;
    s32 dd;
    f32 h;
    f32 pw;
    f32 d;
    f32 al;

    e = arg0;
    pool = e->parts;
    for (i = 0; i < n; i++) {
        if (i != 0) {
            e = (Comet_b387_01E00410 *)((u8 *)e + 0x44);
        }
        if (func_00101AF0(e) == 0) {
            continue;
        }
        tex = (void *)dotr_b_sheet(5, e->texid);
        func_0020EB40(mat);
        if (e->follow != 0) {
            func_00101BA0(e, &t);
            e->pos[0] = t.x;
            e->pos[1] = t.y;
            e->pos[2] = t.z;
        }
        fr = e->mask & (e->max - e->life);
        if (e->life == 0) {
            for (k = 0; k < e->count; k++) {
                p = &pool[e->slot[k]];
                p->life = 0;
                e->slot[k] = -1;
            }
            continue;
        }
        for (k = e->count; k > 0; k--) {
            if (e->slot[k - 1] >= 0) {
                p = &pool[e->slot[k - 1]];
                p->life = e->life;
            }
            if (!(e->flags & 8)) {
                e->slot[k] = e->slot[k - 1];
            }
        }
        if (!(e->flags & 8)) {
            if (e->slot[e->count] >= 0) {
                p = &pool[e->slot[e->count]];
                p->life = 0;
                e->slot[e->count] = -1;
            }
            idx = func_00101C30(pool, 0x10, e->type);
            if (idx >= 0) {
                e->slot[0] = idx;
                p = &pool[e->slot[0]];
                func_00101B40(p, e->life, 0);
                p->x = e->pos[0];
                p->y = e->pos[1];
                p->z = e->pos[2];
            } else {
                e->slot[0] = -1;
            }
        }
        if (e->b24 & 4) {
            m = 0;
            for (k = 0; k < e->count; k++) {
                if (e->slot[k] >= 0) {
                    p = &pool[e->slot[k]];
                    sp.out[k].x = p->x;
                    sp.out[k].y = p->y;
                    sp.out[k].z = p->z;
                    m++;
                }
            }
        } else {
            sp.n = 0;
            for (k = 0; k < e->count; k++) {
                if (e->slot[k] >= 0) {
                    p = &pool[e->slot[k]];
                    sp.x[sp.n] = p->x;
                    sp.y[sp.n] = p->y;
                    sp.z[sp.n] = p->z;
                    sp.n++;
                }
            }
            if (func_00102550(&sp) == 0) {
                continue;
            }
            m = (sp.n - 1) * 4;
        }
        ok = dotr_b_mesh_samples(&sp.out[0], mat, &q[1], &dz[1], 1, 0);
        h = func_001018E0(e->size, dz[1]);
        if (ok != 0) {
            ok = func_00101600(&q[1]);
        }
        if (ok != 0 && !(e->flags & 1)) {
            dotr_mesh_begin(&spr, DOTR_MESH_SHEET);
            spr.r = e->r;
            spr.g = e->g;
            spr.b = e->b;
            spr.q = 1.0f;
            if (e->flags & 2) {
                dd = fr & 7;
                if (e->life < 7) {
                    dd = 7 - e->life;
                }
            } else {
                dd = e->frame;
            }
            td.page = e->page;
            dotr_b_mesh_frame(&td, dd, e->b20);
            dotr_b_mesh_tile(&spr, &td, (unsigned)tex);
            spr.a = e->a;
            if (!(e->flags & 0x40)) {
                if (e->life < 4) {
                    spr.a = (e->a >> 2) * e->life;
                }
            }
            if (e->flags & 0x80) {
                view_spr.v[0][2] = view_spr.v[1][2] = view_spr.v[2][2] = view_spr.v[3][2] = 0x1.fffffcp-1f;
                d = 0.0f;
            } else {
                view_spr.v[0][2] = view_spr.v[1][2] = view_spr.v[2][2] = view_spr.v[3][2] = (q[1].z) * 0x1p-24f;
                d = dz[1];
            }
            view_spr.v[0][0] = view_spr.v[2][0] = (q[1].x - h) * 0.0625f;
            view_spr.v[1][0] = view_spr.v[3][0] = (q[1].x + h) * 0.0625f;
            view_spr.v[0][1] = view_spr.v[1][1] = (q[1].y - h) * 0.0625f;
            view_spr.v[2][1] = view_spr.v[3][1] = (q[1].y + h) * 0.0625f;
            dotr_b_mesh_submit(&view_spr, &spr, (u32)d);
        }
        dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
        pkt.v[0].r = pkt.v[1].r = pkt.v[2].r = pkt.v[3].r = e->r;
        pkt.v[0].g = pkt.v[1].g = pkt.v[2].g = pkt.v[3].g = e->g;
        pkt.v[0].b = pkt.v[1].b = pkt.v[2].b = pkt.v[3].b = e->b;
        pkt.v[0].q = pkt.v[1].q = pkt.v[2].q = pkt.v[3].q = 1.0f;
        td.page = e->page;
        dotr_b_mesh_frame(&td, e->frame2, e->b20);
        if (e->flags & 4) {
            dd = (td.w - td.u) >> 1;
            td.u = td.u + dd - 1;
            td.w = td.w - dd + 1;
        }
        dotr_b_mesh_tile(&pkt, &td, (unsigned)tex);
        h = func_001018E0(e->width, dz[1]);
        for (k = 1; k < m - 1; k++) {
            q[0] = q[1];
            dz[0] = dz[1];
            pw = h;
            pok = ok;
            ok = dotr_b_mesh_samples(&sp.out[k], mat, &q[1], &dz[1], 1, 0);
            if (ok != 0) {
                ok = func_00101600(&q[1]);
            }
            if (pok == 0 || ok == 0) {
                break;
            }
                h = func_001018E0(e->width, dz[1]);
                if (e->life < 4 && !(e->flags & 0x40)) {
                    al = (f32)e->life * e->a / 4.0f;
                } else {
                    al = e->a;
                }
                d = al / m;
                pkt.v[0].a = pkt.v[2].a = d * (m - k);
                pkt.v[1].a = pkt.v[3].a = d * (m - k - 1);
                if (k == 1 && (e->b24 & 2)) {
                    pkt.v[0].a = pkt.v[2].a = 0;
                }
                if (e->flags & 0x80) {
                    view_pkt.v[0][2] = view_pkt.v[1][2] = view_pkt.v[2][2] = view_pkt.v[3][2] = 0x1.fffffcp-1f;
                    d = 0.0f;
                } else {
                    view_pkt.v[0][2] = view_pkt.v[2][2] = (q[0].z) * 0x1p-24f;
                    view_pkt.v[1][2] = view_pkt.v[3][2] = (q[1].z) * 0x1p-24f;
                    if (dz[0] < dz[1]) {
                        d = dz[0];
                    } else {
                        d = dz[1];
                    }
                }
                view_pkt.v[0][1] = (q[0].y - pw) * 0.0625f;
                view_pkt.v[1][1] = (q[1].y - h) * 0.0625f;
                view_pkt.v[2][1] = (q[0].y + pw) * 0.0625f;
                view_pkt.v[3][1] = (q[1].y + h) * 0.0625f;
                view_pkt.v[0][0] = view_pkt.v[2][0] = (q[0].x) * 0.0625f;
                view_pkt.v[1][0] = view_pkt.v[3][0] = (q[1].x) * 0.0625f;
                dotr_b_mesh_submit(&view_pkt, &pkt, (u32)d);
                view_pkt.v[0][0] = (q[0].x - pw) * 0.0625f;
                view_pkt.v[1][0] = (q[1].x - h) * 0.0625f;
                view_pkt.v[2][0] = (q[0].x + pw) * 0.0625f;
                view_pkt.v[3][0] = (q[1].x + h) * 0.0625f;
                view_pkt.v[0][1] = view_pkt.v[2][1] = (q[0].y) * 0.0625f;
                view_pkt.v[1][1] = view_pkt.v[3][1] = (q[1].y) * 0.0625f;
                dotr_b_mesh_submit(&view_pkt, &pkt, (u32)d);
        }
    }
    return 1;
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

static s32 func_01E01400_b387(Obj_b035_01E00410 *obj, s32 tex, s32 n) {
    extern Tex_b035_01E00410 D_01E05200_b387;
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
    t = D_01E05200_b387;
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

extern Tex_b532_01E00080 D_01E05220_b387;

#pragma optimization_level 2

/* target aligned: its spill slot, needed for the match */
static s32 func_01E01F80_b387(Ray_b532_01E00080 *obj, s32 target, s32 count) {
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
    tex0 = D_01E05220_b387;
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

static s32 func_01E02B10_b387(Part_b010_01E04D20 *arg0, s32 id, s32 n) {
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

#define DOTR_LOCAL_FADE func_01E03530_b387
#include "dreamcast/fade_337.inc"
#undef DOTR_LOCAL_FADE
#pragma optimization_level reset

/* shape b213:01E00F90 (ShFx_Core01), 644 insns, 28 copies (-O2,p): update and draw spinning 2-D beams (0x50 bytes
   each): move, project, and draw each as two quads per half-turn, alpha and length fading in and out */

#define ABS_b213_01E00F90(x) ((x) >= 0.0f ? (x) : -(x))

typedef struct {
    f32 x, y, z, w;
} Vec_b213_01E00F90;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b213_01E00F90;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b213_01E00F90 p;
} Vtx_b213_01E00F90;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b213_01E00F90 v[4];
    u8 tail[0x20];
} Pkt_b213_01E00F90;

typedef struct {
    s32 id;
    u8 kind;
    u8 pad05[0x13];
} Tex_b213_01E00F90;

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
    Vec_b213_01E00F90 pos;
    Vec_b213_01E00F90 vel;
    Vec_b213_01E00F90 point;
} Beam_b213_01E00F90;

#pragma optimization_level 2

static s32 func_01E03A80_b387(void *p, s32 target, s32 count) {
    extern Tex_b213_01E00F90 D_01E05240_b387;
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
    Beam_b213_01E00F90 *o = p;
    s32 i;
    s32 h __attribute__((aligned(16)));
    s32 j;
    u8 k;
    u8 a;
    s32 s;
    f32 zd;
    f32 dx;
    f32 ady;
    f32 dy;
    f32 len;
    f32 r1;
    f32 w;
    f32 t;
    f32 m2[16];
    f32 m1[16];
    Vec_b213_01E00F90 pt;
    Tex_b213_01E00F90 tex;
    Xyz_b213_01E00F90 q;
    Pkt_b213_01E00F90 pkt __attribute__((aligned(8)));
    f32 dep;

    tex = D_01E05240_b387;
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
        a = o->a;
        s = a >> 3;
        if (o->life >= 8 || (o->flags & 0x40)) {
            pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = a;
        } else {
            pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = s * o->life;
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

#pragma optimization_level reset

/* shape b387:01E04490 (b387), 836 insns, 1 copy (-O2,p): the b387 module main (b586:01E04710's -O2 form): code >= 0
   clears the scene, takes both units and a joint; else counts the frame: 12 four spinning beams, a flare and the glow
   on the joint, 45 the fade, two flares and the glow at the target, 160 ends; frames 45..104 four comets, ten
   particles and a needle per frame, mirrored by the camera side; comets fall each frame; steps every effect; returns
   6 on frames 45..101, 1/2 on frames 35/102 */

typedef struct {
    u8 count;
    u8 pad1;
    u8 len;
    u8 mask;
    u8 mode;
    u8 follow;
    u8 joint;
    u8 pad7[0xD];
    f32 sx, sy, sz;
    Vec4f pos;
    f32 f70;
    f32 f74;
    u8 pad78[0x18];
    f32 f90;
    u8 pad94[0xC];
} Fx_b387_01E04490;

typedef struct {
    f32 x, y, z;
} Vec3_b387_01E04490;

typedef struct {
    s32 a;
    s32 dir;
    u8 pad8[0xC];
} Cam_b387_01E04490;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[4];
    u8 pad1C[0x10];
    Cam_b387_01E04490 cam;
    Fx_b387_01E04490 fx;
    s16 wv[2];
    Obj_b010_01E05740 glow;
    Obj_b035_01E00410 flear[0x20];
    Ray_b532_01E00080 ray[0x3C];
    Comet_b387_01E00410 lz[0x50];
    Vec3_b387_01E04490 vel[0x50];
    Part_b387_01E00410 pool[0xF0];
    Part_b010_01E04D20 part[0xFA];
    u8 pad8CF4[0x1590];
    Beam_b213_01E00F90 beam[4];
    u8 tbl[0x100];
    u8 padA4C4[0xC];
} Scene_b387_01E04490;

#pragma optimization_level 2

static s32 func_01E04490_b387(Scene_b387_01E04490 *g, s32 code) {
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


    s32 ot;
    Vec_b532_01E00080 v;
    Vec4f q[2];
    s32 i;
    s32 k;
    s32 j;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0xA4D0);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, &g->cam);
        for (i = 0; i < 2; i++) {
        }
        g->m[0] = func_001F5560(g->unitA, 4, 1);
        g->wv[0] = 2;
        g->wv[1] = 0x9A;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 0xC:
        for (i = 0; i < 4; i++) {
            func_00101AD0(&g->beam[i], 0x12, 0, 0xFF);
            g->beam[i].pad05[0] = 1;
            g->beam[i].pad05[1] = g->m[0];
            g->beam[i].flags = 0x80;
            switch (i) {
            case 0:
                g->beam[i].len = 1000.0f;
                g->beam[i].angle = 45.0f;
                g->beam[i].width = 20.0f;
                break;
            case 1:
            case 2:
            case 3:
                g->beam[i].len = 400.0f;
                g->beam[i].angle = 45.0f + 45.0f * i;
                g->beam[i].width = 15.0f;
                break;
            }
            g->beam[i].b2 = 0x80;
            g->beam[i].g2 = 0x80;
            g->beam[i].r2 = 0x80;
            g->beam[i].a = 0x30;
            g->beam[i].r = 0xC0;
            g->beam[i].g = 0x80;
            g->beam[i].b = 0x30;
            g->beam[i].spin = 6.0f;
        }
        func_00101AD0(&g->flear[0], 0x12, 0, 0xFF);
        g->flear[0].pad5[0] = 1;
        g->flear[0].pad5[1] = g->m[0];
        g->flear[0].flags = 0x81;
        g->flear[0].segs = 9;
        g->flear[0].radius = 180.0f;
        g->flear[0].grow = 10.0f;
        g->flear[0].ib = 0xC0;
        g->flear[0].ig = 0xC0;
        g->flear[0].ir = 0xC0;
        g->flear[0].r = 0x40;
        g->flear[0].g = 0x10;
        g->flear[0].b = 0x80;
        g->flear[0].alpha = 0xD0;
        g->flear[0].org.x = g->flear[0].org.y = g->flear[0].org.z = 0.0f;
        func_00101AD0(&g->fx, 0x12, 0, 0xFF);
        g->fx.follow = 1;
        g->fx.joint = g->m[0];
        g->fx.mode = 1;
        g->fx.sx = 1.8f;
        g->fx.sy = 1.8f;
        g->fx.sz = 1.6f;
        g->fx.f70 = 0.0f;
        g->fx.f74 = 40.0f;
        g->fx.f90 = 8.0f;
        break;
    case 0x2D:
        func_00101AD0(&g->glow, 0x10, 0, 0xFF);
        g->glow.flags = 1;
        for (i = 0; i < 2; i++) {
            func_00101AD0(&g->flear[i], 0x4E, 0, 0xFF);
            g->flear[i].pad5[0] = 0;
            g->flear[i].segs = 9;
            if (i != 0) {
                g->flear[i].flags = 3;
                g->flear[i].radius = 200.0f;
                g->flear[i].ir = g->flear[i].ig = g->flear[i].ib = g->flear[i].alpha = 0xC0;
            } else {
                g->flear[i].flags = 0x83;
                g->flear[i].radius = 800.0f;
                g->flear[i].ir = g->flear[i].ig = g->flear[i].ib = g->flear[i].alpha = 0xC0;
            }
            g->flear[i].r = 0x80;
            g->flear[i].g = 0x80;
            g->flear[i].b = 0x10;
            g->flear[i].grow = 0.0f;
            g->flear[i].width = 0.0f;
            g->flear[i].pos = *(V4_b035_01E00410 *)&v;
        }
        func_00101AD0(&g->fx, 0x4C, 0, 0xFF);
        g->fx.follow = 0;
        g->fx.mode = 8;
        g->fx.sx = 2.0f;
        g->fx.sy = 1.6f;
        g->fx.sz = 1.0f;
        g->fx.f70 = 0.0f;
        g->fx.f74 = 40.0f;
        g->fx.f90 = 6.0f;
        g->fx.pos = *(Vec4f *)&v;
        break;
    case 0xA0:
        return 8;
    }
    if (g->t >= 0x2D && g->t < 0x69) {
        for (i = 0; i < 4; i++) {
            k = func_00101C30(g->lz, 0x44, 0x50);
            if (k < 0) {
                continue;
            }
            func_00101AD0(&g->lz[k], 0x12, 0, 0xFF);
            g->lz[k].follow = 0;
            g->lz[k].flags = 4;
            g->lz[k].parts = g->pool;
            g->lz[k].type = 0xF0;
            g->lz[k].count = 4;
            g->lz[k].texid = 0;
            g->lz[k].page = 2;
            g->lz[k].frame = 5;
            g->lz[k].frame2 = 5;
            g->lz[k].r = 0xB0;
            g->lz[k].g = 0xE0;
            g->lz[k].b = 0x80;
            g->lz[k].a = 0xC0;
            g->lz[k].size = 30.0f;
            g->lz[k].width = 30.0f;
            for (j = 0; j < g->lz[k].count + 1; j++) {
                g->lz[k].slot[j] = -1;
            }
            func_001F5620(g->unitA, g->m[3], &q[0]);
            g->lz[k].pos[0] = v.x;
            g->lz[k].pos[1] = v.y;
            g->lz[k].pos[2] = v.z;
            g->vel[k].x = (f32)((func_0019A5C8() >> 4) % 300 - 150) / 100.0f;
            g->vel[k].y = 0.4f + (f32)((func_0019A5C8() >> 4) % 200 - 100) / 100.0f;
            g->vel[k].z = (f32)((func_0019A5C8() >> 4) % 400 - 200) / 100.0f;
            if (g->cam.dir != 0x8000) {
                g->vel[k].z *= -1.0f;
            }
        }
        for (i = 0; i < 10; i++) {
            k = func_00101C30(g->part, 0x44, 0xFA);
            if (k < 0) {
                continue;
            }
            func_00101AD0(&g->part[k], 0x18, func_0019A5C8() >> 4 & 7, 0xFF);
            g->part[k].flags = 0x40;
            g->part[k].tex = 0;
            g->part[k].bB = 2;
            g->part[k].anim = 0;
            g->part[k].frame = func_0019A5C8() >> 4 & 3;
            g->part[k].b = 0x80;
            g->part[k].g = 0xC0;
            g->part[k].r = 0xC0;
            g->part[k].a = 0xC0;
            g->part[k].size = 60.0f;
            g->part[k].grow = -0.5f;
            g->part[k].grav = -0.08f;
            g->part[k].floor = 0.0f;
            g->part[k].pos[0] = v.x;
            g->part[k].pos[1] = v.y;
            g->part[k].pos[2] = v.z;
            g->part[k].vel[0] = (f32)((func_0019A5C8() >> 4) % 200 - 100) / 100.0f;
            g->part[k].vel[1] = 0.4f + (f32)((func_0019A5C8() >> 4) % 100 - 50) / 100.0f;
            g->part[k].vel[2] = (f32)((func_0019A5C8() >> 4) % 200 - 100) / 100.0f;
            if (g->cam.dir != 0x8000) {
                g->part[k].vel[2] *= -1.0f;
            }
        }
        k = func_00101C30(g->ray, 0x68, 0x3C);
        if (k >= 0) {
            func_00101AD0(&g->ray[k], 0x14, 0, 0xFF);
            g->ray[k].flags = 5;
            g->ray[k].size = 2.5f;
            g->ray[k].width = 40.0f;
            g->ray[k].segments = 8;
            g->ray[k].pad05[0] = 0;
            g->ray[k].texkind = 0;
            g->ray[k].texpage = 2;
            g->ray[k].texmode = 6;
            g->ray[k].index = func_0019A5C8() >> 4;
            g->ray[k].table = g->tbl;
            g->ray[k].radius = 1.0f;
            g->ray[k].r0 = g->ray[k].g0 = g->ray[k].b0 = g->ray[k].r1 = g->ray[k].g1 = g->ray[k].b1 = 0x80;
            g->ray[k].a0 = 0x10;
            g->ray[k].a1 = 0x80;
            g->ray[k].spin[2] = func_0019A5C8() >> 4 & 0x3FF;
            if (g->cam.dir != 0x8000) {
                g->ray[k].spin[2] = -g->ray[k].spin[2];
            }
            g->ray[k].pos = v;
        }
    }
    for (i = 0; i < 0x50; i++) {
        if (g->lz[i].life > 0) {
            g->vel[i].y -= 0.09f;
            g->lz[i].pos[0] += g->vel[i].x;
            g->lz[i].pos[1] += g->vel[i].y;
            g->lz[i].pos[2] += g->vel[i].z;
        }
    }
    func_01E00080_b387((Obj_b010_01E00080 *)&g->fx);
    dotr_blackout_frame16(g->wv, g->t);
    func_01E03530_b387(&g->glow, ot);
    func_01E00410_b387(g->lz, ot, 0x50);
    func_01E01400_b387(g->flear, ot, 5);
    func_01E01F80_b387(g->ray, ot, 0x3C);
    func_01E02B10_b387(g->part, ot, 0xFA);
    func_01E03A80_b387(g->beam, ot, 4);
    if (g->t >= 0x2D && g->t < 0x66) {
        return 6;
    }
    switch (g->t) {
    case 0x23:
        return 1;
    case 0x66:
        return 2;
    }
    return 0;
}
#pragma optimization_level reset
