#include "common.h"
#include "dreamcast/effect_screen.h"
#include "dreamcast/effect_cell.h"
#include "dreamcast/c557_draw.h"

static unsigned project_leader_hit(dotr_c557_draw_t *draw, unsigned at, void *source, void *view) {
    return dotr_effect_project_xy(source, view, &draw->x[at], &draw->y[at], &draw->w[at]);
}

static void submit_leader_hit_quad(enum dotr_c557_kind kind, dotr_c557_draw_t *draw) {
    const f32 *w = draw->w;
    draw->order = func_001A23B0((w[0] + w[1] + w[2] + w[3]) / 4.0f);
    dotr_practice_c557_draw(kind, draw);
}

/* shape b000:01E00080, 31 insns, 12 copies: colour the two vertices of a line packet; mode 0 = colour on the
   first vertex (second black), else on the second (first black); alpha and q = 1.0 on both */

typedef struct Src_b000_01E00080 {
    u8 b, g, r, a;
} Src_b000_01E00080;

typedef struct Xyz_b000_01E00080 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b000_01E00080;

typedef struct Vtx_b000_01E00080 {
    u8 r, g, b, a;
    f32 q;
    Xyz_b000_01E00080 p;
} Vtx_b000_01E00080;

typedef struct Pk_b000_01E00080 {
    u8 head[0x10];
    Vtx_b000_01E00080 v[2];
} Pk_b000_01E00080;


/* static in its module (callers that include this file #define OVL_LOCAL static first) */

static void func_01E00080_c557(Pk_b000_01E00080 *p, Src_b000_01E00080 *s, s32 mode) {
    if (mode == 0) {
        p->v[0].r = s->r;
        p->v[0].g = s->g;
        p->v[0].b = s->b;
        p->v[1].r = 0;
        p->v[1].g = 0;
        p->v[1].b = 0;
    } else {
        p->v[0].r = 0;
        p->v[0].g = 0;
        p->v[0].b = 0;
        p->v[1].r = s->r;
        p->v[1].g = s->g;
        p->v[1].b = s->b;
    }
    p->v[0].a = s->a;
    p->v[0].q = 1.0f;
    p->v[1].a = s->a;
    p->v[1].q = 1.0f;
    p->v[0].p.f = 0;
    p->v[1].p.f = 0;
}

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

static void func_01E00100_c557(Vtx_b000_01E00100 *v, Src_b000_01E00100 *s) {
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

static s32 func_01E001A0_c557(s32 obj, Cam_b001_01E00A30 *cam, Emit_b001_01E00A30 *e, Vec_b001_01E00A30 *vel) {
    (void)obj;
    const unsigned flags = e->flags;
    if ((flags != 0x481u && flags != 0x81u) || e->w != 16 || e->h != 16 ||
        e->count != 8) {
        dotr_practice_c557_draw(DOTR_C557_FLAME_ADD, NULL);
        return 0;
    }
    const enum dotr_c557_kind kind = flags & 0x400u ? DOTR_C557_FLAME_SUB : DOTR_C557_FLAME_ADD;
    for (unsigned i = 0; i < 8; ++i) {
        Pt_b001_01E00A30 *p = &e->pts[i];
        func_001036A0(&p->x, vel);
        if (!dotr_effect_step_particle(e, i)) {
            dotr_practice_c557_draw(kind, NULL);
            return 0;
        }
        if (p->life < 0)
            continue;
        if (e->u != 240 || e->v < 0 || e->v > 112 || (e->v & 15)) {
            dotr_practice_c557_draw(kind, NULL);
            return 0;
        }
        dotr_c557_draw_t draw = {
            .r = e->color.r, .g = e->color.g, .b = e->color.b,
            .gain = e->color.a, .cell = e->v / 16,
        };
        unsigned visible = 0;
        for (unsigned j = 0; j < 4; ++j) {
            Vec_b001_01E00A30 point = {
                j & 1 ? p->x + e->size : p->x - e->size,
                j & 2 ? p->y - e->size : p->y + e->size,
                p->z, 0,
            };
            visible |= project_leader_hit(&draw, j, &point, cam->view) << j;
        }
        if (visible == 15)
            submit_leader_hit_quad(kind, &draw);
    }
    e->cur = e->angle;
    return 0;
}

/* shape b013:01E010C0, 376 insns, 42 copies: 60-point spark sprite draw (sibling of b001:01E03860).
   Calls the module colour helper at 0x1E00100 (shape b000:01E00100) as a plain extern: nothing is kept
   in a scratch register across that call, so it need not be static in this file. */

typedef struct {
    u8 b, g, r, a;
} Src_b013_01E010C0;

typedef struct {
    u16 s : 14;
    u16 s_pad : 2;
    u16 t : 14;
    u16 t_pad : 2;
} Uv_b013_01E010C0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    union {
        Uv_b013_01E010C0 i;
        f32 f[2];
    } st;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Vtx_b013_01E010C0;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    Vtx_b013_01E010C0 v[4];
    u8 tail[0x20];
} Pkt_b013_01E010C0;

typedef struct {
    f32 x, y, z, w;
} Vec_b013_01E010C0;

typedef struct {
    f32 x, y, z;
} Pt_b013_01E010C0;

typedef struct {
    void *texture;
    s32 flags;
    Src_b013_01E010C0 color;
    f32 r;
    union {
        struct {
            s16 u, v, w, h;
        } i;
        struct {
            f32 u, v, w, h;
        } f;
    } uv;
    Pt_b013_01E010C0 pts[60];
} Spark_b013_01E010C0;

typedef struct {
    u8 pad[0x30];
    f32 view[1];
} Cam_b013_01E010C0;

extern void c557_01E00100(Pkt_b013_01E010C0 *p, Src_b013_01E010C0 *s);

static s32 func_01E00D30_c557(s32 obj, Spark_b013_01E010C0 *sp, Cam_b013_01E010C0 *cam, s32 mode) {
    (void)obj;
    if ((u32)sp->flags != 0x80000001u || sp->uv.i.u != 176 || sp->uv.i.v != 96 ||
        sp->uv.i.w != 32 || sp->uv.i.h != 32) {
        dotr_practice_c557_draw(DOTR_C557_SPARK, NULL);
        return 0;
    }
    for (unsigned i = 0; i < 60; ++i) {
        Pt_b013_01E010C0 *p = &sp->pts[i];
        func_00103620(p, mode);
        dotr_c557_draw_t draw = {
            .r = sp->color.r, .g = sp->color.g, .b = sp->color.b, .gain = sp->color.a,
        };
        unsigned visible = 0;
        for (unsigned j = 0; j < 4; ++j) {
            Vec_b013_01E010C0 point = {
                j & 1 ? p->x + sp->r : p->x - sp->r,
                j & 2 ? p->y - sp->r : p->y + sp->r,
                p->z, 0,
            };
            visible |= project_leader_hit(&draw, j, &point, cam->view) << j;
        }
        if (visible == 15)
            submit_leader_hit_quad(DOTR_C557_SPARK, &draw);
    }
    return 0;
}

/* shape b000:01E04EC0, 148 insns, 12 copies: seed n points with random positions: flag 0x1D set and v < 0:
   +-50 / +-50 / 0..50, flag set and v >= 0: +-240 / +-240 / 240..480, flag clear: tenths of +-240 / 0..240 */

typedef struct Pt_b000_01E04EC0 {
    f32 x, y, z, w;
} Pt_b000_01E04EC0;

typedef struct Obj_b000_01E04EC0 {
    s32 flags;
    u8 pad4[4];
    f32 f8;
    s32 count;
    Pt_b000_01E04EC0 pts[1];
} Obj_b000_01E04EC0;

static s32 func_01E01310_c557(Obj_b000_01E04EC0 *o, s32 n, f32 v) {
    extern f32 func_001A6970(f32);
    extern s32 func_0019A5C8(void);
    s32 i;

    o->f8 = func_001A6970(v);
    o->count = n;
    for (i = 0; i < o->count; i++) {
        if (func_00104520(o->flags, 0x1D) != 0) {
            if (v < 0.0f) {
                o->pts[i].x = func_0019A5C8() % 100 - 50;
                o->pts[i].y = func_0019A5C8() % 100 - 50;
                o->pts[i].z = func_0019A5C8() % 50;
            } else {
                o->pts[i].x = func_0019A5C8() % 480 - 240;
                o->pts[i].y = func_0019A5C8() % 480 - 240;
                o->pts[i].z = func_0019A5C8() % 240 + 240;
            }
        } else {
            o->pts[i].x = 0.1f * (func_0019A5C8() % 480 - 240);
            o->pts[i].z = 0.1f * (func_0019A5C8() % 480 - 240);
            o->pts[i].y = 0.1f * (func_0019A5C8() % 240);
        }
    }
    return 0;
}

/* shape b000:01E05110, 344 insns, 12 copies: draws falling streaks (rain/snow): each point is drawn as a line
   from it along its normalised direction, then moved; points that fall past the floor are reseeded (the two
   ranges of b000:01E04EC0); drawn twice with flag 0x1C. Calls the module's line colour helper (b000:01E00080),
   included above as a static function. */

typedef struct Pt_b000_01E05110 {
    f32 x, y, z, w;
} Pt_b000_01E05110;

typedef struct Obj_b000_01E05110 {
    s32 flags;
    Src_b000_01E00080 color;
    f32 len;
    s32 count;
    Pt_b000_01E05110 pts[1];
} Obj_b000_01E05110;

typedef struct Cam_b000_01E05110 {
    u8 pad[0x30];
    f32 view[1];
} Cam_b000_01E05110;

typedef struct LPk_b000_01E05110 {
    s16 size;
    s16 flags;
    s32 pad4;
    u64 regs;
    Vtx_b000_01E00080 v[2];
} LPk_b000_01E05110;

static s32 func_01E01560_c557(s32 obj, Obj_b000_01E05110 *o, Cam_b000_01E05110 *cam, f32 v) {
    (void)obj;
    if (o->flags != 0x10000001 || o->count != 64 || v != -3.0f) {
        dotr_practice_c557_draw(DOTR_C557_RAIN, NULL);
        return 0;
    }
    for (unsigned i = 0; i < 64; ++i) {
        Vec4f a = {o->pts[i].x, o->pts[i].y, o->pts[i].z, 0};
        Vec4f b = a;
        dotr_c557_draw_t draw = {
            .r = o->color.r, .g = o->color.g, .b = o->color.b, .gain = o->color.a,
        };
        const unsigned first = project_leader_hit(&draw, 0, &a, cam->view);
        func_0020D070(&a);
        b.x += a.x * o->len;
        b.y += a.y * o->len;
        b.z += a.z * o->len;
        const unsigned second = project_leader_hit(&draw, 1, &b, cam->view);
        o->pts[i].x -= a.x * v;
        o->pts[i].y -= a.y * v;
        o->pts[i].z -= a.z * v;
        if (o->pts[i].y <= 0.0f) {
            o->pts[i].x = 0.1f * (func_0019A5C8() % 480 - 240);
            o->pts[i].z = 0.1f * (func_0019A5C8() % 480 - 240);
            o->pts[i].y = 0.1f * (func_0019A5C8() % 240);
        }
        if (first && second) {
            draw.order = func_001A23B0((draw.w[0] + draw.w[1]) / 2.0f);
            dotr_practice_c557_draw(DOTR_C557_RAIN, &draw);
        }
    }
    return 0;
}

/* shape c557:01E01AC0 (c557), 483 insns, 1 copy: the c557 module main: on start clears the 0x11D0 scene (timer 50),
   five cameras, 64 falling streaks (20), two flame emitters (texture 15, 12/15 size), three 60-point sparks; each
   tick steps the cameras, draws the streaks (-3), both emitters (scale 1.02/1.03), and from ticks 12/15/18 one more
   spark each, swinging with the sine of its angle; 8 when the timer ends */

typedef struct {
    u8 b, g, r, a;
} Col_c557_01E01AC0;

typedef struct {
    f32 x, y, z;
    u8 padC[0x14];
    u8 pos[0x50];
} Cam_c557_01E01AC0;

typedef struct {
    f32 x, y, z;
    s16 hC;
    s16 hE;
} Pt_c557_01E01AC0;

typedef struct {
    s32 texture;
    s32 flags;
    Col_c557_01E01AC0 color;
    f32 size;
    f32 cx;
    f32 cy;
    f32 z0;
    s32 w1C;
    s16 rect[8];
    Pt_c557_01E01AC0 pt[16];
    s16 count;
    u8 pad132[4];
    s16 h136;
    s16 h138;
    s16 step;
    s16 h13C;
    s16 h13E;
    s16 h140;
    u8 pad142[0xE];
} Emit_c557_01E01AC0;

typedef struct {
    f32 x, y, z;
} SPt_c557_01E01AC0;

typedef struct {
    s32 texture;
    s32 flags;
    Col_c557_01E01AC0 color;
    f32 size;
    s16 u, v, w, h;
    u8 pad18[8];
    SPt_c557_01E01AC0 pts[60];
} Spark_c557_01E01AC0;

typedef struct {
    s32 flags;
    Col_c557_01E01AC0 color;
    f32 len;
    s32 count;
    Vec4f pts[64];
} Rain_c557_01E01AC0;

typedef struct {
    Cam_c557_01E01AC0 cam0;
    Emit_c557_01E01AC0 e0;
    Emit_c557_01E01AC0 e1;
    Cam_c557_01E01AC0 cams[3];
    Spark_c557_01E01AC0 sp[3];
    s32 ang[3];
    s32 n;
    Cam_c557_01E01AC0 cam4;
    Rain_c557_01E01AC0 rain;
    s32 timer;
    s32 code;
    s32 t;
    s32 z;
} Scene_c557_01E01AC0;

static s32 func_01E01AC0_c557(s32 arg0, s32 code) {
    Scene_c557_01E01AC0 *g = (Scene_c557_01E01AC0 *)arg0;
    extern u8 *func_00207500(void);
    extern void func_00195108(void *, s32);
    extern void func_00103890(void *);
    extern s32 func_00103260(s32 *out, s32 id);
    extern s32 func_001039A0(void *obj);
    extern void func_001038D0(void *);
    extern void func_001F53B0(s32, void *);
    Vec4f sc;
    s32 tex __attribute__((aligned(16)));
    s32 ot;
    s32 i;
    s32 j;
    f32 v;

    ot = 0;
    if (code >= 0) {
        func_00195108(g, 0x11D0);
        g->z = 0;
        g->timer = 50;
        g->code = code;
        func_00103890(g);
        func_00103890(&g->cam4);
        for (i = 0; i < 3; i++) {
            func_00103890(&g->cams[i]);
        }
        g->rain.flags = 0x10000001;
        g->rain.color.r = 0x80;
        g->rain.color.g = 0x30;
        g->rain.color.b = 0x30;
        g->rain.color.a = 0x80;
        v = 20.0f;
        func_01E01310_c557((Obj_b000_01E04EC0 *)&g->rain, 64, v);
        tex = 0;
        g->e0.texture = tex;
        g->e0.flags = 0x481;
        g->e0.cx = 0.0f;
        g->e0.cy = 5.0f;
        g->e0.z0 = 0.0f;
        g->e0.w1C = 0;
        g->e0.rect[4] = 0xF0;
        g->e0.rect[5] = 0;
        g->e0.rect[2] = 0x10;
        g->e0.rect[3] = 0x10;
        g->e0.rect[6] = 0x100;
        g->e0.rect[7] = 0x100;
        g->e0.size = 12.0f;
        g->e0.count = 8;
        g->e0.step = 3;
        g->e0.h13C = 1;
        g->e0.h140 = 8;
        g->e0.h136 = 10;
        g->e0.h138 = 10;
        g->e0.color.r = 0x40;
        g->e0.color.g = 0x20;
        g->e0.color.b = 0x60;
        g->e0.color.a = 0x60;
        for (i = 0; i < 16; i++) {
            g->e0.pt[i].x = g->e0.cx + (func_0019A5C8() % 20 - 10);
            g->e0.pt[i].y = g->e0.cy + (func_0019A5C8() % 16 - 4);
            g->e0.pt[i].z = g->e0.z0;
            g->e0.pt[i].hE = -g->e0.step * i;
            g->e0.pt[i].hC = 0;
            g->e0.h13E = g->e0.h140 - 1;
        }
        g->e1.texture = tex;
        g->e1.flags = 0x81;
        g->e1.cx = 0.0f;
        g->e1.cy = 10.0f;
        g->e1.z0 = 0.0f;
        g->e1.w1C = 0;
        g->e1.rect[4] = 0xF0;
        g->e1.rect[5] = 0;
        g->e1.rect[2] = 0x10;
        g->e1.rect[3] = 0x10;
        g->e1.rect[6] = 0x100;
        g->e1.rect[7] = 0x100;
        g->e1.size = 15.0f;
        g->e1.count = 8;
        g->e1.step = 3;
        g->e1.h13C = 1;
        g->e1.h140 = 8;
        g->e1.h136 = 20;
        g->e1.h138 = 20;
        g->e1.color.r = 0x80;
        g->e1.color.g = 0;
        g->e1.color.b = 0;
        g->e1.color.a = 0x60;
        for (i = 0; i < 16; i++) {
            g->e1.pt[i].x = g->e1.cx + (func_0019A5C8() % 20 - 10);
            g->e1.pt[i].y = g->e1.cy + (func_0019A5C8() % 16 - 4);
            g->e1.pt[i].z = g->e1.z0;
            g->e1.pt[i].hE = -g->e1.step * i;
            g->e1.pt[i].hC = 0;
            g->e1.h13E = g->e1.h140 - 1;
        }
        for (i = 0; i < 3; i++) {
            g->sp[i].texture = tex;
            g->sp[i].size = 2.0f;
            for (j = 0; j < 60; j++) {
                if (func_00104520(g->sp[i].flags, 0x1D)) {
                    g->sp[i].pts[j].x = func_0019A5C8() % 100 - 50;
                    g->sp[i].pts[j].z = func_0019A5C8() % 50;
                    g->sp[i].pts[j].y = func_0019A5C8() % 100 - 50;
                } else {
                    g->sp[i].pts[j].x = func_0019A5C8() % 50 - 25;
                    g->sp[i].pts[j].y = func_0019A5C8() % 25;
                    g->sp[i].pts[j].z = func_0019A5C8() % 50 - 25;
                }
            }
            g->sp[i].flags = 0x80000001;
            g->sp[i].u = 0xB0;
            g->sp[i].v = 0x60;
            g->sp[i].w = 0x20;
            g->sp[i].h = 0x20;
            g->sp[i].color.r = 0x80;
            g->sp[i].color.g = 0x20;
            g->sp[i].color.b = 0x20;
            g->sp[i].color.a = 0x80;
        }
        func_001F53B0(0, g->cam0.pos);
        func_001F53B0(0, g->cam4.pos);
        g->cam4.x = g->cam4.y = g->cam4.z = 0.1f;
        for (i = 0; i < 3; i++) {
            func_001F53B0(0, g->cams[i].pos);
            g->cams[i].x = g->cams[i].y = g->cams[i].z = 0.1f;
        }
        return 0;
    }
    func_001039A0(g);
    for (i = 0; i < 3; i++) {
        func_001039A0(&g->cams[i]);
    }
    func_001038D0(&g->cam4);
    func_01E01560_c557(ot, (Obj_b000_01E05110 *)&g->rain, (Cam_b000_01E05110 *)&g->cam4, -3.0f);
    func_00103470(&g->rain.color.a, 0, 4);
    func_001033D0((f32 *)&g->cam4, 1.0f, 0.3f);
    sc.x = sc.y = sc.z = 1.02f;
    func_01E001A0_c557(ot, (Cam_b001_01E00A30 *)g, (Emit_b001_01E00A30 *)&g->e0, (Vec_b001_01E00A30 *)&sc);
    func_00103470(&g->e0.color.a, 0, 4);
    sc.x = sc.y = sc.z = 1.03f;
    func_01E001A0_c557(ot, (Cam_b001_01E00A30 *)g, (Emit_b001_01E00A30 *)&g->e1, (Vec_b001_01E00A30 *)&sc);
    func_00103470(&g->e1.color.a, 0, 3);
    switch (g->t) {
    case 12:
        g->n = 1;
        break;
    case 15:
        g->n = 2;
        break;
    case 18:
        g->n = 3;
        break;
    }
    for (i = 0; i < g->n; i++) {
        sc.x = 0.8f * func_0020B550(g->ang[i]);
        sc.z = 0.0f;
        sc.y = 0.8f;
        func_01E00D30_c557(ot, (Spark_b013_01E010C0 *)&g->sp[i], (Cam_b013_01E010C0 *)&g->cams[i], (s32)&sc);
        func_00103470(&g->sp[i].color.a, 0, 4);
        func_001033D0((f32 *)&g->cams[i], 10.0f, 0.05f);
        g->ang[i] += 0x2000;
    }
    g->t++;
    if (--g->timer <= 0) {
        return 8;
    }
    return 0;
}
