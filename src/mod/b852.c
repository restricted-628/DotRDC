#include "common.h"
#ifdef DOTR_BATTLE_NATIVE_SCENE
#include "dreamcast/c_mesh.h"
#endif
#ifdef DOTR_DREAMCAST_MODULE
struct Rib_b852_01E04370;
static void func_01E04370_b852(void *o, struct Rib_b852_01E04370 *s, Vec4f *pa MW_ALIGN(16), Vec4f *pb MW_ALIGN(16));
#define B852_CALL_04370(a0,a1,a2,a3) func_01E04370_b852((void *)(a0),(void *)(a1),(void *)(a2),(void *)(a3))
#else
#define B852_CALL_04370 b852_01E04370
#endif
#ifdef DOTR_DREAMCAST_MODULE
struct Obj_b256_01E04900;
struct Scene_b852_01E02150;
struct Fx_b852_01E02150;
struct Scene_b852_01E02420;
struct Fx_b852_01E02420;
struct Obj_b852_01E028B0;
struct Spr_b852_01E02A60;
struct Obj_b852_01E02C20;
struct Scn_b852_01E02E20;
struct Sp_b852_01E02E20;
struct Scene_b852_01E03070;
struct Fx_b852_01E03070;
struct Fx_b852_01E032B0;
struct Game_b852_01E033D0;
struct Fade_b852_01E033D0;
struct Ctx_b852_01E034E0;
struct Fx_b852_01E034E0;
static s32 func_01E041C0_b852(struct Obj_b256_01E04900 *obj, s32 arg1, s32 arg2);
static s32 func_01E02150_b852(struct Scene_b852_01E02150 *g, struct Fx_b852_01E02150 *o);
static s32 func_01E02420_b852(struct Scene_b852_01E02420 *g, struct Fx_b852_01E02420 *o);
static s32 func_01E028B0_b852(void *arg0, struct Obj_b852_01E028B0 *o);
static s32 func_01E02A60_b852(s32 arg0, struct Spr_b852_01E02A60 *o);
static s32 func_01E02C20_b852(s32 arg0, struct Obj_b852_01E02C20 *o);
static s32 func_01E02E20_b852(struct Scn_b852_01E02E20 *w, struct Sp_b852_01E02E20 *o);
static s32 func_01E03070_b852(struct Scene_b852_01E03070 *g, struct Fx_b852_01E03070 *o);
static s32 func_01E032B0_b852(s32 arg0, struct Fx_b852_01E032B0 *o);
static s32 func_01E033D0_b852(struct Game_b852_01E033D0 *g, struct Fade_b852_01E033D0 *o);
static s32 func_01E034E0_b852(struct Ctx_b852_01E034E0 *g, struct Fx_b852_01E034E0 *o);
#define B852_SPAWN(g,id) func_01E041C0_b852((void *)(g),(s32)func_01E##id##_b852,0)
#else
#define B852_SPAWN(g,id) b852_01E041C0((g),b852_01E##id,0)
#endif

/* shape b034:01E00080, 33 insns, 52 copies: shift a position history down by one, the newest from src */

static s32 func_01E00080_b852(Vec4f *dst, s32 n, s32 arg2, Vec4f *src) {
    s16 i;
    s32 k = n - 1;
    Vec4f *prev = dst;

    prev--;
    for (i = 0; i < n; i++, dst--, prev--, k--) {
        if (k != 0) {
            dst->x = prev->x;
            dst->y = prev->y;
            dst->z = prev->z;
        } else {
            dst->x = src->x;
            dst->y = src->y;
            dst->z = src->z;
        }
    }
    return 0;
}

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

static void func_01E00110_b852(Pk_b003_01E00080 *p, Rect_b003_01E00080 *r, s32 mode) {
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

static void func_01E009B0_b852(Obj_b016_01E00920 *obj, Cam_b016_01E00920 *cam, s32 flags, s8 *table) {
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
    func_01E00110_b852((Pk_b003_01E00080 *)p, &obj->rect, 0);
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_surface(p, (unsigned)((void *)obj->f88), 1);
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
            func_01E00110_b852((Pk_b003_01E00080 *)p, &obj->rect, obj->fC0[i]);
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

static void func_01E00F60_b852(Obj_b016_01E01190 *obj, Data_b016_01E01190 *data, s32 flags, Vec_b016_01E01190 *color) {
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
   position; mode (flags & 0xF) 0 = depth from the projection, 1 = far z, else -1. Needs func_01E00110_b852 in the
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

static void func_01E012C0_b852(Obj_b016_01E00ED0 *obj, Cam_b016_01E00ED0 *cam, s32 flags, Vec4f c) {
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
    func_01E00110_b852((Pk_b003_01E00080 *)p, (Rect_b003_01E00080 *)obj->f94, obj->fBE);
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_surface(p, (unsigned)((void *)obj->f88), 1);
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

typedef Vec4f Vec_b018_01E00EE0;


/* static in its module (callers that include this file #define OVL_LOCAL static first) */

static Vec_b018_01E00EE0 func_01E01580_b852(Vec_b018_01E00EE0 *p, s32 type, f32 t) {
    Vec_b018_01E00EE0 r;
    f32 b0;
    f32 b1;
    f32 b2;
    f32 b3;

    if (type == 0) {
        b0 = -t * ((t - 1.0f) * (t - 2.0f)) / 6.0f;
        b1 = (t - 2.0f) * ((1.0f + t) * (t - 1.0f)) / 2.0f;
        b2 = -(1.0f + t) * (t * (t - 2.0f)) / 2.0f;
        b3 = (1.0f + t) * (t * (t - 1.0f)) / 6.0f;
    } else if (type == 1) {
        b0 = (1.0f - t) * ((1.0f - t) * (1.0f - t)) / 6.0f;
        b1 = 2.0f / 3.0f + ((t * (t * t)) / 2.0f - (t * t));
        b2 = 1.0f / 6.0f + (t / 2.0f + (-(t * (t * t)) / 2.0f + (t * t) / 2.0f));
        b3 = (t * (t * t)) / 6.0f;
    } else if (type == 2) {
        b0 = (1.0f - t) * ((1.0f - t) * (1.0f - t));
        b1 = 1.75f * (t * (t * t)) - 4.5f * (t * t) + 3.0f * t;
        b2 = -(11.0f / 12.0f * (t * (t * t))) + 1.5f * (t * t);
        b3 = 1.0f / 6.0f * (t * (t * t));
    } else if (type == 3) {
        b0 = 0.25f * ((1.0f - t) * ((1.0f - t) * (1.0f - t)));
        b1 = 7.0f / 12.0f + (7.0f / 12.0f * (t * (t * t)) - 1.25f * (t * t) + 0.25f * t);
        b2 = 1.0f / 6.0f + (t / 2.0f + (-(0.5f * (t * (t * t))) + 0.5f * (t * t)));
        b3 = 1.0f / 6.0f * (t * (t * t));
    } else if (type == 4) {
        b0 = 1.0f / 6.0f * ((1.0f - t) * ((1.0f - t) * (1.0f - t)));
        b1 = 1.0f / 6.0f + (-0.5f * ((1.0f - t) * ((1.0f - t) * (1.0f - t))) + 0.5f * ((1.0f - t) * (1.0f - t)) + 0.5f * (1.0f - t));
        b2 = 7.0f / 12.0f + (7.0f / 12.0f * ((1.0f - t) * ((1.0f - t) * (1.0f - t))) - 1.25f * ((1.0f - t) * (1.0f - t)) + 0.25f * (1.0f - t));
        b3 = 0.25f * (t * (t * t));
    } else if (type == 5) {
        b0 = 1.0f / 6.0f * ((1.0f - t) * ((1.0f - t) * (1.0f - t)));
        b1 = -11.0f / 12.0f * ((1.0f - t) * ((1.0f - t) * (1.0f - t))) + 1.5f * ((1.0f - t) * (1.0f - t));
        b2 = 1.75f * ((1.0f - t) * ((1.0f - t) * (1.0f - t))) - 4.5f * ((1.0f - t) * (1.0f - t)) + 3.0f * (1.0f - t);
        b3 = (t * (t * t));
    } else if (type == 6) {
        b0 = (1.0f - t) * ((1.0f - t) * (1.0f - t));
        b1 = 3.0f * t * ((1.0f - t) * (1.0f - t));
        b2 = (1.0f - t) * (3.0f * (t * t));
        b3 = t * (t * t);
    }
    r.x = p[0].x * b0 + p[1].x * b1 + p[2].x * b2 + p[3].x * b3;
    r.y = p[0].y * b0 + p[1].y * b1 + p[2].y * b2 + p[3].y * b3;
    r.z = p[0].z * b0 + p[1].z * b1 + p[2].z * b2 + p[3].z * b3;
    return r;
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

static void func_01E019C0_b852(Obj_b020_01E00E70 *o, Fx_b020_01E00E70 *fx, s32 flags, Vec4f pos) {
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
    dotr_mesh_surface(p, (unsigned)(o->texture), 1);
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

/* shape b852:01E01D30, 264 insns: b852's scene step: frame count g+0xCBB8, the third trail follows joint 0xCB48;
   at frame 1 it spawns 0x1E033D0 and 0x1E034E0; before frame 255 two sparks a tick at joint 0xCB44 (from the scene
   point 0xCAD0); frames 251..256 ten pairs of 0x1E028B0 stepping from joint 0xCB48 toward the third trail's point 1;
   frame 80 spawns 0x1E03070; frame 253 bursts at the model at height 45: ten 0x1E02A60, twenty 0x1E02E20, four
   0x1E02C20 (angles 0/90/45/135, kinds 0/0/1/1) and 0x1E032B0 */

typedef Vec4f Pt_b852_01E01D30;

typedef struct {
    u8 pad0[0x250];
    Pt_b852_01E01D30 pos;
    u8 pad260[0xB1D0 - 0x260];
    Pt_b852_01E01D30 a[20];
    Pt_b852_01E01D30 b[20];
    Pt_b852_01E01D30 c[20];
    u8 padB590[0xCAD0 - 0xB590];
    Pt_b852_01E01D30 pt;
    u8 padCAE0[0xCB44 - 0xCAE0];
    s16 ja;
    s16 jb;
    s16 jc;
    u8 padCB4A[0xCBA2 - 0xCB4A];
    s16 ang;
    u8 padCBA4[0xCBB0 - 0xCBA4];
    s16 kind;
    u8 padCBB2[0xCBB8 - 0xCBB2];
    s16 frame;
} Scene_b852_01E01D30;

static void func_01E01D30_b852(Scene_b852_01E01D30 *g) {
    DOTR_PS2_IMPORT(extern s32 b852_01E02150(void);)
    DOTR_PS2_IMPORT(extern s32 b852_01E02420(void);)
    DOTR_PS2_IMPORT(extern s32 b852_01E028B0(void);)
    DOTR_PS2_IMPORT(extern s32 b852_01E02A60(void);)
    DOTR_PS2_IMPORT(extern s32 b852_01E02C20(void);)
    DOTR_PS2_IMPORT(extern s32 b852_01E02E20(void);)
    DOTR_PS2_IMPORT(extern s32 b852_01E03070(void);)
    DOTR_PS2_IMPORT(extern s32 b852_01E032B0(void);)
    DOTR_PS2_IMPORT(extern s32 b852_01E033D0(void);)
    DOTR_PS2_IMPORT(extern s32 b852_01E034E0(void);)
    DOTR_PS2_IMPORT(extern s32 b852_01E041C0(Scene_b852_01E01D30 *, s32 (*)(void), s32);)
    extern s32 func_001F5380(void);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_001F5F90(s32, void *);
    Vec4f p[2];
    s16 i;
    f32 f;

    g->frame++;
    func_001F5620(func_001F53A0(), g->jc, p);
    func_01E00080_b852(&g->c[19], 20, 0, p);
    if (g->frame == 1) {
        B852_SPAWN(g, 033D0);
    }
    if (g->frame == 1) {
        B852_SPAWN(g, 034E0);
    }
    if (g->frame < 255) {
        g->pos = g->pt;
        func_001F5620(func_001F53A0(), g->ja, &g->pos);
        B852_SPAWN(g, 02150);
        B852_SPAWN(g, 02420);
    }
    if (g->frame > 250 && g->frame < 257) {
        for (i = 0; i < 10; i++) {
            func_001F5620(func_001F53A0(), g->jc, &g->pos);
            f = i;
            g->pos.x -= f * ((g->pos.x - g->c[1].x) / 10.0f);
            g->pos.y -= f * ((g->pos.y - g->c[1].y) / 10.0f);
            g->pos.z -= f * ((g->pos.z - g->c[1].z) / 10.0f);
            B852_SPAWN(g, 028B0);
            B852_SPAWN(g, 028B0);
        }
    }
    if (g->frame == 80) {
        B852_SPAWN(g, 03070);
    }
    if (g->frame == 253) {
        func_001F5F90(func_001F5380(), &g->pos);
        g->pos.y = 45.0f;
        for (i = 0; i < 10; i++) {
            B852_SPAWN(g, 02A60);
        }
        for (i = 0; i < 20; i++) {
            B852_SPAWN(g, 02E20);
        }
        g->ang = 0;
        g->kind = 0;
        B852_SPAWN(g, 02C20);
        g->ang = 90;
        g->kind = 0;
        B852_SPAWN(g, 02C20);
        g->ang = 45;
        g->kind = 1;
        B852_SPAWN(g, 02C20);
        g->ang = 135;
        g->kind = 1;
        B852_SPAWN(g, 02C20);
        B852_SPAWN(g, 032B0);
    }
}

/* shape b852:01E02150, 179 insns: b377:01E01CA0's joint spark in dark red (0x48/8/0x18), size 30..49, hold 7..10,
   walking fifteenths from joint 0xCB44 to the next one (k counts up each tick); it grows by 1, turns 6 a tick and
   jumps to its fade once the scene frame (0xCBB8) passes 255 */

typedef struct Fx_b852_01E02150 {
    u8 pad0[6];
    s16 hold;
    s16 f8;
    u8 padA[4];
    s16 speed;
    f32 pos[3];
    u8 pad1C[0x2C];
    f32 f48;
    u8 pad4C[4];
    s16 f50;
    s16 k;
    s16 tick;
    s16 f56;
    s16 mode;
    s16 f5A;
    u8 pad5C[4];
    u8 col[4];
} Fx_b852_01E02150;

typedef struct Scene_b852_01E02150 {
    u8 pad0[0xCB44];
    s16 ja;
    s16 jb;
    u8 padJ[0xCBB8 - 0xCB44 - 4];
    s16 frame;
} Scene_b852_01E02150;

static s32 func_01E02150_b852(Scene_b852_01E02150 *g, Fx_b852_01E02150 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)
    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    Vec4f v;
    f32 k;

    if (o->mode == 1) {
        o->f48 = func_0019A5C8() % 20 + 30;
        o->f56 = func_0019A5C8() % 3;
        func_001076F0(o->col, 0x48, 8, 0x18);
        o->f50 = func_0019A5C8() % 10 + 5;
        o->f5A = func_0019A5C8() % 360;
        o->speed = func_0019A5C8() % 6 + 5;
        o->f8 = func_0019A5C8() % 35;
        o->hold = func_0019A5C8() % 4 + 7;
        o->k = 0;
        o->mode = 2;
    }
    if (o->tick < o->hold) {
        if (o->col[3] < 0xC0) {
            o->col[3] += 0x40;
        }
    } else if (o->col[3] > 0x14) {
        o->col[3] -= 19;
    } else {
        o->mode = 0;
    }
    func_001F5620(func_001F53A0(), g->ja, o->pos);
    func_001F5620(func_001F53A0(), g->jb, &v);
    v.x = (v.x - o->pos[0]) / 15.0f;
    v.y = (v.y - o->pos[1]) / 15.0f;
    v.z = (v.z - o->pos[2]) / 15.0f;
    o->pos[0] += v.x * (k = o->k);
    o->pos[1] += v.y * k;
    o->pos[2] += v.z * k;
    o->k++;
    if (o->tick != 0) {
        o->f48 += 1.0f;
    }
    o->f5A += 6;
    o->tick++;
    if (g->frame > 255) {
        o->tick = 20;
    }
    return 0;
}

/* shape b852:01E02420, 179 insns: b377:01E01CA0's joint spark in dark red (0x48/8/0x18), size 30..49, hold 7..14,
   walking fifteenths from joint 0xCB46 to the next one (k counts up each tick); it grows by 1, turns 6 a tick and
   jumps to its fade once the scene frame (0xCBB8) passes 255 */

typedef struct Fx_b852_01E02420 {
    u8 pad0[6];
    s16 hold;
    s16 f8;
    u8 padA[4];
    s16 speed;
    f32 pos[3];
    u8 pad1C[0x2C];
    f32 f48;
    u8 pad4C[4];
    s16 f50;
    s16 k;
    s16 tick;
    s16 f56;
    s16 mode;
    s16 f5A;
    u8 pad5C[4];
    u8 col[4];
} Fx_b852_01E02420;

typedef struct Scene_b852_01E02420 {
    u8 pad0[0xCB46];
    s16 ja;
    s16 jb;
    u8 padJ[0xCBB8 - 0xCB46 - 4];
    s16 frame;
} Scene_b852_01E02420;

static s32 func_01E02420_b852(Scene_b852_01E02420 *g, Fx_b852_01E02420 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)
    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    Vec4f v;
    f32 k;

    if (o->mode == 1) {
        o->f48 = func_0019A5C8() % 20 + 30;
        o->f56 = func_0019A5C8() % 3;
        func_001076F0(o->col, 0x48, 8, 0x18);
        o->f50 = func_0019A5C8() % 10 + 5;
        o->f5A = func_0019A5C8() % 360;
        o->speed = func_0019A5C8() % 6 + 5;
        o->f8 = func_0019A5C8() % 35;
        o->hold = func_0019A5C8() % 8 + 7;
        o->k = 0;
        o->mode = 2;
    }
    if (o->tick < o->hold) {
        if (o->col[3] < 0xC0) {
            o->col[3] += 0x40;
        }
    } else if (o->col[3] > 0x14) {
        o->col[3] -= 19;
    } else {
        o->mode = 0;
    }
    func_001F5620(func_001F53A0(), g->ja, o->pos);
    func_001F5620(func_001F53A0(), g->jb, &v);
    v.x = (v.x - o->pos[0]) / 15.0f;
    v.y = (v.y - o->pos[1]) / 15.0f;
    v.z = (v.z - o->pos[2]) / 15.0f;
    o->pos[0] += v.x * (k = o->k);
    o->pos[1] += v.y * k;
    o->pos[2] += v.z * k;
    o->k++;
    if (o->tick != 0) {
        o->f48 += 1.0f;
    }
    o->f5A += 6;
    o->tick++;
    if (g->frame > 255) {
        o->tick = 20;
    }
    return 0;
}

/* shape b852:01E026F0, 111 insns: on start f48 80..99, variant 0..2, colour (0x80, 8, 0x40), 0x50 20..39, random 0x5A,
   speed 5..10 (0xE), 0x8 0..34, hold 0..14 (0x6), 0x52 = 0; alpha grows by 0x40 (below 0xC0) during the hold, then
   fades by 19 and stops; after the first tick f48 grows by 2; 0x5A turns 6 a tick */

typedef struct {
    u8 pad0[6];
    s16 hold;
    s16 f8;
    u8 padA[4];
    s16 speed;
    u8 pad10[0x38];
    f32 f48;
    u8 pad4C[4];
    s16 f50;
    s16 f52;
    s16 tick;
    s16 f56;
    s16 mode;
    s16 f5A;
    u8 pad5C[4];
    u8 col[4];
} Fx_b852_01E026F0;

static s32 func_01E026F0_b852(s32 arg0, Fx_b852_01E026F0 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)

    if (o->mode == 1) {
        o->f48 = func_0019A5C8() % 20 + 80;
        o->f56 = func_0019A5C8() % 3;
        func_001076F0(o->col, 0x80, 8, 0x40);
        o->f50 = func_0019A5C8() % 20 + 20;
        o->f5A = func_0019A5C8() % 360;
        o->speed = func_0019A5C8() % 6 + 5;
        o->f8 = func_0019A5C8() % 35;
        o->hold = func_0019A5C8() % 8 + 7;
        o->f52 = 0;
        o->mode = 2;
    }
    if (o->tick < o->hold) {
        if (o->col[3] < 0xC0) {
            o->col[3] += 0x40;
        }
    } else if (o->col[3] > 0x14) {
        o->col[3] -= 19;
    } else {
        o->mode = 0;
    }
    if (o->tick != 0) {
        o->f48 += 2.0f;
    }
    o->f5A += 6;
    o->tick++;
    return 0;
}

/* shape b852:01E028B0, 106 insns: a white rising spark (b631:01E01D30 shape): size 15..29, random sub-frame 0..2, height 10..29,
   angle, rise 25..44 once started, width 0..34, hold 7..14; alpha up by 0x40 to 0xC0 until the hold, then down by 19 */

typedef struct Obj_b852_01E028B0 {
    u8 pad0[6];
    s16 hold;
    s16 w;
    u8 padA[4];
    s16 step;
    u8 pad10[0x38];
    f32 size;
    u8 pad4C[4];
    s16 y;
    s16 h52;
    s16 t;
    s16 sub;
    s16 state;
    s16 ang;
    u8 pad5C[4];
    u8 c0[4];
} Obj_b852_01E028B0;

static s32 func_01E028B0_b852(void *arg0, Obj_b852_01E028B0 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)

    if (o->state == 1) {
        o->size = func_0019A5C8() % 15 + 0xF;
        o->sub = func_0019A5C8() % 3;
        func_001076F0(o->c0, 0xFF, 0xFF, 0xFF);
        o->y = func_0019A5C8() % 20 + 0xA;
        o->ang = func_0019A5C8() % 360;
        o->step = func_0019A5C8() % 20 + 0x19;
        o->w = func_0019A5C8() % 35;
        o->hold = func_0019A5C8() % 8 + 7;
        o->h52 = 0;
        o->state = 2;
    }
    if (o->t < o->hold) {
        if (o->c0[3] < 0xC0) {
            o->c0[3] += 0x40;
        }
    } else if (o->c0[3] > 0x14) {
        o->c0[3] -= 0x13;
    } else {
        o->state = 0;
    }
    if (o->t != 0) {
        o->y += o->step;
    }
    o->t++;
    return 0;
}

/* func_001076F0 takes plain ints here (functions.h says s8): hide that prototype */

/* shape b852:01E02A60, 109 insns: (re)start a drifting sprite with random speed, angle and life, fade it in and out */

typedef struct Spr_b852_01E02A60 {
    u8 pad0[6];
    s16 life;
    s16 h8;
    u8 padA[4];
    s16 spin;
    u8 pad10[0x38];
    f32 f48;
    u8 pad4C[4];
    s16 rad;
    s16 h52;
    s16 age;
    s16 h56;
    s16 state;
    s16 ang;
    u8 pad5C[4];
    u8 col[4];
} Spr_b852_01E02A60;

static s32 func_01E02A60_b852(s32 arg0, Spr_b852_01E02A60 *o) {
    extern s32 func_001076F0(void *rgb, s8 r, s8 g, s8 b);
    if (o->state == 1) {
        o->f48 = func_0019A5C8() % 15 + 25;
        o->h56 = func_0019A5C8() % 3;
        func_001076F0(o->col, 0xFF, 0xFF, 0xFF);
        o->rad = func_0019A5C8() % 20 + 10;
        o->ang = func_0019A5C8() % 360;
        o->spin = func_0019A5C8() % 20 + 65;
        o->h8 = func_0019A5C8() % 35;
        o->life = func_0019A5C8() % 8 + 10;
        o->h52 = 0;
        o->state = 2;
    }
    if (o->age < o->life) {
        if (o->col[3] < 0xC0) {
            o->col[3] += 0x40;
        }
    } else if (o->col[3] > 10) {
        o->col[3] -= 9;
    } else {
        o->state = 0;
    }
    if (o->age != 0) {
        o->rad += o->spin;
    }
    o->ang += 6;
    o->age++;
    return 0;
}

/* shape b852:01E02C20, 127 insns: constant variant of b745:01E02870 (4->10, 160.0f->200.0f, 1.0f->4.0f, 80.0f->100.0f, 0.5f->2.0f) */

typedef struct Obj_b852_01E02C20 {
    u8 pad0[0x30];
    f32 f30;
    f32 f34;
    u8 pad38[0x10];
    f32 f48;
    u8 pad4C[4];
    s16 h50;
    s16 h52;
    s16 t;
    u8 pad56[2];
    s16 mode;
    u8 pad5A[6];
    u8 col[4];
    u8 col2[4];
} Obj_b852_01E02C20;

static s32 func_01E02C20_b852(s32 arg0, Obj_b852_01E02C20 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)

    if (o->mode == 1) {
        o->f48 = 6.0f;
        func_001076F0(o->col, 0xFF, 0xFF, 0xFF);
        func_001076F0(o->col2, 0xFF, 0x40, 0x40);
        if (o->h50 == 0) {
            o->f30 = 20.0f;
            o->f34 = 870.0f;
        }
        if (o->h50 == 1) {
            o->f30 = 20.0f;
            o->f34 = 630.0f;
        }
        if (o->h50 == 2) {
            o->f30 = 8.0f;
            o->f34 = 400.0f;
        }
        o->mode = 2;
        o->col2[3] = 0;
        o->h52 = 0;
    }
    if (o->t < 10) {
        if (o->col[3] < 0x80) {
            o->col[3] += 0x40;
        }
    } else if (o->col[3] > 10) {
        o->col[3] -= 9;
    } else {
        o->mode = 0;
    }
    if (o->h50 == 0) {
        if (o->t != 0) {
            o->f34 += 200.0f;
        }
        if (o->t != 0) {
            o->f30 += 4.0f;
        }
    }
    if (o->h50 == 1) {
        if (o->t != 0) {
            o->f34 += 100.0f;
        }
        if (o->t != 0) {
            o->f30 += 2.0f;
        }
    }
    if (o->t != 0) {
        if (o->h52 < 25) {
            o->h52++;
        }
    }
    o->t++;
    return 0;
}

/* func_001076F0 takes plain ints here (functions.h says s8): hide that prototype */

/* shape b852:01E02E20, 147 insns: b751:01E016C0 in 3D: size 150, lilac colour, a second random angle for the depth,
   a 26-tick fade-in, and the sine table at w+0xCDBC */

typedef struct Sp_b852_01E02E20 {
    u8 pad0[8];
    s16 h8;
    s16 hA;
    u8 padC[4];
    f32 x;
    f32 y;
    f32 z;
    u8 pad1C[4];
    s32 rot[4];
    u8 pad30[0x24];
    s16 age;
    s16 h56;
    s16 state;
    s16 ang;
    s16 ang2;
    u8 pad5E[2];
    u8 col[4];
} Sp_b852_01E02E20;

typedef struct Scn_b852_01E02E20 {
    u8 pad0[0xCDBC];
    u8 table[0x10];
} Scn_b852_01E02E20;

static s32 func_01E02E20_b852(Scn_b852_01E02E20 *w, Sp_b852_01E02E20 *o) {
    extern s32 func_001076F0(void *rgb, s8 r, s8 g, s8 b);
    if (o->state == 1) {
        o->h8 = 150;
        o->hA = o->h8;
        o->h56 = (func_0019A5C8() >> 4) % 3 + 2;
        func_001076F0(o->col, 0xEF, 0xDF, 0xFF);
        o->state = 2;
        o->ang = (func_0019A5C8() >> 4) % 360;
        o->ang2 = (func_0019A5C8() >> 4) % 360;
        o->y += 8.6f * func_00108030((s32)w->table, o->ang, 0);
        o->x += 8.6f * func_00108030((s32)w->table, o->ang, 1);
        o->z += 8.6f * func_00108030((s32)w->table, o->ang2, 1);
    }
    if (o->age < 26) {
        if (o->col[3] < 0xC0) {
            o->col[3] += 0x60;
        }
    } else if (o->col[3] > 0x14) {
        o->col[3] -= 0x13;
    } else {
        o->state = 0;
    }
    if (o->age != 0) {
        o->y += 0.6f * func_00108030((s32)w->table, o->ang, 0);
        o->x += 0.6f * func_00108030((s32)w->table, o->ang, 1);
        o->z += 0.6f * func_00108030((s32)w->table, o->ang2, 1);
    }
    func_00205C40(DOTR_EFFECT_PTR(o->rot));
    o->age++;
    return 0;
}

/* shape b852:01E03070, 141 insns: b415:01E02A90 with a purple colour (0x80/0x40/0xC0), the first joint at g+0xCB46,
   the scene frame at g+0xCBB8 (fade-in under 89, trail under 90), fade-out by 29, h6 6 */

typedef Vec4f Pt_b852_01E03070;

typedef struct Scene_b852_01E03070 {
    u8 pad0[0xB1D0];
    Pt_b852_01E03070 a[20];
    Pt_b852_01E03070 b[20];
    u8 padB450[0x16F6];
    s16 jb;
    s16 ja;
    u8 padCB4A[0x6E];
    s16 frame;
} Scene_b852_01E03070;

typedef struct Fx_b852_01E03070 {
    u8 pad0[6];
    s16 h6;
    u8 pad8[6];
    s16 hE;
    u8 pad10[0x38];
    f32 f48;
    u8 pad4C[8];
    s16 t;
    u8 pad56[2];
    s16 mode;
    u8 pad5A[6];
    u8 col[4];
} Fx_b852_01E03070;

static s32 func_01E03070_b852(Scene_b852_01E03070 *g, Fx_b852_01E03070 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)
    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    Vec4f p;
    s16 i;
    s16 j;
    Pt_b852_01E03070 *q;

    func_001076F0(o->col, 0x80, 0x40, 0xC0);
    if (o->mode == 1) {
        o->f48 = 5.0f;
        o->hE = 30;
        func_001F5620(func_001F53A0(), g->jb, &p);
        q = g->a;
        for (i = 0; i < 19; i++) {
            q[i].x = p.x;
            q[i].y = p.y;
            q[i].z = p.z;
        }
        func_001F5620(func_001F53A0(), g->ja, &p);
        q = g->b;
        for (j = 0; j < 19; j++) {
            q[j].x = p.x;
            q[j].y = p.y;
            q[j].z = p.z;
        }
        o->mode = 2;
    }
    if (g->frame < 89) {
        if (o->col[3] < 0xF0) {
            o->col[3] += 0x3C;
        }
    } else if (o->col[3] > 30) {
        o->col[3] -= 29;
    } else {
        o->mode = 0;
    }
    if (g->frame < 90) {
        func_001F5620(func_001F53A0(), g->jb, &p);
        func_01E00080_b852(&g->a[19], 20, 0, &p);
        func_001F5620(func_001F53A0(), g->ja, &p);
        func_01E00080_b852(&g->b[19], 20, 0, &p);
    }
    o->h6 = 6;
    o->t++;
    return 0;
}

/* shape b852:01E032B0, 69 insns: constant variant of b287:01E02C80 (0x30->0x60, 0x10->0xA, 15->9, 150.0f->350.0f, colour (128, 64, 255)) */

typedef struct Fx_b852_01E032B0 {
    u8 pad0[8];
    s16 f8;
    s16 fA;
    u8 padC[0x14];
    s32 rot[4];
    u8 pad30[4];
    f32 f34;
    u8 pad38[4];
    f32 f3C;
    u8 pad40[8];
    f32 f48;
    f32 size;
    s16 f50;
    s16 f52;
    s16 tick;
    s16 f56;
    s16 mode;
    s16 f5A;
    s16 f5C;
    u8 pad5E[2];
    u8 col[4];
    u8 col2[4];
} Fx_b852_01E032B0;

static s32 func_01E032B0_b852(s32 arg0, Fx_b852_01E032B0 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)

    if (o->mode == 1) {
        o->size = 350.0f;
        func_001076F0(o->col2, 0xC0, 0xC0, 0xC0);
        func_001076F0(o->col, 0x80, 0x40, 0xFF);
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
    if (o->tick != 0) {
        o->size += 0.4f;
    }
    o->tick++;
    return 0;
}

/* shape b852:01E033D0, 66 insns: twin of b180:01E021D0 (volume fade), tick limit 0x97, floor 0x60, state at 0xCB10 below 0x1E */

typedef struct Game_b852_01E033D0 {
    u8 pad[0xCB10];
    s32 state;
} Game_b852_01E033D0;

typedef struct Fade_b852_01E033D0 {
    u8 pad[0x50];
    s16 vol;
    s16 pad52;
    s16 tick;
    s16 pad56;
    s16 mode;
} Fade_b852_01E033D0;

static s32 func_01E033D0_b852(Game_b852_01E033D0 *g, Fade_b852_01E033D0 *o) {
    extern void func_001F6D00(s32);

    if (o->mode == 1) {
        o->vol = 0x80;
        o->mode = 2;
    }
    if (o->tick < 0x97) {
        if (o->vol > 0x60) {
            o->vol -= 10;
        } else {
            o->vol = 0x60;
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

/* shape b852:01E034E0, 179 insns: b065:01E02AD0's veil in grey 0x60 (0x84/0x74/0x94 on scene frame 250, frame at
   0xCBB8); from 251 it zooms by 0.3 to 5 and its alpha climbs by 0x16 to 0x58; it fades from frame 280 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b852_01E034E0;

typedef struct {
    f32 s, t;
    Xyz_b852_01E034E0 p;
} Tv_b852_01E034E0;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Tv_b852_01E034E0 v[2];
    u8 tail[0x20];
} Tex_b852_01E034E0;

typedef struct Ctx_b852_01E034E0 {
    u8 pad0[0xCBB8];
    s16 count;
} Ctx_b852_01E034E0;

typedef struct Fx_b852_01E034E0 {
    u8 pad0[0x48];
    f32 f48;
    u8 pad4C[8];
    s16 tick;
    u8 pad56[2];
    s16 mode;
    u8 pad5A[6];
    u8 col[4];
} Fx_b852_01E034E0;

static s32 func_01E034E0_b852(Ctx_b852_01E034E0 *g, Fx_b852_01E034E0 *o) {
    DOTR_PS2_IMPORT(extern void func_001076F0(void *, s32, s32, s32);)
    extern s32 func_002087A0(void *prim, s32 frame);
    Tex_b852_01E034E0 pk __attribute__((aligned(8)));

    if (o->mode == 1) {
        o->f48 = 2.5f;
        func_001076F0(o->col, 0x60, 0x60, 0x60);
        o->mode = 2;
    }
    if (g->count == 250) {
        func_001076F0(o->col, 0x84, 0x74, 0x94);
    }
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_begin(&pk, DOTR_MESH_HISTORY);
#else
    ((Tex_b852_01E034E0 *)(s32)&pk)->flags = 0x26;
    ((Tex_b852_01E034E0 *)(s32)&pk)->size = 5;
    ((Tex_b852_01E034E0 *)(s32)&pk)->regs = 0x42421;
    ((Tex_b852_01E034E0 *)(s32)&pk)->pad4 = 0;
#endif
    pk.r = o->col[0];
    pk.g = o->col[1];
    pk.b = o->col[2];
    pk.a = o->col[3];
    pk.q = 1.0f;
    pk.v[0].p.x = 0x6BF8;
    pk.v[0].p.y = 0x71F8;
    pk.v[0].p.z = 0xFFFFFF;
    pk.v[0].p.f = 0;
    pk.v[1].p.x = 0x93F8;
    pk.v[1].p.y = 0x8DF8;
    pk.v[1].p.z = 0xFFFFFF;
    pk.v[1].p.f = 0;
    pk.v[0].s = o->f48 / 1024.0f;
    pk.v[0].t = o->f48 / 512.0f;
    pk.v[1].s = (640.0f - o->f48) / 1024.0f;
    pk.v[1].t = (448.0f - o->f48) / 512.0f;
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_blend(&pk, DOTR_MESH_OVER);
    dotr_b_mesh_emit((void *)&pk, 0);
#else
    func_002086D0(&pk, ((u64)0x80 << 32) | 0x44);
    func_002087A0(&pk, 1);
    func_002075F0((void *)&pk, (s32)func_00207500(), 0);
#endif
    if (g->count > 250) {
        if (o->f48 < 5.0f) {
            o->f48 += 0.3f;
        }
    }
    if (g->count < 280) {
        if (o->col[3] < 0x48) {
            o->col[3] += 14;
        }
        if (g->count > 250) {
            if (o->col[3] < 0x58) {
                o->col[3] += 0x16;
            }
        }
    } else if (o->col[3] > 5) {
        o->col[3] -= 4;
    } else {
        o->mode = 0;
    }
    o->tick++;
    return 0;
}

/* shape b027:01E00DA0, 2 insns, 89 copies: an empty handler that returns 0 */

static s32 func_01E037B0_b852(void) {
    return 0;
}

/* shape b852:01E037C0 (b852), 639 insns, 1 copy: b852 scene manager in b293:01E03000 form: setup (six joints and a
   camera, one type-4 and three type-5 textures, two 256 s8 jitter tables at +-15, the second re-filled +-10 at
   100..179, 30 random s16 0..7, angle from the turn), step b852:01E01D30 and every slot (400 of 0x70) but the empty
   b852:01E037B0, draw five magic-gas kinds, a ring, a sprite, the ribbon pair three times and a circle; scene code
   from the timer (1 / 4 / 2 at 245 / 310 / 275, 6 in 256..269, 8 once the 310-frame countdown runs out) */

typedef struct {
    u8 pad0[0x10];
    Vec4f pos;
    u8 pad20[0x24];
    s32 (*fn)();
    u8 pad48[0xE];
    s16 h56;
    s16 used;
    u8 pad5A[0x16];
} Fx_b852_01E037C0;

typedef struct {
    u8 pad0[0x10];
    f32 sx;
    f32 sy;
    f32 sz;
    u8 pad1C[0x64];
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
        Fx_b852_01E037C0 fx[400];
        union {
            Fx_b852_01E037C0 physical;
            Cam_b016_01E00920 cam_0920;
            Fx_b020_01E00E70 fx_0e70;
            Cam_b016_01E00ED0 cam_0ed0;
            Data_b016_01E01190 data_1190;
        } draw[400];
    };
    u8 padB1A0[0xB1D0 - 0xB1A0];
    u8 ribA[0x140];
    u8 ribB[0x140];
    u8 padB450[0xCAF0 - 0xB450];
    s32 tex[3];
    u8 padCAFC[0xCB10 - 0xCAFC];
    s32 count;
    u8 padCB14[8];
    s32 ot;
    u8 padCB20[0xCB44 - 0xCB20];
    s16 jA;
    s16 jB;
    s16 jC;
    s16 jD;
    s16 jE;
    s16 jF;
    u8 padCB50[4];
    s16 cam;
    u8 padCB56[0xE];
    s16 jit16[30];
    u8 padCBA0[0x14];
    s16 turn;
    s16 id;
    s16 frame;
    s8 jit[0x100];
    s8 jit2[0x100];
    u8 padCDBA[2];
    u8 crd[0x174];
} Scene_b852_01E037C0;
_Static_assert(sizeof(((Scene_b852_01E037C0 *)0)->fx[0]) == 0x70 && sizeof(((Scene_b852_01E037C0 *)0)->draw[0]) == 0x70 &&
               __builtin_offsetof(Scene_b852_01E037C0, fx) == 0x2a0, "native slot and draw views");
typedef union {
    Scene_b852_01E037C0 scene;
    Obj_b016_01E00920 obj_0920;
    Obj_b020_01E00E70 obj_0e70;
    Obj_b016_01E00ED0 obj_0ed0;
    Obj_b016_01E01190 obj_1190;
} DrawStorage_b852;

static s32 func_01E037C0_b852(s32 arg0, s32 id) {
    extern void func_00195108(void *, s32);
    extern void func_00107C10(f32 *table);
    extern u8 *func_00207500(void);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    DOTR_PS2_IMPORT(extern s16 func_001F5560(s32, s32, s32);)
    extern s32 func_001F6160(s32 id, void *out);
    extern s32 func_00202BF0(s32, s32);
    DOTR_PS2_IMPORT(extern void func_00106080(void *, s32, s32, void *);)
    extern void b852_01E01D30();
    DOTR_PS2_IMPORT(extern void b852_01E04370();)
    DrawStorage_b852 *storage = (DrawStorage_b852 *)arg0;
    Scene_b852_01E037C0 *g = &storage->scene;
    s16 n;
    s32 rm[4];
    s32 rm2[4];
    s32 rm3[4];
    s32 rm4[4];
    s32 rm5[4];
    s32 rm6[4];
    s32 rm7[4];
    s32 ang[4];
    s32 i;
    s16 k;

    n = 0;
#ifdef DOTR_BATTLE_NATIVE_SCENE
    g->ot = 0;
    g->ot80 = 0;
#else
    g->ot = (s32)func_00207500();
    g->ot80 = (s32)func_00207500();
#endif
    if (id >= 0) {
        func_00195108(g, 0xCF30);
        DOTR_FILL_SINE_ARRAY(g->crd);
        DOTR_FILL_SINE_ARRAY(g->crdD8);
        g->id = id;
        g->count = 310;
        g->jA = dotr_effect_ref16(func_001F53A0(), 0x5A, 1);
        g->jB = dotr_effect_ref16(func_001F53A0(), 0x60, 0);
        g->jC = dotr_effect_ref16(func_001F53A0(), 0x62, 0);
        g->jD = dotr_effect_ref16(func_001F53A0(), 0x30, 0);
        g->jE = dotr_effect_ref16(func_001F53A0(), 0x2F, 0);
        g->jF = dotr_effect_ref16(func_001F53A0(), 0x2C, 0);
        g->cam = dotr_effect_ref16(func_001F5380(), 1, 1);
        for (i = 15; i < 16; i++) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
            g->tex260[i] = 9u + i;
#else
            g->tex260[i] = func_00202BF0(4, i);
#endif
        }
        for (i = 0; i < 3; i++) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
            g->tex[i] = 1u + i;
#else
            g->tex[i] = func_00202BF0(5, i);
#endif
        }
        func_001F6160(func_001F53A0(), ang);
        g->turn = (s32)(ang[1] / 180.0f);
        g->sx = 0.1f;
        g->sy = 0.1f;
        g->sz = 0.1f;
        for (k = 0; k < 0x100; k++) {
            g->jit[k] = func_0019A5C8() % 30 - 15;
        }
        for (k = 0; k < 0x100; k++) {
            g->jit2[k] = func_0019A5C8() % 30 - 15;
        }
        for (k = 100; k < 180; k++) {
            g->jit2[k] = func_0019A5C8() % 20 - 10;
        }
        for (k = 0; k < 30; k++) {
            g->jit16[k] = func_0019A5C8() % 8;
        }
        return 0;
    }
#ifdef DOTR_DREAMCAST
    DOTR_SCENE_STEP(func_01E01D30_b852, g);
#else
    b852_01E01D30(g, 0);
#endif
    for (k = 0; k < 400; k++) {
        if (g->fx[k].used != 0) {
            if (g->fx[k].fn != NULL) {
                if (g->fx[k].fn != (s32 (*)())func_01E037B0_b852) {
                    g->fx[k].fn(g, &g->fx[k]);
                }
            }
        }
    }
    for (k = 0; k < 400; k++) {
        if (g->fx[k].used != 0) {
            n++;
            if (g->fx[k].fn == (s32 (*)())func_01E02150_b852) {
                dotr_rect2_extra_ptr(rm, 0x14, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm;
                g->tex88 = g->tex[0];
                g->u94.uv[0] = g->fx[k].h56 * 32;
                g->u94.uv[1] = 0;
                g->u94.uv[2] = 0x20;
                g->u94.uv[3] = 0x40;
                g->hB8 = 2;
                g->hBE = func_0019A5C8() % 4;
                g->hB0 = 0;
                func_01E009B0_b852(&storage->obj_0920, &g->draw[k].cam_0920, 0x20, g->jit);
                g->hB8 = 0;
            }
            if (g->fx[k].fn == (s32 (*)())func_01E02420_b852) {
                dotr_rect2_extra_ptr(rm2, 0x14, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm2;
                g->tex88 = g->tex[0];
                g->u94.uv[0] = g->fx[k].h56 * 32;
                g->u94.uv[1] = 0;
                g->u94.uv[2] = 0x20;
                g->u94.uv[3] = 0x40;
                g->hB8 = 2;
                g->hBE = func_0019A5C8() % 4;
                g->hB0 = 0;
                func_01E009B0_b852(&storage->obj_0920, &g->draw[k].cam_0920, 0x20, g->jit);
                g->hB8 = 0;
            }
            if (g->fx[k].fn == (s32 (*)())func_01E026F0_b852) {
                dotr_rect2_extra_ptr(rm3, 0x14, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm3;
                g->tex88 = g->tex[0];
                g->u94.uv[0] = g->fx[k].h56 * 32;
                g->u94.uv[1] = 0;
                g->u94.uv[2] = 0x20;
                g->u94.uv[3] = 0x40;
                g->hB8 = 4;
                g->hBE = func_0019A5C8() % 4;
                g->hB0 = 0;
                func_01E009B0_b852(&storage->obj_0920, &g->draw[k].cam_0920, 0x20, g->jit);
                g->hB8 = 0;
            }
            if (g->fx[k].fn == (s32 (*)())func_01E028B0_b852) {
                dotr_rect2_extra_ptr(rm4, 0x14, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm4;
                g->tex88 = g->tex[1];
                g->hB8 = 5;
                g->hBE = func_0019A5C8() % 4;
                g->hB0 = 0;
                func_01E009B0_b852(&storage->obj_0920, &g->draw[k].cam_0920, 0x20, g->jit2);
                g->hB8 = 0;
            }
            if (g->fx[k].fn == (s32 (*)())func_01E02A60_b852) {
                dotr_rect2_extra_ptr(rm5, 0x14, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm5;
                g->tex88 = g->tex[1];
                g->hB8 = 5;
                g->hBE = func_0019A5C8() % 4;
                g->hB0 = 1;
                func_01E009B0_b852(&storage->obj_0920, &g->draw[k].cam_0920, 0x20, g->jit);
                g->hB8 = 0;
            }
            if (g->fx[k].fn == (s32 (*)())func_01E02C20_b852) {
                g->tex88 = g->tex260[15];
                dotr_rect2_extra_ptr(rm6, 0x9A, 0, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm6;
                g->hBE = 0;
                func_01E019C0_b852(&storage->obj_0e70, &g->draw[k].fx_0e70, 0, g->fx[k].pos);
            }
            if (g->fx[k].fn == (s32 (*)())func_01E02E20_b852) {
                g->tex88 = g->tex[2];
                dotr_rect2_extra_ptr(rm7, 0x14, g->fx[k].h56, NULL);
                *(Vec4f *)g->u94.rm = *(Vec4f *)rm7;
                g->hBE = 0;
                func_01E012C0_b852(&storage->obj_0ed0, &g->draw[k].cam_0ed0, 0x10, g->fx[k].pos);
            }
            if (g->fx[k].fn == (s32 (*)())func_01E03070_b852) {
                B852_CALL_04370(g, &g->fx[k], g->ribA, g->ribB);
                B852_CALL_04370(g, &g->fx[k], g->ribA, g->ribB);
                B852_CALL_04370(g, &g->fx[k], g->ribA, g->ribB);
            }
            if (g->fx[k].fn == (s32 (*)())func_01E032B0_b852) {
                g->hB8 = 0x24;
                func_01E00F60_b852(&storage->obj_1190, &g->draw[k].data_1190, 0x21, &g->fx[k].pos);
                g->hB8 = 0;
            }
        }
    }
    if (g->count != 0) {
        g->count--;
    }
    if (g->frame == 245) {
        return 1;
    }
    if (g->frame == 310) {
        return 4;
    }
    if (g->frame == 275) {
        return 2;
    }
    if (g->frame > 255 && g->frame < 270) {
        return 6;
    }
    if (g->count <= 0) {
        return 8;
    }
    return 0;
}

/* shape b256:01E04900, 106 insns, 7 copies: b759:01E03880 with 400 slots and two more fields copied (f52 = owner fCBB0, f5A = owner fCBA2): take a free effect slot, clear it, colour it from the
   owner's colour, place it at the owner's position; returns 1, or 0 if every slot is in use */

typedef struct Slot_b256_01E04900 {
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
} Slot_b256_01E04900;

typedef struct Obj_b256_01E04900 {
    u8 pad0[0x250];
    f32 pos[3];
    u8 padA[0x2a0 - 0x250 - 12];
    Slot_b256_01E04900 slots[400];
    u8 padB[0xCB14 - 0x2a0 - 400 * 0x70];
    u8 rgba[4];
    u8 padC[0xCBA2 - 0xCB14 - 4];
    s16 fB;
    u8 padD[0xCBB0 - 0xCBA2 - 2];
    s16 fA;
} Obj_b256_01E04900;

static s32 func_01E041C0_b852(Obj_b256_01E04900 *obj, s32 arg1, s32 arg2) {
    extern s32 func_001076F0(void *rgb, s8 r, s8 g, s8 b);
    DOTR_PS2_IMPORT(extern void func_00106AB0(s16 *out, f32 *vec, s32 second);)
    extern void func_00195108(void *, s32);
    Slot_b256_01E04900 *s = NULL;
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

/* shape b852:01E04370 (B852KPOINT_RAIN_3), 347 insns, 9 copies: the B092KPOINT_RAIN_3 ribbon (b092:01E04290): two
   point trails drawn as 4 spline quads per segment, the far edge fading by alpha / (3n) */

typedef struct Rgbaq_b852_01E04370 {
    u8 r, g, b, a;
    f32 q;
} Rgbaq_b852_01E04370;

typedef struct {
    Rgbaq_b852_01E04370 c;
    u64 xyz;
} Vtx_b852_01E04370;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    Vtx_b852_01E04370 v[4];
    u8 tail[0x40];
} Pkt_b852_01E04370;

typedef struct {
    u8 r, g, b, a;
} C4_b852_01E04370;

typedef struct Rib_b852_01E04370 {
    u8 pad00[6];
    s16 n;
    u8 pad08[0x58];
    C4_b852_01E04370 col;
} Rib_b852_01E04370;

static inline u8 b852_01E04370_fade(s32 x, s16 step) {
    s16 r = x;

    r -= step;
    if (r < 0) {
        r = 0;
    }
    return r;
}

static void func_01E04370_b852(void *o, Rib_b852_01E04370 *s, Vec_b018_01E00EE0 *pa MW_ALIGN(16), Vec_b018_01E00EE0 *pb MW_ALIGN(16)) {
    DOTR_PS2_IMPORT(extern Rgbaq_b852_01E04370 func_00107740(void *);)
    extern s32 func_001092E0(void *prim, s32 additive);
    extern s32 func_001094F0(void *box);
    extern s32 func_00109A70(void *dstVec, void *srcVec);
    extern s32 func_00205630(void *, void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    f32 depth[4];
    Vec_b018_01E00EE0 quad[4];
    Vec_b018_01E00EE0 A[2];
    Vec_b018_01E00EE0 B[2];
    Vec_b018_01E00EE0 a4[4];
    Vec_b018_01E00EE0 b4[4];
    Pkt_b852_01E04370 pkt __attribute__((aligned(8)));
    C4_b852_01E04370 c0;
    C4_b852_01E04370 c1;
    s32 k;
    s32 j;
    s16 n;
    s16 al;
    s16 step;
    s32 ot;
    Pkt_b852_01E04370 *p;
    Vec_b018_01E00EE0 *pp;
    Vec_b018_01E00EE0 *pq;
    f32 t;

#ifdef DOTR_BATTLE_NATIVE_SCENE
    ot = 0;
#else
    ot = (s32)func_00207500();
#endif
    n = s->n;
    p = (Pkt_b852_01E04370 *)(s32)&pkt;
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_plain(p, 0);
#else
    func_001092E0(p, 0);
#endif
    func_001094F0(p);
    c0 = s->col;
    c1 = s->col;
    c0.a = 0;
    a4[0] = pa[0];
    a4[1] = pa[0];
    a4[2] = pa[1];
    a4[3] = pa[2];
    b4[0] = pb[0];
    b4[1] = pb[0];
    b4[2] = pb[1];
    b4[3] = pb[2];
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_tint(&(pkt.v[0].c), &c0);
    dotr_mesh_tint(&(pkt.v[1].c), &c0);
    dotr_mesh_tint(&(pkt.v[2].c), &c1);
    dotr_mesh_tint(&(pkt.v[3].c), &c1);
#else
    DOTR_WRITE_RGBAQ(pkt.v[0].c, &c0);
    DOTR_WRITE_RGBAQ(pkt.v[1].c, &c0);
    DOTR_WRITE_RGBAQ(pkt.v[2].c, &c1);
    DOTR_WRITE_RGBAQ(pkt.v[3].c, &c1);
#endif
    step = s->col.a;
    step /= (s16)(n * 3);
    for (k = 0; k < n - 1; k++) {
        t = 0.0f;
        pp = pa + (k - 1);
        pq = pb + (k - 1);
        for (j = 0; j < 4; j++) {
#ifdef DOTR_BATTLE_NATIVE_SCENE
            dotr_mesh_tint(&(p->v[2].c), &c1);
#else
            DOTR_WRITE_RGBAQ(p->v[2].c, &c1);
#endif
            al = c1.a;
            if (al - step > 0) {
                c1.a = b852_01E04370_fade(al, step);
            } else {
                c1.a = 0;
            }
#ifdef DOTR_BATTLE_NATIVE_SCENE
            dotr_mesh_tint(&(p->v[3].c), &c1);
#else
            DOTR_WRITE_RGBAQ(p->v[3].c, &c1);
#endif
            if (k != 0) {
                A[0] = func_01E01580_b852(pp, 0, t);
                B[0] = func_01E01580_b852(pq, 0, t);
                t += 0.25f;
                A[1] = func_01E01580_b852(pp, 0, t);
                B[1] = func_01E01580_b852(pq, 0, t);
            } else {
                A[0] = func_01E01580_b852(a4, 0, t);
                B[0] = func_01E01580_b852(b4, 0, t);
                t += 0.25f;
                A[1] = func_01E01580_b852(a4, 0, t);
                B[1] = func_01E01580_b852(b4, 0, t);
            }
            func_00109A70(&quad[0], &A[0]);
            func_00109A70(&quad[1], &A[1]);
            func_00109A70(&quad[2], &B[0]);
            func_00109A70(&quad[3], &B[1]);
#ifdef DOTR_BATTLE_NATIVE_SCENE
            if (dotr_mesh_project(quad, NULL, p, depth) != 0) {
                dotr_b_mesh_emit(p, 0);
#else
            if (func_00205630(quad, (void *)SCRATCHPAD_ADDR, NULL, p, depth) != 0) {
                func_002075F0(p, ot, 0);
#endif
            }
        }
    }
}
