#include "common.h"
#include "dreamcast/c_mesh.h"

/* Module-private calls and slot addresses target this overlay's own functions. */
extern void b179_01E00080(void *) __asm__("_func_01E00080_b179");
extern s32 b179_01E00440(void *, s32, s32) __asm__("_func_01E00440_b179");
extern s32 b179_01E00F20(void *, s32, s32) __asm__("_func_01E00F20_b179");
extern s32 b179_01E01C40(void *, s32, s32) __asm__("_func_01E01C40_b179");
extern s32 b179_01E02970(void *, s32, s32) __asm__("_func_01E02970_b179");
extern s32 b179_01E03940(void *, s32, u16) __asm__("_func_01E03940_b179");

/* OVL_CFLAGS: -O1,p -sdatathreshold 0 -relax_pointers */

/* shape b002:01E00080, 237 insns, 27 copies: b010:01E00080 (move an emitter, set its level from the blend mode) built at -O1,p: every field read again, nothing CSEd */

typedef struct Obj_b002_01E00080 {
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
} Obj_b002_01E00080;

#pragma optimization_level 1

static void func_01E00080_b179(Obj_b002_01E00080 *arg0) {
    extern s32 func_00101AF0(void *timerIn);
    extern void func_00101BA0(void *, void *);
    extern void func_001F6C10(s32 value);
    Obj_b002_01E00080 *o;
    u8 d;
    u8 e;
    s32 on;
    f32 k;

    o = arg0;
    if (func_00101AF0(o) == 0) {
        return;
    }
    o->pos.x += o->vel.x;
    o->pos.y += o->vel.y;
    o->pos.z += o->vel.z;
    func_00101BA0(o, &o->pos);
    d = o->b0 & o->b3;
    e = o->b2 - o->b0;
    if (o->b3 == 0xFF) {
        k = o->base / o->b2;
    } else {
        k = o->base / (o->b3 + 1);
    }
    on = 1;
    switch (o->b4 & 0xF) {
    case 1:
        o->level = k * d;
        break;
    case 2:
        if (o->b3 == 0xFF) {
            if (e < o->b2 >> 1) {
                o->level = 2.0f * k * e;
            } else {
                o->level = 2.0f * k * o->b0;
            }
        } else {
            if (d < o->b3 >> 1) {
                o->level = 2.0f * k * (o->b3 - d);
            } else {
                o->level = 2.0f * k * d;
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
        if (o->b0 & 1) {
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

/* OVL_CFLAGS: -O1,p -sdatathreshold 0 -relax_pointers */
/* OVL_WARM */

/* shape b061:01E01170, 696 insns, 12 copies: moves and draws n spark emitters (0x44 bytes each): velocity, gravity, floor
   bounce, size growth, optional follow; each live one is one camera-facing square of its size around its
   projected point, with one of four texture corner orders picked by flags & 0x30. */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b061_01E01170;

typedef struct {
    u64 uv;
    Xyz_b061_01E01170 xyz;
} Vtx_b061_01E01170;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Vtx_b061_01E01170 v[4];
    u8 tail[0x20];
} Pkt_b061_01E01170;

typedef struct {
    s32 id;
    u8 kind;
    u8 page;
    u8 pad06[0x12];
} Tex_b061_01E01170;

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
} Spark_b061_01E01170;

#pragma optimization_level 1

static s32 func_01E00440_b179(void *arg0, s32 ot, s32 n) {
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
    Tex_b061_01E01170 td;
    Pkt_b061_01E01170 pkt __attribute__((aligned(8)));
    Xyz_b061_01E01170 scr;
    f32 depth;
    Spark_b061_01E01170 *e;
    s32 i;
    s32 tex;
    s32 mode;
    s32 d;
    f32 s;
    f32 zf;

    e = arg0;
    for (i = 0; i < n; i++) {
        if (i != 0) {
            e = (Spark_b061_01E01170 *)((u8 *)e + 0x44);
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

/* shape b241:01E00440 (ShFx_Flear01), 839 insns, 26 copies (-O1,p): draws each emitter of a list as a glowing ring: a
   fan of triangles and a quad pair per segment */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b241_01E00440;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
} Hdr_b241_01E00440;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    Xyz_b241_01E00440 xyz;
} Vtx1_b241_01E00440;

typedef struct {
    Hdr_b241_01E00440 h;
    Vtx1_b241_01E00440 v[3];
    u8 tail[8];
} Pkt1_b241_01E00440;

typedef struct {
    u64 st;
    Xyz_b241_01E00440 xyz;
} Vtx2_b241_01E00440;

typedef struct {
    Hdr_b241_01E00440 h;
    u8 r, g, b, a;
    f32 q;
    Vtx2_b241_01E00440 v[4];
    u8 tail[0x20];
} Pkt2_b241_01E00440;

typedef struct {
    f32 x, y, z, w;
} V4_b241_01E00440;

typedef struct {
    s32 id;
    u8 kind;
    u8 pad05[3];
    s32 w[4];
} Tex_b241_01E00440;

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
    V4_b241_01E00440 pos;
    V4_b241_01E00440 vel;
    V4_b241_01E00440 org;
} Obj_b241_01E00440;

#pragma optimization_level 1

static s32 func_01E00F20_b179(Obj_b241_01E00440 *obj, s32 tex, s32 n) {
    extern Tex_b241_01E00440 D_01E05180_b179;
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
    Obj_b241_01E00440 *o;
    s32 k;
    s32 i;
    s32 segs;
    s32 h;
    f32 m0[16];
    f32 m1[16];
    V4_b241_01E00440 org;
    Tex_b241_01E00440 t;
    Xyz_b241_01E00440 scr;
    Pkt1_b241_01E00440 p1 __attribute__((aligned(8)));
    Pkt2_b241_01E00440 p2 __attribute__((aligned(8)));
    f32 depth;
    f32 zf;
    f32 px;
    f32 py;
    f32 x;
    f32 y;
    f32 step;
    f32 r;
    f32 w;
    u8 d;

    o = obj;
    t = D_01E05180_b179;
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
        segs = o->segs > 9 ? 9 : o->segs;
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

/* OVL_CFLAGS: -O1,p -sdatathreshold 0 -relax_pointers */
/* OVL_WARM */

#define ABS_b011_01E04380(x) ((x) >= 0 ? (x) : -(x))

typedef struct {
    f32 x, y, z, w;
} Vec_b011_01E04380;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b011_01E04380;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    Xyz_b011_01E04380 p;
} Vtx_b011_01E04380;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b011_01E04380 v[4];
    u8 tail[0x20];
} Pkt_b011_01E04380;

typedef struct {
    s32 id;
    u8 kind;
    u8 page;
    u8 pad06[6];
    s32 u;
    u8 pad10[4];
    s32 v;
} Tex_b011_01E04380;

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
    Vec_b011_01E04380 pos;
    Vec_b011_01E04380 vel;
    s32 rot[4];
    s32 spin[4];
} Ray_b011_01E04380;

extern Tex_b011_01E04380 D_01E051A0_b179;

#pragma optimization_level 1

static s32 func_01E01C40_b179(Ray_b011_01E04380 *obj, s32 target, s32 count) {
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
    Ray_b011_01E04380 *o;
    s32 i;
    s32 j;
    u8 idx;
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
    Xyz_b011_01E04380 xy[2];
    Vec_b011_01E04380 pt;
    Vec_b011_01E04380 d;
    Vec_b011_01E04380 tmp;
    Tex_b011_01E04380 tex0;
    Tex_b011_01E04380 tex;
    Pkt_b011_01E04380 pkt __attribute__((aligned(8)));
    f32 dep[2];

    o = obj;
    tex0 = D_01E051A0_b179;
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

/* shape b059:01E03720 (ShFx_Afx04), 1011 insns, 4 copies (-O1,p): the -O1 build of b172:01E012E0 (ShFx_Afx04): draws
   n flare entities with a fan of up to 8 triangles per ring */

#include "dreamcast/battle_flare.h"

typedef struct {
    f32 x, y, z;
} V3_b059_01E03720;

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
    V3_b059_01E03720 pos;
    f32 pad24;
    V3_b059_01E03720 vel;
    f32 pad34;
} Afx_b059_01E03720;

#pragma optimization_level 1

/* ot aligned: its spill slot, needed for the match */
static s32 func_01E02970_b179(Afx_b059_01E03720 *arg0, s32 ot, s32 n) {
    _Static_assert(sizeof(*arg0) == 0x38 && __builtin_offsetof(__typeof__(*arg0), pos) == 0x18,
                   "Afx04 work record");
    (void)ot;
    return dotr_battle_flare_draw(arg0, n);
}
#pragma optimization_level reset

/* shape b179:01E03940 (ShFx_ReqBlur), 340 insns, 1 copy (-O1,p): ShFx_ReqBlur, -O1 build of b029:01E05AA0 (obj
   parameter copied under opt_propagation off): a flat textured screen quad between frames start..end with an alpha
   fade */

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
} Obj_b179_01E03940;

typedef struct {
    s16 n;
    u16 nreg;
    s32 pad4;
    u64 regs;
} Hdr_b179_01E03940;

typedef struct {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    u32 pad4;
} Uv_b179_01E03940;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b179_01E03940;

typedef struct {
    Hdr_b179_01E03940 h;
    struct {
        u8 r, g, b, a;
        f32 q;
        Uv_b179_01E03940 uv;
        Xyz_b179_01E03940 xyz;
    } v[4];
    u8 tail[0x20];
} Pk_b179_01E03940;

typedef struct {
    u8 pad0[5];
    u8 tex;
    u8 pad6[0x12];
} Tex_b179_01E03940;

#pragma optimization_level 1
#pragma opt_propagation off

static s32 func_01E03940_b179(Obj_b179_01E03940 *arg0, s32 dst, u16 frame) {
    Obj_b179_01E03940 *obj = arg0;
    Tex_b179_01E03940 tex;
    Pk_b179_01E03940 pk __attribute__((aligned(8)));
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

#pragma opt_propagation reset
#pragma optimization_level reset

/* shape b179:01E03E90 (b179), 1183 insns, 1 copy (-O1,p): b179 scene manager (-O1, b091:01E05310's ShFx form): code
   -3/-2 returns 8; code >= 0 clears the scene, takes both units, the camera and seven joints; else counts the frame:
   104/126 80 sparks around the target, 105/127 the blur quad, the afx, a needle ray, the flare, 100 gusts and the
   emitter, 159 ends; a puff at each joint on frames 8..98; steps every effect; returns 6 on frames 105..139, 1/2 on
   frames 95/140; the colour runs are chained assignments */

typedef struct {
    s32 a;
    s32 dir;
    u8 pad8[0xC];
} Cam_b179_01E03E90;

typedef struct {
    u8 pad0[4];
    u8 on;
    u8 b5;
    u8 pad6[0xE];
    f32 f14;
    f32 f18;
    f32 f1C;
    Vec4f pos;
    f32 f30;
    f32 f34;
    u8 pad38[0x18];
    f32 f50;
    u8 pad54[0xC];
} Emit_b179_01E03E90;

typedef struct {
    s16 a;
    s16 b;
} Wv_b179_01E03E90;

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
} Gus_b179_01E03E90;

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
    f32 f18;
    Vec4f pos;
    u8 pad2C[0x20];
} Flear_b179_01E03E90;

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
} Quad_b179_01E03E90;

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
} Afx_b179_01E03E90;

typedef struct {
    u8 step;
    u8 pad01;
    u8 total;
    u8 pad03;
    u8 flags;
    u8 b5;
    u8 pad06[2];
    u8 segments;
    u8 index;
    u8 texkind;
    u8 texpage;
    u8 texmode;
    u8 delay;
    u8 target;
    u8 pad0F;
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
} Ray_b179_01E03E90;

typedef struct {
    u16 t;
    u8 pad2[2];
    s32 unitA;
    s32 unitB;
    s32 m[7];
    u8 pad28[4];
    Cam_b179_01E03E90 cam;
    Emit_b179_01E03E90 emit;
    Wv_b179_01E03E90 wv;
    Gus_b179_01E03E90 gus[0x12C];
    u8 pad5054[0x280];
    Flear_b179_01E03E90 flear;
    Quad_b179_01E03E90 quad;
    Afx_b179_01E03E90 afx;
    Ray_b179_01E03E90 ray[2];
    s8 tbl[0x100];
    u8 pad5558[8];
} Scene_b179_01E03E90;

#pragma optimization_level 1

static s32 func_01E03E90_b179(Scene_b179_01E03E90 *g, s32 code) {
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
    s32 i;
    Vec4f v;
    Vec4f w[3]; /* only w[0] is used; the frame keeps all three slots */
    s32 k;

    ot = 0;
    if (code == -3 || code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00198948(g, 0, 0x5560);
        g->unitA = func_001F53A0();
        g->unitB = func_001F5380();
        func_001F6160(g->unitA, &g->cam);
        for (i = 0; i < 3; i++) {
        }
        g->m[0] = func_001F5560(g->unitA, 0x12, 1);
        g->m[1] = func_001F5560(g->unitA, 0x1A, 0);
        g->m[2] = func_001F5560(g->unitA, 0x22, 0);
        g->m[3] = func_001F5560(g->unitA, 0x2A, 0);
        g->m[4] = func_001F5560(g->unitA, 0x32, 0);
        g->m[5] = func_001F5560(g->unitA, 0x3A, 0);
        g->m[6] = func_001F5560(g->unitA, 0x42, 0);
        g->wv.a = 0x5A;
        g->wv.b = 0x99;
        func_00102330(g->tbl, 0x100);
        return 0;
    }
    g->t++;
    func_001F5F90(g->unitB, &v);
    switch (g->t) {
    case 0x68:
    case 0x7E:
        for (i = 0; i < 0x50; i++) {
            k = func_00101C30(g->gus, 0x44, 0x12C);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x1C, func_0019A5C8() >> 4 & 7, 0xFF);
                g->gus[k].b4 = (func_0019A5C8() >> 4 & 3) << 4;
                g->gus[k].b8 = 0;
                g->gus[k].c[2] = 0x80;
                g->gus[k].c[1] = 0xA0;
                g->gus[k].c[0] = 0xC0;
                g->gus[k].c[3] = (func_0019A5C8() >> 4 & 0x3F) + 0x20;
                g->gus[k].f10 = 120.0f + (f32)((func_0019A5C8() >> 4) % 20 * 200 - 2000) / 100.0f;
                g->gus[k].f14 = 12.0f + (f32)((func_0019A5C8() >> 4) % 4 * 200 - 400) / 100.0f;
                g->gus[k].bB = 1;
                g->gus[k].bA = 5;
                g->gus[k].b9 = func_0019A5C8() >> 4 & 3;
                g->gus[k].f18 = 0.0f;
                g->gus[k].f1C = 0.0f;
                w[0].x = (f32)((func_0019A5C8() >> 4) % 1800 - 900) / 100.0f;
                w[0].y = (f32)((func_0019A5C8() >> 4) % 1800 - 900) / 100.0f;
                w[0].z = (f32)((func_0019A5C8() >> 4) % 1800 - 900) / 100.0f;
                g->gus[k].x = v.x + w[0].x;
                g->gus[k].y = v.y + w[0].y;
                g->gus[k].z = v.z + w[0].z;
                g->gus[k].f2C = w[0].x / 45.0f;
                g->gus[k].f30 = w[0].y / 45.0f;
                g->gus[k].f34 = w[0].z / 45.0f;
            }
        }
        break;
    case 0x69:
    case 0x7F:
        g->quad.start = g->t;
        g->quad.end = g->t + 0x18;
        g->quad.b5 = 6;
        g->quad.b6 = 2;
        g->quad.size = 16.0f;
        g->quad.x[0] = g->quad.x[2] = -8;
        g->quad.x[1] = g->quad.x[3] = 8;
        g->quad.y[0] = g->quad.y[1] = -8;
        g->quad.y[2] = g->quad.y[3] = 8;
        g->quad.c[2] = 0x40;
        g->quad.c[1] = 0x80;
        g->quad.c[0] = 0x60;
        func_00101AD0(&g->afx, 0x20, 0, 0xFF);
        g->afx.b4 = 0x80;
        g->afx.b9 = 1;
        g->afx.bA = 0xFF;
        g->afx.b8 = 0;
        g->afx.bB = 1;
        g->afx.unit = g->unitA;
        g->afx.c14[2] = g->afx.c14[1] = g->afx.c14[0] = 0x80;
        g->afx.c14[3] = 0x40;
        g->afx.c10[2] = g->afx.c10[1] = g->afx.c10[0] = 0x80;
        g->afx.c10[3] = 0x40;
        g->afx.b5 = 1;
        g->afx.b6 = g->m[0];
        i = func_00101C30(g->ray, 0x68, 2);
        func_00101AD0(&g->ray[i], 0x12, 0, 0xFF);
        g->ray[i].b5 = 0;
        g->ray[i].flags = 5;
        g->ray[i].texkind = 2;
        g->ray[i].texmode = 6;
        g->ray[i].size = 3.5f;
        g->ray[i].width = 20.0f;
        g->ray[i].a0 = 0;
        g->ray[i].a1 = 0x60;
        g->ray[i].segments = 0x28;
        g->ray[i].spin[0] = 0;
        g->ray[i].spin[1] = 0;
        g->ray[i].spin[2] = 0x300;
        g->ray[i].texpage = 2;
        g->ray[i].index = func_0019A5C8() >> 4;
        g->ray[i].table = g->tbl;
        g->ray[i].r0 = g->ray[i].g0 = g->ray[i].b0 = g->ray[i].r1 = g->ray[i].g1 = g->ray[i].b1 = 0x80;
        g->ray[i].pos = v;
        func_00101AD0(&g->flear, 0x12, 0, 0xFF);
        g->flear.b5 = 0;
        g->flear.flags = 0x80;
        g->flear.segs = 9;
        g->flear.f18 = 18.0f;
        g->flear.c[2] = g->flear.c[1] = g->flear.c[0] = g->flear.c[3] = 0xD0;
        g->flear.bA = 0x10;
        g->flear.b9 = 0x80;
        g->flear.b8 = 0x10;
        g->flear.grow = 60.0f;
        g->flear.radius = 50.0f;
        g->flear.pos = v;
        for (i = 0; i < 0x64; i++) {
            k = func_00101C30(g->gus, 0x44, 0x12C);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], 0x18, func_0019A5C8() >> 4 & 7, 0xFF);
                g->gus[k].b4 = 0x42;
                g->gus[k].b8 = 2;
                g->gus[k].bB = 2;
                g->gus[k].bA = 0;
                g->gus[k].b9 = (func_0019A5C8() >> 4 & 3) + 2;
                g->gus[k].c[2] = g->gus[k].c[1] = g->gus[k].c[0] = g->gus[k].c[3] = 0x80;
                g->gus[k].f10 = 40.0f;
                g->gus[k].f14 = -0.2f;
                g->gus[k].f18 = -0.08f;
                g->gus[k].f1C = 0.0f;
                g->gus[k].x = v.x;
                g->gus[k].y = v.y;
                g->gus[k].z = v.z;
                g->gus[k].f2C = (f32)((func_0019A5C8() >> 4) % 250 - 125) / 100.0f;
                g->gus[k].f30 = 0.8f + (f32)((func_0019A5C8() >> 4) % 180 - 90) / 100.0f;
                g->gus[k].f34 = (f32)((func_0019A5C8() >> 4) % 250 - 125) / 100.0f;
            }
        }
        func_00101AD0(&g->emit, 0x12, 0, 0xFF);
        g->emit.b5 = 0;
        g->emit.on = 1;
        g->emit.f14 = 1.0f;
        g->emit.f18 = 2.0f;
        g->emit.f1C = 1.0f;
        g->emit.f30 = 0.0f;
        g->emit.f34 = 80.0f;
        g->emit.f50 = 6.0f;
        g->emit.pos = v;
        break;
    case 0x9F:
        return 8;
    }
    if (g->t >= 8 && g->t < 0x63) {
        for (i = 0; i < 7; i++) {
            k = func_00101C30(g->gus, 0x44, 0x12C);
            if (k >= 0) {
                func_00101AD0(&g->gus[k], (u8)((func_0019A5C8() >> 4 & 3) + 0x14), 0, 0xFF);
                g->gus[k].b4 = (func_0019A5C8() >> 4 & 3) << 4;
                g->gus[k].b8 = 0;
                g->gus[k].bB = 1;
                g->gus[k].bA = 5;
                g->gus[k].b9 = 2;
                g->gus[k].c[2] = g->gus[k].c[1] = g->gus[k].c[0] = 0x80;
                g->gus[k].c[3] = 0x50;
                g->gus[k].f10 = 200.0f;
                g->gus[k].f14 = 10.0f;
                g->gus[k].f18 = -0.02f;
                g->gus[k].f1C = 0.0f;
                func_001F5620(g->unitA, g->m[i], &w[0]);
                g->gus[k].x = w[0].x;
                g->gus[k].y = w[0].y;
                g->gus[k].z = w[0].z;
                g->gus[k].f2C = (f32)((func_0019A5C8() >> 4) % 20 - 10) / 100.0f;
                g->gus[k].f30 = 0.2f;
                g->gus[k].f34 = (f32)((func_0019A5C8() >> 4) % 20 - 10) / 100.0f;
            }
        }
    }
    b179_01E00080(&g->emit);
    dotr_blackout_frame16(&g->wv, g->t);
    b179_01E00440(g->gus, ot, 0x12C);
    b179_01E00F20(&g->flear, ot, 1);
    b179_01E01C40(g->ray, ot, 2);
    b179_01E02970(&g->afx, ot, 1);
    b179_01E03940(&g->quad, ot, g->t);
    if (g->t >= 0x69 && g->t < 0x8C) {
        return 6;
    }
    switch (g->t) {
    case 0x5F:
        return 1;
    case 0x8C:
        return 2;
    }
    return 0;
}

#pragma optimization_level reset
