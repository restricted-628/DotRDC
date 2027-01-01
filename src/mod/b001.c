#include "common.h"
#include "dreamcast/c_mesh.h"
#include "dreamcast/effect_billboard.h"
#include "dreamcast/effect_spot_projection.h"
#include "dreamcast/effect_ring_edges.h"

/* Module-private calls and slot addresses target this overlay's own functions. */
extern s32 b001_01E035A0(void *, s32, f32, f32, f32, f32) __asm__("_func_01E035A0_b001");

/* shape b000:01E00100, 38 insns, 169 copies: one colour into the four vertices of a quad (q = 1.0) */

typedef struct Src_b000_01E00100 {
    u8 b, g, r, a;
} Src_b000_01E00100;

typedef struct Col_b000_01E00100 {
    u8 r, g, b, a;
    f32 q;
} Col_b000_01E00100;

typedef struct Vtx_b000_01E00100 {
    u8 pad[0x10];
    Col_b000_01E00100 c;
} Vtx_b000_01E00100;


/* static in its module (callers that include this file #define OVL_LOCAL static first) */

static void func_01E00080_b001(Vtx_b000_01E00100 *v, Src_b000_01E00100 *s) {
    v[0].c.r = s->r;
    v[0].c.g = s->g;
    v[0].c.b = s->b;
    v[0].c.a = s->a;
    v[0].c.q = 1.0f;
    v[1].c.r = s->r;
    v[1].c.g = s->g;
    v[1].c.b = s->b;
    v[1].c.a = s->a;
    v[1].c.q = 1.0f;
    v[2].c.r = s->r;
    v[2].c.g = s->g;
    v[2].c.b = s->b;
    v[2].c.a = s->a;
    v[2].c.q = 1.0f;
    v[3].c.r = s->r;
    v[3].c.g = s->g;
    v[3].c.b = s->b;
    v[3].c.a = s->a;
    v[3].c.q = 1.0f;
}

/* shape b000:01E00400, 87 insns, 46 copies: one flat-coloured full-screen quad (GS sprite packet, far z). The tag
   is written through a pointer that went through u32 (a plain &pk gets folded into $sp offsets). */

typedef struct Xyz_b000_01E00400 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Xyz_b000_01E00400;

typedef struct Pk_b000_01E00400 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Xyz_b000_01E00400 v[4];
} Pk_b000_01E00400;

typedef struct Src_b000_01E00400 {
    u8 b, g, r, a;
} Src_b000_01E00400;


static s32 func_01E00120_b001(s32 arg0, Src_b000_01E00400 *c) {
    Pk_b000_01E00400 pk;

    dotr_mesh_begin(&pk, DOTR_MESH_FLAT);
    dotr_mesh_blend(&pk, DOTR_MESH_ADD);
    pk.r = c->r;
    pk.g = c->g;
    pk.b = c->b;
    pk.a = c->a;
    pk.q = 1.0f;
    dotr_b_mesh_cover(&pk);
    return 0;
}

/* shape b000:01E00560, 416 insns, 3 copies: screen-split sprite: projects the position, then for count rows draws the four
   quadrants around the projected point as 2-vertex sprites, UVs from per-row offsets (u += 10, v += 7) and the
   point itself; blend from flags 0xC/0xB/0xA, depth far (flag 0x13) or from the position. */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b000_01E00560;

typedef struct {
    u16 s : 14;
    u16 s_pad : 2;
    u16 t : 14;
    u16 t_pad : 2;
    u32 pad;
} Uv_b000_01E00560;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    struct {
        Uv_b000_01E00560 st;
        Xyz_b000_01E00560 p;
    } v[2];
    u8 pad38[8];
    u64 t40;
    u64 t48;
    u8 pad50[8];
} Pkt_b000_01E00560;

typedef struct {
    u8 pad00[0x30];
    f32 m[16];
} Cam_b000_01E00560;

typedef struct {
    s32 flags;
    u8 b4, b5, b6, b7;
    u8 pad8[4];
    s16 count;
    s16 model;
} Obj_b000_01E00560;

static s32 func_01E00280_b001(Obj_b000_01E00560 *o, Vec4f *pos) {
    dotr_mesh_span_t view_pkt;
    extern s32 func_00207F60(void);
    extern void func_00103890(void *);
    extern void func_001038D0(void *);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_00208460(void);

    extern f32 func_001F5860(s32);

    extern f32 func_00205DF0(void *, f32);
    extern void func_002075F0(void *, s32, s32);
    extern u8 *func_00207500(void);
    extern void func_00207FD0(s32, s32, s32);
    s32 h;
    s32 k;
    s32 i;
    s32 j;
    Cam_b000_01E00560 cam;
    Pkt_b000_01E00560 pkt __attribute__((aligned(8)));
    Xyz_b000_01E00560 q;
    f32 dep;

    h = dotr_b_mesh_group_begin();
    func_00103890(&cam);
    func_001038D0(&cam);
    if (dotr_b_mesh_samples(pos, cam.m, &q, &dep, 1, 0) == 0) {
        return -1;
    }
    dotr_mesh_begin(&pkt, DOTR_MESH_SPRITE);
    if (func_00104520(o->flags, 0xC) != 0) {
        dotr_mesh_blend(&pkt, DOTR_MESH_OVER);
    } else if (func_00104520(o->flags, 0xB) != 0) {
        dotr_mesh_blend(&pkt, DOTR_MESH_COPY);
    } else if (func_00104520(o->flags, 0xA) != 0) {
        dotr_mesh_blend(&pkt, DOTR_MESH_DARK);
    } else {
        dotr_mesh_blend(&pkt, DOTR_MESH_ADD);
    }
    pkt.r = o->b6;
    pkt.g = o->b5;
    pkt.b = o->b4;
    pkt.a = o->b7;
    pkt.q = 1.0f;
    dotr_b_mesh_shot(&pkt, o->model, 0);
    dotr_mesh_texels(&pkt);
    for (k = 0; k < o->count; k++) {
        for (i = 0; i < 2; i++) {
            for (j = 0; j < 2; j++) {
                view_pkt.v[0][0] = ((q.x >> 4) - 1728) * j + 1728 - 0.5f;
                view_pkt.v[0][1] = ((q.y >> 4) - 1824) * i + 1824 - 0.5f;
                view_pkt.v[1][0] = ((q.x >> 4) - 1728) * (j + 1) + 1728 - 0.5f;
                view_pkt.v[1][1] = ((q.y >> 4) - 1824) * (i + 1) + 1824 - 0.5f;
                dotr_mesh_texels(&pkt);
                if (i == 0) {
                    if (j == 0) {
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[0].st)->s = (k * 10) << 4;
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[0].st)->t = (k * 7) << 4;
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[1].st)->s = ((q.x >> 4) - 0x6C0) << 4;
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[1].st)->t = ((q.y >> 4) - 0x720) << 4;
                    } else {
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[0].st)->s = ((q.x >> 4) - 0x6C0) << 4;
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[0].st)->t = (k * 7) << 4;
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[1].st)->s = (0x280 - k * 10) << 4;
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[1].st)->t = ((q.y >> 4) - 0x720) << 4;
                    }
                } else {
                    if (j == 0) {
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[0].st)->s = (k * 10) << 4;
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[0].st)->t = ((q.y >> 4) - 0x720) << 4;
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[1].st)->s = ((q.x >> 4) - 0x6C0) << 4;
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[1].st)->t = (0x1C0 - k * 7) << 4;
                    } else {
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[0].st)->s = ((q.x >> 4) - 0x6C0) << 4;
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[0].st)->t = ((q.y >> 4) - 0x720) << 4;
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[1].st)->s = (0x280 - k * 10) << 4;
                        ((Uv_b000_01E00560 *)(s32)&pkt.v[1].st)->t = (0x1C0 - k * 7) << 4;
                    }
                }
                if (func_00104520(o->flags, 0x13) != 0) {
                    view_pkt.v[0][2] = view_pkt.v[1][2] = 0x1.fffffep-1f;
                    dotr_b_mesh_submit(&view_pkt, &pkt, 0);
                } else {
                    view_pkt.v[0][2] = view_pkt.v[1][2] = (func_00205D10(pos, -func_001F5860(o->model))) * 0x1p-24f;
                    dotr_b_mesh_submit(&view_pkt, &pkt, (u32)func_00205DF0(pos, -func_001F5860(o->model)));
                }
            }
        }
    }
    dotr_b_mesh_group_end(h);
    return 0;
}

/* shape b001:01E00900, 73 insns, 54 copies: one GS sprite (RGBAQ, ST, XYZ2, ST, XYZ2) sent with the current texture */

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
} Hdr_b001_01E00900;

typedef struct {
    Hdr_b001_01E00900 h;
    u8 r, g, b, a;
    f32 q;
    f32 s0, t0;
    u64 x0 : 16;
    u64 y0 : 16;
    u64 z0 : 24;
    u64 f0 : 8;
    f32 s1, t1;
    u64 x1 : 16;
    u64 y1 : 16;
    u64 z1 : 24;
    u64 f1 : 8;
    u8 tail[0x20];
} Pkt_b001_01E00900;

static s32 func_01E00900_b001(void) {
    Pkt_b001_01E00900 p __attribute__((aligned(8)));

    dotr_mesh_begin(&p, DOTR_MESH_SPRITE);
    p.r = 0x80;
    p.g = 0x80;
    p.b = 0x80;
    p.a = 0x60;
    p.q = 1.0f;
    p.s0 = 0.0f;
    p.t0 = 0.0f;
    p.s1 = 0.625f;
    p.t1 = 0.875f;
    dotr_mesh_blend(&p, DOTR_MESH_OVER);
    dotr_mesh_surface(&p, DOTR_MESH_DISPLAY, 1);
    dotr_b_mesh_cover(&p);
    return 0;
}

/* shape b001:01E00A30, 740 insns, 55 copies: draws an emitter's particles as textured quads. Each point moves
   with the velocity (or func_001036A0), turns around the emitter centre while the angle catches up, and gets a
   square of the emitter size, aspect-scaled, either rotated (flag 0x1E) or axis-aligned.
   Calls the module's colour helper (shape b000:01E00100), included above as a static function. */

typedef struct {
    u8 b, g, r, a;
} Src_b001_01E00A30;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Vtx_b001_01E00A30;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b001_01E00A30 v[4];
    u8 tail[0x20];
} Pkt_b001_01E00A30;

typedef struct {
    f32 x, y, z, w;
} Vec_b001_01E00A30;

typedef struct {
    f32 x, y, z;
    s16 pad;
    s16 life;
} Pt_b001_01E00A30;

typedef struct {
    void *texture;
    s32 flags;
    Src_b001_01E00A30 color;
    f32 size;
    f32 cx, cy;
    u8 pad18[8];
    s16 u, v, w, h;
    f32 fw, fh;
    Pt_b001_01E00A30 pts[16];
    s16 count;
    s16 angle;
    s16 cur;
} Emit_b001_01E00A30;

typedef struct {
    u8 pad[0x30];
    f32 view[1];
} Cam_b001_01E00A30;

static s32 func_01E00A30_b001(s32 obj, Cam_b001_01E00A30 *cam, Emit_b001_01E00A30 *e, Vec_b001_01E00A30 *vel) {
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    f32 depth[4];
    Vec_b001_01E00A30 p;
    Pkt_b001_01E00A30 pkt;
    s32 i;
    f32 dx;
    f32 dy;
    f32 da;
    f32 r;
    f32 kx;
    f32 ky;

    dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
    if (func_00104520(e->flags, 0xC) != 0) {
        dotr_mesh_blend(&pkt, DOTR_MESH_OVER);
    } else if (func_00104520(e->flags, 0xB) != 0) {
        dotr_mesh_blend(&pkt, DOTR_MESH_COPY);
    } else if (func_00104520(e->flags, 0xA) != 0) {
        dotr_mesh_blend(&pkt, DOTR_MESH_DARK);
    } else {
        dotr_mesh_blend(&pkt, DOTR_MESH_ADD);
    }
    func_01E00080_b001((Vtx_b000_01E00100 *)&pkt, (Src_b000_01E00100 *)&e->color);
    dotr_billboard_shape_t shape;
    int shape_ready=0;
    for (i = 0; i < e->count; i++) {
        if (e->cur != e->angle) {
            if (func_00104520(e->flags, 0x1F) != 0) {
                da = e->angle - e->cur;
                dx = e->pts[i].x - e->cx;
                dy = e->pts[i].y - e->cy;
                if (func_00104520(e->flags, 7) != 0) {
                    func_001036A0(&e->pts[i].x, vel);
                    r = 0.017453292f * da;
                    e->pts[i].x = e->cx + (dx * func_0020B620(r) - dy * func_0020B730(r));
                    e->pts[i].y = e->cy + (dx * func_0020B730(r) + dy * func_0020B620(r));
                } else {
                    r = 0.017453292f * da;
                    e->pts[i].x = vel->x + (e->cx + (dx * func_0020B620(r) - dy * func_0020B730(r)));
                    e->pts[i].y = vel->y + (e->cy + (dx * func_0020B730(r) + dy * func_0020B620(r)));
                }
            } else if (func_00104520(e->flags, 7) != 0) {
                func_001036A0(&e->pts[i].x, vel);
            } else {
                e->pts[i].x += vel->x;
                e->pts[i].y += vel->y;
            }
            if (i == e->count - 1) {
                e->cur = e->angle;
            }
        } else if (func_00104520(e->flags, 7) != 0) {
            func_001036A0(&e->pts[i].x, vel);
        } else {
            e->pts[i].x += vel->x;
            e->pts[i].y += vel->y;
        }
        dotr_mesh_particle(&pkt, e, i);
        /* The UV step can reset the timer. Check life after it runs. */
        if (e->pts[i].life < 0) {
            e->flags &= 0xFF0FFFFF;
            continue;
        }
#include "dreamcast/effect_billboard_particle.inc"
        e->flags &= 0xFF0FFFFF;
    }
    if (func_00104520(e->flags, 7) == 0) {
        e->cx += vel->x;
        e->cy += vel->y;
    }
    return 0;
}

/* shape b540:01E00250 (LkPrim_SortSpot), 341 insns, 66 copies: a flat disc drawn as count triangles from the centre
   (the colour and its alpha) to the rim (alpha 0); flags 0x100000..0x400000 record which vertices projected, flag
   bits 0x13/0x12 force the far or the near z */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b540_01E00250;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    Xyz_b540_01E00250 xyz;
} Vtx_b540_01E00250;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b540_01E00250 v[3];
    u8 tail[8];
} Pkt_b540_01E00250;

typedef struct {
    s32 flags;
    u8 b, g, r, a;
    f32 radius;
    s16 count;
    s16 height;
} Disc_b540_01E00250;

typedef struct {
    u8 pad[0x30];
    f32 view[16];
} Cam_b540_01E00250;

static s32 func_01E015C0_b001(s32 ot, Disc_b540_01E00250 *d, Cam_b540_01E00250 *cam) {
    extern s32 func_00104520(s32, s32);
    extern s32 func_002086D0(void *, s64);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern f32 func_0020B620(f32);
    extern f32 func_0020B730(f32);
    extern void func_002075F0(void *, s32, s32);
    Vec4f c[3];
    Pkt_b540_01E00250 pkt __attribute__((aligned(8)));
    f32 dep[3];
    f32 step;
    f32 a;
    s32 i;

    step = 6.2831855f / d->count;
    dotr_mesh_begin(&pkt, DOTR_MESH_TRI);
    if (func_00104520(d->flags, 0xC) != 0) {
        dotr_mesh_blend(&pkt, DOTR_MESH_OVER);
    } else if (func_00104520(d->flags, 0xA) != 0) {
        dotr_mesh_blend(&pkt, DOTR_MESH_DARK);
    } else {
        dotr_mesh_blend(&pkt, DOTR_MESH_ADD);
    }
    pkt.v[0].r = d->r;
    pkt.v[0].g = d->g;
    pkt.v[0].b = d->b;
    pkt.v[0].a = d->a;
    pkt.v[0].q = 1.0f;
    pkt.v[1].r = d->r;
    pkt.v[1].g = d->g;
    pkt.v[1].b = d->b;
    pkt.v[1].a = 0;
    pkt.v[1].q = 1.0f;
    pkt.v[2].r = d->r;
    pkt.v[2].g = d->g;
    pkt.v[2].b = d->b;
    pkt.v[2].a = 0;
    pkt.v[2].q = 1.0f;
    dotr_b_mesh_spot(cam->view, &pkt, d->radius, 0.1f * d->height, d->count, d->flags);
    d->flags &= 0xFF8FFFFF;
    return 0;
}

typedef struct {
    f32 x, y, z, w;
} Vec_b001_01E01B20;

typedef struct {
    u8 pad00[4];
    s32 flags;
    u8 pad08[4];
    f32 half;
    u8 pad10[0x30];
    Vec_b001_01E01B20 *pts;
    u8 pad44[8];
    f32 radius;
    u8 pad50[0xA];
    s16 count;
} Ring_b001_01E01B20;

static s32 func_01E01B20_b001(Ring_b001_01E01B20 *o, f32 size) {
    s32 i;
    s32 ang;

    o->half = size / 2.0f;
    for (i = 0; i < o->count; i++) {
        if (func_00104520(o->flags, 0x1D) != 0) {
            ang = func_0019A5C8() % 0x10000;
            o->pts[i].y = o->radius * func_0020B550(ang);
            o->pts[i].z = func_0019A5C8() % 20;
            o->pts[i].x = o->radius * func_0020B480(ang);
        } else {
            ang = func_0019A5C8() % 0x10000;
            o->pts[i].y = func_0019A5C8() % 20;
            o->pts[i].z = o->radius * func_0020B480(ang);
            o->pts[i].x = o->radius * func_0020B550(ang);
        }
    }
    return 0;
}

/* shape b000:01E01140, 1595 insns, 70 copies: draws an emitter's particles. Each particle is either a camera-facing
   sprite (strip packet, 9 regs) sized by distance, or with flag 0x1F a quad (12 regs) turned by its own rotation;
   UV or ST frames animate per particle; flag 2 respawns a particle on a circle when its animation wraps.
   Calls the module's colour helper (shape b000:01E00100), included above as a static function. */

typedef struct {
    u8 b, g, r, a;
} Src_b000_01E01140;

typedef struct {
    u64 u : 14;
    u64 pad0 : 2;
    u64 v : 14;
    u64 pad1 : 34;
} UV_b000_01E01140;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b000_01E01140;

typedef union {
    UV_b000_01E01140 uv;
    struct {
        f32 s, t;
    } st;
} Tc_b000_01E01140;

typedef struct {
    Tc_b000_01E01140 tc;
    Xyz_b000_01E01140 xyz;
} Vtx1_b000_01E01140;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Vtx1_b000_01E01140 v[4];
    u8 tail[0x20];
} Pkt1_b000_01E01140;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    Tc_b000_01E01140 tc;
    Xyz_b000_01E01140 xyz;
} Vtx2_b000_01E01140;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    Vtx2_b000_01E01140 v[4];
    u8 tail[0x20];
} Pkt2_b000_01E01140;

typedef struct {
    f32 x, y, z;
    u8 a;
    u8 frame;
    s16 t;
} Pt_b000_01E01140;

typedef struct {
    void *texture;
    s32 flags;
    Src_b000_01E01140 color;
    f32 size;
    u8 pad10[0x10];
    Vec4f rot;
    union {
        struct {
            s16 u, v, w, h;
            s16 u0, v0, tw, th;
        } i;
        struct {
            f32 s, t, w, h;
        } f;
    } r;
    Pt_b000_01E01140 *pts;
    Vec4f *rots;
    u8 pad48[4];
    f32 radius;
    f32 grow;
    f32 amp;
    s16 freq;
    s16 count;
    s16 nframes;
    s16 rate;
} Emit_b000_01E01140;

typedef struct {
    u8 pad[0x30];
    f32 view[1];
} Cam_b000_01E01140;

#define UV1(k) ((UV_b000_01E01140 *)(s32)&p1.v[k].tc)
#define UV2(k) ((UV_b000_01E01140 *)(s32)&p2.v[k].tc)

static s32 func_01E01CB0_b001(s32 obj, Emit_b000_01E01140 *e, Cam_b000_01E01140 *cam) {
    extern s32 func_002058D0(void *, void *, void *, void *, f32 *);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    f32 depth[4];
    f32 m[16];
    Vec4f c[4];
    Vec4f off;
    Vec4f tmp;
    Vec4f pos;
    Pkt1_b000_01E01140 p1 __attribute__((aligned(8)));
    Pkt2_b000_01E01140 p2 __attribute__((aligned(8)));
    f32 nx;
    f32 ny;
    f32 sx;
    f32 sy;
    s32 i;
    f32 hx;
    f32 hy;
    f32 dz;
    s32 a;

    dotr_mesh_begin(&p1, DOTR_MESH_SHEET);
    dotr_mesh_begin(&p2, DOTR_MESH_LIT);
    if (e->rate == 0) {
        e->rate = 1;
    }
    if (e->r.i.w == e->r.i.h) {
        sy = e->size;
        sx = sy;
    } else if (e->r.i.h < e->r.i.w) {
        sx = e->size;
        sy = sx * ((f32)e->r.i.h / (f32)e->r.i.w);
    } else {
        sy = e->size;
        sx = sy * ((f32)e->r.i.w / (f32)e->r.i.h);
    }
    if (func_00104520(e->flags, 0xC) != 0) {
        dotr_mesh_blend(&p1, DOTR_MESH_OVER);
        dotr_mesh_blend(&p2, DOTR_MESH_OVER);
    } else if (func_00104520(e->flags, 0xB) != 0) {
        dotr_mesh_blend(&p1, DOTR_MESH_COPY);
        dotr_mesh_blend(&p2, DOTR_MESH_COPY);
    } else if (func_00104520(e->flags, 0xA) != 0) {
        dotr_mesh_blend(&p1, DOTR_MESH_DARK);
        dotr_mesh_blend(&p2, DOTR_MESH_DARK);
    } else {
        dotr_mesh_blend(&p1, DOTR_MESH_ADD);
        dotr_mesh_blend(&p2, DOTR_MESH_ADD);
    }
    p1.r = e->color.r;
    p1.g = e->color.g;
    p1.b = e->color.b;
    *(u8 *)(s32)&p1.a = e->color.a;
    p1.q = 1.0f;
    func_01E00080_b001((Vtx_b000_01E00100 *)&p2, (Src_b000_01E00100 *)&e->color);
    if (func_00104520(e->flags, 3) != 0) {
        if (func_00104520(e->flags, 0) != 0) {
            dotr_mesh_texels(&p1);
            UV1(0)->u = e->r.i.u * 16;
            UV1(0)->v = e->r.i.v * 16;
            UV1(1)->u = (e->r.i.u + e->r.i.w) * 16;
            UV1(1)->v = e->r.i.v * 16;
            UV1(2)->u = e->r.i.u * 16;
            UV1(2)->v = (e->r.i.v + e->r.i.h) * 16;
            UV1(3)->u = (e->r.i.u + e->r.i.w) * 16;
            UV1(3)->v = (e->r.i.v + e->r.i.h) * 16;
            dotr_mesh_texels(&p2);
            UV2(0)->u = e->r.i.u * 16;
            UV2(0)->v = e->r.i.v * 16;
            UV2(1)->u = (e->r.i.u + e->r.i.w) * 16;
            UV2(1)->v = e->r.i.v * 16;
            UV2(2)->u = e->r.i.u * 16;
            UV2(2)->v = (e->r.i.v + e->r.i.h) * 16;
            UV2(3)->u = (e->r.i.u + e->r.i.w) * 16;
            UV2(3)->v = (e->r.i.v + e->r.i.h) * 16;
        } else {
            p1.v[0].tc.st.s = e->r.f.s;
            p1.v[0].tc.st.t = e->r.f.t;
            p1.v[1].tc.st.s = e->r.f.s + e->r.f.w;
            p1.v[1].tc.st.t = e->r.f.t;
            p1.v[2].tc.st.s = e->r.f.s;
            p1.v[2].tc.st.t = e->r.f.t + e->r.f.h;
            p1.v[3].tc.st.s = e->r.f.s + e->r.f.w;
            p1.v[3].tc.st.t = e->r.f.t + e->r.f.h;
            p2.v[0].tc.st.s = e->r.f.s;
            p2.v[0].tc.st.t = e->r.f.t;
            p2.v[1].tc.st.s = e->r.f.s + e->r.f.w;
            p2.v[1].tc.st.t = e->r.f.t;
            p2.v[2].tc.st.s = e->r.f.s;
            p2.v[2].tc.st.t = e->r.f.t + e->r.f.h;
            p2.v[3].tc.st.s = e->r.f.s + e->r.f.w;
            p2.v[3].tc.st.t = e->r.f.t + e->r.f.h;
        }
    }
    if (func_00104520(e->flags, 0x1C) != 0) {
        func_0020C630(m, &e->rot);
        for (i = 0; i < e->count; i++) {
            tmp.x = e->pts[i].x;
            tmp.y = e->pts[i].y;
            tmp.z = e->pts[i].z;
            func_0020CDD0(&off, m, &tmp);
            e->pts[i].x = off.x;
            e->pts[i].y = off.y;
            e->pts[i].z = off.z;
        }
    }
    nx = -sx;
    ny = -sy;
    for (i = 0; i < e->count; i++) {
        if (e->pts[i].a < e->color.a) {
            *(u8 *)(s32)&p1.a = p2.v[0].a = p2.v[1].a = p2.v[2].a = p2.v[3].a = e->pts[i].a;
        } else {
            *(u8 *)(s32)&p1.a = p2.v[0].a = p2.v[1].a = p2.v[2].a = p2.v[3].a = e->color.a;
        }
        if (func_00104520(e->flags, 3) == 0) {
            if (func_00104520(e->flags, 0) != 0) {
                if (func_00104520(e->flags, 1) != 0) {
                    e->r.i.u = e->r.i.u0 + e->r.i.w * (e->pts[i].frame % (e->r.i.tw / e->r.i.w));
                    e->r.i.v = e->r.i.v0 + e->r.i.h * (e->pts[i].frame / (e->r.i.tw / e->r.i.w));
                } else {
                    e->r.i.u = e->r.i.u0 + e->r.i.w * (e->pts[i].frame / (e->r.i.th / e->r.i.h));
                    e->r.i.v = e->r.i.v0 + e->r.i.h * (e->pts[i].frame % (e->r.i.th / e->r.i.h));
                }
                dotr_mesh_texels(&p1);
                UV1(0)->u = e->r.i.u * 16;
                UV1(0)->v = e->r.i.v * 16;
                UV1(1)->u = (e->r.i.u + e->r.i.w) * 16;
                UV1(1)->v = e->r.i.v * 16;
                UV1(2)->u = e->r.i.u * 16;
                UV1(2)->v = (e->r.i.v + e->r.i.h) * 16;
                UV1(3)->u = (e->r.i.u + e->r.i.w) * 16;
                UV1(3)->v = (e->r.i.v + e->r.i.h) * 16;
                dotr_mesh_texels(&p2);
                UV2(0)->u = e->r.i.u * 16;
                UV2(0)->v = e->r.i.v * 16;
                UV2(1)->u = (e->r.i.u + e->r.i.w) * 16;
                UV2(1)->v = e->r.i.v * 16;
                UV2(2)->u = e->r.i.u * 16;
                UV2(2)->v = (e->r.i.v + e->r.i.h) * 16;
                UV2(3)->u = (e->r.i.u + e->r.i.w) * 16;
                UV2(3)->v = (e->r.i.v + e->r.i.h) * 16;
            } else {
                if (func_00104520(e->flags, 1) != 0) {
                    e->r.f.s = e->r.f.w * (e->pts[i].frame % (s16)(s32)(1.0f / e->r.f.w));
                    e->r.f.t = e->r.f.h * (e->pts[i].frame / (s16)(s32)(1.0f / e->r.f.w));
                } else {
                    e->r.f.s = e->r.f.w * (e->pts[i].frame / (s16)(s32)(1.0f / e->r.f.h));
                    e->r.f.t = e->r.f.h * (e->pts[i].frame % (s16)(s32)(1.0f / e->r.f.h));
                }
                p1.v[0].tc.st.s = e->r.f.s;
                p1.v[0].tc.st.t = e->r.f.t;
                p1.v[1].tc.st.s = e->r.f.s + e->r.f.w;
                p1.v[1].tc.st.t = e->r.f.t;
                p1.v[2].tc.st.s = e->r.f.s;
                p1.v[2].tc.st.t = e->r.f.t + e->r.f.h;
                p1.v[3].tc.st.s = e->r.f.s + e->r.f.w;
                p1.v[3].tc.st.t = e->r.f.t + e->r.f.h;
                p2.v[0].tc.st.s = e->r.f.s;
                p2.v[0].tc.st.t = e->r.f.t;
                p2.v[1].tc.st.s = e->r.f.s + e->r.f.w;
                p2.v[1].tc.st.t = e->r.f.t;
                p2.v[2].tc.st.s = e->r.f.s;
                p2.v[2].tc.st.t = e->r.f.t + e->r.f.h;
                p2.v[3].tc.st.s = e->r.f.s + e->r.f.w;
                p2.v[3].tc.st.t = e->r.f.t + e->r.f.h;
            }
        }
        if (func_00104520(e->flags, 0x18) != 0) {
            dotr_mesh_surface(&p1, (unsigned)e->texture, 0);
            dotr_mesh_surface(&p2, (unsigned)e->texture, 0);
        } else {
            if (func_00104520(e->flags, 0) != 0) {
                dotr_mesh_crop(&p1, &e->r.i.u);
                dotr_mesh_crop(&p2, &e->r.i.u);
            }
            dotr_mesh_surface(&p1, (unsigned)e->texture, 1);
            dotr_mesh_surface(&p2, (unsigned)e->texture, 1);
        }
        pos.x = e->pts[i].x;
        pos.y = e->pts[i].y;
        pos.z = e->pts[i].z;
        if (func_00104520(e->flags, 0x1A) != 0) {
            dz = -(e->amp * func_0020B550(e->freq * e->pts[i].t));
            pos.z += dz;
        }
        if (func_00104520(e->flags, 0x1F) != 0) {
            func_0020C630(m, &e->rots[i]);
            if (func_00104520(e->flags, 0x1B) != 0) {
                hx = sx + sx * e->grow * e->pts[i].t;
                hy = sy + sy * e->grow * e->pts[i].t;
                off.x = -hx;
                off.y = 0.0f;
                off.z = -hy;
                func_0020CDD0(&c[0], m, &off);
                func_00103620(&c[0], &pos);
                off.x = hx;
                off.y = 0.0f;
                off.z = -hy;
                func_0020CDD0(&c[1], m, &off);
                func_00103620(&c[1], &pos);
                off.x = -hx;
                off.y = 0.0f;
                off.z = hy;
                func_0020CDD0(&c[2], m, &off);
                func_00103620(&c[2], &pos);
                off.x = hx;
                off.y = 0.0f;
                off.z = hy;
                func_0020CDD0(&c[3], m, &off);
                func_00103620(&c[3], &pos);
                if (e->pts[i].t >= 0) {
                    dotr_b_mesh_draw(c, cam->view, &p2, depth, DOTR_ORDER_DEPTH);
                }
            } else {
                off.x = nx;
                off.y = 0.0f;
                off.z = ny;
                func_0020CDD0(&c[0], m, &off);
                func_00103620(&c[0], &pos);
                off.x = sx;
                off.y = 0.0f;
                off.z = ny;
                func_0020CDD0(&c[1], m, &off);
                func_00103620(&c[1], &pos);
                off.x = nx;
                off.y = 0.0f;
                off.z = sy;
                func_0020CDD0(&c[2], m, &off);
                func_00103620(&c[2], &pos);
                off.x = sx;
                off.y = 0.0f;
                off.z = sy;
                func_0020CDD0(&c[3], m, &off);
                func_00103620(&c[3], &pos);
                if (e->pts[i].t >= 0) {
                    dotr_b_mesh_draw(c, cam->view, &p2, depth, DOTR_ORDER_DEPTH);
                }
            }
        } else {
            dotr_mesh_center_t center;
            if (e->pts[i].t >= 0 && dotr_b_mesh_center(&pos, cam->view, &center)) {
                hx = 1.25f * func_001018E0(sx, center.w);
                hy = 1.25f * func_001018E0(sy, center.w);
                if (func_00104520(e->flags, 0x1B) != 0) {
                    float growth = e->grow * e->pts[i].t * (1.0f / 16);
                    hx += sx * growth;
                    hy += sy * growth;
                }
                dotr_b_mesh_billboard(&center, hx, hy, e->flags, &p1);
            }
            e->flags &= 0xFF0FFFFF;
        }
        if (func_00104520(e->flags, 3) == 0) {
            e->pts[i].t++;
            if (e->pts[i].t % e->rate == 0) {
                e->pts[i].frame++;
                if (e->nframes == e->pts[i].frame) {
                    e->pts[i].frame = 0;
                    if (func_00104520(e->flags, 2) != 0) {
                        if (func_00104520(e->flags, 0x1D) != 0) {
                            a = func_0019A5C8() % 0x10000;
                            e->pts[i].y = e->radius * func_0020B550(a);
                            e->pts[i].z = func_0019A5C8() % 20;
                            e->pts[i].x = e->radius * func_0020B480(a);
                        } else {
                            a = func_0019A5C8() % 0x10000;
                            e->pts[i].y = func_0019A5C8() % 20;
                            e->pts[i].z = e->radius * func_0020B480(a);
                            e->pts[i].x = e->radius * func_0020B550(a);
                        }
                    }
                }
            }
        }
    }
    return 0;
}

typedef struct {
    f32 x, y, z, w;
} Vec_b001_01E035A0;

typedef struct {
    s32 type;
    s32 id;
    u8 pad08[4];
    f32 height;
    u8 pad10[0x10];
    f32 inner;
    f32 a24;
    f32 a28;
    u8 pad2C[4];
    f32 outer;
    f32 b34;
    f32 b38;
    u8 pad3C[4];
    Vec_b001_01E035A0 in[30];
    Vec_b001_01E035A0 out[30];
} Ring_b001_01E035A0;

static s32 func_01E035A0_b001(Ring_b001_01E035A0 *o, s32 type, f32 inner, f32 outer, f32 y, f32 height) {
    extern s32 func_001A22C0(f32);
    Vec_b001_01E035A0 *in;
    s32 i;
    f32 span;
    f32 top;
    f32 span2;
    f32 top2;
    f32 angle;
    s32 r;

    o->type = type;
    o->height = height;
    o->inner = inner;
    o->outer = outer;
    if (func_00104520(o->id, 0x1D) != 0) {
        o->a24 = 0.0f;
        top = y + height;
        o->a28 = y;
        o->b34 = 0.0f;
        span = 2.0f * height;
        o->b38 = top;
        for (i = 0; i < 30; i++) {
            angle = 0.20943952f * (i + 1);
            o->in[i].x = inner * func_0020B620(angle);
            o->in[i].y = inner * func_0020B730(angle);
            o->in[i].z = y;
            o->out[i].x = outer * func_0020B620(angle);
            o->out[i].y = outer * func_0020B730(angle);
            if (func_00104520(o->id, 0xF) != 0) {
                r = func_0019A5C8();
                o->out[i].z = top + ((r % func_001A22C0(span) - func_001A22C0(height)) >> 1);
            } else {
                o->out[i].z = top;
            }
        }
    } else {
        top2 = y + height;
        o->a24 = y;
        o->a28 = 0.0f;
        o->b34 = top2;
        span2 = 2.0f * height;
        o->b38 = 0.0f;
        for (i = 0; i < 30; i++) {
            angle = 0.20943952f * (i + 1);
            o->in[i].x = inner * func_0020B620(angle);
            o->in[i].z = inner * func_0020B730(angle);
            o->in[i].y = y;
            o->out[i].x = outer * func_0020B620(angle);
            o->out[i].z = outer * func_0020B730(angle);
            if (func_00104520(o->id, 0xF) != 0) {
                r = func_0019A5C8();
                o->out[i].y = top2 + ((r % func_001A22C0(span2) - func_001A22C0(height)) >> 1);
            } else {
                o->out[i].y = top2;
            }
        }
    }
    return 0;
}

/* shape b001:01E03860, 316 insns, 72 copies: draws the 30-segment ring built by b001:01E035A0.
   It calls the module's colour helper (shape b000:01E00100, here func_01E00080_b001) and needs that helper
   defined EARLIER in the same file as a static function: MWCC keeps &pkt in a0 across the call only then.
   The static copy below is that helper (identical code to ovl-matched/b000_01E00100.c). */

typedef struct {
    u8 b, g, r, a;
} Src_b001_01E03860;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    u64 st;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Vtx_b001_01E03860;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_b001_01E03860 v[4];
    u8 tail[0x20];
} Pkt_b001_01E03860;

typedef struct {
    f32 x, y, z, w;
} Vec_b001_01E03860;

typedef struct {
    void *texture;
    s32 flags;
    Src_b001_01E03860 color;
    u8 pad0C[4];
    s16 u;
    s16 v;
    s16 w;
    s16 h;
    u8 pad18[8];
    Vec_b001_01E03860 p0;
    Vec_b001_01E03860 p1;
    Vec_b001_01E03860 in[30];
    Vec_b001_01E03860 out[30];
} Ring_b001_01E03860;

typedef struct {
    u8 pad[0x30];
    f32 view[1];
} Cam_b001_01E03860;


static inline void init_b001_01E03860(Pkt_b001_01E03860 *p) {
    dotr_mesh_begin(p, DOTR_MESH_LIT);
}

static s32 func_01E03860_b001(s32 obj, Ring_b001_01E03860 *ring, Cam_b001_01E03860 *cam) {
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    extern s32 func_00104540(void *, void *, s32);
    f32 depth[4];
    Pkt_b001_01E03860 pkt;
    dotr_ring_edges_t edges;
    s32 i;
    Pkt_b001_01E03860 *hdr;

    dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
    if (func_00104520(ring->flags, 0xB) != 0) {
        dotr_mesh_blend(&pkt, DOTR_MESH_COPY);
    } else if (func_00104520(ring->flags, 0xA) != 0) {
        dotr_mesh_blend(&pkt, DOTR_MESH_DARK);
    } else {
        dotr_mesh_blend(&pkt, DOTR_MESH_ADD);
    }
    _Static_assert(sizeof(ring->in[0]) == 4 * sizeof(float), "annulus point stride");
    DOTR_OVERLAY_QUAD_COLOR(func_01E00080_b001, &pkt, &ring->color);
    dotr_mesh_rect(&pkt, &ring->u, 2);
    dotr_mesh_crop(&pkt, &ring->u);
    dotr_mesh_surface(&pkt, (unsigned)ring->texture, 1);
    dotr_b_mesh_annulus(cam->view, &pkt, &ring->p0, &ring->p1, ring->in, ring->out, ring->flags);
    ring->flags &= 0xFF0FFFFF;
    return 0;
}

typedef struct V4_b000_01E032C0 {
    f32 x, y, z, w;
} V4_b000_01E032C0;

typedef struct Rnd_b000_01E032C0 {
    s32 a, b, c, d;
} Rnd_b000_01E032C0;

typedef struct Obj_b000_01E032C0 {
    s32 kind;
    s32 model;
    s32 pad8;
    f32 scale;
    s32 pad10[4];
    V4_b000_01E032C0 v[4];
    Rnd_b000_01E032C0 r[64];
} Obj_b000_01E032C0;

typedef struct Tbl_b000_01E032C0 {
    V4_b000_01E032C0 v[4];
} Tbl_b000_01E032C0;

static s32 func_01E03D50_b001(Obj_b000_01E032C0 *obj, s32 kind, f32 scale) {
    extern Tbl_b000_01E032C0 D_01E05080_b001;
    Tbl_b000_01E032C0 tbl = D_01E05080_b001;
    s32 flag;
    s32 n;
    s32 i;

    flag = func_00104520(obj->model, 0x1F);
    obj->scale = scale;
    obj->kind = kind;
    n = flag ? 0x10 : 0x40;
    for (i = 0; i < 4; i++) {
        obj->v[i].x = obj->scale * tbl.v[i].x;
        obj->v[i].y = obj->scale * tbl.v[i].y;
        obj->v[i].z = obj->scale * tbl.v[i].z;
    }
    for (i = 0; i < n; i++) {
        obj->r[i].a = func_0019A5C8() % 0x10000;
        obj->r[i].b = func_0019A5C8() % 0x10000;
        obj->r[i].c = func_0019A5C8() % 0x10000;
    }
    return 0;
}

/* shape b000:01E03420, 387 insns, 68 copies: draws a textured sprite quad: n rotations of its 4 corner points,
   UV (texel) or ST coordinates from the sprite rect, depth-sorted unless flag 0x13/0x12.
   Calls the module's colour helper (shape b000:01E00100), included above as a static function. */

typedef struct {
    u8 b, g, r, a;
} Src_b000_01E03420;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    union {
        struct {
            f32 s, t;
        } st;
        struct {
            u64 u : 14;
            u64 pad0 : 2;
            u64 v : 14;
            u64 pad1 : 34;
        } uv;
    } tc;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Vtx_b000_01E03420;

typedef struct {
    u64 u : 14;
    u64 pad0 : 2;
    u64 v : 14;
    u64 pad1 : 34;
} UV_b000_01E03420;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    Vtx_b000_01E03420 v[4];
    u8 tail[0x20];
} Pkt_b000_01E03420;

typedef struct {
    f32 x, y, z, w;
} Vec_b000_01E03420;

typedef struct {
    void *texture;
    s32 flags;
    Src_b000_01E03420 color;
    u8 pad0C[4];
    union {
        struct {
            s16 u, v, w, h;
        } i;
        struct {
            f32 s, t, w, h;
        } f;
    } rect;
    Vec_b000_01E03420 p[4];
    Vec_b000_01E03420 rot[1];
} Spr_b000_01E03420;

typedef struct {
    u8 pad[0x30];
    f32 view[1];
} Cam_b000_01E03420;

static s32 func_01E03EB0_b001(s32 obj, Spr_b000_01E03420 *spr, Cam_b000_01E03420 *cam) {
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    s32 n[1];
    Vec_b000_01E03420 out;
    f32 m[16];
    f32 depth[4];
    Pkt_b000_01E03420 pkt;
    s32 i;
    s32 t;

    t = func_00104520(spr->flags, 0x1F);
    n[0] = 0x10;
    n[0] = t ? n[0] : 0x40;
    dotr_mesh_begin(&pkt, DOTR_MESH_LIT);
    if (func_00104520(spr->flags, 0xB) != 0) {
        dotr_mesh_blend(&pkt, DOTR_MESH_COPY);
    } else if (func_00104520(spr->flags, 0xA) != 0) {
        dotr_mesh_blend(&pkt, DOTR_MESH_DARK);
    } else {
        dotr_mesh_blend(&pkt, DOTR_MESH_ADD);
    }
    func_01E00080_b001((Vtx_b000_01E00100 *)&pkt, (Src_b000_01E00100 *)&spr->color);
    if (func_00104520(spr->flags, 0) != 0) {
        dotr_mesh_texels(&pkt);
        ((UV_b000_01E03420 *)(s32)&pkt.v[0].tc)->u = spr->rect.i.u * 16;
        ((UV_b000_01E03420 *)(s32)&pkt.v[0].tc)->v = spr->rect.i.v * 16;
        ((UV_b000_01E03420 *)(s32)&pkt.v[1].tc)->u = (spr->rect.i.u + spr->rect.i.w - 1) * 16;
        ((UV_b000_01E03420 *)(s32)&pkt.v[1].tc)->v = spr->rect.i.v * 16;
        ((UV_b000_01E03420 *)(s32)&pkt.v[2].tc)->u = spr->rect.i.u * 16;
        ((UV_b000_01E03420 *)(s32)&pkt.v[2].tc)->v = (spr->rect.i.v + spr->rect.i.h - 1) * 16;
        ((UV_b000_01E03420 *)(s32)&pkt.v[3].tc)->u = (spr->rect.i.u + spr->rect.i.w - 1) * 16;
        ((UV_b000_01E03420 *)(s32)&pkt.v[3].tc)->v = (spr->rect.i.v + spr->rect.i.h - 1) * 16;
    } else {
        pkt.v[0].tc.st.s = spr->rect.f.s;
        pkt.v[0].tc.st.t = spr->rect.f.t;
        pkt.v[1].tc.st.s = spr->rect.f.s + spr->rect.f.w;
        pkt.v[1].tc.st.t = spr->rect.f.t;
        pkt.v[2].tc.st.s = spr->rect.f.s;
        pkt.v[2].tc.st.t = spr->rect.f.t + spr->rect.f.h;
        pkt.v[3].tc.st.s = spr->rect.f.s + spr->rect.f.w;
        pkt.v[3].tc.st.t = spr->rect.f.t + spr->rect.f.h;
    }
    for (i = 0; i < n[0]; i++) {
        func_0020C630(m, &spr->rot[i]);
        func_0020CDD0(&out, m, &spr->p[0]);
        {
            _Alignas(16) float samples[4][4];
            dotr_mesh_sample(samples[0], &out);
            func_0020CDD0(&out, m, &spr->p[1]);
            dotr_mesh_sample(samples[1], &out);
            func_0020CDD0(&out, m, &spr->p[2]);
            dotr_mesh_sample(samples[2], &out);
            func_0020CDD0(&out, m, &spr->p[3]);
            dotr_mesh_sample(samples[3], &out);
            dotr_mesh_surface(&pkt, (unsigned)spr->texture, 0);
            dotr_b_mesh_draw(samples, cam->view, &pkt, NULL, spr->flags & (1u<<19) ? DOTR_ORDER_FRONT : spr->flags & (1u<<18) ? DOTR_ORDER_LAST : DOTR_ORDER_DEPTH);
        }
        spr->flags &= 0xFF0FFFFF;
    }
    return 0;
}

/* shape b001:01E044C0 (b001), 738 insns, 1 copy: b001 scene manager: code >= 0 sets up seven coords, two joints, a
   380-tick timer, a disc, a model shot, a light, two tall rings, four flat rings, an 8-point spark emitter and a
   256-point rising emitter; else follows the joints, fades, draws disc, rings, light and shot 40..180 (camera shakes
   from 151), the sparks from 358, the tall rings and the emitter from 181 (points rise 2/4/6 by i % 3, respawn above
   35; everything shrinks and fades from 340); returns 2 at 340, 1 at 171, 6 in 181..339, 8 when the timer ends */

typedef struct {
    Vec4f scale;
    s32 rot[4];
    Vec4f pos;
    u8 pad30[0x40];
} Crd_b001_01E044C0;

typedef struct {
    s32 a, b, c, d;
} Rnd_b001_01E044C0;

typedef struct {
    s32 kind;
    s32 model;
    u8 b, g, r, a;
    f32 scale;
    s16 u, v, w, h;
    u8 pad18[0x48];
    Rnd_b001_01E044C0 rnd[64];
} Light_b001_01E044C0;

typedef struct {
    s32 f0;
    u8 b, g, r, a;
    f32 size;
    s16 n;
    s16 id;
} Shot_b001_01E044C0;

typedef struct {
    s32 type;
    s32 flags;
    u8 b, g, r, a;
    u8 pad0C[4];
    s16 u, v, w, h;
    u8 rest[0x3E8];
} Ring_b001_01E044C0;

typedef struct {
    f32 x, y, z;
    s16 pad;
    s16 life;
} Pt3_b001_01E044C0;

typedef struct {
    void *texture;
    s32 flags;
    u8 b, g, r, a;
    f32 size;
    f32 cx, cy;
    s32 x18;
    u8 pad1C[4];
    s16 u, v, w, h;
    s16 u0, v0, tw, th;
    Pt3_b001_01E044C0 pts[16];
    s16 count;
    s16 angle;
    s16 cur;
    s16 h136;
    s16 h138;
    s16 h13A;
    s16 h13C;
    s16 h13E;
    s16 h140;
    u8 pad142[0xE];
} Em3_b001_01E044C0;

typedef struct {
    Crd_b001_01E044C0 cam0;
    Crd_b001_01E044C0 cam1;
    Disc_b540_01E00250 disc;
    Shot_b001_01E044C0 shot;
    Light_b001_01E044C0 light;
    Crd_b001_01E044C0 cam2;
    Ring_b001_01E044C0 ring[4];
    Crd_b001_01E044C0 cam3;
    Emit_b000_01E01140 emit;
    Pt_b000_01E01140 pts[0x100];
    Crd_b001_01E044C0 cam4;
    Ring_b001_01E044C0 ringA;
    Crd_b001_01E044C0 cam5;
    Ring_b001_01E044C0 ringB;
    Crd_b001_01E044C0 cam6;
    Em3_b001_01E044C0 em3;
    u8 col[4];
    s32 timer;
    s32 t;
    s32 code;
    s32 j0;
    s32 j1;
    s32 alpha;
    u8 pad315C[4];
} Scene_b001_01E044C0;

static s32 func_01E044C0_b001(s32 arg0, s32 code) {
    Scene_b001_01E044C0 *g = (Scene_b001_01E044C0 *)arg0;
    extern char D_01E05100_b001;

    extern u8 *func_00207500(void);
    extern void func_00195108(void *, s32);
    extern void func_00103890(void *);
    extern void func_001038D0(void *);
    extern s32 func_001039A0(void *);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F5560(s32, s32, s32);
    extern s32 func_001F53C0(s32 what, s32 unit, void *out);
    extern s32 func_001F5F90(s32, void *);
    extern void func_001F6D00(s32);
    extern s32 func_00103260(s32 *out, s32 id);
    extern s32 func_00103290(s32 *out, s32 id);
    extern s32 func_00103470(u8 *, u8, s32);

    extern s32 func_00103580(void *valuesIn, f32 target, f32 step);
    extern s32 func_00103540(f32 *p, f32 target, f32 step);
    extern f32 func_0020B480(s32);
    extern f32 func_0020B550(s32);
    extern s32 func_0019A5C8(void);

    Vec_b001_01E00A30 vel;
    s32 tx[4];
    s32 ot;
    s32 i;
    s32 a;
    f32 r;

    ot = 0;
    if (code >= 0) {
        func_00199B50(&D_01E05100_b001, 0x3160);
        func_00195108(g, 0x3160);
        func_00103890(&g->cam0);
        func_00103890(&g->cam1);
        func_00103890(&g->cam3);
        func_00103890(&g->cam4);
        func_00103890(&g->cam5);
        func_00103890(&g->cam6);
        g->j0 = func_001F5560(func_001F53A0(), 0x12, 1);
        g->j1 = func_001F5560(func_001F53A0(), 1, 0);
        g->timer = 0x17C;
        g->t = 1;
        g->code = code;
        g->alpha = 0x80;
        g->col[0] = 0x80;
        g->col[1] = 0x80;
        g->col[2] = 0x80;
        g->col[3] = 0xFF;
        g->disc.flags = 0;
        g->disc.r = 0x70;
        g->disc.g = 0xB0;
        g->disc.b = 0xE0;
        g->disc.a = 0;
        g->disc.radius = 20.0f;
        g->disc.count = 0x24;
        g->disc.height = 0;
        g->shot.f0 = 0;
        g->shot.r = 0x60;
        g->shot.g = 0x60;
        g->shot.b = 0x80;
        g->shot.a = 0;
        g->shot.size = 0.3f;
        g->shot.n = 10;
        g->shot.id = func_001F53A0();
        dotr_b_mesh_bind(tx, 4, 0xF);
        g->light.model = 0x40001;
        g->light.u = 0x8E;
        g->light.v = 0;
        g->light.w = 0x22;
        g->light.h = 0x40;
        g->light.r = 0xD0;
        g->light.g = 0xA0;
        g->light.b = 0x70;
        g->light.a = 0;
        func_01E03D50_b001((Obj_b000_01E032C0 *)&g->light, tx[0], 0.8f);
        g->ringA.flags = 0;
        g->ringA.u = 0x8E;
        g->ringA.v = 0;
        g->ringA.w = 0x20;
        g->ringA.h = 0x80;
        g->ringA.r = 0x70;
        g->ringA.g = 0xB0;
        g->ringA.b = 0xE0;
        g->ringA.a = 0x20;
        r = 18.0f;
        {
            f32 h;

            h = 80.0f;
            b001_01E035A0(&g->ringA, tx[0], r, r, 0.0f, h);
        }
        g->ringB.flags = 0;
        g->ringB.u = 0x8E;
        g->ringB.v = 0;
        g->ringB.w = 0x20;
        g->ringB.h = 0x80;
        g->ringB.r = 0x70;
        g->ringB.g = 0xB0;
        g->ringB.b = 0xE0;
        g->ringB.a = 0x20;
        r = 18.0f;
        {
            f32 y;
            f32 h;

            y = -40.0f;
            h = 80.0f;
            b001_01E035A0(&g->ringB, tx[0], r, r, y, h);
        }
        for (i = 0; i < 4; i++) {
            r = 6.0f * (f32)(i + 1);
            g->ring[i].flags = 0x20000000;
            g->ring[i].u = 0x8E;
            g->ring[i].v = 0;
            g->ring[i].w = 0x20;
            g->ring[i].h = 0x80;
            g->ring[i].r = 0x70;
            g->ring[i].g = 0xB0;
            g->ring[i].b = 0xE0;
            g->ring[i].a = 0;
            func_01E035A0_b001((Ring_b001_01E035A0 *)&g->ring[i], tx[0], r, r - 4.0f, 0.0f, 0.0f);
        }
        dotr_b_mesh_bind(tx, 5, 0);
        g->em3.texture = (void *)tx[0];
        g->em3.flags = 0x80007;
        g->em3.cx = 0.0f;
        g->em3.cy = 0.0f;
        g->em3.x18 = 0;
        g->em3.u = 0;
        g->em3.v = 0;
        g->em3.w = 0x20;
        g->em3.h = 0x20;
        g->em3.u0 = 0;
        g->em3.v0 = 0;
        g->em3.tw = 0x80;
        g->em3.th = 0x40;
        g->em3.size = 1.0f;
        g->em3.count = 0x10;
        g->em3.h13A = 1;
        g->em3.h13C = 0;
        g->em3.h140 = 4;
        g->em3.h136 = 10;
        g->em3.h138 = 10;
        g->em3.r = 0x80;
        g->em3.g = 0x80;
        g->em3.b = 0x80;
        g->em3.a = 0x40;
        for (i = 0; i < 8; i++) {
            g->em3.pts[i].x = func_0019A5C8() % 20 - 10;
            g->em3.pts[i].y = func_0019A5C8() % 20 - 10;
            g->em3.pts[i].life = -g->em3.h13A * i;
            g->em3.pts[i].pad = 0;
            g->em3.h13E = g->em3.h140 - 1;
        }
        g->emit.texture = (void *)tx[0];
        g->emit.flags = 0x50000003;
        g->emit.color.r = 0x80;
        g->emit.color.g = 0x80;
        g->emit.color.b = 0x80;
        g->emit.color.a = 0x80;
        g->emit.size = 12.0f;
        *(s32 *)&g->emit.rot.x = 0;
        *(s32 *)&g->emit.rot.y = 0x400;
        *(s32 *)&g->emit.rot.z = 0;
        g->emit.r.i.u = 0;
        g->emit.r.i.v = 0;
        g->emit.r.i.w = 0x20;
        g->emit.r.i.h = 0x20;
        g->emit.r.i.u0 = 0;
        g->emit.r.i.v0 = 0;
        g->emit.r.i.tw = 0x80;
        g->emit.r.i.th = 0x40;
        g->emit.pts = g->pts;
        g->emit.rots = NULL;
        *(s32 *)g->emit.pad48 = 0;
        g->emit.radius = 15.0f;
        g->emit.count = 0x100;
        g->emit.nframes = 8;
        g->emit.rate = 0;
        func_01E01B20_b001((Ring_b001_01E01B20 *)&g->emit, 12.0f);
        for (i = 0; i < g->emit.count; i++) {
            g->pts[i].t = -(func_0019A5C8() % 12);
            g->pts[i].a = 0;
            g->pts[i].frame = 0;
            g->pts[i].y -= 35.0f;
        }
        g->cam1.scale.y = 1.5f;
        func_001F5F90(func_001F5380(), &g->cam6.pos);
        func_001F53C0(1, func_001F5380(), &g->cam3.pos);
        g->cam3.scale.x = g->cam3.scale.z = 0.1f;
        g->cam3.pos.y = 50.0f;
        func_001F53C0(1, func_001F5380(), &g->cam4.pos);
        g->cam4.scale.x = g->cam4.scale.z = 0.1f;
        g->cam4.pos.y = 15.0f;
        func_001F53C0(1, func_001F5380(), &g->cam5.pos);
        g->cam5.scale.x = g->cam5.scale.z = 0.1f;
        g->cam5.pos.y = 55.0f;
        return 0;
    }
    func_001F53C0(1, func_001F53A0(), &g->cam1.pos);
    func_001F53C0(1, func_001F53A0(), &g->cam2.pos);
    g->cam4.rot[1] += 0x400;
    func_001038D0(&g->cam0);
    func_001039A0(&g->cam1);
    func_001039A0(&g->cam2);
    func_001038D0(&g->cam3);
    func_001038D0(&g->cam4);
    func_001038D0(&g->cam5);
    func_001039A0(&g->cam6);
    if (g->t <= 0x95) {
        func_00103470((u8 *)&g->alpha, 0x20, 4);
    } else {
        func_001032C0((u8 *)&g->alpha, 0x80, 4);
    }
    func_001F6D00(*(u8 *)&g->alpha);
    if (g->t >= 0x157) {
        func_01E00120_b001(ot, (Src_b000_01E00400 *)g->col);
        func_00103470(&g->col[3], 0, 8);
    }
    if (g->t >= 0x28 && g->t <= 0xB4) {
        func_01E00900_b001();
        func_01E015C0_b001(ot, (Disc_b540_01E00250 *)&g->disc, (Cam_b540_01E00250 *)&g->cam1);
        func_001032C0(&g->disc.a, 0xFF, 0x10);
        for (i = 0; i < 4; i++) {
            func_01E03860_b001(ot, (Ring_b001_01E03860 *)&g->ring[i], (Cam_b001_01E03860 *)&g->cam2);
            func_001032C0(&g->ring[i].a, 0x40, 4);
        }
        func_01E03EB0_b001(ot, (Spr_b000_01E03420 *)&g->light, (Cam_b000_01E03420 *)&g->cam1);
        func_001032C0(&g->light.a, 0x10, 1);
        for (i = 0; i < 64; i++) {
            g->light.rnd[i].a += 0x40;
            g->light.rnd[i].b += 0x40;
            g->light.rnd[i].c += 0x40;
        }
        func_01E00280_b001((Obj_b000_01E00560 *)&g->shot, &g->cam1.pos);
        func_001032C0(&g->shot.a, 0x40, 4);
        if (g->t > 0x96) {
            func_001033D0(&g->cam2, 15.0f, 1.0f);
            func_001033D0(&g->cam1, 10.0f, 0.1f);
        }
    }
    if (g->t >= 0x166) {
        vel.x = vel.y = vel.z = 0.0f;
        func_01E00A30_b001(ot, (Cam_b001_01E00A30 *)&g->cam6, (Emit_b001_01E00A30 *)&g->em3, &vel);
        func_00103470(&g->em3.a, 0, 2);
    }
    if (g->t >= 0xB5) {
        func_01E03860_b001(ot, (Ring_b001_01E03860 *)&g->ringA, (Cam_b001_01E03860 *)&g->cam4);
        func_01E03860_b001(ot, (Ring_b001_01E03860 *)&g->ringB, (Cam_b001_01E03860 *)&g->cam5);
        if (g->t >= 0x154) {
            {
                f32 q = 0.05f;
                func_00103580(&g->cam4, 0.03f, q);
            }
            g->cam4.scale.y = 1.0f;
            func_00103470(&g->ringA.a, 0, 6);
            g->cam5.scale.x += 0.4f;
            g->cam5.scale.z += 0.4f;
            func_00103540(&g->cam5.scale.y, 0.03f, 0.08f);
            func_00103470(&g->ringB.a, 0, 8);
            func_00103580(&g->cam3, 0.03f, 0.05f);
            g->cam3.scale.y = 1.0f;
            func_00103470(&g->emit.color.a, 0, 6);
        } else {
            func_001032C0(&g->ringB.a, 0x80, 1);
            func_001032C0(&g->ringA.a, 0x60, 1);
            func_001033D0(&g->cam4, 1.0f, 0.025f);
            func_001033D0(&g->cam3, 1.0f, 0.025f);
        }
        func_01E01CB0_b001(ot, (Emit_b000_01E01140 *)&g->emit, (Cam_b000_01E01140 *)&g->cam3);
        for (i = 0; i < g->emit.count; i++) {
            if (g->pts[i].t >= 0) {
                if (i % 3 == 0) {
                    g->pts[i].y += 2.0f;
                } else if (i % 3 == 1) {
                    g->pts[i].y += 4.0f;
                } else {
                    g->pts[i].y += 6.0f;
                }
                g->pts[i].a = 0x80;
                if (g->pts[i].y > 35.0f) {
                    a = func_0019A5C8() % 0x10000;
                    g->pts[i].z = g->emit.radius * func_0020B480(a);
                    g->pts[i].x = g->emit.radius * func_0020B550(a);
                    g->pts[i].y = -(f32)(func_0019A5C8() % 10) - 35.0f;
                    g->pts[i].a = 0;
                }
            }
        }
    }
    g->t++;
    g->timer--;
    if (g->t == 0x154) {
        return 2;
    }
    if (g->t == 0xAB) {
        return 1;
    }
    if (g->t >= 0xB5 && g->t < 0x154) {
        return 6;
    }
    if (g->timer <= 0) {
        return 8;
    }
    return 0;
}
