#include "common.h"
#include "dreamcast/effect_screen.h"
#include "dreamcast/effect_cell.h"
#include "dreamcast/c612_draw.h"

static unsigned project_crush(dotr_c612_sprite_t *draw, unsigned corner, void *p, void *view) {
    return dotr_effect_project_xy(p, view, &draw->x[corner], &draw->y[corner], &draw->w[corner]);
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

static void func_01E00080_c612(Vtx_b000_01E00100 *v, Src_b000_01E00100 *s) {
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

static s32 func_01E00120_c612(s32 obj, Cam_b001_01E00A30 *cam, Emit_b001_01E00A30 *e, Vec_b001_01E00A30 *vel) {
    (void)obj;
    if (e->flags != 0x81083 || e->w != 32 || e->h != 32 || e->count != 8 ||
        e->color.g != (e->color.r == 64 ? 32 : 64) ||
        (e->color.r == 64 ? e->color.b != 96 : (e->color.r != 128 || e->color.b != 128)) ||
        e->color.a != 32) {
        dotr_practice_c612_sprite(DOTR_C612_FLAME_DARK, NULL);
        return 0;
    }
    const enum dotr_c612_kind kind = e->color.r == 64 ? DOTR_C612_FLAME_DARK : DOTR_C612_FLAME_LIGHT;
    for (unsigned i = 0; i < 8; ++i) {
        Pt_b001_01E00A30 *p = &e->pts[i];
        func_001036A0(&p->x, vel);
        if (!dotr_effect_step_particle(e, i)) {
            dotr_practice_c612_sprite(kind, NULL);
            return 0;
        }
        if (p->life < 0)
            continue;
        if (e->u < 128 || e->u > 224 || (e->u & 31) || (e->v != 192 && e->v != 224)) {
            dotr_practice_c612_sprite(kind, NULL);
            return 0;
        }
        dotr_c612_sprite_t draw = {
            .gain = 32, .cell = (e->u - 128) / 32 + 4 * ((e->v - 192) / 32),
        };
        unsigned visible = 0;
        for (unsigned j = 0; j < 4; ++j) {
            Vec_b001_01E00A30 corner = {
                j & 1 ? p->x + e->size : p->x - e->size,
                j & 2 ? p->y - e->size : p->y + e->size,
                p->z, 0,
            };
            visible |= project_crush(&draw, j, &corner, cam->view) << j;
        }
        if (visible == 15)
            dotr_practice_c612_sprite(kind, &draw);
    }
    e->cur = e->angle;
    return 0;
}

/* shape b025:01E016F0, 509 insns, 17 copies: draws a cloud of sprite quads whose offsets follow a wave table: per point,
   amplitude from |tab[i]| / 10, x/y/z from tab[k], tab[k+1], tab[k+2] (or their absolute values, or 0, per
   flag bits), scaled by the frame count; depth-sorted unless flag 0x13 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b025_01E016F0;

typedef struct {
    u64 u : 14;
    u64 pad0 : 2;
    u64 v : 14;
    u64 pad1 : 34;
} UV_b025_01E016F0;

typedef struct {
    u64 uv;
    Xyz_b025_01E016F0 p;
} Vtx_b025_01E016F0;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Vtx_b025_01E016F0 v[4];
    u8 tail[0x20];
} Pk_b025_01E016F0;

typedef struct {
    void *texture;
    s32 flags;
    u8 b8, b9, bA, bB;
    s8 *tab;
    s16 u, v, w, h;
    u8 pad18[8];
    f32 size;
    f32 amp;
    s16 count;
    s16 frame;
    u8 phase;
} Wave_b025_01E016F0;

typedef struct {
    u8 pad[0x30];
    f32 view[1];
} Cam_b025_01E016F0;

static s32 func_01E00CB0_c612(s32 obj, Wave_b025_01E016F0 *w, Cam_b025_01E016F0 *cam) {
    (void)obj;
    if (w->frame > 0 && w->bB) {
        if (w->flags != 0x20000000 || w->count != 256 || w->u != 176 || w->v != 64 ||
            w->w != 32 || w->h != 32 || w->bA != 0x90 || w->b9 != 0x70 || w->b8 != 0x40 ||
            w->bB > 128 || (w->bB & 15)) {
            dotr_practice_c612_sprite(DOTR_C612_WAVE, NULL);
            return 0;
        }
        for (unsigned i = 0; i < 256; ++i) {
            const u8 k = w->phase + i;
            const f32 amp = w->amp * (0.1f * func_00195070(w->tab[i]));
            const f32 x = w->frame * (amp * w->tab[k]);
            const f32 y = w->frame * (amp * w->tab[(u8)(k + 1)]);
            dotr_c612_sprite_t draw = {.gain = w->bB};
            unsigned visible = 0;
            for (unsigned j = 0; j < 4; ++j) {
                Vec4f p = {
                    j & 1 ? x + w->size : x - w->size,
                    j & 2 ? y - w->size : y + w->size,
                    0, 0,
                };
                visible |= project_crush(&draw, j, &p, cam->view) << j;
            }
            if (visible == 15) {
                const f32 *depth = draw.w;
                draw.order = func_001A23B0((depth[0] + depth[1] + depth[2] + depth[3]) / 4.0f);
                dotr_practice_c612_sprite(DOTR_C612_WAVE, &draw);
            }
        }
    }
    w->frame++;
    return 0;
}

/* shape c612:01E014B0 (c612), 336 insns, 1 copy: the c612 module main (c545:01E00CB0 family): on start clears the
   0x560 scene, 67 ticks, two violet flame emitters (texture 15, flags 0x81083, 16 points jittered around the origin),
   a 256-byte random wave table and four wave sprites (c612:01E00CB0) phased 2 frames apart, both coordinates read
   from slot 1 and scale 0.1; each tick draws the waves until tick 53 (restarting each at frame 10, fading by 16),
   both emitters scaled 1.01, steps the scale toward 1.0 by 0.2; 2 at tick 65, 8 when the timer ends */

typedef struct {
    u8 b, g, r, a;
} Src_c612_01E014B0;

typedef struct {
    f32 x, y, z;
    s16 hC;
    s16 hE;
} Pt_c612_01E014B0;

typedef struct {
    s32 texture;
    s32 flags;
    Src_c612_01E014B0 color;
    f32 size;
    f32 cx;
    f32 cy;
    f32 z0;
    s32 w1C;
    s16 rect[8];
    Pt_c612_01E014B0 pt[16];
    s16 count;
    u8 pad132[4];
    s16 h136;
    s16 h138;
    s16 step;
    s16 h13C;
    s16 h13E;
    s16 h140;
    u8 pad142[0xE];
} Emit_c612_01E014B0;

typedef struct {
    s32 texture;
    s32 flags;
    u8 b8, b9, bA, bB;
    s8 *tab;
    s16 u, v, w, h;
    u8 pad18[8];
    f32 size;
    f32 amp;
    s16 count;
    s16 frame;
    u8 phase;
    u8 pad2D[3];
} Wave_c612_01E014B0;

typedef struct {
    f32 x, y, z;
    u8 pad0C[0x14];
    u8 pos[0x50];
    Emit_c612_01E014B0 e0;
    Emit_c612_01E014B0 e1;
    u8 cam2[0x20];
    u8 pos2[0x50];
    Wave_c612_01E014B0 w[4];
    s32 ch;
    s32 timer;
    s32 t;
    s32 code;
    s32 flags;
    s8 tab[0x100];
    u8 pad554[0xC];
} Scene_c612_01E014B0;

/* steps the scene scale toward target (inline: written as a direct call the two constants load in the other order) */
static inline void Step_c612_01E014B0(Scene_c612_01E014B0 *g, f32 target, f32 step) {
    func_001033D0((f32 *)g, target, step);
}

static s32 func_01E014B0_c612(s32 arg0, s32 code) {
    Scene_c612_01E014B0 *g = (Scene_c612_01E014B0 *)arg0;
    extern u8 *func_00207500(void);
    extern void func_00195108(void *, s32);
    extern s32 func_001F5380(void);
    extern void func_00103890(void *);
    extern s32 func_00103260(s32 *out, s32 id);
    extern s32 func_001039A0(void *obj);
    extern void func_001F53B0(s32, void *);
    Vec4f sc;
    s32 tex __attribute__((aligned(16)));
    s32 ot;
    s32 i;

    ot = 0;
    if (code >= 0) {
        func_00195108(g, 0x560);
        g->flags = 0;
        g->timer = 0x43;
        g->code = code;
        g->ch = func_001F5380();
        func_00103890(g);
        func_00103890(g->cam2);
        tex = 0;
        g->e0.texture = tex;
        g->e0.flags = 0x81083;
        g->e0.cx = 0.0f;
        g->e0.cy = 0.0f;
        g->e0.z0 = 0.0f;
        g->e0.w1C = 0;
        g->e0.rect[4] = 0x80;
        g->e0.rect[5] = 0xC0;
        g->e0.rect[2] = 0x20;
        g->e0.rect[3] = 0x20;
        g->e0.rect[6] = 0x80;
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
        g->e0.color.a = 0x20;
        for (i = 0; i < 16; i++) {
            g->e0.pt[i].x = g->e0.cx + (func_0019A5C8() % 20 - 10);
            g->e0.pt[i].y = g->e0.cy + (func_0019A5C8() % 16 - 4);
            g->e0.pt[i].z = g->e0.z0;
            g->e0.pt[i].hE = -g->e0.step * i;
            g->e0.pt[i].hC = 0;
            g->e0.h13E = g->e0.h140 - 1;
        }
        g->e1.texture = tex;
        g->e1.flags = 0x81083;
        g->e1.cx = 0.0f;
        g->e1.cy = 0.0f;
        g->e1.z0 = 0.0f;
        g->e1.w1C = 0;
        g->e1.rect[4] = 0x80;
        g->e1.rect[5] = 0xC0;
        g->e1.rect[2] = 0x20;
        g->e1.rect[3] = 0x20;
        g->e1.rect[6] = 0x80;
        g->e1.rect[7] = 0x100;
        g->e1.size = 12.0f;
        g->e1.count = 8;
        g->e1.step = 3;
        g->e1.h13C = 1;
        g->e1.h140 = 8;
        g->e1.h136 = 20;
        g->e1.h138 = 20;
        g->e1.color.r = 0x80;
        g->e1.color.g = 0x40;
        g->e1.color.b = 0x80;
        g->e1.color.a = 0x20;
        for (i = 0; i < 16; i++) {
            g->e1.pt[i].x = g->e1.cx + (func_0019A5C8() % 20 - 10);
            g->e1.pt[i].y = g->e1.cy + (func_0019A5C8() % 16 - 4);
            g->e1.pt[i].z = g->e1.z0;
            g->e1.pt[i].hE = -g->e1.step * i;
            g->e1.pt[i].hC = 0;
            g->e1.h13E = g->e1.h140 - 1;
        }
        for (i = 0; i < 0x100; i++) {
            g->tab[i] = func_0019A5C8() >> 4;
        }
        for (i = 0; i < 4; i++) {
            g->w[i].texture = tex;
            g->w[i].tab = g->tab;
            g->w[i].flags = 0x20000000;
            g->w[i].u = 0xB0;
            g->w[i].v = 0x40;
            g->w[i].w = 0x20;
            g->w[i].h = 0x20;
            g->w[i].bA = 0x90;
            g->w[i].b9 = 0x70;
            g->w[i].b8 = 0x40;
            g->w[i].bB = 0x80;
            g->w[i].size = 0.3f;
            g->w[i].amp = 0.05f;
            g->w[i].frame = -(s16)(i * 2);
            g->w[i].count = 0x100;
            g->w[i].phase = i + 7;
        }
        func_001F53B0(1, g->pos);
        func_001F53B0(1, g->pos2);
        g->x = g->y = g->z = 0.1f;
        return 0;
    }
    func_001039A0(g);
    func_001039A0(g->cam2);
    if (g->t < 0x35) {
        for (i = 0; i < 4; i++) {
            if (g->w[i].frame > 9) {
                g->w[i].frame = 0;
                g->w[i].bB = 0x80;
            }
            func_01E00CB0_c612(ot, (Wave_b025_01E016F0 *)&g->w[i], (Cam_b025_01E016F0 *)g->cam2);
            func_00103470(&g->w[i].bB, 0, 0x10);
        }
    }
    sc.x = sc.y = sc.z = 1.01f;
    func_01E00120_c612(ot, (Cam_b001_01E00A30 *)g, (Emit_b001_01E00A30 *)&g->e0, (Vec_b001_01E00A30 *)&sc);
    sc.x = sc.y = sc.z = 1.01f;
    func_01E00120_c612(ot, (Cam_b001_01E00A30 *)g, (Emit_b001_01E00A30 *)&g->e1, (Vec_b001_01E00A30 *)&sc);
    Step_c612_01E014B0(g, 1.0f, 0.2f);
    g->t++;
    g->timer--;
    if (g->t == 0x41) {
        return 2;
    }
    if (g->timer <= 0) {
        return 8;
    }
    return 0;
}
