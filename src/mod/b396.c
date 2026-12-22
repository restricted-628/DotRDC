#include "common.h"
#ifdef DOTR_BATTLE_NATIVE_ORBIT
#include "dreamcast/battle_orbit.h"
#endif

#ifdef DOTR_DREAMCAST_MODULE
/* Store and compare the same native callback that receives the shared scene/slot records. */
static s32 func_01E025D0_b396(void *, s32, s32);
static s32 func_01E01790_b396(void *, void *);
static s32 func_01E01990_b396(void *, void *);
static s32 func_01E01B40_b396(void *, void *);
static s32 func_01E01CF0_b396(void *, void *);
#define b396_01E025D0(scene, fn, arg) func_01E025D0_b396((scene), (s32)(fn), (arg))
#define b396_01E01790 func_01E01790_b396
#define b396_01E01990 func_01E01990_b396
#define b396_01E01B40 func_01E01B40_b396
#define b396_01E01CF0 func_01E01CF0_b396
#endif

/* shape b003:01E00080, 552 insns, 183 copies: the module's first function. Texture coordinates of a
   sprite quad from a rectangle, in one of 8 corner orders (flips and quarter turns). Callers in the same
   file rely on it leaving $a0 alone, so it must stay in their file. */

typedef struct Rect_b003_01E00080 {
    s16 x, y, w, h;
} Rect_b003_01E00080;

typedef struct Uv_b003_01E00080 {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    u32 pad4;
    u64 xyz;
} Uv_b003_01E00080;

typedef struct Pk_b003_01E00080 {
    u8 pad0[0x18];
    Uv_b003_01E00080 c[4];
} Pk_b003_01E00080;


/* static in its module (callers that include this file #define OVL_LOCAL static first) */

static void func_01E00080_b396(Pk_b003_01E00080 *p, Rect_b003_01E00080 *r, s32 mode) {
    if (mode == 0) {
        p->c[0].u = (r->x) << 4;
        p->c[0].v = (r->y) << 4;
        p->c[1].u = (r->x + r->w) << 4;
        p->c[1].v = (r->y) << 4;
        p->c[2].u = (r->x) << 4;
        p->c[2].v = (r->y + r->h) << 4;
        p->c[3].u = (r->x + r->w) << 4;
        p->c[3].v = (r->y + r->h) << 4;
    } else if (mode == 1) {
        p->c[3].u = (r->x) << 4;
        p->c[3].v = (r->y) << 4;
        p->c[2].u = (r->x + r->w) << 4;
        p->c[2].v = (r->y) << 4;
        p->c[1].u = (r->x) << 4;
        p->c[1].v = (r->y + r->h) << 4;
        p->c[0].u = (r->x + r->w) << 4;
        p->c[0].v = (r->y + r->h) << 4;
    } else if (mode == 2) {
        p->c[1].u = (r->x) << 4;
        p->c[1].v = (r->y) << 4;
        p->c[0].u = (r->x + r->w) << 4;
        p->c[0].v = (r->y) << 4;
        p->c[3].u = (r->x) << 4;
        p->c[3].v = (r->y + r->h) << 4;
        p->c[2].u = (r->x + r->w) << 4;
        p->c[2].v = (r->y + r->h) << 4;
    } else if (mode == 3) {
        p->c[2].u = (r->x) << 4;
        p->c[2].v = (r->y) << 4;
        p->c[3].u = (r->x + r->w) << 4;
        p->c[3].v = (r->y) << 4;
        p->c[0].u = (r->x) << 4;
        p->c[0].v = (r->y + r->h) << 4;
        p->c[1].u = (r->x + r->w) << 4;
        p->c[1].v = (r->y + r->h) << 4;
    } else if (mode == 4) {
        p->c[1].u = (r->x) << 4;
        p->c[1].v = (r->y) << 4;
        p->c[3].u = (r->x + r->w) << 4;
        p->c[3].v = (r->y) << 4;
        p->c[0].u = (r->x) << 4;
        p->c[0].v = (r->y + r->h) << 4;
        p->c[2].u = (r->x + r->w) << 4;
        p->c[2].v = (r->y + r->h) << 4;
    } else if (mode == 5) {
        p->c[2].u = (r->x) << 4;
        p->c[2].v = (r->y) << 4;
        p->c[0].u = (r->x + r->w) << 4;
        p->c[0].v = (r->y) << 4;
        p->c[3].u = (r->x) << 4;
        p->c[3].v = (r->y + r->h) << 4;
        p->c[1].u = (r->x + r->w) << 4;
        p->c[1].v = (r->y + r->h) << 4;
    } else if (mode == 6) {
        p->c[3].u = (r->x) << 4;
        p->c[3].v = (r->y) << 4;
        p->c[1].u = (r->x + r->w) << 4;
        p->c[1].v = (r->y) << 4;
        p->c[2].u = (r->x) << 4;
        p->c[2].v = (r->y + r->h) << 4;
        p->c[0].u = (r->x + r->w) << 4;
        p->c[0].v = (r->y + r->h) << 4;
    } else if (mode == 7) {
        p->c[0].u = (r->x) << 4;
        p->c[0].v = (r->y) << 4;
        p->c[2].u = (r->x + r->w) << 4;
        p->c[2].v = (r->y) << 4;
        p->c[1].u = (r->x) << 4;
        p->c[1].v = (r->y + r->h) << 4;
        p->c[3].u = (r->x + r->w) << 4;
        p->c[3].v = (r->y + r->h) << 4;
    }
}

/* amp product in its own variable (u = v * amp) puts it in the amp conversion's register; plus the in-place divide (chatA 16 Oct). */

/* shape b016:01E00920, 362 insns, 90 copies: draw an object's parts as sprite quads, each part shaken on three
   axes from a signed byte table (scaled by cam->f50 + part / 2); same packet and depth modes as b016:01E00ED0 */

typedef struct Cam_b016_01E00920 {
    u8 pad0[8];
    s16 h8;
    u8 padA[6];
    f32 f10, f14, f18;
    u8 pad1C[4];
    Vec4f pos;
    u8 pad30[0x18];
    f32 f48;
    u8 pad4C[4];
    s16 f50;
    u8 pad52[8];
    s16 f5A;
    u8 pad5C[4];
    Vec4f at;
} Cam_b016_01E00920;

typedef struct Obj_b016_01E00920 {
    u8 pad0[0x10];
    Vec4f f10;
    u8 pad20[0x60];
    s32 f80;
    u8 pad84[4];
    s32 f88;
    u8 pad8C[8];
    Rect_b003_01E00080 rect;
    u8 pad9C[0x14];
    s16 fB0;
    u8 padB2[6];
    s16 fB8;
    u8 padBA[6];
    s16 fC0[12];
    u8 fD8[0x10];
} Obj_b016_01E00920;

typedef struct Uv_b016_01E00920 {
    f32 u, v;
} Uv_b016_01E00920;

typedef struct Xyz_b016_01E00920 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
    u64 reg;
} Xyz_b016_01E00920;

typedef struct Pk_b016_01E00920 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Uv_b016_01E00920 uv;
    u64 pad18;
    Xyz_b016_01E00920 v[4];
    u64 pad60[6];
} Pk_b016_01E00920;

typedef struct Buf_b016_01E00920 {
    u64 tag;
    Pk_b016_01E00920 pk;
} Buf_b016_01E00920;

static void func_01E00920_b396(Obj_b016_01E00920 *obj, Cam_b016_01E00920 *cam, s32 flags, s8 *table) {
#ifdef DOTR_BATTLE_NATIVE_ORBIT
    /* This controller uses the camera-facing variant only. */
    dotr_orbit_cloud_t d={
        .style=dotr_orbit_style(flags,obj->f88,&obj->rect,0,&cam->at,NULL),
        .origin=&cam->f10, .scale=&obj->f10, .sine=obj->fD8, .samples=table,
        .turns=obj->fC0, .half=cam->f48, .count=obj->fB8,
        .base=cam->h8, .spread=cam->f50, .spin=cam->f5A, .axis=0,
    };
    dotr_battle_orbit_cloud(obj->fB0 ? NULL : &d);
#else
    f32 u;
    extern void func_00108EF0(void *, void *, void *, void *);
    extern f32 func_00205C40(void *);
    DOTR_PS2_IMPORT(extern int func_00108950(void *row_v, void *v_v, int axis, int unit);)
    DOTR_PS2_IMPORT(extern s32 func_00109100(u8 *matrix, void *vec, s32 axis, s32 unit);)
    s16 off;
    f32 v;
    Pk_b016_01E00920 *p;
    s16 j;
    s16 i;
    s32 sel;

    f32 view[4][4];
    Vec4f pos;
    f32 out[4];
    f32 out2[4];
    f32 m[4][4];
    s32 rot[4];
    s32 x[4];
    Buf_b016_01E00920 buf;
    Uv_b016_01E00920 uv;

    p = &buf.pk;
    p->flags = 0x24;
    p->size = 9;
    p->regs = ((u64)4 << 32) | 0x24242421;
    p->pad4 = 0;
    p->flags |= 0x800;
    sel = flags >> 4;
    if (sel == 0) {
        func_002086D0(p, ((u64)0x80 << 32) | 0x42);
    } else {
        func_002086D0(p, ((s64)sel << 2) | (((u64)0x80 << 32) | 0x40));
    }
    func_00107740(&uv, &cam->at);
    p->uv = uv;
    func_01E00080_b396((Pk_b003_01E00080 *)p, &obj->rect, 0);
    func_00208700(p, (void *)obj->f88, 1);
    func_00205C40(rot);
    rot[1] /= 180;
    rot[1] = -rot[1];
    rot[0] /= 180;
    rot[0] = -rot[0];
    pos.x = cam->f10;
    pos.y = cam->f14;
    pos.z = cam->f18;
    if (obj->fB0 == 0) {
        func_00108EF0(m, &obj->f10, NULL, &pos);
    } else if (obj->fB0 == 1) {
        func_00108EF0(m, &obj->f10, &cam->pos, &pos);
    }
    x[1] = cam->f5A;
    for (i = 0; i < obj->fB8; i++) {
        if (obj->fB0 == 0) {
            func_01E00080_b396((Pk_b003_01E00080 *)p, &obj->rect, obj->fC0[i]);
            func_00108CE0(view, cam->f48, cam->f48);
            dotr_rotate_rows(view, rot, 1, obj->fD8);
            dotr_rotate_rows(view, rot, 0, obj->fD8);
        } else if (obj->fB0 == 1) {
            func_00108CE0(view, cam->f48, cam->f48);
        }
        for (j = 0; j < 3; j++) {
            if (j == 0) {
                off = 0;
            }
            if (j == 1) {
                off = 100;
            }
            if (j == 2) {
                off = 180;
            }
            v = (table + i)[cam->h8 + off];
            v /= 20.0f;
            u = v * (f32)(cam->f50 + (i >> 1));
            if (j == 0) {
                out[0] = u;
            }
            if (j == 1) {
                out[1] = u;
            }
            if (j == 2) {
                out[2] = u;
            }
        }
        if (obj->fB0 == 0) {
            dotr_rotate_row(out, x, 0, obj->fD8);
        }
        func_00107070(view, 0, out[0]);
        func_00107070(view, 1, out[1]);
        func_00107070(view, 2, out[2]);
        if (obj->fB0 == 1) {
            view[0][1] = 0.0f;
            view[1][1] = 0.0f;
            view[0][0] = cam->f48;
            view[1][0] = -cam->f48;
            view[0][2] = 0.0f;
            view[1][2] = 0.0f;
        }
        if ((flags & 0xF) == 0) {
            if (func_00205630((void *)view, (void *)SCRATCHPAD_ADDR, (void *)m, (void *)p, out2) != 0) {
                func_002075F0((void *)p, obj->f80, func_001A23B0(out2[0]));
            }
        } else if ((flags & 0xF) == 1) {
            if (func_00205630(DOTR_EFFECT_PTR(view), (void *)SCRATCHPAD_ADDR, DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out2) != 0) {
                p->v[0].z = p->v[1].z = p->v[2].z = p->v[3].z = 0xFFFFFF;
                func_002075F0((void *)p, obj->f80, 0);
            }
        } else if ((flags & 0xF) == 2) {
            if (func_00205630(DOTR_EFFECT_PTR(view), (void *)SCRATCHPAD_ADDR, DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out2) != 0) {
                func_002075F0((void *)p, obj->f80, -1);
            }
        }
    }
#endif
}

/* shape b016:01E00ED0, 175 insns, 99 copies: draw one sprite quad (GS packet of 9 qwords) at an object's
   position; mode (flags & 0xF) 0 = depth from the projection, 1 = far z, else -1. Needs func_01E00080_b396 in the
   same file and static (the original reuses $a0 across the call). The colour is passed by value. */

typedef struct Cam_b016_01E00ED0 {
    u8 pad0[8];
    s16 w;
    s16 h;
    u8 padC[0x14];
    Vec4f pos;
    u8 pad30[0x30];
    Vec4f at;
} Cam_b016_01E00ED0;

typedef struct Obj_b016_01E00ED0 {
    u8 pad0[0x80];
    s32 f80;
    u8 pad84[4];
    s32 f88;
    u8 pad8C[8];
    u8 f94[0x2A];
    s16 fBE;
} Obj_b016_01E00ED0;

typedef struct Xyz_b016_01E00ED0 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
    u64 reg;
} Xyz_b016_01E00ED0;

typedef struct Uv_b016_01E00ED0 {
    f32 u, v;
} Uv_b016_01E00ED0;

typedef struct Pk_b016_01E00ED0 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Uv_b016_01E00ED0 uv;
    u64 pad18;
    Xyz_b016_01E00ED0 v[4];
    u64 pad60[6];
} Pk_b016_01E00ED0;

typedef struct Buf_b016_01E00ED0 {
    u64 tag;
    Pk_b016_01E00ED0 pk;
} Buf_b016_01E00ED0;

#ifdef DOTR_DREAMCAST_MODULE
static void func_01E00ED0_b396(Obj_b016_01E00ED0 *obj, Cam_b016_01E00ED0 *cam, s32 flags, const Vec4f *xyz) {
    Vec4f c = {xyz->x, xyz->y, xyz->z, 0.0f};
#else
static void func_01E00ED0_b396(Obj_b016_01E00ED0 *obj, Cam_b016_01E00ED0 *cam, s32 flags, Vec4f c) {
#endif
#ifdef DOTR_BATTLE_NATIVE_ORBIT
    extern void func_00108EF0(void *, void *, void *, void *);
    float m[16], view[4][4], scale[4]={0.1f,0.1f,0.1f,1};
    dotr_orbit_style_t style=dotr_orbit_style(flags,obj->f88,obj->f94,obj->fBE,&cam->at,NULL);
    func_00108EF0(m,scale,&cam->pos,&c);
    dotr_orbit_plane(view,cam->w,cam->h);
    dotr_battle_orbit_quad(view,m,&style);
#else
    extern void func_00108EF0(void *, void *, void *, void *);
    f32 view[4][4];
    Vec4f a;
    Vec4f s;
    f32 out[4];
    f32 m[4][4];
    Buf_b016_01E00ED0 buf;
    Uv_b016_01E00ED0 uv;
    s32 sel;
    s32 mode;
    Pk_b016_01E00ED0 *p = &buf.pk;

    sel = (flags >> 4) & 0xF;
    p->flags = 0x24;
    p->size = 9;
    p->regs = ((u64)4 << 32) | 0x24242421;
    p->pad4 = 0;
    p->flags |= 0x800;
    if (sel == 0) {
        func_002086D0(p, ((u64)0x80 << 32) | 0x42);
    } else {
        func_002086D0(p, ((s64)sel << 2) | (((u64)0x80 << 32) | 0x40));
    }
    func_00107740(&uv, &cam->at);
    p->uv = uv;
    func_01E00080_b396((Pk_b003_01E00080 *)p, (Rect_b003_01E00080 *)obj->f94, obj->fBE);
    func_00208700(p, (void *)obj->f88, 1);
    s.x = 0.1f;
    a.x = c.x;
    s.y = 0.1f;
    a.y = c.y;
    s.z = 0.1f;
    a.z = c.z;
    func_00108EF0(m, &s, &cam->pos, &a);
    func_00108CE0(view, cam->w, cam->h);
    if (func_00205630(DOTR_EFFECT_PTR(view), (void *)SCRATCHPAD_ADDR, DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out) != 0) {
        mode = flags & 0xF;
        if (mode == 0) {
            func_002075F0((void *)p, obj->f80, func_001A23B0(out[0]));
        } else if (mode == 1) {
            p->v[0].z = p->v[1].z = p->v[2].z = p->v[3].z = 0xFFFFFF;
            func_002075F0((void *)p, obj->f80, 0);
        } else {
            func_002075F0((void *)p, obj->f80, -1);
        }
    }
#endif
}

/* func_00108030 really takes an s16 angle (functions.h says s32): hide that prototype */

/* shape b016:01E014F0, 256 insns, 37 copies: draw an object's parts as camera-facing bands (two edge widths,
   angles stepped by cam->f5A through a sine table); colour passed by value */

typedef struct Cam_b016_01E014F0 {
    u8 pad0[0x20];
    Vec4f pos;
    u8 pad30[0x18];
    f32 w0;
    f32 w1;
    u8 pad50[0xA];
    s16 step;
    s16 n;
    u8 pad5E[2];
    u8 uv0[4];
    u8 uv1[4];
} Cam_b016_01E014F0;

typedef struct Obj_b016_01E014F0 {
    u8 pad0[0x80];
    s32 f80;
    u8 pad84[4];
    s32 f88;
    u8 pad8C[8];
    u8 rect[0x24];
    s16 count;
    u8 padBA[4];
    s16 fBE;
    u8 padC0[0x18];
    u8 table[0x10];
} Obj_b016_01E014F0;

typedef struct Uv_b016_01E014F0 {
    f32 u, v;
} Uv_b016_01E014F0;

typedef struct Vtx_b016_01E014F0 {
    Uv_b016_01E014F0 st;
    u64 rgba;
    u64 xyz;
} Vtx_b016_01E014F0;

typedef struct Pk_b016_01E014F0 {
    u8 hdr[0x10];
    Vtx_b016_01E014F0 v[4];
    u8 pad70[0x20];
} Pk_b016_01E014F0;

#ifdef DOTR_DREAMCAST_MODULE
static void func_01E01190_b396(Obj_b016_01E014F0 *o, Cam_b016_01E014F0 *cam, s32 flags, const Vec4f *xyz) {
    Vec4f c = {xyz->x, xyz->y, xyz->z, 0.0f};
#else
static void func_01E01190_b396(Obj_b016_01E014F0 *o, Cam_b016_01E014F0 *cam, s32 flags, Vec4f c) {
#endif
#ifdef DOTR_BATTLE_NATIVE_ORBIT
    extern void func_00108EF0(void *, void *, void *, void *);
    dotr_orbit_style_t style=dotr_orbit_style(flags,o->f88,o->rect,o->fBE,cam->uv0,cam->uv1);
    Vec4f pts[4], a, s;
    f32 m[4][4], w0, w1;
    s32 i, idx, n=cam->n;
    s16 k, ang=0;
#else
    DOTR_PS2_IMPORT(extern f32 func_00108030(void *table, s16 angle, s32 axis);)
    extern void func_00108EF0(void *, void *, void *, void *);
    DOTR_PS2_IMPORT(extern s32 func_00109270(void *prim);)
    s32 i;
    s16 k;
    s32 n;
    s32 idx;
    s16 ang;
    f32 w0;
    s16 sel;
    Pk_b016_01E014F0 *p;
    f32 w1;

    Vec4f pts[4];
    Vec4f a;
    Vec4f s;
    f32 m[4][4];
    f32 out[4];
    Pk_b016_01E014F0 pk;
    Uv_b016_01E014F0 uv0;
    Uv_b016_01E014F0 uv1;
    Uv_b016_01E014F0 uv2;
    Uv_b016_01E014F0 uv3;

    p = &pk;
    n = cam->n;
    ang = 0;
    func_00107990(p, cam->uv0, 2);
    func_00107990(p, cam->uv1, 1);
    sel = flags >> 4;
    dotr_init_textured_quad(p);
    func_00107790(p, cam->uv0, 0);
    if (sel == 0) {
        func_002086D0(p, ((u64)0x80 << 32) | 0x42);
    } else {
        func_002086D0(p, ((s64)sel << 2) | (((u64)0x80 << 32) | 0x40));
    }
    func_00108500(p, o->rect, o->fBE);
    func_00208700(p, (void *)o->f88, 1);
    func_00107740(&uv0, cam->uv0);
    p->v[0].st = uv0;
    func_00107740(&uv1, cam->uv1);
    p->v[2].st = uv1;
    func_00107740(&uv2, cam->uv0);
    p->v[1].st = uv2;
    func_00107740(&uv3, cam->uv1);
    p->v[3].st = uv3;
#endif
    s.x = 0.1f;
    a.x = c.x;
    s.y = 0.1f;
    a.y = c.y;
    s.z = 0.1f;
    a.z = c.z;
    func_00108EF0(m, &s, &cam->pos, &a);
    pts[0].y = 0.0f;
    pts[1].y = 0.0f;
    pts[2].y = 0.0f;
    pts[3].y = 0.0f;
    w0 = cam->w0;
    w1 = cam->w1;
    for (i = 0; i < o->count; i++) {
        k = ang;
        idx = cam->step + k;
        pts[0].x = w0 * dotr_table_angle16(o->table, idx, 1);
        pts[0].z = w0 * dotr_table_angle16(o->table, idx, 0);
        pts[2].x = w1 * dotr_table_angle16(o->table, idx, 1);
        pts[2].z = w1 * dotr_table_angle16(o->table, idx, 0);
        idx = k + (cam->step + (s16)n);
        pts[1].x = w0 * dotr_table_angle16(o->table, idx, 1);
        pts[1].z = w0 * dotr_table_angle16(o->table, idx, 0);
        pts[3].x = w1 * dotr_table_angle16(o->table, idx, 1);
        pts[3].z = w1 * dotr_table_angle16(o->table, idx, 0);
#ifdef DOTR_BATTLE_NATIVE_ORBIT
        dotr_battle_orbit_quad(pts,m,&style);
#else
        if ((flags & 0xF) == 0) {
            if (func_00205630(DOTR_EFFECT_PTR(pts), (void *)SCRATCHPAD_ADDR, DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out) != 0) {
                func_002075F0((void *)p, o->f80, func_001A23B0(out[0]));
            }
        } else if ((flags & 0xF) == 1) {
            if (func_00205630(DOTR_EFFECT_PTR(pts), (void *)SCRATCHPAD_ADDR, DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out) != 0) {
                func_00109380(p, 1);
                func_002075F0((void *)p, o->f80, 0);
            }
        }
#endif
        ang += cam->step;
    }
}

/* shape b396:01E01590, 128 insns: the b396 module's event step: counts ticks; from 34 to 78 it moves its point halfway to the second tracked point (minus 5 up) and spawns two b396:01E01790 sparks; from 73 to 78 it snaps the point to the camera and spawns ten b396:01E01990, one b396:01E01B40 and one b396:01E01CF0 */

typedef struct {
    u8 pad0[0x250];
    f32 pos[3];
    u8 pad25C[0xB244 - 0x25C];
    s16 id0;
    s16 id1;
    u8 padB248[0xB2B8 - 0xB248];
    s16 timer;
} Ctx_b396_01E01590;

static void func_01E01590_b396(Ctx_b396_01E01590 *g) {
    DOTR_PS2_IMPORT(extern s32 b396_01E01790(void);)
    DOTR_PS2_IMPORT(extern s32 b396_01E01990(void);)
    DOTR_PS2_IMPORT(extern s32 b396_01E01B40(void);)
    DOTR_PS2_IMPORT(extern s32 b396_01E01CF0(void);)
    DOTR_PS2_IMPORT(extern void b396_01E025D0(Ctx_b396_01E01590 *, s32 (*)(void), s32);)
    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_001F5380(void);
    extern s32 func_001F5F90(s32, void *);
    f32 v[8];
    s16 i;

    g->timer++;
    if (g->timer >= 34 && g->timer < 79) {
        func_001F5620(func_001F53A0(), g->id0, g->pos);
        func_001F5620(func_001F53A0(), g->id1, v);
        v[0] = (v[0] - g->pos[0]) / 2.0f;
        v[1] = (v[1] - g->pos[1]) / 2.0f;
        v[2] = (v[2] - g->pos[2]) / 2.0f;
        g->pos[0] += v[0];
        g->pos[1] += v[1];
        g->pos[2] += v[2];
        g->pos[1] -= 5.0f;
        b396_01E025D0(g, b396_01E01790, 0);
        b396_01E025D0(g, b396_01E01790, 0);
    }
    if (g->timer >= 73 && g->timer < 79) {
        func_001F5F90(func_001F5380(), g->pos);
        for (i = 0; i < 10; i++) {
            b396_01E025D0(g, b396_01E01990, 0);
        }
        b396_01E025D0(g, b396_01E01B40, 0);
        b396_01E025D0(g, b396_01E01CF0, 0);
    }
}

/* shape b396:01E01790, 128 insns: b256:01E02DF0 family white spark (size 100) drifting 0.6 along its angle, rising 0..19/15 per tick, and z +-2 by the scene flag at ctx+0xB2B4; alpha up by 0x30 to 0xC0 for 6 ticks, then down by 19 */

typedef struct {
    u8 pad0000[0xB2B4];
    s16 flag;
    u8 padB2B6[0xB4BC - 0xB2B6];
    u8 tab[1];
} Mgr_b396_01E01790;

typedef struct {
    u8 pad00[8];
    s16 h8;
    s16 hA;
    u8 pad0C[4];
    f32 f10;
    f32 f14;
    f32 f18;
    u8 pad1C[4];
    s32 rot[4];
    u8 pad30[4];
    f32 f34;
    u8 pad38[0x1C];
    s16 h54;
    s16 h56;
    s16 h58;
    s16 h5A;
    u8 pad5C[4];
    u8 c60[4];
} Obj_b396_01E01790;

#ifdef DOTR_DREAMCAST_MODULE
static s32 func_01E01790_b396(void *scene, void *slot) {
    Mgr_b396_01E01790 *m = scene;
    Obj_b396_01E01790 *o = slot;
#else
static s32 func_01E01790_b396(Mgr_b396_01E01790 *m, Obj_b396_01E01790 *o) {
#endif
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)
    DOTR_PS2_IMPORT(extern f32 func_00108030(void *, s16, s32);)
    extern f32 func_00205C40(void *);

    if (o->h58 == 1) {
        o->h8 = 100;
        o->hA = o->h8;
        o->h56 = (func_0019A5C8() >> 4) % 3 + 2;
        func_001076F0(o->c60, 0xFF, 0xFF, 0xFF);
        o->h58 = 2;
        o->h5A = (func_0019A5C8() >> 4) % 360;
        o->f34 = func_0019A5C8() % 20;
        o->f34 /= 15.0f;
    }
    if (o->h54 < 6) {
        if (o->c60[3] < 0xC0) {
            o->c60[3] += 0x30;
        }
    } else if (o->c60[3] > 20) {
        o->c60[3] -= 0x13;
    } else {
        o->h58 = 0;
    }
    if (o->h54 != 0) {
        o->f18 += 0.6f * dotr_table_angle16(m->tab, o->h5A, 0);
        o->f10 += 0.6f * dotr_table_angle16(m->tab, o->h5A, 1);
        o->f14 += o->f34;
        if (m->flag != 0) {
            o->f18 += 2.0f;
        } else {
            o->f18 -= 2.0f;
        }
    }
    func_00205C40(o->rot);
    o->h54++;
    return 0;
}

/* shape b396:01E01990, 105 insns, 3 copies: step of a rising grey puff: on state 1 picks a random size, phase, height,
   angle, speed and lifetime; fades in by 0x40, then out by 14 until it ends; climbs by its speed. */

typedef struct {
    u8 pad00[6];
    s16 life;
    s16 h8;
    u8 padA[4];
    s16 speed;
    u8 pad10[0x38];
    f32 size;
    u8 pad4C[4];
    s16 h50;
    u8 pad52[2];
    s16 t;
    s16 h56;
    s16 state;
    s16 ang;
    u8 pad5C[4];
    u8 c0[4];
} Obj_b396_01E01990;

#ifdef DOTR_DREAMCAST_MODULE
static s32 func_01E01990_b396(void *scene, void *slot) {
    void *arg0 = scene;
    Obj_b396_01E01990 *o = slot;
#else
static s32 func_01E01990_b396(void *arg0, Obj_b396_01E01990 *o) {
#endif
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)

    if (o->state == 1) {
        o->size = func_0019A5C8() % 20 + 25;
        o->h56 = func_0019A5C8() % 3;
        func_001076F0(o->c0, 0x80, 0x80, 0x80);
        o->h50 = func_0019A5C8() % 40 + 10;
        o->ang = func_0019A5C8() % 360;
        o->speed = func_0019A5C8() % 30 + 26;
        o->h8 = func_0019A5C8() % 35;
        o->life = func_0019A5C8() % 3 + 3;
        o->state = 2;
    }
    if (o->t < o->life) {
        if (o->c0[3] < 0xC0) {
            o->c0[3] += 0x40;
        }
    } else if (o->c0[3] > 15) {
        o->c0[3] -= 14;
    } else {
        o->state = 0;
    }
    if (o->t != 0) {
        o->h50 += o->speed;
    }
    o->t++;
    return 0;
}

/* shape b396:01E01B40, 106 insns: a red or pink (by a random kind) rising flash (b445:01E02570 family): size 200 rising by
   (150..229) / 10 with the inner size a tenth of it, sizes 60; full alpha for 8 frames, then down by 5 until it ends */

typedef struct {
    u8 pad0[0x20];
    s32 rot0;
    u8 pad24[0x10];
    f32 rise;
    u8 pad38[0x10];
    f32 f48;
    f32 f4C;
    s16 kind;
    u8 pad52[2];
    s16 t;
    u8 pad56[2];
    s16 state;
    s16 w;
    s16 h;
    u8 pad5E[2];
    u8 c0[4];
    u8 c1[4];
} Obj_b396_01E01B40;

#ifdef DOTR_DREAMCAST_MODULE
static s32 func_01E01B40_b396(void *scene, void *slot) {
    void *arg0 = scene;
    Obj_b396_01E01B40 *o = slot;
#else
static s32 func_01E01B40_b396(void *arg0, Obj_b396_01E01B40 *o) {
#endif
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)

    if (o->state == 1) {
        o->f48 = 200.0f;
        o->f4C = o->f48 - 58.0f;
        o->kind = (func_0019A5C8() >> 4) % 2;
        if (o->kind == 0) {
            func_001076F0(o->c0, 0xC0, 0x20, 0x20);
            func_001076F0(o->c1, 0, 0, 0);
        }
        if (o->kind == 1) {
            func_001076F0(o->c0, 0xFF, 0xA0, 0xA0);
            func_001076F0(o->c1, 0x30, 0x30, 0x30);
        }
        o->w = 0x3C;
        o->h = 0x3C;
        o->rise = func_0019A5C8() % 80 + 0x96;
        o->rise /= 10.0f;
        o->state = 2;
        o->c1[3] = 0;
        o->rot0 = 0x4000;
    }
    if (o->t < 8) {
        o->c0[3] = 0x80;
    } else if (o->c0[3] > 6) {
        o->c0[3] -= 5;
    } else {
        o->state = 0;
    }
    o->f48 += o->rise;
    o->f4C = 0.1f * o->f48;
    o->t++;
    return 0;
}

/* shape b396:01E01CF0, 126 insns: b763:01E02200 with size 200, red or white-blue colours, speed 15.0..22.9 and
   f4C = 0.1 * size; its third random spin overwrites the first (w20) as in the original */

typedef struct {
    u8 pad00[0x20];
    s32 w20;
    s32 w24;
    s32 w28;
    u8 pad2C[8];
    f32 f34;
    u8 pad38[0x10];
    f32 f48;
    f32 f4C;
    s16 h50;
    u8 pad52[2];
    s16 t;
    u8 pad56[2];
    s16 state;
    s16 h5A;
    s16 h5C;
    u8 pad5E[2];
    u8 col[4];
    u8 col2[4];
} Obj_b396_01E01CF0;

#ifdef DOTR_DREAMCAST_MODULE
static s32 func_01E01CF0_b396(void *scene, void *slot) {
    void *arg0 = scene;
    Obj_b396_01E01CF0 *o = slot;
#else
static s32 func_01E01CF0_b396(void *arg0, Obj_b396_01E01CF0 *o) {
#endif
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)

    if (o->state == 1) {
        o->f48 = 200.0f;
        o->f4C = o->f48 - 58.0f;
        o->h50 = (func_0019A5C8() >> 4) % 2;
        if (o->h50 == 0) {
            func_001076F0(o->col, 0xC0, 0x20, 0x20);
            func_001076F0(o->col2, 0, 0, 0);
        }
        if (o->h50 == 1) {
            func_001076F0(o->col, 0xFF, 0xA0, 0xA0);
            func_001076F0(o->col2, 0x30, 0x30, 0x30);
        }
        o->h5A = 60;
        o->h5C = 2;
        o->f34 = func_0019A5C8() % 80 + 150;
        o->f34 /= 10.0f;
        o->state = 2;
        o->col2[3] = 0;
        o->w20 = func_0019A5C8() % 65535;
        o->w24 = func_0019A5C8() % 65535;
        o->w20 = func_0019A5C8() % 65535;
    }
    if (o->t < 8) {
        o->col[3] = 0x80;
    } else if (o->col[3] > 6) {
        o->col[3] -= 5;
    } else {
        o->state = 0;
    }
    o->f48 += o->f34;
    o->f4C = 0.1f * o->f48;
    o->t++;
    return 0;
}

/* shape b027:01E00DA0, 2 insns, 89 copies: an empty handler that returns 0 */

static s32 func_01E01EF0_b396(void) {
    return 0;
}

/* shape b396:01E01F00 (b396), 433 insns, 1 copy: b396 scene manager in b236:01E01D80 form: setup (six joints, two
   type-4 and three type-5 textures, 256 s8 and 30 s16 jitters), step b396:01E01590 and every slot except
   b396:01E01EF0, draw the b396:01E01790 smoke, b396:01E01990 sparks (s8 jitters) and b396:01E01B40/01E01CF0 circles;
   scene code from the timer */

typedef struct {
    u8 pad0[0x10];
    Vec4f pos;
    u8 pad20[0x24];
#ifdef DOTR_DREAMCAST_MODULE
    s32 (*fn)(void *, void *);
#else
    s32 (*fn)();
#endif
    u8 pad48[0xE];
    s16 h56;
    s16 used;
    u8 pad5A[0x16];
} Fx_b396_01E01F00;

typedef struct {
    u8 pad0[0x10];
    f32 sx;
    f32 sy;
    f32 sz;
    u8 pad1C[4];
    f32 px;
    f32 py;
    f32 pz;
    u8 pad2C[0x54];
    s32 ot80;
    u8 pad84[4];
    s32 tex88;
    u8 pad8C[8];
    union {
        s32 rm[4];
        s16 uv[4];
    } u94;
    u8 padA4[0xC];
    s16 hB0;
    u8 padB2[6];
    s16 hB8;
    u8 padBA[4];
    s16 hBE;
    u8 padC0[0x18];
    u8 crdD8[0x188];
    s32 tex260[16];
    Fx_b396_01E01F00 fx[400];
    u8 padB1A0[0x50];
    s32 tex[3];
    u8 padB1FC[0x14];
    s32 count;
    u8 padB214[8];
    s32 ot;
    u8 padB220[0x24];
    s16 jA;
    s16 jB;
    s16 jC;
    s16 jD;
    s16 jE;
    s16 jF;
    u8 padB250[4];
    s16 cam;
    u8 padB256[0xE];
    s16 jit16[30];
    u8 padB2A0[0x14];
    s16 turn;
    s16 id;
    s16 frame;
    s8 jit[0x100];
    u8 padB3BA[0x102];
    u8 crd[0x174];
} Scene_b396_01E01F00;

static s32 func_01E01F00_b396(s32 arg0, s32 id) {
    extern void func_00195108(void *, s32);
    extern void func_00107C10(f32 *table);
    extern u8 *func_00207500(void);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    DOTR_PS2_IMPORT(extern s16 func_001F5560(s32, s32, s32);)
    extern s32 func_001F6160(s32 id, void *out);
    extern s32 func_00202BF0(s32, s32);
    DOTR_PS2_IMPORT(extern void func_00106080(void *, s32, s32, void *);)
    extern void func_01E01590_b396();
    extern void func_01E00920_b396();
    extern void func_01E00ED0_b396();
    extern void func_01E01190_b396();
    Scene_b396_01E01F00 *g = (Scene_b396_01E01F00 *)arg0;
    s16 n;
    s32 rm[4];
    s32 rm2[4];
    s32 rm3[4];
    s32 rm4[4];
    s32 ang[4];
    s32 i;
    s16 k;

    n = 0;
#ifndef DOTR_BATTLE_NATIVE_ORBIT
    g->ot = (s32)func_00207500();
    g->ot80 = (s32)func_00207500();
#endif
    if (id >= 0) {
        func_00195108(g, 0xB630);
        DOTR_FILL_SINE_ARRAY(g->crd);
        DOTR_FILL_SINE_ARRAY(g->crdD8);
        g->id = id;
        g->count = 120;
        g->jA = dotr_effect_ref16(func_001F53A0(), 7, 1);
        g->jB = dotr_effect_ref16(func_001F53A0(), 0xF, 0);
        g->jC = dotr_effect_ref16(func_001F53A0(), 0x35, 0);
        g->jD = dotr_effect_ref16(func_001F53A0(), 0x30, 0);
        g->jE = dotr_effect_ref16(func_001F53A0(), 0x2F, 0);
        g->jF = dotr_effect_ref16(func_001F53A0(), 0x2C, 0);
        g->cam = dotr_effect_ref16(func_001F5380(), 1, 1);
#ifdef DOTR_BATTLE_NATIVE_ORBIT
        for (i = 0; i < 3; ++i) g->tex[i] = i;
#else
        for (i = 14; i < 16; i++) {
            g->tex260[i] = func_00202BF0(4, i);
        }
        for (i = 0; i < 3; i++) {
            g->tex[i] = func_00202BF0(5, i);
        }
#endif
        func_001F6160(func_001F53A0(), ang);
        g->turn = ang[1] / 180.0f;
        g->sx = 0.1f;
        g->sy = 0.1f;
        g->sz = 0.1f;
        for (k = 0; k < 0x100; k++) {
            g->jit[k] = func_0019A5C8() % 30 - 15;
        }
        for (k = 0; k < 30; k++) {
            g->jit16[k] = func_0019A5C8() % 8;
        }
        return 0;
    }
    DOTR_SCENE_STEP(func_01E01590_b396, g);
    for (k = 0; k < 400; k++) {
        if (g->fx[k].used != 0) {
            if (g->fx[k].fn != NULL) {
                if (g->fx[k].fn != (s32 (*)())func_01E01EF0_b396) {
                    g->fx[k].fn(g, &g->fx[k]);
                }
            }
        }
    }
    for (k = 0; k < 400; k++) {
        if (g->fx[k].used != 0) {
            n++;
            if (g->fx[k].fn == (s32 (*)())func_01E01790_b396) {
                g->tex88 = g->tex[0];
#ifdef DOTR_BATTLE_NATIVE_ORBIT
                dotr_orbit_cell(g->u94.rm, g->fx[k].h56);
#else
                dotr_rect2_extra_ptr(rm, 0x14, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm;
#endif
#ifdef DOTR_DREAMCAST_MODULE
                func_01E00ED0_b396((Obj_b016_01E00ED0 *)g, (Cam_b016_01E00ED0 *)&g->fx[k], 0x10, &g->fx[k].pos);
#else
                func_01E00ED0_b396(g, &g->fx[k], 0x10, g->fx[k].pos);
#endif
            }
            if (g->fx[k].fn == (s32 (*)())func_01E01990_b396) {
                g->tex88 = g->tex[1];
#ifdef DOTR_BATTLE_NATIVE_ORBIT
                dotr_orbit_cell(g->u94.rm, g->fx[k].h56);
#else
                dotr_rect2_extra_ptr(rm2, 0x14, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm2;
#endif
                g->hB8 = 4;
                g->hBE = func_0019A5C8() % 4;
                g->hB0 = 0;
                func_01E00920_b396((Obj_b016_01E00920 *)g, (Cam_b016_01E00920 *)&g->fx[k], 0x21, g->jit);
                g->hB8 = 0;
            }
            if (g->fx[k].fn == (s32 (*)())func_01E01B40_b396) {
#ifndef DOTR_BATTLE_NATIVE_ORBIT
                dotr_rect2_extra_ptr(rm3, 0x97, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm3;
                g->tex88 = g->tex260[15];
#endif
                g->tex88 = g->tex[2];
                g->u94.uv[0] = 0;
                g->u94.uv[1] = 0;
                g->u94.uv[2] = 0x20;
                g->u94.uv[3] = 0x40;
                g->hB8 = 0;
                g->px = g->fx[k].pos.x;
                g->py = g->fx[k].pos.y;
                g->pz = g->fx[k].pos.z;
                g->hB8 = 12;
                g->hBE = 0;
#ifdef DOTR_DREAMCAST_MODULE
                func_01E01190_b396((Obj_b016_01E014F0 *)g, (Cam_b016_01E014F0 *)&g->fx[k], 0x20, &g->fx[k].pos);
#else
                func_01E01190_b396(g, &g->fx[k], 0x20, g->fx[k].pos);
#endif
                g->hB8 = 0;
            }
            if (g->fx[k].fn == (s32 (*)())func_01E01CF0_b396) {
#ifndef DOTR_BATTLE_NATIVE_ORBIT
                dotr_rect2_extra_ptr(rm4, 0x97, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm4;
                g->tex88 = g->tex260[15];
#endif
                g->tex88 = g->tex[2];
                g->u94.uv[0] = 0;
                g->u94.uv[1] = 0;
                g->u94.uv[2] = 0x20;
                g->u94.uv[3] = 0x40;
                g->hB8 = 0;
                g->px = g->fx[k].pos.x;
                g->py = g->fx[k].pos.y;
                g->pz = g->fx[k].pos.z;
                g->hB8 = 12;
                g->hBE = 0;
#ifdef DOTR_DREAMCAST_MODULE
                func_01E01190_b396((Obj_b016_01E014F0 *)g, (Cam_b016_01E014F0 *)&g->fx[k], 0x20, &g->fx[k].pos);
#else
                func_01E01190_b396(g, &g->fx[k], 0x20, g->fx[k].pos);
#endif
                g->hB8 = 0;
            }
        }
    }
    if (g->count != 0) {
        g->count--;
    }
    if (g->frame == 63) {
        return 1;
    }
    if (g->frame == 115) {
        return 4;
    }
    if (g->frame == 93) {
        return 2;
    }
    if (g->frame > 73 && g->frame < 88) {
        return 6;
    }
    if (g->count <= 0) {
        return 8;
    }
    return 0;
}

/* shape b236:01E02330, 98 insns, 15 copies: take a free effect slot (400 of 0x70 bytes), clear it, colour it from the
   owner's colour, place it at the owner's position; returns 1, or 0 if every slot is in use */

typedef struct Slot_b236_01E02330 {
    u8 pad0[0x10];
    f32 pos[3];
    u8 pad1C[0x24];
    s32 f40;
    s32 f44;
    u8 pad48[8];
    s16 f50;
    u8 pad52[6];
    s16 used;
    u8 pad5A[6];
    u8 c60[4];
    u8 c64[4];
    u8 pad68[8];
} Slot_b236_01E02330;

typedef struct Obj_b236_01E02330 {
    u8 pad0[0x250];
    f32 pos[3];
    u8 pad25C[0x44];
    Slot_b236_01E02330 slots[400];
    u8 padB1A0[0x74];
    u8 rgba[4];
    u8 padB218[0x98];
    s16 fB2B0;
} Obj_b236_01E02330;

#ifdef DOTR_DREAMCAST_MODULE
static s32 func_01E025D0_b396(void *pool, s32 arg1, s32 arg2) {
    Obj_b236_01E02330 *obj = pool;
#else
static s32 func_01E025D0_b396(Obj_b236_01E02330 *obj, s32 arg1, s32 arg2) {
#endif
    extern s32 func_001076F0(void *rgb, s8 r, s8 g, s8 b);
    DOTR_PS2_IMPORT(extern void func_00106AB0(s16 *out, f32 *vec, s32 second);)
    extern void func_00195108(void *, s32);
    Slot_b236_01E02330 *s = NULL;
    s16 i;

    for (i = 0; i < 400; i++) {
        if (obj->slots[i].used == 0) {
            func_00195108(&obj->slots[i], 0x70);
            obj->slots[i].used = 1;
            s = &obj->slots[i];
            i = 400;
        }
    }
    if (s != NULL) {
        func_001076F0(s->c60, obj->rgba[0], obj->rgba[1], obj->rgba[2]);
        s->c60[3] = obj->rgba[3];
        func_001076F0(s->c64, obj->rgba[0], obj->rgba[1], obj->rgba[2]);
        s->c64[3] = obj->rgba[3];
        func_00106AB0(s, obj->pos, 0);
        s->pos[0] = obj->pos[0];
        s->pos[1] = obj->pos[1];
        s->pos[2] = obj->pos[2];
        s->f50 = obj->fB2B0;
        s->f40 = arg2;
        s->f44 = arg1;
        return 1;
    }
    return 0;
}
