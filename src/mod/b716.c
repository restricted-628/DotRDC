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

static void func_01E00080_b716(Fx_b005_01E00080 *o) {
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

static s32 func_01E003A0_b716(Obj_b051_01E003A0 *obj, s32 tex, s32 n) {
    extern Tex_b051_01E003A0 D_01E07600_b716;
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
    t = D_01E07600_b716;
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

extern Tex_b040_01E03E90 D_01E07620_b716;

static s32 func_01E00DF0_b716(Beam_b040_01E03E90 *o, s32 target, s32 count) {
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

    tex = D_01E07620_b716;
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

/* shape b285:01E003A0 (ShFx_Blade), 1096 insns, 11 copies (-O3,p): ShFx_Blade variant, -O3 build of b091:01E00410's
   source; the glow quad's alpha as an if/else, divided by segs at each use */

typedef struct Pool_b285_01E003A0 {
    u8 kind;
    u8 pad1[3];
    f32 x, y, z;
} Pool_b285_01E003A0;

typedef struct Spl_b285_01E003A0 {
    s32 n;
    f32 x[8];
    f32 y[8];
    f32 z[8];
    Vec4f out[28];
} Spl_b285_01E003A0;

typedef struct Rib_b285_01E003A0 {
    u8 kind;
    u8 pad1[3];
    u8 flags;
    u8 b5;
    u8 b6;
    u8 pad7;
    Pool_b285_01E003A0 *pool;
    s16 idx[2][9];
    u8 slot;
    u8 count;
    u8 selA;
    u8 selB;
    u8 type;
    u8 pad35;
    s16 vset;
    f32 t1;
    f32 t2;
    f32 width;
    u8 b1, g1, r1, a1;
    u8 b2, g2, r2, a2;
    u8 b3, g3, r3, a3;
    f32 dx;
    f32 dy;
    u8 pad58[8];
} Rib_b285_01E003A0;

typedef struct Uvs_b285_01E003A0 {
    s32 kind;
    u8 tex;
    u8 b5;
    u16 pad6;
    s32 u0, v0, u1, v1;
} Uvs_b285_01E003A0;

typedef struct Tbl_b285_01E003A0 {
    Uvs_b285_01E003A0 v[3];
} Tbl_b285_01E003A0;

typedef struct Xyz_b285_01E003A0 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Xyz_b285_01E003A0;

typedef struct Vtx_b285_01E003A0 {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b285_01E003A0 xyz;
} Vtx_b285_01E003A0;

typedef struct Pk_b285_01E003A0 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Vtx_b285_01E003A0 v[4];
    u64 pad70[3];
    u64 b0 : 2;
    u64 abe : 2;
    u64 b4 : 20;
    u64 fix : 10;
    u64 ref : 10;
    u64 b44 : 20;
} Pk_b285_01E003A0;

#pragma optimization_level 3

static s32 func_01E016F0_b716(Rib_b285_01E003A0 *arg0, s32 id, s32 n) {
    extern s32 func_00101AF0(void *timerIn);
    extern void func_0020EB40(void *out);
    extern void func_00101BA0(void *, void *);
    extern s32 func_00101C30(void *base, s32 size, s32 count);

    extern s32 func_00102550(void *effect);
    extern s32 func_00202BF0(s32 category, s32 id);
    extern s32 func_00205440(void *point, void *matrix, void *out, f32 *outW);
    extern s32 func_00101600(void *vertex);

    extern void func_002075F0(void *, s32, s32);
    Rib_b285_01E003A0 *rib = arg0;
    Pool_b285_01E003A0 *pool = arg0->pool;
    Pool_b285_01E003A0 *pt;
    s32 i __attribute__((aligned(16)));
    s32 j;
    s32 k;
    s32 idx;
    s32 tex0 __attribute__((aligned(16)));
    s32 tex1 __attribute__((aligned(16)));
    s32 tex2 __attribute__((aligned(16)));
    s32 segs __attribute__((aligned(16)));
    s32 cnt __attribute__((aligned(16)));
    f32 a;
    f32 h0;
    f32 h1;
    f32 m[4][4];
    Spl_b285_01E003A0 spl[2];
    Vec4f pos[2];
    Vec4f v[5];
    Vec4f q[2];
    Xyz_b285_01E003A0 s[2];
    f32 depth[4];
    extern Tbl_b285_01E003A0 D_01E07640_b716;
    Tbl_b285_01E003A0 tbl = D_01E07640_b716;
    extern Uvs_b285_01E003A0 D_01E07690_b716;
    Uvs_b285_01E003A0 tbl1 = D_01E07690_b716;
    extern Uvs_b285_01E003A0 D_01E076B0_b716;
    Uvs_b285_01E003A0 tbl2 = D_01E076B0_b716;
    Uvs_b285_01E003A0 uvs;
    Pk_b285_01E003A0 pk;

    for (i = 0; i < n; i++) {
        if (i != 0) {
            rib++;
        }
        if (func_00101AF0(rib) == 0) {
            continue;
        }
        func_0020EB40(m);
        rib->b5 = 1;
        rib->b6 = rib->selA;
        func_00101BA0(rib, &pos[0]);
        rib->b6 = rib->selB;
        func_00101BA0(rib, &pos[1]);
        for (j = 0; j < 2; j++) {
            for (k = rib->count; k > 0; k--) {
                if (rib->idx[j][k - 1] >= 0) {
                    pt = &pool[rib->idx[j][k - 1]];
                    pt->kind = rib->kind;
                }
                rib->idx[j][k] = rib->idx[j][k - 1];
            }
            if (rib->idx[j][rib->count] >= 0) {
                pt = &pool[rib->idx[j][rib->count]];
                pt->kind = 0;
                rib->idx[j][rib->count] = -1;
            }
        }
        if (rib->kind == 0) {
            continue;
        }
        idx = func_00101C30(pool, 0x10, rib->slot);
        if (idx >= 0) {
            rib->idx[0][0] = idx;
            pt = &pool[rib->idx[0][0]];
            func_00101B40(pt, rib->kind, 0);
            pt->x = pos[0].x;
            pt->y = pos[0].y;
            pt->z = pos[0].z;
        } else {
            rib->idx[0][0] = -1;
        }
        idx = func_00101C30(pool, 0x10, rib->slot);
        if (idx >= 0) {
            rib->idx[1][0] = idx;
            pt = &pool[rib->idx[1][0]];
            func_00101B40(pt, rib->kind, 0);
            pt->x = pos[1].x;
            pt->y = pos[1].y;
            pt->z = pos[1].z;
        } else {
            rib->idx[1][0] = -1;
        }
        for (j = 0; j < 2; j++) {
            spl[j].n = 0;
            for (k = 0; k < rib->count; k++) {
                if (rib->idx[j][k] >= 0) {
                    pt = &pool[rib->idx[j][k]];
                    spl[j].x[spl[j].n] = pt->x;
                    spl[j].y[spl[j].n] = pt->y;
                    spl[j].z[spl[j].n] = pt->z;
                    spl[j].n++;
                }
            }
        }
        if (spl[0].n != spl[1].n || func_00102550(&spl[0]) == 0 || func_00102550(&spl[1]) == 0) {
            continue;
        }
        segs = (spl[0].n - 1) * 4;
        tex0 = dotr_b_sheet(tbl.v[rib->type].kind, tbl.v[rib->type].tex);
        tex1 = dotr_b_sheet(tbl1.kind, tbl1.tex);
        tex2 = dotr_b_sheet(tbl2.kind, tbl2.tex);
        dotr_mesh_begin(&pk, DOTR_MESH_LIT);
        for (k = 0; k < segs - 1; k++) {
            v[0].x = spl[1].out[k].x + rib->t1 * (spl[0].out[k].x - spl[1].out[k].x);
            v[0].y = spl[1].out[k].y + rib->t1 * (spl[0].out[k].y - spl[1].out[k].y);
            v[0].z = spl[1].out[k].z + rib->t1 * (spl[0].out[k].z - spl[1].out[k].z);
            v[1].x = spl[1].out[k + 1].x + rib->t1 * (spl[0].out[k + 1].x - spl[1].out[k + 1].x);
            v[1].y = spl[1].out[k + 1].y + rib->t1 * (spl[0].out[k + 1].y - spl[1].out[k + 1].y);
            v[1].z = spl[1].out[k + 1].z + rib->t1 * (spl[0].out[k + 1].z - spl[1].out[k + 1].z);
            v[2] = spl[1].out[k];
            v[3] = spl[1].out[k + 1];
            v[4].x = v[0].x + rib->t2 * (v[1].x - v[0].x);
            v[4].y = v[0].y + rib->t2 * (v[1].y - v[0].y);
            v[4].z = v[0].z + rib->t2 * (v[1].z - v[0].z);
            while (rib->flags & 1) {
                pk.v[0].r = pk.v[1].r = rib->r1;
                pk.v[2].r = pk.v[3].r = rib->r2;
                pk.v[0].g = pk.v[1].g = rib->g1;
                pk.v[2].g = pk.v[3].g = rib->g2;
                pk.v[0].b = pk.v[1].b = rib->b1;
                pk.v[2].b = pk.v[3].b = rib->b2;
                pk.v[0].q = pk.v[1].q = pk.v[2].q = pk.v[3].q = 1.0f;
                uvs = tbl.v[rib->type];
                if (rib->type != 0 && rib->vset != 0) {
                    uvs.v1 = rib->vset;
                }
                dotr_b_mesh_tile(&pk, &uvs, (unsigned)(tex0));
                a = (rib->kind < 8 ? (f32)rib->kind * (f32)(u32)rib->a1 / 8.0f : (f32)(u32)rib->a1) / (f32)segs;
                pk.v[2].a = pk.v[3].a = 0;
                pk.v[0].a = (u32)(a * (f32)(segs - k));
                pk.v[1].a = (u32)(a * (f32)(segs - k - 1));
                dotr_b_mesh_ribbon(v, m, &pk);
                break;
            }
            cnt = 0;
            if (rib->flags & 2) {
                cnt = 1;
            }
            if (rib->flags & 4) {
                cnt = 3;
            }
            for (j = 0; j < cnt; j++) {
                q[0] = v[0];
                if (rib->flags & 8) {
                    q[1] = v[4];
                } else {
                    q[1] = v[1];
                }
                switch (j) {
                case 1:
                    q[0].x += rib->dx;
                    q[0].y += rib->dy;
                    q[1].x += rib->dx;
                    q[1].y += rib->dy;
                    break;
                case 2:
                    q[0].x -= rib->dx;
                    q[0].y -= rib->dy;
                    q[1].x -= rib->dx;
                    q[1].y -= rib->dy;
                    break;
                }
                dotr_mesh_center_t edge[2];
                if (!dotr_b_mesh_center(&q[0], m, edge) ||
                    !dotr_b_mesh_center(&q[1], m, edge + 1)) continue;
                h0 = h1 = rib->width * 16.0f * edge[0].q;
                if (rib->flags & 8) {
                    h1 = 0.0f;
                    dotr_b_mesh_tile(&pk, &tbl2, (unsigned)(tex2));
                } else {
                    dotr_b_mesh_tile(&pk, &tbl1, (unsigned)tex1);
                }
                pk.v[0].r = pk.v[2].r = pk.v[1].r = pk.v[3].r = rib->r3;
                pk.v[0].g = pk.v[2].g = pk.v[1].g = pk.v[3].g = rib->g3;
                pk.v[0].b = pk.v[2].b = pk.v[1].b = pk.v[3].b = rib->b3;
                pk.v[0].q = pk.v[1].q = pk.v[2].q = pk.v[3].q = 1.0f;
                if (rib->kind < 8) {
                    a = (f32)rib->kind * (f32)(u32)rib->a3 / 8.0f;
                } else {
                    a = (f32)(u32)rib->a3;
                }
                pk.v[0].a = pk.v[1].a = (u32)(a / (f32)segs * (f32)(segs - k));
                pk.v[2].a = pk.v[3].a = (u32)(a / (f32)segs * (f32)(segs - k - 1));
                if (k == 0) {
                    pk.v[0].a = pk.v[1].a = 0;
                }
                dotr_b_mesh_cross(edge, h0, h1, &pk);
            }
        }
    }
    return 1;
}
#pragma optimization_level reset

/* shape b405:01E03430 (ShFx_Redeye), 669 insns, 3 copies: red-eye streak (b444:01E03C10's ShFx_Redeye2 form, no
   segment cap): tracks the emitter's trail points in a pool, fits a spline and draws the strip, the first segment as
   one quad from template 0, the rest as two quads from template 1 joining the previous point */

typedef struct {
    f32 x, y, z;
} Vec3_b405_01E03430;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b405_01E03430;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b405_01E03430 xyz;
} Vtx_b405_01E03430;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b405_01E03430 v[4];
    u8 tail[0x20];
} Pkt_b405_01E03430;

typedef struct {
    s32 k0, k1;
    s32 u, w, v, h;
} Tex_b405_01E03430;

typedef struct {
    Tex_b405_01E03430 v[2];
} Tmpl_b405_01E03430;

typedef struct {
    u8 life;
    u8 pad1[3];
    f32 x;
    f32 y;
    f32 z;
} Rec_b405_01E03430;

typedef struct {
    s32 n;
    f32 x[8];
    f32 y[8];
    f32 z[8];
    Vec4f pts[28];
    u8 pad[0xC];
} Spl_b405_01E03430;

typedef struct {
    u8 life;
    u8 pad1[4];
    u8 on;
    u8 sel;
    u8 pad7;
    Rec_b405_01E03430 *pool;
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
    Vec3_b405_01E03430 off;
    u8 pad44[4];
} Emit_b405_01E03430;

static s32 func_01E02810_b716(void *arg0, s32 ot, s32 n) {
    dotr_mesh_span_t view_pkt;
    extern void func_00101BA0(void *, void *);
    extern s32 func_00205440(void *, void *, void *, f32 *);

    extern s32 func_00101C30(void *, s32, s32);

    Emit_b405_01E03430 *e = arg0;
    Rec_b405_01E03430 *pool = e->pool;
    f32 mat[16];
    Spl_b405_01E03430 spl;
    Vec4f pos;
    extern Tmpl_b405_01E03430 D_01E076D0_b716;
    Tmpl_b405_01E03430 tmpl = D_01E076D0_b716;
    Vec4f pos2;
    Vec4f dir;
    Vec4f cam;
    Xyz_b405_01E03430 scr;
    Pkt_b405_01E03430 pkt __attribute__((aligned(8)));
    f32 depth;
    s32 i;
    s32 idx;
    s32 k;
    void *tex;
    s32 m;
    Rec_b405_01E03430 *r;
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
            if (k == 0) {
                dotr_b_mesh_tile(&pkt, &tmpl.v[0], (unsigned)tex);
                view_pkt.v[0][0] = view_pkt.v[2][0] = (spl.pts[k].x - hw) * 0.0625f;
                view_pkt.v[1][0] = view_pkt.v[3][0] = (spl.pts[k].x + hw) * 0.0625f;
                view_pkt.v[0][1] = view_pkt.v[1][1] = (spl.pts[k].y - hw) * 0.0625f;
                view_pkt.v[2][1] = view_pkt.v[3][1] = (spl.pts[k].y + hw) * 0.0625f;
                pkt.v[0].a = pkt.v[1].a = pkt.v[2].a = pkt.v[3].a = (u32)(as * (f32)(m - k));
                dotr_b_mesh_submit(&view_pkt, &pkt, 0);
            } else {
                dotr_b_mesh_tile(&pkt, &tmpl.v[1], (unsigned)tex);
                pkt.v[0].a = pkt.v[2].a = (u32)(as * (f32)(m - k));
                pkt.v[1].a = pkt.v[3].a = (u32)(as * (f32)(m - k - 1));
                view_pkt.v[0][1] = (scr.y - hw) * 0.0625f;
                view_pkt.v[2][1] = (scr.y + hw) * 0.0625f;
                view_pkt.v[1][1] = (spl.pts[k].y - hw) * 0.0625f;
                view_pkt.v[3][1] = (spl.pts[k].y + hw) * 0.0625f;
                view_pkt.v[0][0] = view_pkt.v[2][0] = (scr.x) * 0.0625f;
                view_pkt.v[1][0] = view_pkt.v[3][0] = (s32)spl.pts[k].x * 0.0625f;
                dotr_b_mesh_submit(&view_pkt, &pkt, 0);
                view_pkt.v[0][0] = (scr.x - hw) * 0.0625f;
                view_pkt.v[2][0] = (scr.x + hw) * 0.0625f;
                view_pkt.v[1][0] = (spl.pts[k].x - hw) * 0.0625f;
                view_pkt.v[3][0] = (spl.pts[k].x + hw) * 0.0625f;
                view_pkt.v[0][1] = view_pkt.v[2][1] = (scr.y) * 0.0625f;
                view_pkt.v[1][1] = view_pkt.v[3][1] = (s32)spl.pts[k].y * 0.0625f;
                dotr_b_mesh_submit(&view_pkt, &pkt, 0);
            }
            scr.x = (u32)spl.pts[k].x;
            scr.y = (u32)spl.pts[k].y;
        }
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

static s32 func_01E03290_b716(Afx_b172_01E012E0 *arg0, s32 ot, s32 n) {
    _Static_assert(sizeof(*arg0) == 0x38 && __builtin_offsetof(__typeof__(*arg0), pos) == 0x18,
                   "Afx04 work record");
    (void)ot;
    return dotr_battle_flare_draw(arg0, n);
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


static s32 func_01E040A0_b716(Rib_b029_01E02B80 *arg0, s32 id, s32 n) {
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
    extern Uvs_b029_01E02B80 D_01E07700_b716;
    Uvs_b029_01E02B80 tbl = D_01E07700_b716;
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
        dotr_b_mesh_tile(&pk, &uvs, (unsigned)tex);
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

static s32 func_01E04B80_b716(void *arg0, s32 ot, s32 n) {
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

#define DOTR_LOCAL_FADE func_01E05490_b716
#include "dreamcast/fade_310.inc"
#undef DOTR_LOCAL_FADE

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
static s32 func_01E05970_b716(void *arg0, s32 ot, s32 n) {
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

/* shape b716:01E060B0 (b716_vecFlear), 154 insns, 1 copy: between frames lo and hi of its counter, lays four points
   from joint C toward the middle of joints A and B (quarter steps); on frame lo it also sets up the four 0x4C-byte
   particles at +0x672C; each frame the particles get the points and an alpha of 0xC0 on odd frames, 0x70 on even ones
   (conditional_move off) */

typedef struct {
    u8 b0[4];
    u8 b4;
    u8 b5;
    u8 pad6;
    u8 b7;
    u8 c8[3];
    u8 padB;
    u8 cC[3];
    u8 alpha;
    f32 f10;
    f32 f14;
    f32 f18;
    Vec4f pos;
    u8 pad2C[0x10];
    s32 w3C;
    s32 w40;
    s32 w44;
    u8 pad48[4];
} Part_b716_01E060B0;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 skel;
    u8 pad8[0x14];
    s32 ja;
    s32 jb;
    u8 pad24[4];
    s32 jc;
    u8 pad2C[0x6700];
    Part_b716_01E060B0 p[4];
} Fx_b716_01E060B0;

#pragma conditional_move off

static void func_01E060B0_b716(Fx_b716_01E060B0 *o, s32 lo, s32 hi) {
    extern s32 func_001F5620(s32, s32, void *);

    f32 a[4];
    f32 b[4];
    f32 dx;
    f32 dy;
    f32 dz;
    f32 f;
    s32 i;

    if (o->t < lo || o->t > hi) {
        return;
    }
    func_001F5620(o->skel, o->ja, a);
    func_001F5620(o->skel, o->jb, b);
    a[0] = (a[0] + b[0]) / 2.0f;
    a[1] = (a[1] + b[1]) / 2.0f;
    a[2] = (a[2] + b[2]) / 2.0f;
    func_001F5620(o->skel, o->jc, b);
    dx = (a[0] - b[0]) / 4.0f;
    dy = (a[1] - b[1]) / 4.0f;
    dz = (a[2] - b[2]) / 4.0f;
    for (i = 0; i < 4; i++) {
        a[0] = b[0] + dx * (f = i);
        a[1] = b[1] + dy * f;
        a[2] = b[2] + dz * f;
        if (o->t == lo) {
            func_00101AD0(&o->p[i], hi - lo, 0, 0xFF);
            o->p[i].b5 = 0;
            o->p[i].b4 = 0x81;
            o->p[i].b7 = 4;
            o->p[i].f10 = 180.0f;
            o->p[i].f14 = 0.0f;
            o->p[i].f18 = 10.0f;
            o->p[i].cC[0] = 0xC0;
            o->p[i].cC[1] = 0xC0;
            o->p[i].cC[2] = 0xC0;
            o->p[i].c8[2] = 0x80;
            o->p[i].c8[1] = 0x80;
            o->p[i].c8[0] = 0x10;
            o->p[i].w44 = 0;
            o->p[i].w40 = 0;
            o->p[i].w3C = 0;
        }
        if (o->t & 1) {
            o->p[i].alpha = 0xC0;
        } else {
            o->p[i].alpha = 0x70;
        }
        o->p[i].pos = *(Vec4f *)a;
    }
}

#pragma conditional_move reset

/* shape b716:01E06320 (b716), 1191 insns, 1 copy: b716 scene manager (b405:01E047B0's -O4 form, written from the
   asm): setup clears the scene, takes both units and eight joints; frame 8 arms two red-eye streaks, 9 a beam on each
   live one, 30 36 sparks in a ring around a joint, 32 the emitter, 83 four blades, 99 the fade, 32 rings, a flear, a
   ribbon, 200 sparks and the emitter, 109 the flare, 180 ends; frames 56..97 spray 8 sparks from joint 0; steps every
   effect, re-takes the joints on frame 31; returns 6 on 99..139, 1/2 on 89/140 */

typedef struct Cam_b716_01E06320 {
    s32 a;
    s32 dir;
    u8 pad8[0xC];
} Cam_b716_01E06320;

typedef struct Emit_b716_01E06320 {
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
} Emit_b716_01E06320;

typedef struct Wv_b716_01E06320 {
    s16 a;
    s16 b;
} Wv_b716_01E06320;

typedef struct Col_b716_01E06320 {
    u8 b, g, r, a;
} Col_b716_01E06320;

typedef struct Ring_b716_01E06320 {
    u8 life;
    u8 pad1[3];
    u8 flags;
    u8 on;
    u8 pad6;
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
    Col_b716_01E06320 c0;
    Col_b716_01E06320 c1;
    Vec4f pos;
    s32 rot[4];
    s32 drot[3];
    u8 pad58[4];
} Ring_b716_01E06320;

typedef struct Rib_b716_01E06320 {
    u8 age;
    u8 b1;
    u8 life;
    u8 b3;
    u8 flags;
    u8 on;
    u8 pad6[2];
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
} Rib_b716_01E06320;

typedef struct Gus_b716_01E06320 {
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
} Gus_b716_01E06320;

typedef struct Fade_b716_01E06320 {
    u8 cur;
    u8 pad1;
    u8 max;
    u8 pad3;
    u8 flags;
    u8 pad5[3];
} Fade_b716_01E06320;

typedef struct Afx_b716_01E06320 {
    u8 life;
    u8 pad1;
    u8 span;
    u8 pad3;
    u8 flags;
    u8 on;
    u8 sel;
    u8 pad7;
    u8 scale;
    u8 blend;
    u8 mask;
    u8 len;
    s32 obj;
    u8 b2, g2, r2, a2;
    u8 b, g, r, a;
    u8 pad18[0x20];
} Afx_b716_01E06320;

typedef struct Flear_b716_01E06320 {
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
    f32 ox, oy, oz, ow;
} Flear_b716_01E06320;

typedef struct Beam_b716_01E06320 {
    u8 life;
    u8 pad01;
    u8 total;
    u8 pad03;
    u8 flags;
    u8 on;
    u8 sel;
    u8 pad07;
    u8 b, g, r;
    u8 pad0B;
    u8 b2, g2, r2, a;
    f32 len;
    f32 width;
    f32 angle;
    f32 spin;
    Vec4f pos;
    Vec4f vel;
    f32 px, py, pz, pw;
} Beam_b716_01E06320;

typedef struct Blade_b716_01E06320 {
    u8 kind;
    u8 pad1[3];
    u8 flags;
    u8 b5;
    u8 b6;
    u8 pad7;
    void *pool;
    s16 idx[2][9];
    u8 slot;
    u8 count;
    u8 selA;
    u8 selB;
    u8 type;
    u8 pad35;
    s16 vset;
    f32 t1;
    f32 t2;
    f32 width;
    u8 b1, g1, r1, a1;
    u8 b2, g2, r2, a2;
    u8 b3, g3, r3, a3;
    f32 dx;
    f32 dy;
    u8 pad58[8];
} Blade_b716_01E06320;

typedef struct Red_b716_01E06320 {
    u8 life;
    u8 pad1[4];
    u8 on;
    u8 sel;
    u8 pad7;
    void *pool;
    s16 ids[9];
    u8 kind;
    u8 n;
    u8 texid;
    u8 sel0;
    u8 sel1;
    u8 pad23[5];
    f32 th;
    f32 width;
    f32 depth;
    u8 b, g, r, a;
    f32 dir;
    f32 f3C;
    f32 f40;
    u8 pad44[4];
} Red_b716_01E06320;

typedef struct Scene_b716_01E06320 {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[8];
    Cam_b716_01E06320 cam;
    Emit_b716_01E06320 emit;
    Wv_b716_01E06320 wv;
    Ring_b716_01E06320 ring[0x20];
    Rib_b716_01E06320 rib[0x3C];
    Gus_b716_01E06320 gus[0xFA];
    Fade_b716_01E06320 fade;
    Afx_b716_01E06320 afx;
    Flear_b716_01E06320 flear[6];
    u8 pad68F4[0x4C];
    Beam_b716_01E06320 beam[2];
    Blade_b716_01E06320 blade[4];
    Red_b716_01E06320 red[2];
    u8 pool[0x500];
    u8 tbl[0x100];
} Scene_b716_01E06320;

static s32 func_01E06320_b716(Scene_b716_01E06320 *g, s32 code) {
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

    extern f32 func_001A6898(f32);
    extern f32 func_001A6A88(f32);

    s32 ot;
    Vec4f v;
    Vec4f w;
    f32 a;
    f32 b;
    f32 c;
    s32 i;
    s32 k;
    s32 j;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x71F0);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, &g->cam);
        for (k = 0; k < 4; k++) {
        }
        g->m[0] = func_001F5560(g->unitA, 0x33, 1);
        g->m[1] = func_001F5560(g->unitA, 0x3B, 0);
        g->m[2] = func_001F5560(g->unitA, 0x3E, 0);
        g->m[3] = func_001F5560(g->unitA, 0x12, 0);
        g->m[4] = func_001F5560(g->unitA, 0x13, 0);
        g->m[5] = func_001F5560(g->unitA, 0x14, 0);
        g->m[6] = func_001F5560(g->unitA, 0x15, 0);
        g->m[7] = func_001F5560(g->unitA, 0x55, 0);
        g->wv.a = 2;
        g->wv.b = 0xAE;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 0x8:
        for (i = 0; i < 2; i++) {
            func_00101AD0(&g->red[i], 0xC8, 0, 0xFF);
            g->red[i].on = 1;
            if (i == 0) {
                g->red[i].sel0 = g->m[1];
                g->red[i].sel1 = g->m[0];
            } else {
                g->red[i].sel0 = g->m[2];
                g->red[i].sel1 = g->m[0];
            }
            g->red[i].pool = g->pool;
            g->red[i].kind = 0x50;
            g->red[i].n = 4;
            g->red[i].texid = 0;
            g->red[i].width = 30.0f;
            g->red[i].th = 0.57f;
            g->red[i].r = g->red[i].g = g->red[i].b = 0x80;
            g->red[i].a = 0x60;
            for (k = 0; k < g->red[i].n + 1; k++) {
                g->red[i].ids[k] = -1;
            }
            g->red[i].f3C = 1.0f;
            if (g->cam.dir == 0x8000) {
                g->red[i].f40 = -0.4f;
            } else {
                g->red[i].f40 = 0.4f;
            }
            g->red[i].depth = -1.0f;
        }
        break;
    case 0x9:
        for (i = 0; i < 2; i++) {
            if (g->red[i].depth != -1.0f) {
                func_00101AD0(&g->beam[i], 0x10, 0, 0xFF);
                g->beam[i].on = 1;
                g->beam[i].sel = g->m[i + 1];
                g->beam[i].flags = 0x80;
                g->beam[i].len = 300.0f;
                g->beam[i].width = 4.0f;
                g->beam[i].a = g->beam[i].r2 = g->beam[i].g2 = g->beam[i].b2 = 0x80;
                g->beam[i].r = 0x80;
                g->beam[i].g = 0;
                g->beam[i].b = 0x10;
                g->beam[i].angle = 90.0f;
                g->beam[i].spin = 0.0f;
                g->beam[i].py = 1.0f;
                if (g->cam.dir == 0x8000) {
                    g->beam[i].pz = -0.4f;
                } else {
                    g->beam[i].pz = 0.4f;
                }
            }
        }
        break;
    case 0x1E:
        func_001F5620(g->unitA, g->m[7], &w);
        for (i = 0; i < 0x24; i++) {
            k = func_00101C30(g->gus, 0x44, 0xFA);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x28, func_0019A5C8() >> 4 & 0xF, 0xFF);
                g->gus[k].flags = (func_0019A5C8() >> 4 & 3) << 4;
                g->gus[k].texkind = 3;
                g->gus[k].page = 1;
                g->gus[k].texmode = 5;
                g->gus[k].mode = func_0019A5C8() >> 4 & 3;
                g->gus[k].r = g->gus[k].g = g->gus[k].b = 0x80;
                g->gus[k].a = 0x50;
                g->gus[k].size = 10.0f + (f32)((func_0019A5C8() >> 4) % 3 * 200 - 300) / 100.0f;
                g->gus[k].grow = 15.0f + (f32)((func_0019A5C8() >> 4) % 3 * 200 - 300) / 100.0f;
                g->gus[k].gravity = -0.02f;
                g->gus[k].floor = w.y;
                g->gus[k].px = w.x;
                g->gus[k].py = w.y;
                g->gus[k].pz = w.z;
                a = 10.0f * i;
                b = 0.5f + (f32)((func_0019A5C8() >> 4) % 80 - 40) / 100.0f;
                a = 3.1415927f * a / 180.0f;
                g->gus[k].vx = b * func_001A6898(a);
                g->gus[k].vz = b * func_001A6A88(a);
                g->gus[k].vy = 0.4f;
            }
        }
        break;
    case 0x20:
        func_00101AD0(&g->emit, 0x43, 0, 0xFF);
        g->emit.on = 1;
        g->emit.sel = g->m[7];
        g->emit.kind = 4;
        g->emit.f14 = 1.5f;
        g->emit.f18 = 1.5f;
        g->emit.f1C = 1.0f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 80.0f;
        g->emit.f50 = 4.0f;
        break;
    case 0x53:
        for (j = 0; j < 4; j++) {
            func_00101AD0(&g->blade[j], 0x18, 0, 0xFF);
            g->blade[j].flags = 3;
            g->blade[j].pool = g->pool;
            g->blade[j].slot = 0x50;
            g->blade[j].count = 8;
            g->blade[j].selA = g->m[j + 3];
            g->blade[j].selB = g->m[7];
            g->blade[j].t1 = 1.0f;
            g->blade[j].width = 50.0f;
            g->blade[j].type = 0;
            g->blade[j].a1 = g->blade[j].r1 = g->blade[j].g1 = g->blade[j].b1 = 0x80;
            g->blade[j].g2 = 0x40;
            g->blade[j].r2 = 0x40;
            g->blade[j].b2 = 0x10;
            g->blade[j].g3 = 0x40;
            g->blade[j].r3 = 0x40;
            g->blade[j].b3 = 0x10;
            g->blade[j].a3 = 0x40;
            for (k = 0; k < g->blade[j].count + 1; k++) {
                g->blade[j].idx[0][k] = g->blade[j].idx[1][k] = -1;
            }
        }
        break;
    case 0x63:
        func_00101AD0(&g->fade, 0xC, 0, 0xFF);
        g->fade.flags = 1;
        for (i = 0; i < 0x20; i++) {
            k = func_00101C30(g->ring, 0x5C, 0x20);
            if (k >= 0) {
                func_00101AD0(&g->ring[k], 0x20, func_0019A5C8() >> 4 & 0xF, 0xFF);
                g->ring[k].on = 0;
                g->ring[k].seg = 0x24;
                g->ring[k].mode = 2;
                g->ring[k].texid = 1;
                g->ring[k].sub = 2;
                g->ring[k].bA = 0;
                g->ring[k].bB = 4;
                g->ring[k].radius[0] = 3.0f + (f32)((func_0019A5C8() >> 4) % 190 - 95) / 100.0f;
                g->ring[k].radius[1] = 0.0f;
                g->ring[k].c1.a = g->ring[k].c0.a = g->ring[k].c0.r = g->ring[k].c0.g = g->ring[k].c0.b =
                    g->ring[k].c1.r = g->ring[k].c1.g = g->ring[k].c1.b = 0x80;
                g->ring[k].rot[0] = func_0019A5C8() >> 4 & 0x7FFF;
                g->ring[k].rot[1] = func_0019A5C8() >> 4 & 0x7FFF;
                g->ring[k].rot[2] = func_0019A5C8() >> 4 & 0x7FFF;
                g->ring[k].dradius[0] = 2.0f + (f32)((func_0019A5C8() >> 4) % 190 - 95) / 100.0f;
                g->ring[k].dradius[1] = g->ring[k].dradius[0] - 0.4f;
                g->ring[k].pos = v;
            }
        }
        k = func_00101C30(g->flear, 0x4C, 6);
        if (k >= 0) {
            func_00101AD0(&g->flear[k], 0x30, 0, 0xFF);
            g->flear[k].on = 0;
            g->flear[k].flags = 0x81;
            g->flear[k].segs = 9;
            g->flear[k].radius = 800.0f;
            g->flear[k].grow = 0.0f;
            g->flear[k].alpha = 0xF0;
            g->flear[k].ib = 0xF0;
            g->flear[k].ig = 0xF0;
            g->flear[k].ir = 0xF0;
            g->flear[k].r = 0;
            g->flear[k].g = 0;
            g->flear[k].b = 0xC0;
            g->flear[k].ox = g->flear[k].oy = g->flear[k].oz = 0.0f;
            g->flear[k].pos = v;
        }
        k = func_00101C30(g->rib, 0x68, 0x3C);
        if (k >= 0) {
            g->rib[k].flags = 5;
            func_00101AD0(&g->rib[k], 0x2E, 0, 0xFF);
            g->rib[k].scale = 1.8f;
            g->rib[k].width = 60.0f;
            g->rib[k].a1 = 0x40;
            g->rib[k].a0 = 0;
            g->rib[k].on = 0;
            g->rib[k].idx = 1;
            g->rib[k].b5c = 2;
            g->rib[k].frame = 3;
            g->rib[k].count = 0xC8;
            g->rib[k].k = func_0019A5C8() >> 4;
            g->rib[k].pts = g->tbl;
            g->rib[k].f18 = 1.0f;
            g->rib[k].r0 = g->rib[k].g0 = g->rib[k].b0 = g->rib[k].r1 = g->rib[k].g1 = g->rib[k].b1c = 0x80;
            g->rib[k].pos = v;
            g->rib[k].drot[0] = 0x40;
            g->rib[k].drot[1] = 0x80;
            g->rib[k].drot[2] = 0x100;
        }
        for (i = 0; i < 200; i++) {
            k = func_00101C30(g->gus, 0x44, 0xFA);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x2E, func_0019A5C8() >> 4 & 0xF, 0xFF);
                g->gus[k].flags = 1;
                g->gus[k].texkind = 1;
                g->gus[k].page = 2;
                g->gus[k].texmode = 0;
                g->gus[k].mode = 3;
                g->gus[k].r = g->gus[k].g = g->gus[k].b = g->gus[k].a = 0x80;
                g->gus[k].size = 100.0f + (f32)((func_0019A5C8() >> 4) % 20 * 200 - 2000) / 100.0f;
                g->gus[k].grow = -1.0f;
                g->gus[k].gravity = -0.09f;
                g->gus[k].floor = 0.0f;
                g->gus[k].px = v.x;
                g->gus[k].py = v.y;
                g->gus[k].pz = v.z;
                g->gus[k].vx = (f32)((func_0019A5C8() >> 4) % 190 - 95) / 100.0f;
                g->gus[k].vy = 1.0f + (f32)((func_0019A5C8() >> 4) % 190 - 95) / 100.0f;
                g->gus[k].vz = (f32)((func_0019A5C8() >> 4) % 190 - 95) / 100.0f;
            }
        }
        func_00101AD0(&g->emit, 0x32, 0, 0xFF);
        g->emit.on = 0;
        g->emit.kind = 1;
        g->emit.f14 = 1.8f;
        g->emit.f18 = 1.8f;
        g->emit.f1C = 1.0f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 40.0f;
        g->emit.f50 = 6.0f;
        func_001F5F90(g->unitB, &g->emit.pos);
        break;
    case 0x6D:
        func_00101AD0(&g->afx, 0x30, 0, 0xFF);
        g->afx.flags = 0x80;
        g->afx.blend = 1;
        g->afx.mask = 0xFF;
        g->afx.scale = 0;
        g->afx.len = 1;
        g->afx.obj = g->unitA;
        g->afx.r = g->afx.g = g->afx.b = 0x80;
        g->afx.a = 0x60;
        g->afx.r2 = g->afx.g2 = g->afx.b2 = 0x80;
        g->afx.a2 = 0x60;
        g->afx.on = 1;
        g->afx.sel = g->m[0];
        break;
    case 0xB4:
        return 8;
    }
    if (g->t >= 0x38 && g->t <= 0x61) {
        func_001F5620(g->unitA, g->m[0], &w);
        for (i = 0; i < 8; i++) {
            k = func_00101C30(g->gus, 0x44, 0xFA);
            if (k >= 0) {
                a = 12.0f + (f32)((func_0019A5C8() >> 4) % 4 * 200 - 400) / 100.0f;
                func_00101AD0(&g->gus[k], (u8)(s32)a, 0, 0xFF);
                g->gus[k].flags = 0x41;
                g->gus[k].texkind = 2;
                g->gus[k].page = 2;
                g->gus[k].mode = func_0019A5C8() >> 4 & 7;
                g->gus[k].texmode = 0;
                g->gus[k].r = g->gus[k].g = g->gus[k].b = g->gus[k].a = (func_0019A5C8() >> 4 & 0x3F) + 0x60;
                g->gus[k].size = 60.0f;
                g->gus[k].grow = -0.8f;
                g->gus[k].gravity = g->gus[k].floor = 0.0f;
                b = (f32)((func_0019A5C8() >> 4) % 7 * 200 - 700) / 100.0f;
                c = (f32)((func_0019A5C8() >> 4) % 7 * 200 - 700) / 100.0f;
                g->gus[k].vx = -(b / a);
                g->gus[k].vy = -(c / a);
                g->gus[k].vz = 1.0f + (f32)((func_0019A5C8() >> 4) % 100 - 50) / 100.0f;
                if (g->cam.dir != 0x8000) {
                    g->gus[k].vz *= -1.0f;
                }
                g->gus[k].px = w.x + 3.0f * g->gus[k].vx;
                g->gus[k].py = w.y + 3.0f * g->gus[k].vy;
                g->gus[k].pz = w.z + 3.0f * g->gus[k].vz;
                g->gus[k].ax = g->gus[k].ay = g->gus[k].az = 0.0f;
            }
        }
    }
    func_01E060B0_b716((Fx_b716_01E060B0 *)g, 0x20, 0x6B);
    func_01E00080_b716((Fx_b005_01E00080 *)&g->emit);
    dotr_blackout_frame16(&g->wv, g->t);
    func_01E05490_b716(&g->fade, ot);
    func_01E02810_b716(g->red, ot, 2);
    func_01E016F0_b716((Rib_b285_01E003A0 *)g->blade, ot, 4);
    func_01E00DF0_b716((Beam_b040_01E03E90 *)g->beam, ot, 2);
    func_01E003A0_b716((Obj_b051_01E003A0 *)g->flear, ot, 6);
    func_01E03290_b716((Afx_b172_01E012E0 *)&g->afx, ot, 1);
    func_01E040A0_b716((Rib_b029_01E02B80 *)g->rib, ot, 0x3C);
    func_01E04B80_b716(g->gus, ot, 0xFA);
    func_01E05970_b716(g->ring, ot, 0x20);
    if (g->t == 0x1F) {
        g->m[0] = func_001F5560(g->unitA, 0x33, 1);
        g->m[1] = func_001F5560(g->unitA, 0x3B, 0);
        g->m[2] = func_001F5560(g->unitA, 0x3E, 0);
        g->m[3] = func_001F5560(g->unitA, 0x12, 0);
        g->m[4] = func_001F5560(g->unitA, 0x13, 0);
        g->m[5] = func_001F5560(g->unitA, 0x14, 0);
        g->m[6] = func_001F5560(g->unitA, 0x15, 0);
        g->m[7] = func_001F5560(g->unitA, 0x16, 0);
    }
    if (g->t >= 0x63 && g->t <= 0x8B) {
        return 6;
    }
    switch (g->t) {
    case 0x59:
        return 1;
    case 0x8C:
        return 2;
    }
    return 0;
}
