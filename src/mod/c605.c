#include "common.h"
#include "dreamcast/effect_screen.h"
#include "dreamcast/effect_quad.h"
#include "dreamcast/effect_cell.h"

#include "dreamcast/c605_flake.h"
#include "dreamcast/c605_card.h"

/* Native entries for the private EE jumps and handler addresses in this overlay. */
static void func_01E03C10_c605(void *raw_s, void *raw_b, void *raw_f);
#define c605_01E03C10 func_01E03C10_c605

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

static void func_01E00080_c605(Vtx_b000_01E00100 *v, Src_b000_01E00100 *s) {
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

typedef struct Cam_c536_01E00120 {
    f32 pos[3];
    u8 padC[4];
    s32 a[3];
    u8 pad1C[4];
    s32 b[3];
    u8 pad2C[4];
    f32 f30;
    f32 f34;
    u8 pad38[0x10];
    s32 steps;
} Cam_c536_01E00120;

static s32 func_01E00120_c605(Cam_c536_01E00120 *c, Cam_c536_01E00120 *t) {
    f32 k;
    f32 px;
    f32 py;
    f32 pz;
    s32 a0;
    s32 a1;
    s32 a2;
    s32 b1;
    s32 b2;

    if (t->steps != 0) {
        k = 1.0f / t->steps;
        py = k * (t->f30 - c->f30);
        pz = k * (t->f34 - c->f34);
        c->f30 += py;
        c->f34 += pz;
        a0 = k * (t->a[0] - c->a[0]);
        a1 = k * (t->a[1] - c->a[1]);
        a2 = k * (t->a[2] - c->a[2]);
        c->a[0] += a0;
        c->a[1] += a1;
        c->a[2] += a2;
        a2 = k * (t->b[0] - c->b[0]);
        a0 = k * (t->b[1] - c->b[1]);
        a1 = k * (t->b[2] - c->b[2]);
        c->b[0] += a2;
        c->b[1] += a0;
        c->b[2] += a1;
        px = k * (t->pos[0] - c->pos[0]);
        py = k * (t->pos[1] - c->pos[1]);
        pz = k * (t->pos[2] - c->pos[2]);
        c->pos[0] += px;
        c->pos[1] += py;
        c->pos[2] += pz;
    }
    t->steps--;
    return t->steps;
}

/* shape c536:01E00330: module copy of main-program func_0027F180 (rules/ta_misc.c): reset every vertex colour to white with the given alpha, then refresh the model. */

typedef struct Vertex_c536_01E00330 {
    u8 pad0[0x10];
    u64 lower : 32;
    u64 color : 24;
    u64 upper : 8;
    u8 pad18[3];
    u8 alpha;
    u8 pad1C[0x14];
} Vertex_c536_01E00330;

typedef struct Count_c536_01E00330 {
    s16 count : 12;
    s16 reserved : 4;
} Count_c536_01E00330;

typedef struct Object_c536_01E00330 {
    u8 pad0[0x78];
    Vertex_c536_01E00330 *vertices;
    s32 field7C;
    s16 field80;
    Count_c536_01E00330 field82;
    u8 pad84[0xC];
    s32 field90;
} Object_c536_01E00330;

static s32 func_01E00330_c605(void *arg0, s32 arg1, f32 *arg2) {
    Object_c536_01E00330 *object = arg0;
    s32 result;
    s32 i;

    if (arg2 != NULL) {
        result = func_001DA2B0(object, 0, arg2[0], arg2[1]);
    } else {
        result = func_001D9F00(object, 1);
    }
    for (i = 0; i < object->field82.count; i++) {
        object->vertices[i].color = 0xFFFFFF;
        object->vertices[i].alpha = arg1;
    }
    dotr_practice_c605_card(result ? (const void *)object->field90 : NULL, object, NULL);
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

static s32 func_01E00440_c605(s32 obj, Cam_b001_01E00A30 *cam, Emit_b001_01E00A30 *e, Vec_b001_01E00A30 *vel) {
    (void)obj;
    extern s32 func_00205440(void *, void *, void *, f32 *);
    /* In fixed-UV mode these four shorts occupy the floating sampler view. */
    _Static_assert(__builtin_offsetof(Emit_b001_01E00A30, fw) == 0x28 &&
                   __builtin_offsetof(Emit_b001_01E00A30, pts) == 0x30 &&
                   sizeof(Pt_b001_01E00A30) == 16, "LkAssignUVST3 emitter layout");
    s16 sampler[4];
    __builtin_memcpy(sampler, &e->fw, sizeof(sampler));
    if (e->flags != 0x40080001 || e->w != 24 || e->h != 32 ||
        sampler[0] != 0 || sampler[1] != 0 || sampler[2] != 128 || sampler[3] != 64 ||
        e->count < 0 || e->count > 16 || e->color.r != 128 ||
        e->color.g != 128 || e->color.b != 128 || e->color.a > 128) {
        dotr_practice_c605_flame(NULL);
        return 0;
    }

    /* One set of rotated offsets for the entire emitter. Preserve the
     * source multiply order (size first, then the aspect scale). */
    static const s16 angles[4] = {135, 45, 225, 315};
    f32 dx[4], dy[4];
    if (e->count != 0) {
        for (unsigned j = 0; j < 4; ++j) {
            f32 radians = 0.017453292f * ((e->angle + angles[j]) % 360);
            dx[j] = 0.75f * (e->size * func_0020B620(radians));
            dy[j] = e->size * func_0020B730(radians);
        }
    }
    for (s32 i = 0; i < e->count; ++i) {
        Pt_b001_01E00A30 *point = &e->pts[i];
        point->x += vel->x;
        point->y += vel->y;
        if (i == e->count - 1)
            e->cur = e->angle;
        if (!dotr_effect_step_particle(e, i)) {
            dotr_practice_c605_flame(NULL);
            return 0;
        }
        if (point->life < 0)
            continue;
        _Alignas(16) dotr_effect_quad_t points;
        dotr_c605_flame_t flame = {.u = e->u, .v = e->v, .gain = e->color.a};
        for (unsigned corner = 0; corner < 4; ++corner) {
            points[corner][0] = point->x + dx[corner];
            points[corner][1] = point->y + dy[corner];
            points[corner][2] = point->z;
        }
        dotr_geom_transform_points(points, cam->view, points, 4);
        if (dotr_effect_quad_xy(points, flame.x, flame.y, NULL))
            dotr_practice_c605_flame(&flame);
    }
    e->cx += vel->x;
    e->cy += vel->y;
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

static s32 func_01E00FD0_c605(s32 obj, Emit_b000_01E01140 *e, Cam_b000_01E01140 *cam) {
    (void)obj;
    if (e->flags != 0x50080003 || e->r.i.w != 32 || e->r.i.h != 32 ||
        e->r.i.u0 != 0 || e->r.i.v0 != 0 || e->r.i.tw != 128 || e->r.i.th != 64 ||
        e->count < 0 || e->count > 256 || e->nframes != 8 || e->rate < 0 ||
        e->color.r != 128 || e->color.g != 128 || e->color.b != 128 || e->color.a > 128) {
        dotr_practice_c605_flake(NULL);
        return 0;
    }
    if (!e->rate)
        e->rate = 1;

    f32 matrix[16];
    func_0020C630(matrix, &e->rot);
    for (s32 i = 0; i < e->count; ++i) {
        Vec4f p = {e->pts[i].x, e->pts[i].y, e->pts[i].z, 0.0f};
        Vec4f rotated;
        func_0020CDD0(&rotated, matrix, &p);
        e->pts[i].x = rotated.x;
        e->pts[i].y = rotated.y;
        e->pts[i].z = rotated.z;
    }
    for (s32 i = 0; i < e->count; ++i) {
        const s32 cell = e->pts[i].frame;
        if (cell < 0 || cell >= 8) {
            dotr_practice_c605_flake(NULL);
            return 0;
        }
        e->r.i.u = 32 * (cell % 4);
        e->r.i.v = 32 * (cell / 4);
        Vec4f position = {e->pts[i].x, e->pts[i].y, e->pts[i].z, 1.0f};
        f32 x, y, w;
        if (e->pts[i].t >= 0 && dotr_effect_project_xy(&position, cam->view, &x, &y, &w) &&
            dotr_effect_visible(x, y)) {
            const f32 half = 1.25f * func_001018E0(e->size, w);
            const dotr_c605_flake_t flake = {
                .left = x - half, .top = y - half,
                .right = x + half, .bottom = y + half,
                .cell = cell,
                .gain = e->pts[i].a < e->color.a ? e->pts[i].a : e->color.a,
            };
            dotr_practice_c605_flake(&flake);
        }
        e->pts[i].t++;
        if (e->pts[i].t % e->rate == 0 && ++e->pts[i].frame == e->nframes)
            e->pts[i].frame = 0;
    }
    return 0;
}

/* shape c605:01E028C0 (LkSortEraseCard), 352 insns, 1 copy: c602:01E01620-style card quad wiped from the bottom:
   lower corners at height 184 - h, UVs cut to the visible rows (h / 368), the object's three texture words copied
   into the packet tail, drawn at far z or the corners' mean depth once all four corners project */

typedef struct {
    u8 b, g, r, a;
} Src_c605_01E028C0;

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
} Vtx_c605_01E028C0;

typedef struct {
    u64 u : 14;
    u64 pad0 : 2;
    u64 v : 14;
    u64 pad1 : 34;
} UV_c605_01E028C0;

typedef struct {
    u64 v;
} Save1_c605_01E028C0;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    Vtx_c605_01E028C0 v[4];
    u8 pad70[8];
    Save1_c605_01E028C0 t0, t1, t2;
} Pkt_c605_01E028C0;

typedef struct {
    Vec4f v[4];
} Tbl_c605_01E028C0;

typedef struct {
    u8 pad0[0x60];
    Save1_c605_01E028C0 t0, t1, t2;
    u8 pad78[0x18];
    s32 f90;
} Obj_c605_01E028C0;

typedef struct {
    u8 pad0[4];
    s32 flags;
    f32 h;
    Src_c605_01E028C0 color;
    s16 u, v, w, hh;
} Spr_c605_01E028C0;

typedef struct {
    u8 pad[0x30];
    f32 view[1];
} Cam_c605_01E028C0;

static void func_01E00080_c605();

static s32 func_01E028C0_c605(Obj_c605_01E028C0 *o, Cam_c605_01E028C0 *cam, Spr_c605_01E028C0 *spr) {
    extern Tbl_c605_01E028C0 D_01E03E00_c605;
    extern s32 func_001D9F00(void *card, s32 withShadow);

    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    Tbl_c605_01E028C0 pts;
    s32 lit;
    f32 f;

    f = 184.0f - spr->h;
    pts = D_01E03E00_c605;
    pts.v[2].y = f;
    pts.v[3].y = f;
    lit = func_001D9F00(o, 1);
    if (spr->flags != 0x80801 || spr->u != 0 || spr->v != 0 || spr->w != 256 || spr->hh != 368 ||
        !(spr->h >= 0 && spr->h <= 368) || spr->color.r != 128 || spr->color.g != 128 ||
        spr->color.b != 128 || spr->color.a > 128) {
        dotr_practice_c605_card(NULL, NULL, NULL);
        return 0;
    }
    dotr_c605_erase_t erase = {.rows = (s32)(spr->hh * (spr->h / 368.0f)), .gain = spr->color.a};
    _Static_assert(sizeof(pts.v[0]) == 4 * sizeof(float), "effect point stride");
    _Alignas(16) dotr_effect_quad_t projected;
    dotr_geom_transform_points(projected, cam->view, pts.v, 4);
    if (dotr_effect_quad_xy(projected, erase.x, erase.y, NULL))
        dotr_practice_c605_card(lit ? (const void *)o->f90 : NULL, o, &erase);
    return 0;
}

/* shape c605:01E02E40 (c605), 881 insns, 1 copy: the c605 module main (c604:01E037D0's two-unit card form): needs
   unit A; on start copies and flags both units' cards, aims them at -150/150, sets up two 16-point emitters, the two
   erase sprites (h 368) and two 256-flake emitters; each tick turns the views, side 2/3 and 1/3 draw emitter, flakes
   (c605_CrushCard through an alias) and the erasing card shrinking by 18.4, then flips the cards back when bit
   0x1F/0x1E is set; 8 when the timer ends or after tick 35 on side 0; float arguments as block locals */

typedef struct {
    u8 b, g, r, a;
} Col_c605_01E02E40;

typedef struct {
    f32 x, y, z;
    u8 padC[0x64];
} Crd_c605_01E02E40;

typedef struct {
    u8 pad0[4];
    s32 flags;
    f32 h;
    Col_c605_01E02E40 color;
    s16 u, v, w, hh;
    s16 u0, v0;
    u8 pad1C[0x1A04];
} Erase_c605_01E02E40;

typedef struct {
    f32 x, y, z;
    s16 pad;
    s16 life;
} Pt1_c605_01E02E40;

typedef struct {
    s32 tex;
    s32 flags;
    Col_c605_01E02E40 color;
    f32 size;
    f32 x, y, z;
    s32 w1C;
    s16 h20, h22;
    s16 w, h;
    s16 tu, tv, tw, th;
    Pt1_c605_01E02E40 pts[16];
    s16 count;
    s16 angle;
    s16 cur;
    s16 h136;
    s16 h138;
    s16 step;
    s16 h13C;
    s16 h13E;
    s16 h140;
    u8 pad142[0xE];
} Em1_c605_01E02E40;

typedef struct {
    s32 x, y, z, w;
} I4_c605_01E02E40;

typedef struct {
    Vec4f pos;
    I4_c605_01E02E40 a;
    s32 b[4];
    f32 f30;
    f32 f34;
    u8 pad38[0x49];
    s8 lo : 5;
    s8 b5 : 1;
    s8 b6 : 1;
    s8 b7 : 1;
    u8 pad82[0x1E];
} __attribute__((aligned(16))) Unit_c605_01E02E40;

typedef struct {
    Vec4f pos;
    I4_c605_01E02E40 a;
    s32 b[3];
    u8 pad2C[4];
    f32 f30;
    f32 f34;
    u8 pad38[8];
    f32 x;
    f32 y;
    s32 steps;
    u8 pad4C[4];
} Ctl_c605_01E02E40;

typedef struct {
    f32 x, y;
    s32 z;
    u8 a;
    u8 b;
    s16 t;
} Flake_c605_01E02E40;

typedef struct {
    s32 tex;
    s32 flags;
    u8 b, g, r, a;
    f32 size;
    u8 pad10[0x10];
    s32 f20, f24, f28;
    u8 pad2C[4];
    s16 u, v, w, h;
    s16 u0, v0, tw, th;
    Flake_c605_01E02E40 *parts;
    s32 f44;
    s32 f48;
    f32 radius;
    f32 f50;
    u8 pad54[6];
    s16 count;
    s16 nframes;
    s16 rate;
} Emit_c605_01E02E40;

typedef struct {
    u8 pad00[0x10];
    s32 a[3];
    u8 pad1C[0x27];
    u8 f43;
} Src_c605_01E02E40;

typedef struct {
    Crd_c605_01E02E40 cam0;
    Crd_c605_01E02E40 cam1;
    Crd_c605_01E02E40 cam2;
    Erase_c605_01E02E40 sprA;
    Erase_c605_01E02E40 sprB;
    Em1_c605_01E02E40 emA;
    Em1_c605_01E02E40 emB;
    Unit_c605_01E02E40 cardA;
    Unit_c605_01E02E40 cardB;
    Ctl_c605_01E02E40 ctlA;
    Ctl_c605_01E02E40 ctlB;
    Emit_c605_01E02E40 emitA;
    Emit_c605_01E02E40 emitB;
    Flake_c605_01E02E40 ptsA[0x100];
    Flake_c605_01E02E40 ptsB[0x100];
    s32 tex;
    f32 dist;
    s32 timer;
    s32 side;
    s32 alpha;
    s32 tick;
    s32 flags;
    u8 pad5AEC[8];
    s32 w5AF4;
    s32 w5AF8;
    s32 cntA;
    s32 cntB;
    u8 pad5B04[0xC];
} Scene_c605_01E02E40;

static s32 func_01E02E40_c605(s32 arg0, s32 code) {
    Scene_c605_01E02E40 *g = (Scene_c605_01E02E40 *)arg0;
    extern void func_00195108(void *, s32);
    extern s32 func_00103260(s32 *out, s32 id);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);


    Vec4f v;
    s32 ot;
    s32 idA;
    s32 idB;
    Src_c605_01E02E40 *a;
    Src_c605_01E02E40 *b;
    s32 rv;
    s32 i;
    s32 fp;

    ot = 0; /* Native sinks own the ordered span. */
    idA = func_001F53A0();
    idB = func_001F5380();
    a = (Src_c605_01E02E40 *)func_001F5B30(idA);
    b = (Src_c605_01E02E40 *)func_001F5B30(idB);
    rv = 0;
    if (a == NULL) {
        return 8;
    }
    if (a == NULL && b == NULL) {
        return 8;
    }
    if (code == -2) {
        return 8;
    }
    if (code >= 0) {
        func_00195108(g, 0x5B10);
        func_00103890(&g->cam0);
        func_00103890(&g->cam1);
        func_00103890(&g->cam2);
        if (a) {
            g->cardA = *(Unit_c605_01E02E40 *)a;
        }
        if (b) {
            g->cardB = *(Unit_c605_01E02E40 *)b;
        }
        if (a) {
            func_001F59D0(idA, 1);
            g->cardA.b6 = 1;
            g->cardA.b5 = 1;
        }
        if (b) {
            func_001F59D0(idB, 1);
            g->cardB.b6 = 1;
            g->cardB.b5 = 1;
        }
        g->side = code;
        g->flags = 0;
        g->tick = 0;
        if (a) {
            a->f43 = 0;
        }
        if (b) {
            b->f43 = 0;
        }
        g->alpha = 0x80;
        g->w5AF4 = g->w5AF8 = 0x10;
        g->cntA = g->cntB = 0x17;
        g->ctlA.steps = 0x14;
        g->ctlA.x = -150.0f;
        g->ctlA.y = 0.0f;
        func_00205CB0(&g->cardA, g->ctlA.x, g->ctlA.y);
        g->ctlA.pos = ((Unit_c605_01E02E40 *)a)->pos;
        func_00205C40(g->cardA.b);
        g->ctlA.b[0] = g->ctlA.b[1] = g->ctlA.b[2] = 0;
        g->cardA.a.x = 0;
        g->cardA.a.y = 0x10000;
        g->cardA.a.z = 0x10000;
        g->ctlA.a = ((Unit_c605_01E02E40 *)a)->a;
        g->ctlA.f30 = g->ctlA.f34 = 0.1f;
        g->cardA.f30 = g->cardA.f34 = 1.0f;
        if (b) {
            g->ctlB.steps = 0x14;
            g->ctlB.x = 150.0f;
            g->ctlB.y = 0.0f;
            func_00205CB0(&g->cardB, g->ctlB.x, g->ctlB.y);
            g->ctlB.pos = ((Unit_c605_01E02E40 *)b)->pos;
            func_00205C40(g->cardB.b);
            g->ctlB.b[0] = g->ctlB.b[1] = g->ctlB.b[2] = 0;
            g->cardB.a.x = 0;
            g->cardB.a.y = 0x10000;
            g->cardB.a.z = 0x10000;
            g->ctlB.a = ((Unit_c605_01E02E40 *)b)->a;
            g->ctlB.f30 = g->ctlB.f34 = 0.1f;
            g->cardB.f30 = g->cardB.f34 = 1.0f;
        }
        g->timer = 0x32;
        g->emA.flags = g->emB.flags = 0x40080001;
        g->emA.tex = g->emB.tex = g->tex;
        g->emA.x = g->emB.x = 0.0f;
        g->emA.y = g->emB.y = -150.0f;
        g->emA.z = g->emB.z = 0.0f;
        g->emA.w1C = g->emB.w1C = 0;
        g->emA.h20 = g->emB.h20 = 0;
        g->emA.h22 = g->emB.h22 = 0;
        g->emA.w = g->emB.w = 0x18;
        g->emA.h = g->emB.h = 0x20;
        g->emA.tu = g->emB.tu = 0;
        g->emA.tv = g->emB.tv = 0;
        g->emA.tw = g->emB.tw = 0x80;
        g->emA.th = g->emB.th = 0x40;
        g->emA.size = g->emB.size = 100.0f;
        g->emA.count = g->emB.count = 0x10;
        g->emA.step = g->emB.step = 0;
        g->emA.h13C = g->emB.h13C = 1;
        g->emA.h140 = g->emB.h140 = 0xA;
        g->emA.color.r = g->emB.color.r = 0x80;
        g->emA.color.g = g->emB.color.g = 0x80;
        g->emA.color.b = g->emB.color.b = 0x80;
        g->emA.color.a = g->emB.color.a = 0x40;
        g->emA.angle = g->emB.angle = 0;
        for (i = 0; i < g->emB.count; i++) {
            g->emA.pts[i].x = g->emB.pts[i].x = g->emB.x + -160.0f + 20.0f * i;
            g->emA.pts[i].y = g->emB.pts[i].y = g->emB.y + (func_0019A5C8() % 32 - 16);
            g->emA.pts[i].z = g->emB.pts[i].z = g->emB.z;
            g->emA.pts[i].life = -g->emA.step * i;
            g->emB.pts[i].life = -g->emB.step * i;
            g->emA.pts[i].pad = func_0019A5C8() % 10;
            g->emB.pts[i].pad = func_0019A5C8() % 10;
            g->emA.h13E = g->emA.h140 - 1;
            g->emB.h13E = g->emB.h140 - 1;
        }
        g->sprA.flags = g->sprB.flags = 0x80801;
        g->sprA.h = g->sprB.h = 368.0f;
        g->sprA.u = g->sprB.u = 0;
        g->sprA.v = g->sprB.v = 0;
        g->sprA.u0 = g->sprB.u0 = 0;
        g->sprA.v0 = g->sprB.v0 = 0;
        g->sprA.w = g->sprB.w = 0x100;
        g->sprA.hh = g->sprB.hh = 0x170;
        g->sprA.color.r = g->sprB.color.r = 0x80;
        g->sprA.color.g = g->sprB.color.g = 0x80;
        g->sprA.color.b = g->sprB.color.b = 0x80;
        g->sprA.color.a = g->sprB.color.a = 0x80;
        g->emitA.tex = g->tex;
        g->emitA.flags = 0x50080003;
        g->emitA.r = 0x80;
        g->emitA.g = 0x80;
        g->emitA.b = 0x80;
        g->emitA.a = 0x80;
        g->emitA.size = 6.0f;
        g->emitA.f20 = 0;
        g->emitA.f24 = 0;
        g->emitA.f28 = 0;
        g->emitA.u = 0;
        g->emitA.v = 0;
        g->emitA.w = 0x20;
        g->emitA.h = 0x20;
        g->emitA.u0 = 0;
        g->emitA.v0 = 0;
        g->emitA.tw = 0x80;
        g->emitA.th = 0x40;
        g->emitA.parts = g->ptsA;
        g->emitA.f44 = 0;
        g->emitA.f48 = 0;
        g->emitA.radius = 15.0f;
        g->emitA.count = 0x100;
        g->emitA.nframes = 8;
        g->emitA.rate = 8;
        for (i = 0; i < g->emitA.count; i++) {
            g->ptsA[i].x = 0.1f * (func_0019A5C8() % 2560 - 1280);
            g->ptsA[i].y = (184.0f - g->sprA.h) + 0.1f * (func_0019A5C8() % 920);
            g->ptsA[i].z = 0;
            g->ptsA[i].t = -(func_0019A5C8() % 12);
            g->ptsA[i].a = 0x80;
            g->ptsA[i].b = 0;
        }
        g->emitB.tex = g->tex;
        g->emitB.flags = 0x50080003;
        g->emitB.r = 0x80;
        g->emitB.g = 0x80;
        g->emitB.b = 0x80;
        g->emitB.a = 0x80;
        g->emitB.size = 6.0f;
        g->emitB.f20 = 0;
        g->emitB.f24 = 0;
        g->emitB.f28 = 0;
        g->emitB.u = 0;
        g->emitB.v = 0;
        g->emitB.w = 0x20;
        g->emitB.h = 0x20;
        g->emitB.u0 = 0;
        g->emitB.v0 = 0;
        g->emitB.tw = 0x80;
        g->emitB.th = 0x40;
        g->emitB.parts = g->ptsB;
        g->emitB.f44 = 0;
        g->emitB.f48 = 0;
        g->emitB.radius = 15.0f;
        g->emitB.count = 0x100;
        g->emitB.nframes = 8;
        g->emitB.rate = 8;
        for (i = 0; i < g->emitB.count; i++) {
            g->ptsB[i].x = 0.1f * (func_0019A5C8() % 2560 - 1280);
            g->ptsB[i].y = (184.0f - g->sprB.h) + 0.1f * (func_0019A5C8() % 920);
            g->ptsB[i].z = 0;
            g->ptsB[i].t = -(func_0019A5C8() % 12);
            g->ptsB[i].a = 0x80;
            g->ptsB[i].b = 0;
        }
        g->cam0.x = g->cam0.y = g->cam0.z = 0.1f;
        return 0;
    }
    if (func_00104520(g->flags, 0x1F)) {
        g->dist = -150.0f;
    } else {
        g->dist = 150.0f;
    }
    { f32 fs2 = 0.0f; func_00103920(&g->cam0, g->dist, fs2); }
    { f32 fs1; f32 fs2; fs1 = -150.0f; fs2 = 0.0f; func_00103920(&g->cam1, fs1, fs2); }
    { f32 fs2 = 0.0f; func_00103920(&g->cam2, 150.0f, fs2); }
    if (g->side == 0) {
        g->flags |= 0xC0000000;
    }
    if (b == NULL && g->side == 1 && g->tick > 0x14) {
        g->flags |= 0x40000000;
    }
    if (b == NULL && g->side == 3 && g->tick > 0x14) {
        g->flags |= 0x40000000;
    }
    v.x = v.z = 0.0f;
    v.y = 16.0f;
    if (g->side == 2 || g->side == 3) {
        if (g->emA.y < 202.0f) {
            v.y = 16.0f;
        } else {
            v.y = 0.0f;
            func_00103470(&g->emA.color.a, 0, 8);
        }
        func_01E00440_c605(ot, (Cam_b001_01E00A30 *)&g->cam1, (Emit_b001_01E00A30 *)&g->emA,
                           (Vec_b001_01E00A30 *)&v);
        func_01E00FD0_c605(ot, (Emit_b000_01E01140 *)&g->emitA, (Cam_b000_01E01140 *)&g->cam1);
        c605_01E03C10(&g->sprA, &g->emitA, g->ptsA);
    }
    v.y = 16.0f;
    if (g->side == 1 || g->side == 3) {
        if (g->emB.y < 202.0f) {
            v.y = 16.0f;
        } else {
            v.y = 0.0f;
            func_00103470(&g->emB.color.a, 0, 8);
        }
        func_01E00440_c605(ot, (Cam_b001_01E00A30 *)&g->cam2, (Emit_b001_01E00A30 *)&g->emB,
                           (Vec_b001_01E00A30 *)&v);
        func_01E00FD0_c605(ot, (Emit_b000_01E01140 *)&g->emitB, (Cam_b000_01E01140 *)&g->cam2);
        c605_01E03C10(&g->sprB, &g->emitB, g->ptsB);
    }
    dotr_duel_effect_card_session();
    if (b) {
        if (g->side == 1 || g->side == 3) {
            func_01E028C0_c605((Obj_c605_01E028C0 *)&g->cardB, (Cam_c605_01E028C0 *)&g->cam2,
                               (Spr_c605_01E028C0 *)&g->sprB);
            { f32 fs2 = 18.4f; func_00103540(&g->sprB.h, 0.0f, fs2); }
            if (func_00104520(g->flags, 0x1E) == 0) {
                g->cntB--;
                if (g->cntB < 0) {
                    g->flags |= 0x40000000;
                }
            }
        }
    }
    if (g->side == 2 || g->side == 3) {
        func_01E028C0_c605((Obj_c605_01E028C0 *)&g->cardA, (Cam_c605_01E028C0 *)&g->cam1,
                           (Spr_c605_01E028C0 *)&g->sprA);
        { f32 fs1 = 0.0f; f32 fs2 = 18.4f; func_00103540(&g->sprA.h, fs1, fs2); }
        if (func_00104520(g->flags, 0x1F) == 0) {
            g->cntA--;
            if (g->cntA < 0) {
                g->flags |= 0x80000000;
            }
        }
    }
    if (b && (g->side == 2 || g->side == 0)) {
        if (func_00104520(g->flags, 0x1F)) {
            if (func_00104520(g->flags, 1) == 0) {
                if (func_01E00120_c605((Cam_c536_01E00120 *)&g->cardB, (Cam_c536_01E00120 *)&g->ctlB) == 0) {
                    g->flags |= 2;
                    g->cardB.a.x = b->a[0];
                    g->cardB.a.y = b->a[1];
                    g->cardB.a.z = b->a[2];
                    func_001F59D0(idB, 0);
                }
                func_01E00330_c605(&g->cardB, g->alpha, 0);
            }
        } else {
            func_01E00330_c605(&g->cardB, g->alpha, &g->ctlB.x);
        }
    }
    if (g->side == 1 || g->side == 0) {
        if (func_00104520(g->flags, 0x1E)) {
            if (func_00104520(g->flags, 0) == 0) {
                if (func_01E00120_c605((Cam_c536_01E00120 *)&g->cardA, (Cam_c536_01E00120 *)&g->ctlA) == 0) {
                    g->flags |= 1;
                    g->cardA.a.x = a->a[0];
                    g->cardA.a.y = a->a[1];
                    g->cardA.a.z = a->a[2];
                    func_001F59D0(idA, 0);
                }
                func_01E00330_c605(&g->cardA, g->alpha, 0);
            }
        } else {
            func_01E00330_c605(&g->cardA, g->alpha, &g->ctlA.x);
        }
    }
    g->tick++;
    if (--g->timer == 0) {
        rv = 8;
    }
    if (g->side == 0 && g->tick > 0x23) {
        rv = 8;
    }
    return rv;
}

/* shape c605:01E03C10, 116 insns: steps the falling flakes: each live flake sinks by 4, 5 or 6 (by its index) and clears its
   flags; each dead one is respawned at a random spot near the top at full alpha; clears the block flags when the scroll is 0 */

typedef struct {
    f32 x;
    f32 y;
    s32 z;
    u8 a;
    u8 b;
    s16 live;
} Flake_c605_01E03C10;

typedef struct {
    u8 pad0[8];
    f32 scroll;
} Scene_c605_01E03C10;

typedef struct {
    u8 pad0[0xB];
    u8 flags[0x4F];
    s16 count;
} Block_c605_01E03C10;

static void func_01E03C10_c605(void *raw_s, void *raw_b, void *raw_f) {
    Scene_c605_01E03C10 *s = raw_s;
    Block_c605_01E03C10 *b = raw_b;
    Flake_c605_01E03C10 *f = raw_f;
    extern s32 func_00103470(u8 *p, u8 target, s32 step);
    s32 i;
    s32 live;

    for (i = 0; i < b->count; i++) {
        live = f->live;
        if (live != 0) {
            if (i % 3 == 0) {
                f->y -= 4.0f;
            } else if (i % 3 == 1) {
                f->y -= 5.0f;
            } else {
                f->y -= 6.0f;
            }
            func_00103470(&f->a, 0, 8);
        } else if ((s16)live == 0) {
            f->x = 0.1f * (f32)(func_0019A5C8() % 2560 - 0x500);
            f->y = (184.0f - s->scroll) + 0.1f * (f32)(func_0019A5C8() % 920);
            f->z = 0;
            f->live = 0;
            f->a = 0x80;
            f->b = 0;
        }
        f++;
    }
    if (s->scroll == 0.0f) {
        func_00103470(b->flags, 0, 0x20);
    }
}
