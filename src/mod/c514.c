#include "common.h"
#ifdef DOTR_DREAMCAST_MODULE
#include "dreamcast/effect_radial_projection.h"
#ifdef DOTR_C514_NATIVE
#include "dreamcast/c513_draw.h"
#include "dreamcast/effect_radial_cell.h"
#endif
#endif

#ifdef DOTR_DREAMCAST_MODULE
/* Native entries for the private EE jumps and handler addresses in this overlay. */
static s32 func_01E00120_c514(void *raw_m, void *raw_o, s32 kind, f32 scale);
#define c514_01E00120 func_01E00120_c514
static s32 func_01E00460_c514(s32 id, void *raw_m, void *raw_o, void *raw_cam);
#define c514_01E00460 func_01E00460_c514
#endif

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

static void func_01E00080_c514(Vtx_b000_01E00100 *v, Src_b000_01E00100 *s) {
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

/* OVL_CFLAGS: -O3,p -sdatathreshold 0 -relax_pointers */

/* shape b013:01E001A0, 205 insns, 40 copies: set up an 8-point effect outline (scale, aspect from the model's
   texture or size, one of two local point tables or random points) */

typedef struct Model_b013_01E001A0 {
    u8 pad0[4];
    s16 w;
    s16 h;
    f32 fw;
    f32 fh;
    u8 pad10[0x28];
    s32 tex;
} Model_b013_01E001A0;

typedef struct Fx_b013_01E001A0 {
    s32 kind;
    u8 pad4[4];
    s32 type;
    f32 scale;
    f32 f10;
    f32 f14;
    f32 f18;
    u8 pad1C[4];
    Vec4f v[8];
} Fx_b013_01E001A0;

#pragma optimization_level 3
typedef struct W_ta_func_01E00120_c514 {
    Vec4f v[8];
} W_ta_func_01E00120_c514;

typedef struct W_tb_func_01E00120_c514 {
    Vec4f v[8];
} W_tb_func_01E00120_c514;

#ifdef DOTR_DREAMCAST_MODULE
static s32 func_01E00120_c514(void *raw_m, void *raw_o, s32 kind, f32 scale) {
    Model_b013_01E001A0 *m = raw_m;
    Fx_b013_01E001A0 *o = raw_o;
#else
static s32 func_01E00120_c514(Model_b013_01E001A0 *m, Fx_b013_01E001A0 *o, s32 kind, f32 scale) {
#endif
    f32 sx;
    f32 sy;
    s32 i;

    o->f18 = 0.0f;
    o->f14 = 0.0f;
    o->f10 = 0.0f;
    o->scale = scale / 2.0f;
    o->kind = kind;
    if (func_00104520(m->tex, 0) != 0) {
        if (m->w > m->h) {
            sx = 1.0f;
            sy = (f32)m->h / (f32)m->w;
        } else if (m->w < m->h) {
            sx = (f32)m->h / (f32)m->w;
            sy = 1.0f;
        } else {
            sx = sy = 1.0f;
        }
    } else {
        if (!(m->fw <= m->fh)) {
            sy = m->fh / m->fw;
            sx = 1.0f;
        } else if (m->fw < m->fh) {
            sx = m->fh / m->fw;
            sy = 1.0f;
        } else {
            sx = sy = 1.0f;
        }
    }
    if (o->type != 3) {
        if (o->type == 5 || o->type == 6) {
            extern W_ta_func_01E00120_c514 D_01E01300_c514;
            W_ta_func_01E00120_c514 ta_w = D_01E01300_c514;

            for (i = 0; i < 8; i++) {
                o->v[i].x = sx * (o->scale * ta_w.v[i].x);
                o->v[i].y = sy * (o->scale * ta_w.v[i].y);
                o->v[i].z = o->scale * ta_w.v[i].z;
            }
        } else {
            extern W_tb_func_01E00120_c514 D_01E01380_c514;
            W_tb_func_01E00120_c514 tb_w = D_01E01380_c514;

            for (i = 0; i < 8; i++) {
                o->v[i].x = sx * (o->scale * tb_w.v[i].x);
                o->v[i].y = sy * (o->scale * tb_w.v[i].y);
                o->v[i].z = o->scale * tb_w.v[i].z;
            }
        }
    } else {
        for (i = 0; i < 8; i++) {
            o->v[i].x = func_0019A5C8() % 30 - 15;
            o->v[i].y = o->scale;
            o->v[i].z = func_0019A5C8() % 30 - 15;
        }
    }
    return 0;
}
#pragma optimization_level reset

/* func_00205440 is called unprototyped here */

/* shape b013:01E004E0, 757 insns, 40 copies: project the 8-point effect outline set up by b013:01E001A0 as
   quads (8 small squares for type 3, else 4 quads round the centre), flag what landed on screen and draw */

typedef struct Model_b013_01E004E0 {
    s16 x, y, w, h;
    u8 pad8[0x2C];
    Src_b000_01E00100 col;
    s32 tex;
} Model_b013_01E004E0;

typedef struct Fx_b013_01E004E0 {
    s32 kind;
    s32 flags;
    s32 type;
    f32 scale;
    Vec4f c;
    Vec4f v[8];
} Fx_b013_01E004E0;

typedef struct Cam_b013_01E004E0 {
    u8 pad0[0x30];
    u8 view[0x10];
} Cam_b013_01E004E0;

typedef struct Xyz_b013_01E004E0 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Xyz_b013_01E004E0;

typedef struct Vtx_b013_01E004E0 {
    u8 rgbaq[8];
    u64 st;
    Xyz_b013_01E004E0 xyz;
} Vtx_b013_01E004E0;

typedef struct Pk_b013_01E004E0 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Vtx_b013_01E004E0 v[4];
    u8 pad70[0x20];
} Pk_b013_01E004E0;

static inline void b013_01E004E0_tag(Pk_b013_01E004E0 *p, s32 size, s32 flags, u64 regs) {
    p->flags = flags;
    p->size = size;
    p->regs = regs;
    p->pad4 = 0;
}

#ifdef DOTR_DREAMCAST_MODULE
static s32 func_01E00460_c514(s32 id, void *raw_m, void *raw_o, void *raw_cam) {
    Model_b013_01E004E0 *m = raw_m;
    Fx_b013_01E004E0 *o = raw_o;
    Cam_b013_01E004E0 *cam = raw_cam;
#else
static s32 func_01E00460_c514(s32 id, Model_b013_01E004E0 *m, Fx_b013_01E004E0 *o, Cam_b013_01E004E0 *cam) {
#endif
#if defined(DOTR_DREAMCAST_MODULE) && defined(DOTR_C514_NATIVE)
    (void)id;
    dotr_radial_model_t *anim = raw_m;
    if(o->type != 1 || (o->flags & 0xf00000) || anim->flags != 0x80001 ||
       anim->r[2] != 59 || anim->r[3] != 32 || anim->r[4] != 176 || anim->r[5] != 0 ||
       anim->r[7] != 256 || anim->h50 != 0 || m->col.r != 128 || m->col.g != 128 ||
       m->col.b != 128 || !dotr_radial_cell_tick_width(anim, 59)) {
        dotr_practice_c514_fan(NULL,NULL,NULL,0);
        return 0;
    }
    dotr_practice_c514_fan(&o->c,o->v,cam->view,m->col.a);
    return 0;
#else
    extern s32 func_00205440(void *point, void *matrix, void *out, f32 *outW);
    s32 i;
    f32 z[4];
    Vec4f pos;
    Pk_b013_01E004E0 pk;

    b013_01E004E0_tag((Pk_b013_01E004E0 *)(u32)&pk, 0xC, 0x34, ((u64)0x4214 << 32) | 0x21421421);
    if (func_00104520(m->tex, 0xB) != 0) {
        func_002086D0(&pk, ((u64)0x80 << 32) | 0x88);
    } else if (func_00104520(m->tex, 0xA) != 0) {
        func_002086D0(&pk, ((u64)0x80 << 32) | 0x42);
    } else {
        func_002086D0(&pk, ((u64)0x80 << 32) | 0x48);
    }
    func_01E00080_c514((Vtx_b000_01E00100 *)&pk, &m->col);
    func_00104DC0(&pk, m);
    if (o->type == 3) {
        for (i = 0; i < 8; i++) {
            pos.x = o->v[i].x - o->scale;
            pos.y = o->v[i].y + o->scale;
            pos.z = o->v[i].z;
            if (func_00205440(&pos, cam->view, &pk.v[0].xyz, &z[0]) != 0) {
                o->flags |= 0x100000;
            }
            pos.x = o->v[i].x + o->scale;
            pos.y = o->v[i].y + o->scale;
            if (func_00205440(&pos, cam->view, &pk.v[1].xyz, &z[1]) != 0) {
                o->flags |= 0x200000;
            }
            pos.x = o->v[i].x - o->scale;
            pos.y = o->v[i].y - o->scale;
            if (func_00205440(&pos, cam->view, &pk.v[2].xyz, &z[2]) != 0) {
                o->flags |= 0x400000;
            }
            pos.x = o->v[i].x + o->scale;
            pos.y = o->v[i].y - o->scale;
            if (func_00205440(&pos, cam->view, &pk.v[3].xyz, &z[3]) != 0) {
                o->flags |= 0x800000;
            }
            if (func_00104520(m->tex, 0x18) != 0) {
                func_00208700(&pk, (void *)o->kind, 0);
            } else {
                if (func_00104520(m->tex, 0) != 0) {
                    func_00208CB0(&pk, (u64)2 | ((u64)2 << 2) | ((u64)m->x << 4) | ((u64)(m->x + m->w - 1) << 14) |
                                           ((u64)m->y << 24) | ((u64)(m->y + m->h - 1) << 34));
                }
                func_00208700(&pk, (void *)o->kind, 1);
            }
            if (func_00104520(o->flags, 0x14) != 0 && func_00104520(o->flags, 0x15) != 0 &&
                func_00104520(o->flags, 0x16) != 0 && func_00104520(o->flags, 0x17) != 0) {
                if (func_00104520(m->tex, 0x13) != 0) {
                    pk.v[0].xyz.z = pk.v[1].xyz.z = pk.v[2].xyz.z = pk.v[3].xyz.z = 0xFFFFFF;
                    func_002075F0((void *)&pk, id, 0);
                } else {
                    func_002075F0((void *)&pk, id, (u32)((z[0] + z[1] + z[2] + z[3]) / 4.0f));
                }
                o->flags &= 0xFF0FFFFF;
            }
        }
    } else {
#ifdef DOTR_DREAMCAST_MODULE
        dotr_radial_projected_t shared[5];
#endif
        for (i = 0; i < 4; i++) {
            if (o->type == 1 || o->type == 5) {
#ifdef DOTR_DREAMCAST_MODULE
                o->flags |= dotr_radial_project_sector(shared, i, &o->c, o->v, cam->view,
                        &pk.v[0].xyz, sizeof(pk.v[0]), z);
#else
                pos.x = o->c.x + o->v[i + i + 1].x;
                pos.y = o->c.y + o->v[i + i + 1].y;
                pos.z = o->c.z + o->v[i + i + 1].z;
                if (func_00205440(&pos, cam->view, &pk.v[0].xyz, &z[0]) != 0) {
                    o->flags |= 0x100000;
                }
                if (i < 2) {
                    pos.x = o->c.x + o->v[2].x;
                    pos.y = o->c.y + o->v[2].y;
                    pos.z = o->c.z + o->v[2].z;
                    if (func_00205440(&pos, cam->view, &pk.v[1].xyz, &z[1]) != 0) {
                        o->flags |= 0x200000;
                    }
                } else {
                    pos.x = o->c.x + o->v[6].x;
                    pos.y = o->c.y + o->v[6].y;
                    pos.z = o->c.z + o->v[6].z;
                    if (func_00205440(&pos, cam->view, &pk.v[1].xyz, &z[1]) != 0) {
                        o->flags |= 0x200000;
                    }
                }
                if (i == 1 || i == 2) {
                    pos.x = o->c.x + o->v[4].x;
                    pos.y = o->c.y + o->v[4].y;
                    pos.z = o->c.z + o->v[4].z;
                    if (func_00205440(&pos, cam->view, &pk.v[2].xyz, &z[2]) != 0) {
                        o->flags |= 0x400000;
                    }
                } else {
                    pos.x = o->c.x + o->v[0].x;
                    pos.y = o->c.y + o->v[0].y;
                    pos.z = o->c.z + o->v[0].z;
                    if (func_00205440(&pos, cam->view, &pk.v[2].xyz, &z[2]) != 0) {
                        o->flags |= 0x400000;
                    }
                }
                if (func_00205440(&o->c, cam->view, &pk.v[3].xyz, &z[3]) != 0) {
                    o->flags |= 0x800000;
                }
#endif
            } else if (o->type == 2 || o->type == 6) {
                pos.x = o->c.x + o->v[i * 2 + 1].x;
                pos.y = o->c.y + o->v[i * 2 + 1].y;
                pos.z = o->c.z + o->v[i * 2 + 1].z;
                if (func_00205440(&pos, cam->view, &pk.v[0].xyz, &z[0]) != 0) {
                    o->flags |= 0x100000;
                }
                if (i != 3) {
                    pos.x = o->c.x + o->v[i * 2 + 2].x;
                    pos.y = o->c.y + o->v[i * 2 + 2].y;
                    pos.z = o->c.z + o->v[i * 2 + 2].z;
                    if (func_00205440(&pos, cam->view, &pk.v[1].xyz, &z[1]) != 0) {
                        o->flags |= 0x200000;
                    }
                } else {
                    pos.x = o->c.x + o->v[0].x;
                    pos.y = o->c.y + o->v[0].y;
                    pos.z = o->c.z + o->v[0].z;
                    if (func_00205440(&o->v[0], cam->view, &pk.v[1].xyz, &z[1]) != 0) {
                        o->flags |= 0x200000;
                    }
                }
                pos.x = o->c.x + o->v[i * 2].x;
                pos.y = o->c.y + o->v[i * 2].y;
                pos.z = o->c.z + o->v[i * 2].z;
                if (func_00205440(&o->v[i * 2], cam->view, &pk.v[2].xyz, &z[2]) != 0) {
                    o->flags |= 0x400000;
                }
                if (func_00205440(&o->c, cam->view, &pk.v[3].xyz, &z[3]) != 0) {
                    o->flags |= 0x800000;
                }
            }
            if (func_00104520(m->tex, 0x18) != 0) {
                func_00208700(&pk, (void *)o->kind, 0);
            } else {
                if (func_00104520(m->tex, 0) != 0) {
                    func_00208CB0(&pk, (u64)2 | ((u64)2 << 2) | ((u64)m->x << 4) | ((u64)(m->x + m->w - 1) << 14) |
                                           ((u64)m->y << 24) | ((u64)(m->y + m->h - 1) << 34));
                }
                func_00208700(&pk, (void *)o->kind, 1);
            }
            if (func_00104520(o->flags, 0x14) != 0 && func_00104520(o->flags, 0x15) != 0 &&
                func_00104520(o->flags, 0x16) != 0 && func_00104520(o->flags, 0x17) != 0) {
                if (func_00104520(m->tex, 0x13) != 0) {
                    pk.v[0].xyz.z = pk.v[1].xyz.z = pk.v[2].xyz.z = pk.v[3].xyz.z = 0xFFFFFF;
                    func_002075F0((void *)&pk, id, 0);
                } else {
                    func_002075F0((void *)&pk, id, (u32)((z[0] + z[1] + z[2] + z[3]) / 4.0f));
                }
            }
            o->flags &= 0xFF0FFFFF;
        }
    }
    return 0;
#endif
}

/* shape c514:01E01040, 161 insns: c514's scene manager: with a scene id (>= 0) it clears and sets up the scene (60-frame
   countdown, a 30-frame hold, texture 15, the module's sprite rect and grey colour, scale 0.9, the start point); otherwise
   it steps the scene and its sprite; while the fade-out bit (31) is clear the sprite grows by 0.0125 and fades in by 16
   to 0x80 (then sets bit 31); with bit 31 it counts the hold down (bit 30 when it runs out); with bit 30 it grows by 0.05
   and fades out by 16, returning 8 once gone; it returns 8 when the countdown runs out */

typedef struct {
    f32 sc[3];
    u8 padC[0x14];
    Vec4f v20;
    u8 pad30[0x40];
    s16 r[8];
    u8 pad80[0x20];
    f32 fA0;
    u8 col[4];
    s32 wA8;
    u8 padAC[0xC];
    s16 hB8;
    s16 hBA;
    s16 hBC;
    s16 hBE;
    s16 hC0;
    s16 hC2;
    u8 padC4[0xC];
    s32 vD0[4];
    u8 padE0[0x90];
    u32 flags;
    s32 count;
    s32 id;
    s32 hold;
} Scene_c514_01E01040;

DOTR_PS2_IMPORT(extern void c514_01E00120(void *, void *, s32, f32);)
DOTR_PS2_IMPORT(extern void c514_01E00460(s32, void *, void *, void *);)

#pragma opt_propagation off

static s32 func_01E01040_c514(Scene_c514_01E01040 *g0, s32 id) {
    Scene_c514_01E01040 *g = g0;
    extern void func_00195108(void *, s32);
    extern void func_00103890(void *);
    extern s32 func_00103260(s32 *out, s32 id);
    extern void func_001F53B0(s32, void *);
    extern s32 func_00103920(void *object, f32 x, f32 y);
    extern s32 func_00104520(s32, s32);
    s32 t[4];
    s32 ot;

#if defined(DOTR_DREAMCAST_MODULE) && defined(DOTR_C514_NATIVE)
    ot = 0;
#else
    ot = (s32)func_00207500();
#endif
    if (id >= 0) {
        func_00195108(g, 0x180);
        func_00103890(g);
        g->flags = 0;
        g->count = 60;
        g->id = id;
        g->hold = 30;
#if defined(DOTR_DREAMCAST_MODULE) && defined(DOTR_C514_NATIVE)
        t[0] = 0; /* The render bank owns the cooked texture, not the overlay. */
#else
        func_00103260(t, 15);
#endif
        g->fA0 = 1.0f;
        g->wA8 = 0x80001;
        g->r[0] = 0;
        g->r[1] = 0;
        g->r[2] = 0x3B;
        g->r[3] = 0x20;
        g->r[4] = 0xB0;
        g->r[5] = 0;
        g->r[6] = 0x100;
        g->r[7] = 0x100;
        g->hB8 = 0;
        g->hBA = 1;
        g->hBE = 1;
        g->hC2 = 999;
        g->hC0 = 0;
        g->hBC = g->hBE - 1;
        g->vD0[2] = 1;
        c514_01E00120(g->r, g->vD0, t[0], 200.0f);
        g->col[0] = g->col[1] = g->col[2] = 0x80;
        g->col[3] = 0;
        g->sc[0] = g->sc[1] = g->sc[2] = 0.9f;
        func_001F53B0(0, &g->v20);
        return 0;
    }
    func_00103920(g, 0.0f, 0.0f);
    c514_01E00460(ot, g->r, g->vD0, g);
    if (!func_00104520(g->flags, 0x1F)) {
        g->sc[0] = g->sc[1] = g->sc[2] += 0.0125f;
        if (g->col[3] < 0x80) {
            g->col[3] += 16;
        } else {
            g->col[3] = 0x80;
            g->flags |= 0x80000000;
        }
    }
    if (func_00104520(g->flags, 0x1F)) {
        g->hold--;
    }
    if (g->hold < 0) {
        g->flags |= 0x40000000;
    }
    if (func_00104520(g->flags, 0x1E)) {
        g->sc[0] = g->sc[1] = g->sc[2] += 0.05f;
        if (g->col[3] > 16) {
            g->col[3] -= 16;
        } else {
            g->col[3] = 0;
            return 8;
        }
    }
    if (--g->count <= 0) {
        return 8;
    }
    return 0;
}
#pragma opt_propagation reset
