#include "common.h"
#ifdef DOTR_BATTLE_NATIVE_SCENE
#include "dreamcast/c_mesh.h"
#endif
#ifdef DOTR_DREAMCAST_MODULE
struct Ctx_b098_01E02650;
static void func_01E038C0_b750(struct Ctx_b098_01E02650 *ctx);
#define B750_CALL_02C80(a0,a1) func_01E02C80_b750((void *)(a0),(void *)(a1))
#define B750_CALL_038C0(a0) func_01E038C0_b750((void *)(a0))
#else
#define B750_CALL_02C80 b750_01E02C80
#define B750_CALL_038C0 b750_01E038C0
#endif
#ifdef DOTR_DREAMCAST_MODULE
struct Obj_b098_01E024A0;
struct Fx_b750_01E02040;
struct Obj_b396_01E01990;
struct Spark_b479_01E020E0;
struct Obj_b750_01E02580;
struct Obj_b750_01E02770;
struct Obj_b750_01E02960;
struct Game_b750_01E02B70;
struct Fade_b750_01E02B70;
struct Game_b750_01E02C80;
struct Fx_b750_01E02C80;
static s32 func_01E03710_b750(struct Obj_b098_01E024A0 *obj, s32 arg1, s32 arg2);
static s32 func_01E02040_b750(s32 arg0, struct Fx_b750_01E02040 *o);
static s32 func_01E02130_b750(void *arg0, struct Obj_b396_01E01990 *o);
static s32 func_01E022E0_b750(s32 arg0, struct Spark_b479_01E020E0 *o);
static s32 func_01E02580_b750(s32 unused, struct Obj_b750_01E02580 *o);
static s32 func_01E02770_b750(s32 unused, struct Obj_b750_01E02770 *o);
static s32 func_01E02960_b750(s32 arg0, struct Obj_b750_01E02960 *o);
static s32 func_01E02B70_b750(struct Game_b750_01E02B70 *g, struct Fade_b750_01E02B70 *o);
static s32 func_01E02C80_b750(struct Game_b750_01E02C80 *g, struct Fx_b750_01E02C80 *o);
#define B750_SPAWN(g,id) func_01E03710_b750((void *)(g),(s32)func_01E##id##_b750,0)
#define B750_REF(id) ((void *)func_01E##id##_b750)
#else
#define B750_SPAWN(g,id) b750_01E03710((g),b750_01E##id,0)
#define B750_REF(id) b750_01E##id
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

static void func_01E00080_b750(Pk_b003_01E00080 *p, Rect_b003_01E00080 *r, s32 mode) {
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

static void func_01E00920_b750(Obj_b016_01E00920 *obj, Cam_b016_01E00920 *cam, s32 flags, s8 *table) {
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
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_begin(p, DOTR_MESH_SHEET);
    dotr_mesh_texels(p);
#else
    p->flags = 0x24;
    p->size = 9;
    p->regs = ((u64)4 << 32) | 0x24242421;
    p->pad4 = 0;
    p->flags |= 0x800;
#endif
    sel = flags >> 4;
    if (sel == 0) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_mesh_blend(p, DOTR_MESH_DARK);
#else
        func_002086D0(p, ((u64)0x80 << 32) | 0x42);
#endif
    } else {
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_mesh_blend(p, dotr_mesh_operation(sel));
#else
        func_002086D0(p, ((s64)sel << 2) | (((u64)0x80 << 32) | 0x40));
#endif
    }
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_tint(&uv, &cam->at);
#else
    func_00107740(&uv, &cam->at);
#endif
    p->uv = uv;
    func_01E00080_b750((Pk_b003_01E00080 *)p, &obj->rect, 0);
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_surface(p, (unsigned)obj->f88, 1);
#else
    func_00208700(p, (void *)obj->f88, 1);
#endif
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
            func_01E00080_b750((Pk_b003_01E00080 *)p, &obj->rect, obj->fC0[i]);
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
#ifdef DOTR_BATTLE_NATIVE_SCENE
            if (dotr_mesh_project((void *)view, (void *)m, (void *)p, out2) != 0) {
                dotr_b_mesh_emit((void *)p, func_001A23B0(out2[0]));
#else
            if (func_00205630((void *)view, (void *)SCRATCHPAD_ADDR, (void *)m, (void *)p, out2) != 0) {
                func_002075F0((void *)p, obj->f80, func_001A23B0(out2[0]));
#endif
            }
        } else if ((flags & 0xF) == 1) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
            if (dotr_mesh_project(DOTR_EFFECT_PTR(view), DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out2) != 0) {
#else
            if (func_00205630(DOTR_EFFECT_PTR(view), (void *)SCRATCHPAD_ADDR, DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out2) != 0) {
#endif
                p->v[0].z = p->v[1].z = p->v[2].z = p->v[3].z = 0xFFFFFF;
#ifdef DOTR_BATTLE_NATIVE_SCENE
                dotr_b_mesh_emit((void *)p, 0);
#else
                func_002075F0((void *)p, obj->f80, 0);
#endif
            }
        } else if ((flags & 0xF) == 2) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
            if (dotr_mesh_project(DOTR_EFFECT_PTR(view), DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out2) != 0) {
                dotr_b_mesh_emit((void *)p, -1);
#else
            if (func_00205630(DOTR_EFFECT_PTR(view), (void *)SCRATCHPAD_ADDR, DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out2) != 0) {
                func_002075F0((void *)p, obj->f80, -1);
#endif
            }
        }
    }
}

typedef Vec4f Vec_b016_01E01190;

typedef struct {
    u8 pad00[0x80];
    s32 texture;
    u8 pad84[0x34];
    s16 count;
    u8 padBA[0x1E];
    u8 table[1];
} Obj_b016_01E01190;

typedef struct {
    u8 pad00[0x20];
    Vec_b016_01E01190 rotation;
    u8 pad30[4];
    f32 height;
    u8 pad38[0x10];
    f32 inner;
    f32 outer;
    u8 pad50[0xA];
    s16 step;
    s16 width;
    u8 pad5E[2];
    u8 mode0[4];
    u8 mode1[4];
} Data_b016_01E01190;

static void func_01E00ED0_b750(Obj_b016_01E01190 *obj, Data_b016_01E01190 *data, s32 flags, Vec_b016_01E01190 *color) {
    DOTR_PS2_IMPORT(extern f32 func_00108030(void *, s16, s32);)
    extern s32 func_00205630(void *, void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    extern void func_00108EF0(void *, void *, void *, void *);
    Vec_b016_01E01190 c;
    Vec_b016_01E01190 quad[4];
    Vec_b016_01E01190 pos;
    Vec_b016_01E01190 scale;
    f32 matrix[16];
    f32 depth[4];
    u8 packet[0x90];
    s16 alpha;
    s32 i;
    s16 width;
    s32 a;
    s16 j;
    f32 inner;
    u8 *pkt;
    s32 mode;
    f32 outer;

    pkt = packet;
    c = *color;
    width = data->width;
    j = 0;
    func_00107990(pkt, data->mode0, 2);
    func_00107990(pkt, data->mode1, 1);
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_plain(pkt, 0);
#else
    func_001092E0(pkt, 0);
#endif
    func_001094F0(pkt);
    alpha = flags >> 4;
    if (alpha == 0) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_mesh_blend(pkt, DOTR_MESH_DARK);
#else
        func_002086D0(pkt, ((u64)0x80 << 32) | 0x42);
#endif
    } else {
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_mesh_blend(pkt, dotr_mesh_operation(alpha));
#else
        func_002086D0(pkt, ((s64)alpha << 2) | (((u64)0x80 << 32) | 0x40));
#endif
    }
    scale.x = 0.1f;
    pos.x = c.x;
    scale.y = 0.1f;
    pos.y = c.y;
    scale.z = 0.1f;
    pos.z = c.z;
    func_00108EF0(matrix, &scale, &data->rotation, &pos);
    quad[0].y = 0.0f;
    quad[1].y = 0.0f;
    quad[2].y = data->height;
    quad[3].y = data->height;
    inner = data->inner;
    outer = data->outer;
    for (i = 0; i < obj->count; i++) {
        a = data->step + j;
        quad[0].x = inner * dotr_table_angle16(obj->table, a, 1);
        quad[0].z = inner * dotr_table_angle16(obj->table, a, 0);
        quad[2].x = outer * dotr_table_angle16(obj->table, a, 1);
        quad[2].z = outer * dotr_table_angle16(obj->table, a, 0);
        a = j + (data->step + width);
        quad[1].x = inner * dotr_table_angle16(obj->table, a, 1);
        quad[1].z = inner * dotr_table_angle16(obj->table, a, 0);
        quad[3].x = outer * dotr_table_angle16(obj->table, a, 1);
        quad[3].z = outer * dotr_table_angle16(obj->table, a, 0);
        if ((flags & 0xF) == 0) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
            if (dotr_mesh_project(quad, matrix, pkt, depth) != 0) {
                dotr_b_mesh_emit(pkt, func_001A23B0(depth[0]));
#else
            if (func_00205630(quad, (void *)SCRATCHPAD_ADDR, matrix, pkt, depth) != 0) {
                func_002075F0(pkt, obj->texture, func_001A23B0(depth[0]));
#endif
            }
        } else if ((flags & 0xF) == 1) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
            if (dotr_mesh_project(quad, matrix, pkt, depth) != 0) {
#else
            if (func_00205630(quad, (void *)SCRATCHPAD_ADDR, matrix, pkt, depth) != 0) {
#endif
                func_00109380(pkt, 1);
#ifdef DOTR_BATTLE_NATIVE_SCENE
                dotr_b_mesh_emit(pkt, 0);
#else
                func_002075F0(pkt, obj->texture, 0);
#endif
            }
        }
        j += data->step;
    }
}

/* shape b016:01E00ED0, 175 insns, 99 copies: draw one sprite quad (GS packet of 9 qwords) at an object's
   position; mode (flags & 0xF) 0 = depth from the projection, 1 = far z, else -1. Needs func_01E00080_b750 in the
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

static void func_01E01230_b750(Obj_b016_01E00ED0 *obj, Cam_b016_01E00ED0 *cam, s32 flags, Vec4f c) {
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
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_begin(p, DOTR_MESH_SHEET);
    dotr_mesh_texels(p);
#else
    p->flags = 0x24;
    p->size = 9;
    p->regs = ((u64)4 << 32) | 0x24242421;
    p->pad4 = 0;
    p->flags |= 0x800;
#endif
    if (sel == 0) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_mesh_blend(p, DOTR_MESH_DARK);
#else
        func_002086D0(p, ((u64)0x80 << 32) | 0x42);
#endif
    } else {
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_mesh_blend(p, dotr_mesh_operation(sel));
#else
        func_002086D0(p, ((s64)sel << 2) | (((u64)0x80 << 32) | 0x40));
#endif
    }
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_tint(&uv, &cam->at);
#else
    func_00107740(&uv, &cam->at);
#endif
    p->uv = uv;
    func_01E00080_b750((Pk_b003_01E00080 *)p, (Rect_b003_01E00080 *)obj->f94, obj->fBE);
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_surface(p, (unsigned)obj->f88, 1);
#else
    func_00208700(p, (void *)obj->f88, 1);
#endif
    s.x = 0.1f;
    a.x = c.x;
    s.y = 0.1f;
    a.y = c.y;
    s.z = 0.1f;
    a.z = c.z;
    func_00108EF0(m, &s, &cam->pos, &a);
    func_00108CE0(view, cam->w, cam->h);
#ifdef DOTR_BATTLE_NATIVE_SCENE
    if (dotr_mesh_project(DOTR_EFFECT_PTR(view), DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out) != 0) {
#else
    if (func_00205630(DOTR_EFFECT_PTR(view), (void *)SCRATCHPAD_ADDR, DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out) != 0) {
#endif
        mode = flags & 0xF;
        if (mode == 0) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
            dotr_b_mesh_emit((void *)p, func_001A23B0(out[0]));
#else
            func_002075F0((void *)p, obj->f80, func_001A23B0(out[0]));
#endif
        } else if (mode == 1) {
            p->v[0].z = p->v[1].z = p->v[2].z = p->v[3].z = 0xFFFFFF;
#ifdef DOTR_BATTLE_NATIVE_SCENE
            dotr_b_mesh_emit((void *)p, 0);
#else
            func_002075F0((void *)p, obj->f80, 0);
#endif
        } else {
#ifdef DOTR_BATTLE_NATIVE_SCENE
            dotr_b_mesh_emit((void *)p, -1);
#else
            func_002075F0((void *)p, obj->f80, -1);
#endif
        }
    }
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

static void func_01E014F0_b750(Obj_b016_01E014F0 *o, Cam_b016_01E014F0 *cam, s32 flags, Vec4f c) {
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
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_quad(p);
#else
    dotr_init_textured_quad(p);
#endif
    func_00107790(p, cam->uv0, 0);
    if (sel == 0) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_mesh_blend(p, DOTR_MESH_DARK);
#else
        func_002086D0(p, ((u64)0x80 << 32) | 0x42);
#endif
    } else {
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_mesh_blend(p, dotr_mesh_operation(sel));
#else
        func_002086D0(p, ((s64)sel << 2) | (((u64)0x80 << 32) | 0x40));
#endif
    }
    func_00108500(p, o->rect, o->fBE);
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_surface(p, (unsigned)o->f88, 1);
    dotr_mesh_tint(&uv0, cam->uv0);
#else
    func_00208700(p, (void *)o->f88, 1);
    func_00107740(&uv0, cam->uv0);
#endif
    p->v[0].st = uv0;
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_tint(&uv1, cam->uv1);
#else
    func_00107740(&uv1, cam->uv1);
#endif
    p->v[2].st = uv1;
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_tint(&uv2, cam->uv0);
#else
    func_00107740(&uv2, cam->uv0);
#endif
    p->v[1].st = uv2;
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_tint(&uv3, cam->uv1);
#else
    func_00107740(&uv3, cam->uv1);
#endif
    p->v[3].st = uv3;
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
        if ((flags & 0xF) == 0) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
            if (dotr_mesh_project(DOTR_EFFECT_PTR(pts), DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out) != 0) {
                dotr_b_mesh_emit((void *)p, func_001A23B0(out[0]));
#else
            if (func_00205630(DOTR_EFFECT_PTR(pts), (void *)SCRATCHPAD_ADDR, DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out) != 0) {
                func_002075F0((void *)p, o->f80, func_001A23B0(out[0]));
#endif
            }
        } else if ((flags & 0xF) == 1) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
            if (dotr_mesh_project(DOTR_EFFECT_PTR(pts), DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out) != 0) {
#else
            if (func_00205630(DOTR_EFFECT_PTR(pts), (void *)SCRATCHPAD_ADDR, DOTR_EFFECT_PTR(m), DOTR_EFFECT_PTR(p), out) != 0) {
#endif
                func_00109380(p, 1);
#ifdef DOTR_BATTLE_NATIVE_SCENE
                dotr_b_mesh_emit((void *)p, 0);
#else
                func_002075F0((void *)p, o->f80, 0);
#endif
            }
        }
        ang += cam->step;
    }
}

/* OVL_WARM: compile warm (DK_WARM=1, after a runtime-helper call as in the original many-files-per-run build).
   Its float -> int casts are MWCC runtime calls: fptosi = 0x001A22C0, fptoui = 0x001A23B0 (link names). */

/* shape b020:01E00E70, 218 insns, 35 copies: draws 4 copies of a gradient quad (colour A/B per corner, by mode = flags >> 4)
   around a position, each turned by the effect's rotation; far z. The position is passed by value. */

typedef struct {
    u8 r, g, b, a;
    f32 q;
} Rgbaq_b020_01E00E70;

typedef struct {
    Rgbaq_b020_01E00E70 c;
    u64 st;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Vtx_b020_01E00E70;

typedef struct {
    s16 count;
    u16 flags;
    s32 pad;
    u64 regs;
    Vtx_b020_01E00E70 v[4];
    u8 tail[0x20];
} Pkt_b020_01E00E70;

typedef struct {
    u8 pad00[0x80];
    s32 ot;
    u8 pad84[4];
    void *texture;
    u8 pad8C[8];
    u8 tex[0x2A];
    s16 page;
    u8 padC0[0x18];
    u8 xD8[1];
} Obj_b020_01E00E70;

typedef struct {
    u8 pad00[0x30];
    f32 u, v;
    u8 pad38[0x22];
    s16 rz;
    u8 pad5C[4];
    u8 colB[4];
    u8 colA[4];
} Fx_b020_01E00E70;

static void func_01E018F0_b750(Obj_b020_01E00E70 *o, Fx_b020_01E00E70 *fx, s32 flags, Vec4f pos) {
    DOTR_PS2_IMPORT(extern s32 func_00109270(void *, s32, s32);)
    DOTR_PS2_IMPORT(extern Rgbaq_b020_01E00E70 func_00107740(void *);)
    extern void func_00108EF0(void *, void *, void *, void *);
    extern s32 func_00205630(void *, void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    DOTR_PS2_IMPORT(extern s32 func_00109100(void *, void *, s32, void *);)
    Vec4f quad[4];
    Vec4f t;
    Vec4f scale;
    f32 depth[4];
    f32 m[16];
    s32 rot[4];
    Pkt_b020_01E00E70 pkt;
    s32 mode;
    s32 a;
    s16 i;
    Pkt_b020_01E00E70 *p;

    p = &pkt;
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_quad(p);
#else
    dotr_init_textured_quad(p);
#endif
    mode = flags >> 4;
    if (mode == 0) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_mesh_tint(&(p->v[0].c), fx->colA);
        dotr_mesh_tint(&(p->v[1].c), fx->colA);
        dotr_mesh_tint(&(p->v[2].c), fx->colA);
        dotr_mesh_tint(&(p->v[3].c), fx->colB);
#else
        DOTR_WRITE_RGBAQ(p->v[0].c, fx->colA);
        DOTR_WRITE_RGBAQ(p->v[1].c, fx->colA);
        DOTR_WRITE_RGBAQ(p->v[2].c, fx->colA);
        DOTR_WRITE_RGBAQ(p->v[3].c, fx->colB);
#endif
    } else if (mode == 1) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_mesh_tint(&(p->v[0].c), fx->colA);
        dotr_mesh_tint(&(p->v[1].c), fx->colA);
        dotr_mesh_tint(&(p->v[2].c), fx->colB);
        dotr_mesh_tint(&(p->v[3].c), fx->colB);
#else
        DOTR_WRITE_RGBAQ(p->v[0].c, fx->colA);
        DOTR_WRITE_RGBAQ(p->v[1].c, fx->colA);
        DOTR_WRITE_RGBAQ(p->v[2].c, fx->colB);
        DOTR_WRITE_RGBAQ(p->v[3].c, fx->colB);
#endif
    }
    func_00108500(p, o->tex, o->page);
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_surface(p, (unsigned)o->texture, 1);
#else
    func_00208700(p, o->texture, 1);
#endif
    scale.x = 0.05f;
    scale.y = 0.05f;
    scale.z = 0.05f;
    func_00205C40(DOTR_EFFECT_PTR(rot));
    t.x = pos.x;
    t.y = pos.y;
    t.z = pos.z;
    func_00108EF0(m, &scale, rot, &t);
    rot[2] = fx->rz;
    rot[1] = 0;
    rot[0] = 0;
    for (i = 0; i < 4; i++) {
        a = (s32)fx->u;
        func_00108D60(quad, a, (s32)fx->v, i);
        dotr_rotate_rows(quad, rot, 2, o->xD8);
#ifdef DOTR_BATTLE_NATIVE_SCENE
        if (dotr_mesh_project(quad, m, p, depth) != 0) {
#else
        if (func_00205630(quad, (void *)SCRATCHPAD_ADDR, m, p, depth) != 0) {
#endif
            p->v[0].z = p->v[1].z = p->v[2].z = p->v[3].z = 0xFFFFFF;
#ifdef DOTR_BATTLE_NATIVE_SCENE
            dotr_b_mesh_emit(p, (u32)pos.w);
#else
            func_002075F0(p, o->ot, (u32)pos.w);
#endif
        }
    }
}

/* shape b750:01E01C60, 247 insns: the scene script of b750: counts ctx+0xB2B8; from tick 151 to 351 it keeps the saved
   point (ctx+0xB1D0) on the joint ctx+0xB244 lifted by 3.3 and copies it to the burst point (ctx+0x250); on tick 1 it
   spawns one 0x1E02B70 and three 0x1E02C80; on tick 72 it puts the burst point on the joint and spawns 0x1E02040, 20
   each of 0x1E022E0 / 0x1E02580 / 0x1E02770 and four 0x1E02960 at angles 0, 90, 45, 135 (ctx+0xB2A2, side flag
   ctx+0xB2B0); from tick 72 to 77 it spawns four 0x1E02130 a tick on the joint */

typedef struct {
    u8 pad0[0x250];
    Vec4f pos;
    u8 pad260[0xB1D0 - 0x260];
    Vec4f save;
    u8 padB1E0[0xB244 - 0xB1E0];
    s16 joint;
    u8 padB246[0xB2A2 - 0xB246];
    s16 ang;
    u8 padB2A4[0xB2B0 - 0xB2A4];
    s16 side;
    u8 padB2B2[0xB2B8 - 0xB2B2];
    s16 t;
} Ctx_b750_01E01C60;

static void func_01E01C60_b750(Ctx_b750_01E01C60 *g) {
    DOTR_PS2_IMPORT(extern void b750_01E02040();)
    DOTR_PS2_IMPORT(extern void b750_01E02130();)
    DOTR_PS2_IMPORT(extern void b750_01E022E0();)
    DOTR_PS2_IMPORT(extern void b750_01E02580();)
    DOTR_PS2_IMPORT(extern void b750_01E02770();)
    DOTR_PS2_IMPORT(extern void b750_01E02960();)
    DOTR_PS2_IMPORT(extern void b750_01E02B70();)
    DOTR_PS2_IMPORT(extern void b750_01E02C80();)
    DOTR_PS2_IMPORT(extern void b750_01E03710(Ctx_b750_01E01C60 *, void *, s32);)
    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    s16 i;

    g->t++;
    if (g->t > 150 && g->t < 352) {
        func_001F5620(func_001F53A0(), g->joint, &g->save);
        g->save.y += 3.3f;
        g->pos = g->save;
    }
    if (g->t == 1) {
        B750_SPAWN(g, 02B70);
    }
    if (g->t == 1) {
        B750_SPAWN(g, 02C80);
    }
    if (g->t == 1) {
        B750_SPAWN(g, 02C80);
    }
    if (g->t == 1) {
        B750_SPAWN(g, 02C80);
    }
    if (g->t == 72) {
        func_001F5620(func_001F53A0(), g->joint, &g->pos);
        B750_SPAWN(g, 02040);
        for (i = 0; i < 20; i++) {
            B750_SPAWN(g, 022E0);
        }
        for (i = 0; i < 20; i++) {
            B750_SPAWN(g, 02580);
        }
        for (i = 0; i < 20; i++) {
            B750_SPAWN(g, 02770);
        }
        g->ang = 0;
        g->side = 0;
        B750_SPAWN(g, 02960);
        g->ang = 90;
        g->side = 0;
        B750_SPAWN(g, 02960);
        g->ang = 45;
        g->side = 1;
        B750_SPAWN(g, 02960);
        g->ang = 135;
        g->side = 1;
        B750_SPAWN(g, 02960);
    }
    if (g->t >= 72 && g->t < 78) {
        func_001F5620(func_001F53A0(), g->joint, &g->pos);
        for (i = 0; i < 4; i++) {
            B750_SPAWN(g, 02130);
        }
    }
}

/* shape b750:01E02040, 59 insns: constant variant of b415:01E022B0 (colour (255, 192, 192)) */

typedef struct Fx_b750_01E02040 {
    u8 pad0[6];
    s16 life;
    u8 pad8[0x18];
    s32 rot[4];
    u8 pad30[0x18];
    f32 f48;
    f32 size;
    s16 vol;
    s16 f52;
    s16 tick;
    u8 pad56[2];
    s16 mode;
    s16 f5A;
    s16 f5C;
    u8 pad5E[2];
    u8 col[4];
    u8 col2[4];
} Fx_b750_01E02040;

static s32 func_01E02040_b750(s32 arg0, Fx_b750_01E02040 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)

    if (o->mode == 1) {
        o->size = 220.0f;
        func_001076F0(o->col2, 0xFF, 0xC0, 0xC0);
        func_001076F0(o->col, 0xFF, 0x40, 0x40);
        o->f52 = 0;
        o->f5A = 10;
        o->f5C = 10;
        o->mode = 2;
        o->col2[3] = 0;
    }
    if (o->tick < 0xE) {
        if (o->col2[3] < 0xC0) {
            o->col2[3] += 0x60;
        }
    } else if (o->col2[3] > 0xA) {
        o->col2[3] -= 9;
    } else {
        o->mode = 0;
    }
    func_00205C40(DOTR_EFFECT_PTR(o->rot));
    o->rot[0] += 0x4000;
    o->tick++;
    return 0;
}

/* shape b396:01E01990, 105 insns, 3 copies: step of a rising grey puff: on state 1 picks a random size, phase, height,
   angle, speed and lifetime; fades in by 0x40, then out by 14 until it ends; climbs by its speed. */

typedef struct Obj_b396_01E01990 {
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

static s32 func_01E02130_b750(void *arg0, Obj_b396_01E01990 *o) {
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

/* shape b479:01E020E0, 168 insns: a tumbling spark: on start size 100, a random variant, colour (0xFF,0x40,0x40),
   a random drift (-50..49)/60 per axis, a random direction, normalised rotation and a random spin (-0x400..0x3FF)
   per axis; alpha grows by 0x40 (below 0x80) for 20 ticks, then fades out by 9 and stops; it grows by 10 up to
   200, drifts and spins every tick after the first */

typedef struct Spark_b479_01E020E0 {
    s16 spin[3];
    u8 pad6[2];
    s16 w;
    s16 h;
    u8 padC[4];
    f32 pos[3];
    u8 pad1C[4];
    s32 rot[3];
    u8 pad2C[4];
    f32 vel[3];
    u8 pad3C[0x18];
    s16 tick;
    s16 kind;
    s16 mode;
    u8 pad5A[2];
    s16 dir;
    u8 pad5E[2];
    u8 col[4];
} Spark_b479_01E020E0;

static s32 func_01E022E0_b750(s32 arg0, Spark_b479_01E020E0 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)

    if (o->mode == 1) {
        o->w = 100;
        o->h = o->w;
        o->kind = (func_0019A5C8() >> 4) % 3;
        func_001076F0(o->col, 0xFF, 0x40, 0x40);
        o->mode = 2;
        o->vel[1] = func_0019A5C8() % 100 - 50;
        o->vel[0] = func_0019A5C8() % 100 - 50;
        o->vel[2] = func_0019A5C8() % 100 - 50;
        o->vel[1] /= 60.0f;
        o->vel[0] /= 60.0f;
        o->vel[2] /= 60.0f;
        o->dir = func_0019A5C8() % 360;
        func_00205C40(DOTR_EFFECT_PTR(o->rot));
        o->spin[2] = func_0019A5C8() % 0x800 - 0x400;
        o->spin[1] = func_0019A5C8() % 0x800 - 0x400;
        o->spin[0] = func_0019A5C8() % 0x800 - 0x400;
    }
    if (o->tick < 20) {
        if (o->col[3] < 0x80) {
            o->col[3] += 0x40;
        }
    } else if (o->col[3] > 0xA) {
        o->col[3] -= 9;
    } else {
        o->mode = 0;
    }
    if (o->tick != 0) {
        if (o->w < 200) {
            o->w += 10;
        }
        o->h = o->w;
    }
    if (o->tick != 0) {
        o->pos[0] += o->vel[0];
        o->pos[1] += o->vel[1];
        o->pos[2] += o->vel[2];
    }
    o->rot[2] += o->spin[2];
    o->rot[1] += o->spin[1];
    o->rot[0] += o->spin[0];
    func_00205C40(DOTR_EFFECT_PTR(o->rot));
    o->tick++;
    return 0;
}

typedef struct Obj_b750_01E02580 {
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
    s16 h54;
    u8 pad56[2];
    s16 h58;
    s16 h5A;
    s16 h5C;
    u8 pad5E[2];
    u8 c60[4];
    u8 c64[4];
} Obj_b750_01E02580;

static s32 func_01E02580_b750(s32 unused, Obj_b750_01E02580 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)

    if (o->h58 == 1) {
        o->f48 = 200.0f;
        o->f4C = o->f48 - 58.0f;
        o->h50 = (func_0019A5C8() >> 4) % 2;
        if (o->h50 == 0) {
            func_001076F0(o->c60, 0xC0, 0x40, 0x40);
            func_001076F0(o->c64, 0, 0, 0);
        }
        if (o->h50 == 1) {
            func_001076F0(o->c60, 0xFF, 0xA0, 0xA0);
            func_001076F0(o->c64, 0x30, 0x30, 0x30);
        }
        o->h5A = 60;
        o->h5C = 20;
        o->f34 = func_0019A5C8() % 80 + 130;
        o->f34 /= 10.0f;
        o->h58 = 2;
        o->c64[3] = 0;
        o->w20 = func_0019A5C8() % 0xFFFF;
        o->w24 = func_0019A5C8() % 0xFFFF;
        o->w28 = func_0019A5C8() % 0xFFFF;
    }
    if (o->h54 < 10) {
        o->c60[3] = 0x80;
    } else if (o->c60[3] > 6) {
        o->c60[3] -= 5;
    } else {
        o->h58 = 0;
    }
    o->f48 += o->f34;
    o->f4C = 0.0f;
    o->h54++;
    return 0;
}

typedef struct Obj_b750_01E02770 {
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
    s16 h54;
    u8 pad56[2];
    s16 h58;
    s16 h5A;
    s16 h5C;
    u8 pad5E[2];
    u8 c60[4];
    u8 c64[4];
} Obj_b750_01E02770;

static s32 func_01E02770_b750(s32 unused, Obj_b750_01E02770 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)

    if (o->h58 == 1) {
        o->f48 = 200.0f;
        o->f4C = o->f48 - 58.0f;
        o->h50 = (func_0019A5C8() >> 4) % 2;
        if (o->h50 == 0) {
            func_001076F0(o->c60, 0x40, 0x20, 0x20);
            func_001076F0(o->c64, 0, 0, 0);
        }
        if (o->h50 == 1) {
            func_001076F0(o->c60, 0xFF, 0xA0, 0xA0);
            func_001076F0(o->c64, 0x30, 0x30, 0x30);
        }
        o->h5A = 60;
        o->h5C = 4;
        o->f34 = func_0019A5C8() % 80 + 150;
        o->f34 /= 10.0f;
        o->h58 = 2;
        o->c64[3] = 0;
        o->w20 = func_0019A5C8() % 0xFFFF;
        o->w24 = func_0019A5C8() % 0xFFFF;
        o->w28 = func_0019A5C8() % 0xFFFF;
    }
    if (o->h54 < 8) {
        o->c60[3] = 0x80;
    } else if (o->c60[3] > 6) {
        o->c60[3] -= 5;
    } else {
        o->h58 = 0;
    }
    o->f48 += o->f34;
    o->f4C = 0.0f;
    o->h54++;
    return 0;
}

/* shape b750:01E02960, 130 insns: b414:01E01C10 family (red/blue): kind 0 from 1300 growing 80, kind 1 from 800 growing 40 (both width 23), kind 2 from 100 growing 5 in lilac/red, all turning 6 per tick; alpha up by 0x60 to 0xC0 for 4 ticks, then down by 13 */

typedef struct Obj_b750_01E02960 {
    u8 pad0[0x30];
    f32 f30;
    f32 f34;
    u8 pad38[0x10];
    f32 f48;
    u8 pad4C[4];
    s16 h50;
    u8 pad52[2];
    s16 t;
    u8 pad56[2];
    s16 mode;
    s16 ang;
    u8 pad5C[4];
    u8 col[4];
    u8 col2[4];
} Obj_b750_01E02960;

static s32 func_01E02960_b750(s32 arg0, Obj_b750_01E02960 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)

    if (o->mode == 1) {
        o->f48 = 6.0f;
        func_001076F0(o->col, 0xFF, 0x60, 0x60);
        func_001076F0(o->col2, 0x80, 0x40, 0xFF);
        if (o->h50 == 0) {
            o->f30 = 23.0f;
            o->f34 = 1300.0f;
        }
        if (o->h50 == 1) {
            o->f30 = 23.0f;
            o->f34 = 800.0f;
        }
        if (o->h50 == 2) {
            o->f30 = 6.0f;
            o->f34 = 100.0f;
            func_001076F0(o->col, 0x80, 0x80, 0xC0);
            func_001076F0(o->col2, 0xFF, 0x40, 0x40);
        }
        o->mode = 2;
        o->col2[3] = 0;
    }
    if (o->t < 4) {
        if (o->col[3] < 0xC0) {
            o->col[3] += 0x60;
        }
    } else if (o->col[3] > 14) {
        o->col[3] -= 13;
    } else {
        o->mode = 0;
    }
    if (o->h50 == 0) {
        if (o->t != 0) {
            o->f34 += 80.0f;
        }
        o->ang += 6;
    }
    if (o->h50 == 1) {
        if (o->t != 0) {
            o->f34 += 40.0f;
        }
        o->ang += 6;
    }
    if (o->h50 == 2) {
        if (o->t != 0) {
            o->f34 += 5.0f;
        }
        o->ang += 6;
    }
    o->t++;
    return 0;
}

/* shape b750:01E02B70, 66 insns: twin of b180:01E021D0 (volume fade), tick limit 0x28, floor 0x30, state at 0xB210 below 0x1E */

typedef struct Game_b750_01E02B70 {
    u8 pad[0xB210];
    s32 state;
} Game_b750_01E02B70;

typedef struct Fade_b750_01E02B70 {
    u8 pad[0x50];
    s16 vol;
    s16 pad52;
    s16 tick;
    s16 pad56;
    s16 mode;
} Fade_b750_01E02B70;

static s32 func_01E02B70_b750(Game_b750_01E02B70 *g, Fade_b750_01E02B70 *o) {
    extern void func_001F6D00(s32);

    if (o->mode == 1) {
        o->vol = 0x80;
        o->mode = 2;
    }
    if (o->tick < 0x28) {
        if (o->vol > 0x30) {
            o->vol -= 10;
        } else {
            o->vol = 0x30;
        }
    } else if (g->state < 0x1E) {
        if (o->vol < 0x80) {
            o->vol += 10;
        } else {
            o->vol = 0x80;
        }
        if (o->vol > 0x80) {
            o->vol = 0x80;
        }
    }
    o->tick++;
    if (g->state == 3) {
        func_001F6D00(0x80);
        o->mode = 0;
    } else {
        func_001F6D00((u8)o->vol);
    }
    return 0;
}

/* shape b750:01E02C80, 181 insns: b491:01E03360's window (0x50, 0x20, 0x20) in the scene packet at ctx+0xB228, zoomed by
   f8/10 and fA/10 without tracking anything, drawn once from alpha 0; alpha up by 9 to 0x80 for 100 ticks, then down
   by 7 after tick 40 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b750_01E02C80;

typedef struct {
    f32 s, t;
    Xyz_b750_01E02C80 p;
} Tv_b750_01E02C80;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Tv_b750_01E02C80 v[2];
} Tex_b750_01E02C80;

typedef struct Game_b750_01E02C80 {
    u8 pad[0xB228];
    Tex_b750_01E02C80 *pk;
} Game_b750_01E02C80;

typedef struct Fx_b750_01E02C80 {
    u8 pad0[8];
    s16 f8;
    s16 fA;
    u8 padC[0x48];
    s16 tick;
    u8 pad56[2];
    s16 mode;
    u8 pad5A[6];
    u8 col[4];
} Fx_b750_01E02C80;

static s32 func_01E02C80_b750(Game_b750_01E02C80 *g, Fx_b750_01E02C80 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)
    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_001F5F90(s32, void *);
    f32 fx;
    f32 fy;

    fx = o->f8;
    fy = o->fA;
    fx /= 10.0f;
    fy /= 10.0f;
    if (o->mode == 1) {
        o->col[3] = 0;
        func_001076F0(o->col, 0x50, 0x20, 0x20);
        o->mode = 2;
    }
    g->pk->r = o->col[0];
    g->pk->g = o->col[1];
    g->pk->b = o->col[2];
    g->pk->a = o->col[3];
    g->pk->q = 1.0f;
    g->pk->v[0].p.x = 0x6BF8;
    g->pk->v[0].p.y = 0x71F8;
    g->pk->v[0].p.z = 0xFFFFFF;
    g->pk->v[0].p.f = 0;
    g->pk->v[1].p.x = 0x93F8;
    g->pk->v[1].p.y = 0x8DF8;
    g->pk->v[1].p.z = 0xFFFFFF;
    g->pk->v[1].p.f = 0;
    g->pk->v[0].s = fx / 1024.0f;
    g->pk->v[0].t = fy / 512.0f;
    g->pk->v[1].s = (640.0f - fx) / 1024.0f;
    g->pk->v[1].t = (448.0f - fy) / 512.0f;
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_b_mesh_emit((void *)g->pk, 0);
#else
    func_002075F0((void *)g->pk, 0, 0);
#endif
    if (o->tick < 100) {
        if (o->col[3] < 0x80) {
            o->col[3] += 9;
        }
    } else if (o->tick > 40) {
        if (o->col[3] > 8) {
            o->col[3] -= 7;
        } else {
            o->mode = 0;
        }
    }
    o->tick++;
    return 0;
}

/* shape b750:01E02F60 (b750), 492 insns, 1 copy: b750 scene manager in b377:01E02F60 form: setup (six joints and a
   camera, one type-4 and three type-5 textures, a 256 s8 jitter table and 30 random s16 0..7, angle from the turn),
   step b750:01E01C60 and every slot but b750:01E02C80 (counted; any count runs b750:01E038C0 after the draws), draw
   each kind (circle G4, magic gas, smoke, circle GT4 twice, eye); scene code from the timer */

typedef struct {
    u8 pad0[0x10];
    Vec4f pos;
    u8 pad20[0x24];
    s32 (*fn)();
    u8 pad48[8];
    s16 h50;
    s16 h52;
    u8 pad54[2];
    s16 h56;
    s16 used;
    u8 pad5A[0x16];
} Fx_b750_01E02F60;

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
    union {
        Fx_b750_01E02F60 fx[400];
        union {
            Fx_b750_01E02F60 physical;
            Data_b016_01E01190 data_1190;
            Cam_b016_01E00920 cam_0920;
            Cam_b016_01E00ED0 cam_0ed0;
            Cam_b016_01E014F0 cam_14f0;
            Fx_b020_01E00E70 fx_0e70;
        } draw[400];
    };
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
    s16 rnd[30];
    u8 padB2A0[0x14];
    s16 turn;
    s16 id;
    s16 frame;
    s8 jit[0x100];
    u8 padB3BA[0x102];
    u8 crd[0x174];
} Scene_b750_01E02F60;
_Static_assert(sizeof(((Scene_b750_01E02F60 *)0)->draw[0]) == 0x70, "physical effect slot stride");
_Static_assert(__builtin_offsetof(Scene_b750_01E02F60, fx) == 0x2a0, "scene slot base");
typedef union {
    Scene_b750_01E02F60 scene;
    Obj_b016_01E01190 obj_1190;
    Obj_b016_01E00920 obj_0920;
    Obj_b016_01E00ED0 obj_0ed0;
    Obj_b016_01E014F0 obj_14f0;
    Obj_b020_01E00E70 obj_0e70;
} DrawStorage_b750;

static s32 func_01E02F60_b750(s32 arg0, s32 id) {
    extern void func_00195108(void *, s32);
    extern void func_00107C10(f32 *table);
    extern u8 *func_00207500(void);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    DOTR_PS2_IMPORT(extern s16 func_001F5560(s32, s32, s32);)
    extern s32 func_001F6160(s32 id, void *out);
    extern s32 func_00202BF0(s32, s32);
    DOTR_PS2_IMPORT(extern void func_00106080(void *, s32, s32, void *);)
    extern void func_01E01C60_b750();
    DOTR_PS2_IMPORT(extern void b750_01E038C0();)
    DrawStorage_b750 *storage = (DrawStorage_b750 *)arg0;
    Scene_b750_01E02F60 *g = &storage->scene;
    s16 m;
    s16 n;
    s32 rm[4];
    s32 rm2[4];
    s32 rm3[4];
    s32 rm4[4];
    s32 rm5[4];
    s32 ang[4];
    s32 i;
    s16 k;
    s32 (*fn)();

    m = 0;
    n = 0;
#ifdef DOTR_BATTLE_NATIVE_SCENE
    g->ot = 0;
    g->ot80 = 0;
#else
    g->ot = (s32)func_00207500();
    g->ot80 = (s32)func_00207500();
#endif
    if (id >= 0) {
        func_00195108(g, 0xB630);
        DOTR_FILL_SINE_ARRAY(g->crd);
        DOTR_FILL_SINE_ARRAY(g->crdD8);
        g->id = id;
        g->count = 140;
        g->jA = dotr_effect_ref16(func_001F53A0(), 0x58, 1);
        g->jB = dotr_effect_ref16(func_001F53A0(), 0x34, 0);
        g->jC = dotr_effect_ref16(func_001F53A0(), 0x35, 0);
        g->jD = dotr_effect_ref16(func_001F53A0(), 0x30, 0);
        g->jE = dotr_effect_ref16(func_001F53A0(), 0x2F, 0);
        g->jF = dotr_effect_ref16(func_001F53A0(), 0x2C, 0);
        g->cam = dotr_effect_ref16(func_001F5380(), 1, 1);
        for (i = 15; i < 16; i++) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
            g->tex260[i] = dotr_b_sheet(4, i);
#else
            g->tex260[i] = func_00202BF0(4, i);
#endif
        }
        for (i = 0; i < 3; i++) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
            g->tex[i] = dotr_b_sheet(5, i);
#else
            g->tex[i] = func_00202BF0(5, i);
#endif
        }
        func_001F6160(func_001F53A0(), ang);
        g->turn = ang[1] / 180.0f;
        g->sx = 0.1f;
        g->sy = 0.1f;
        g->sz = 0.1f;
        for (k = 0; k < 0x100; k++) {
            g->jit[k] = func_0019A5C8() % 30 - 15;
        }
        for (k = 0; k < 30; k++) {
            g->rnd[k] = func_0019A5C8() % 8;
        }
        return 0;
    }
    DOTR_SCENE_STEP(func_01E01C60_b750, g);
    for (k = 0; k < 400; k++) {
        if (g->fx[k].used != 0) {
            fn = g->fx[k].fn;
            if (fn != NULL) {
                if (fn != (s32 (*)())func_01E02C80_b750) {
                    fn(g, &g->fx[k]);
                } else {
                    m++;
                }
            }
        }
    }
    for (k = 0; k < 400; k++) {
        if (g->fx[k].used != 0) {
            n++;
            if (g->fx[k].fn == (s32 (*)())func_01E02040_b750) {
                g->hB8 = 0x24;
                func_01E00ED0_b750(&storage->obj_1190, &g->draw[k].data_1190, 0x21, &g->fx[k].pos);
                g->hB8 = 0;
            }
            if (g->fx[k].fn == (s32 (*)())func_01E02130_b750) {
                g->tex88 = g->tex[0];
                dotr_rect2_extra_ptr(rm, 0x14, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm;
                g->hB8 = 4;
                g->hBE = func_0019A5C8() % 4;
                g->hB0 = 0;
                func_01E00920_b750(&storage->obj_0920, &g->draw[k].cam_0920, 0x21, g->jit);
                g->hB8 = 0;
            }
            if (g->fx[k].fn == (s32 (*)())func_01E022E0_b750) {
                g->tex88 = g->tex[1];
                dotr_rect2_extra_ptr(rm2, 0x9B, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm2;
                g->u94.uv[0] = 0;
                g->u94.uv[1] = 0;
                g->u94.uv[2] = 0x40;
                g->u94.uv[3] = 0x40;
                func_01E01230_b750(&storage->obj_0ed0, &g->draw[k].cam_0ed0, 0x20, g->fx[k].pos);
            }
            if (g->fx[k].fn == (s32 (*)())func_01E02580_b750) {
                dotr_rect2_extra_ptr(rm3, 0x9B, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm3;
                g->tex88 = g->tex260[15];
                g->tex88 = g->tex[1];
                g->u94.uv[0] = 0;
                g->u94.uv[1] = 0;
                g->u94.uv[2] = 0x20;
                g->u94.uv[3] = 0x40;
                g->hB8 = 0;
                g->px = g->fx[k].pos.x;
                g->py = g->fx[k].pos.y;
                g->pz = g->fx[k].pos.z;
                g->hB8 = 0xC;
                g->hBE = 0;
                func_01E014F0_b750(&storage->obj_14f0, &g->draw[k].cam_14f0, 0x20, g->fx[k].pos);
                g->hB8 = 0;
            }
            if (g->fx[k].fn == (s32 (*)())func_01E02770_b750) {
                dotr_rect2_extra_ptr(rm4, 0x9B, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm4;
                g->tex88 = g->tex260[15];
                g->tex88 = g->tex[2];
                g->u94.uv[0] = 0;
                g->u94.uv[1] = 0;
                g->u94.uv[2] = 0x20;
                g->u94.uv[3] = 0x40;
                g->hB8 = 0;
                g->px = g->fx[k].pos.x;
                g->py = g->fx[k].pos.y;
                g->pz = g->fx[k].pos.z;
                g->hB8 = 0xC;
                g->hBE = 0;
                func_01E014F0_b750(&storage->obj_14f0, &g->draw[k].cam_14f0, 0x20, g->fx[k].pos);
                g->hB8 = 0;
            }
            if (g->fx[k].fn == (s32 (*)())func_01E02960_b750) {
                g->tex88 = g->tex260[15];
                dotr_rect2_extra_ptr(rm5, 0x9A, 0, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm5;
                g->hBE = 0;
                func_01E018F0_b750(&storage->obj_0e70, &g->draw[k].fx_0e70, 0, g->fx[k].pos);
            }
        }
    }
    if (m) {
        B750_CALL_038C0(g);
    }
    if (g->count != 0) {
        g->count--;
    }
    if (g->frame == 0x3E) {
        return 1;
    }
    if (g->frame == 0x87) {
        return 4;
    }
    if (g->frame == 0x66) {
        return 2;
    }
    if (g->frame > 0x48 && g->frame < 0x61) {
        return 6;
    }
    if (g->count <= 0) {
        return 8;
    }
    return 0;
}


/* shape b098:01E024A0, 106 insns, 7 copies: b759:01E03880 with 400 slots and two more fields copied (f52 = owner fB2B0, f5A = owner fB2A2): take a free effect slot, clear it, colour it from the
   owner's colour, place it at the owner's position; returns 1, or 0 if every slot is in use */

typedef struct Slot_b098_01E024A0 {
    u8 pad0[0x10];
    f32 pos[3];
    u8 pad1C[0x24];
    s32 f40;
    s32 f44;
    u8 pad48[8];
    s16 f50;
    s16 f52;
    u8 pad54[4];
    s16 used;
    s16 f5A;
    u8 pad5C[4];
    u8 c60[4];
    u8 c64[4];
    u8 pad68[8];
} Slot_b098_01E024A0;

typedef struct Obj_b098_01E024A0 {
    u8 pad0[0x250];
    f32 pos[3];
    u8 padA[0x2a0 - 0x250 - 12];
    Slot_b098_01E024A0 slots[400];
    u8 padB[0xB214 - 0x2a0 - 400 * 0x70];
    u8 rgba[4];
    u8 padC[0xB2A2 - 0xB214 - 4];
    s16 fB;
    u8 padD[0xB2B0 - 0xB2A2 - 2];
    s16 fA;
} Obj_b098_01E024A0;

static s32 func_01E03710_b750(Obj_b098_01E024A0 *obj, s32 arg1, s32 arg2) {
    extern s32 func_001076F0(void *rgb, s8 r, s8 g, s8 b);
    DOTR_PS2_IMPORT(extern void func_00106AB0(s16 *out, f32 *vec, s32 second);)
    extern void func_00195108(void *, s32);
    Slot_b098_01E024A0 *s = NULL;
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
        s->f50 = obj->fA;
        s->f52 = obj->fA;
        s->f5A = obj->fB;
        s->f40 = arg2;
        s->f44 = arg1;
        return 1;
    }
    return 0;
}

/* shape b098:01E02650, 89 insns, 7 copies: draws the module's live objects: sets up a sprite packet on the stack,
   then for each of the 400 objects (0x70 bytes) that is active and uses the module's draw routine
   (b098:01E01C50), calls it; sends the list if any object was active. */

typedef struct {
    s16 n;
    s16 nreg;
    s32 pad4;
    u64 regs;
    u8 rest[0x30];
} Pk_b098_01E02650;

typedef struct Obj_b098_01E02650 {
    u8 pad0[0x44];
    void *draw;
    u8 pad48[0x10];
    s16 active;
    u8 pad5A[0x16];
} Obj_b098_01E02650;

typedef struct Ctx_b098_01E02650 {
    u8 pad0[0x2A0];
    Obj_b098_01E02650 objs[400];
    u8 padB1A0[0x84];
    s32 list;
    Pk_b098_01E02650 *pk;
} Ctx_b098_01E02650;

typedef struct {
    u64 tag;
    Pk_b098_01E02650 pk;
    s32 a[2];
    s32 b[2];
} Buf_b098_01E02650;

DOTR_PS2_IMPORT(extern void b750_01E02C80(Ctx_b098_01E02650 *ctx, Obj_b098_01E02650 *o);)

static void func_01E038C0_b750(Ctx_b098_01E02650 *ctx) {
    extern s32 func_001F53A0(void);
    Buf_b098_01E02650 buf;
    s32 i;
    s32 n;

    ctx->pk = &buf.pk;
    n = 0;
#ifdef DOTR_BATTLE_NATIVE_SCENE
    ctx->list = dotr_b_mesh_group_begin();
    dotr_mesh_begin(ctx->pk, DOTR_MESH_SPRITE);
    dotr_mesh_blend(ctx->pk, DOTR_MESH_ADD);
    dotr_b_mesh_shot(ctx->pk,func_001F53A0(),0);
#else
    ctx->list = func_00207F60();
    ctx->pk->nreg = 0x26;
    ctx->pk->n = 5;
    ctx->pk->regs = 0x42421;
    ctx->pk->pad4 = 0;
    func_00208460();
    func_002086D0(ctx->pk, 0x48 | ((s64)0x80 << 32));
    func_001F7060(func_001F53A0(), 0, (s32)buf.a, (s32)buf.b);
    func_00208460();
#endif
    for (i = 0; i < 400; i++) {
        if (ctx->objs[i].active != 0) {
            n++;
            if (ctx->objs[i].draw == B750_REF(02C80)) {
                B750_CALL_02C80(ctx, &ctx->objs[i]);
            }
        }
    }
    if (n != 0) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_b_mesh_group_end(ctx->list);
#else
        func_00207FD0(ctx->list, (s32)func_00207500(), 0);
#endif
    }
}
