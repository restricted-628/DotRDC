#include "common.h"
#include "dreamcast/battle_orbit.h"

/* Store and compare the same native callback that receives the shared scene/slot records. */
static s32 func_01E02B00_b547(void *, s32, s32);
static s32 func_01E019E0_b547(void *, void *);
static s32 func_01E02070_b547(void *, void *);
#define b547_01E02B00(scene, fn, arg) func_01E02B00_b547((scene), (s32)(fn), (arg))
#define b547_01E019E0 func_01E019E0_b547
#define b547_01E02070 func_01E02070_b547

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

static void func_01E00080_b547(Pk_b003_01E00080 *p, Rect_b003_01E00080 *r, s32 mode) {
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

/* shape b082:01E00920, 280 insns, 18 copies: draws a full ring of 36 segments (10 table steps each) between an
   inner and an outer radius around a position (passed by value); blend from flags >> 4, depth mode flags & 0xF */

typedef struct {
    u8 pad00[0x80];
    s32 ot;
    u8 pad84[0x54];
    u8 table[1];
} Obj_b082_01E00920;

typedef struct {
    u8 pad00[6];
    s16 outer;
    u8 pad08[0x18];
    Vec4f rot;
    u8 pad30[0x18];
    f32 inner;
    u8 pad4C[0x0E];
    s16 step;
    u8 pad5C[4];
    u8 mode0[4];
    u8 mode1[4];
} Data_b082_01E00920;

static void func_01E00920_b547(Obj_b082_01E00920 *o, Data_b082_01E00920 *data, s32 flags, Vec4f pos) {

    extern s32 func_00205630(void *, void *, void *, void *, f32 *);
    extern void func_002075F0(void *, s32, s32);
    extern void func_00108EF0(void *, void *, void *, void *);
    Vec4f quad[4];
    Vec4f t;
    Vec4f scale;
    f32 m[16];
    dotr_orbit_style_t style=dotr_orbit_style(flags,DOTR_ORBIT_GRADIENT,NULL,0,
                                             data->mode1,data->mode0);
    s32 i, a, mode;
    s16 j=0;
    f32 inner, outer;
    scale.x = 0.1f;
    t.x = pos.x;
    scale.y = 0.1f;
    t.y = pos.y;
    scale.z = 0.1f;
    t.z = pos.z;
    func_00108EF0(m, &scale, &data->rot, &t);
    quad[0].y = 0.0f;
    quad[1].y = 0.0f;
    quad[2].y = 0.0f;
    quad[3].y = 0.0f;
    mode = flags & 0xF;
    inner = data->inner;
    i = 0;
    outer = data->outer;
    do {
        if (i == 0) {
            a = data->step + j;
            quad[0].x = inner * dotr_table_angle16(o->table, a, 1);
            quad[0].z = inner * dotr_table_angle16(o->table, a, 0);
            quad[2].x = outer * dotr_table_angle16(o->table, a, 1);
            quad[2].z = outer * dotr_table_angle16(o->table, a, 0);
            a = j + (data->step + 10);
            quad[1].x = inner * dotr_table_angle16(o->table, a, 1);
            quad[1].z = inner * dotr_table_angle16(o->table, a, 0);
            quad[3].x = outer * dotr_table_angle16(o->table, a, 1);
            quad[3].z = outer * dotr_table_angle16(o->table, a, 0);
        } else {
            quad[0] = quad[1];
            quad[2] = quad[3];
            a = j + (data->step + 10);
            quad[1].x = inner * dotr_table_angle16(o->table, a, 1);
            quad[1].z = inner * dotr_table_angle16(o->table, a, 0);
            quad[3].x = outer * dotr_table_angle16(o->table, a, 1);
            quad[3].z = outer * dotr_table_angle16(o->table, a, 0);
        }
        dotr_battle_orbit_quad(quad,m,&style);
        j += 10;
        i++;
    } while (i < 36);
}

/* z offset: in-place divide (fq = t; fq /= 20.0f;) puts the quotient in the dividend's register (chatA fix pass 16 Oct). */

/* shape b111:01E00D70, 340 insns, 27 copies: draw a ring of sprite quads (GS packet of 9 qwords); each quad
   is pushed out along a rotated offset read from three s8 tables (/ 20) and scaled by the ring radius;
   mode (flags & 0xF) 0 = depth from the projection, 1 = far z, 2 = -1 */

typedef struct Data_b111_01E00D70 {
    u8 pad0[8];
    s16 f8;
    u8 padA[0x3E];
    f32 f48;
    u8 pad4C[4];
    s16 f50;
    u8 pad52[8];
    s16 step;
    u8 pad5C[4];
    Vec4f f60;
} Data_b111_01E00D70;

typedef struct Obj_b111_01E00D70 {
    u8 pad0[0x20];
    Vec4f pos;
    u8 pad30[0x50];
    s32 f80;
    u8 pad84[4];
    s32 f88;
    u8 pad8C[8];
    u8 f94[0x24];
    s16 count;
    u8 padBA[6];
    s16 fC0;
    u8 padC2[0x16];
    u8 table[1];
} Obj_b111_01E00D70;

typedef struct Xyz_b111_01E00D70 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
    u64 reg;
} Xyz_b111_01E00D70;

typedef struct Uv_b111_01E00D70 {
    f32 u, v;
} Uv_b111_01E00D70;

typedef struct Pk_b111_01E00D70 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    Uv_b111_01E00D70 uv;
    u64 pad18;
    Xyz_b111_01E00D70 v[4];
    u64 pad60[6];
} Pk_b111_01E00D70;

typedef struct Buf_b111_01E00D70 {
    u64 tag;
    Pk_b111_01E00D70 pk;
} Buf_b111_01E00D70;

static void func_01E00D80_b547(Obj_b111_01E00D70 *obj, Data_b111_01E00D70 *data, s32 flags, s8 *tab) {
    dotr_orbit_cloud_t d={
        .style=dotr_orbit_style(flags,obj->f88,obj->f94,obj->fC0,&data->f60,NULL),
        .origin=&obj->pos, .sine=obj->table, .samples=tab,
        .half=data->f48, .count=obj->count, .base=data->f8, .spread=data->f50,
        .spin=data->step, .rotate_before_z=1,
    };
    dotr_battle_orbit_cloud(&d);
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

static void func_01E012D0_b547(Obj_b016_01E00920 *obj, Cam_b016_01E00920 *cam, s32 flags, s8 *table) {
    dotr_orbit_cloud_t d={
        .style=dotr_orbit_style(flags,obj->f88,&obj->rect,0,&cam->at,NULL),
        .origin=&cam->f10, .scale=&obj->f10, .rotation=&cam->pos,
        .samples=table, .half=cam->f48, .count=obj->fB8,
        .base=cam->h8, .spread=cam->f50,
    };
    dotr_battle_orbit_cloud(obj->fB0==1 ? &d : NULL);
}

/* shape b547:01E01880, 87 insns: count 0x44F2 up; between 1 and 0x9B, every third tick, twice: place the scene at
   model point 0x44BC (z +/- 8 by the side flag 0x44EE), 0x44EA = 0x44EC, run b547:01E019E0 through b547:01E02B00 and
   cycle 0x44EC through 0..0x77 */

typedef struct {
    u8 pad0[0x250];
    f32 pos[3];
    u8 pad25C[0x44BC - 0x25C];
    s16 point;
    u8 pad44BE[0x2C];
    s16 f44EA;
    s16 f44EC;
    s16 side;
    u8 pad44F0[2];
    s16 count;
} Scene_b547_01E01880;

static void func_01E01880_b547(Scene_b547_01E01880 *g) {


    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    s16 n;
    s16 i;

    g->count++;
    if (g->count > 0 && g->count < 0x9C) {
        if (g->count % 3 == 1) {
            if (g->count < 100) {
                n = 2;
            } else {
                n = 2;
            }
            for (i = 0; i < n; i++) {
                func_001F5620(func_001F53A0(), g->point, g->pos);
                if (g->side != 0) {
                    g->pos[2] += 8.0f;
                } else {
                    g->pos[2] -= 8.0f;
                }
                g->f44EA = g->f44EC;
                b547_01E02B00(g, b547_01E019E0, 0);
                g->f44EC++;
                if (g->f44EC >= 0x78) {
                    g->f44EC = 0;
                }
            }
        }
    }
}

/* shape b547:01E019E0 (B547_OBJ_MOVE_2_), 419 insns, 1 copy: b384:01E01B60 form: random drift and split frames; at
   tick 215 two jittered b547:01E02070 sparks */

typedef struct {
    u8 pad0000[0x250];
    Vec4f pos;
    u8 pad260[0x44EE - 0x260];
    s16 side;
    u8 pad44F0[2];
    s16 count;
    u8 pad44F4[0x46F4 - 0x44F4];
    u8 table[1];
} Mgr_b547_01E019E0;

typedef struct {
    u8 pad00[6];
    s16 h6;
    s16 h8;
    s16 hA;
    s16 hC;
    s16 hE;
    Vec4f pos;
    u8 pad20[0x10];
    f32 f30;
    f32 f34;
    f32 f38;
    u8 pad3C[0xC];
    f32 f48;
    u8 pad4C[4];
    s16 h50;
    s16 h52;
    s16 h54;
    s16 h56;
    s16 h58;
    s16 h5A;
    s16 h5C;
    u8 pad5E[2];
    u8 c60[4];
} Obj_b547_01E019E0;

static s32 func_01E019E0_b547(void *scene, void *slot) {
    Mgr_b547_01E019E0 *m = scene;
    Obj_b547_01E019E0 *o = slot;


    extern s32 func_001F5380(void);
    extern s32 func_001F5F90(s32, void *);

    f32 v[4];

    if (o->h58 == 1) {
        o->f48 = 10.0f;
        o->h56 = func_0019A5C8() % 2;
        func_001076F0(o->c60, 0x80, 0x80, 0x80);
        o->h5A = func_0019A5C8() % 360;
        o->h5C = func_0019A5C8() % 360;
        if (func_0019A5C8() % 2) {
            o->hA = 2;
        } else {
            o->hA = 0;
        }
        o->hC = o->h50;
        o->h50 = 0;
        o->h52 = func_0019A5C8() % 350 + 100;
        o->hE = func_0019A5C8() % 20 + 10;
        o->h8 = func_0019A5C8() % 35;
        o->h6 = func_0019A5C8() % 5 + 3;
        o->f30 = func_0019A5C8() % 40 - 20;
        o->f34 = func_0019A5C8() % 40 - 20;
        o->f38 = func_0019A5C8() % 40 - 20;
        o->f30 /= 18.0f;
        o->f34 /= 18.0f;
        o->f38 /= 18.0f;
        o->h58 = 2;
    }
    if (m->count < 320) {
        if (o->c60[3] < 0x80) {
            o->c60[3] += 0x20;
        }
        if (o->h52 > o->h50) {
            o->h50 += 15;
        }
    } else if (o->c60[3] > 9) {
        o->c60[3] -= 8;
    } else {
        o->h58 = 0;
    }
    if (o->h54 > 20 && o->h54 < 30) {
        o->pos.x += o->f30;
        o->pos.z += o->f38;
        if (m->side != 0) {
            o->pos.z -= 1.0f;
        } else {
            o->pos.z += 1.3f;
        }
    }
    if (o->h54 == 215) {
        m->pos = o->pos;
        m->pos.x += func_0019A5C8() % 30 - 15;
        m->pos.y += func_0019A5C8() % 30 - 15;
        m->pos.z += func_0019A5C8() % 30 - 15;
        b547_01E02B00(m, b547_01E02070, 0);
        m->pos.x += func_0019A5C8() % 30 - 15;
        m->pos.y += func_0019A5C8() % 30 - 15;
        m->pos.z += func_0019A5C8() % 30 - 15;
        b547_01E02B00(m, b547_01E02070, 0);
    }
    if (m->count < 151) {
        if (o->h56 != 0) {
            o->h56 = 0;
        } else {
            o->h56 = 1;
        }
    } else if (o->h54 > 145 && o->h54 < 157) {
        if (o->h56 == 4) {
            o->h56 = 5;
        } else {
            o->h56 = 4;
        }
    } else if (o->h54 > 145 && o->h54 < 181) {
        if (o->h56 == 2) {
            o->h56 = 3;
        } else {
            o->h56 = 2;
        }
    } else if (o->h54 > 182) {
        if (o->h56 != 0) {
            o->h56 = 0;
        } else {
            o->h56 = 1;
        }
    } else {
        if (o->h56 != 0) {
            o->h56 = 0;
        } else {
            o->h56 = 1;
        }
    }
    func_001F5F90(func_001F5380(), v);
    o->f34 = 3.0f * dotr_table_angle32(m->table, o->h5C, 1);
    if (o->h54 > 145 && o->h54 < 181) {
        if (m->side != 0) {
            o->pos.z -= 5.0f;
        } else {
            o->pos.z += 5.0f;
        }
        if (v[1] - 10.0f < o->pos.y) {
            o->pos.y -= 1.0f;
        }
    }
    if (o->h54 > 182) {
        o->pos.y += 0.4f;
    }
    o->h5C += 6;
    o->h54++;
    return 0;
}

/* shape b082:01E01EC0, 100 insns, 2 copies: a grey spark: set up once (size 20, random frame, keeps its old angle, new angle
   10..59, speed 16..45, life 3..7); full for its life, then fades out; turns by its speed (b225:01E026A0 family, 0x58-state layout) */

typedef struct {
    u8 pad0[6];
    s16 life;
    s16 h8;
    s16 hA;
    s16 hC;
    s16 speed;
    u8 pad10[0x38];
    f32 size;
    u8 pad4C[4];
    s16 ang;
    u8 pad52[2];
    s16 t;
    s16 frame;
    s16 state;
    s16 h5A;
    u8 pad5C[4];
    u8 c0[4];
} Spark_b082_01E01EC0;

static s32 func_01E02070_b547(void *scene, void *slot) {
    void *arg0 = scene;
    Spark_b082_01E01EC0 *o = slot;


    if (o->state == 1) {
        o->size = 20.0f;
        o->frame = func_0019A5C8() % 7;
        func_001076F0(o->c0, 0x80, 0x80, 0x80);
        o->h5A = func_0019A5C8() % 360;
        o->hA = func_0019A5C8() % 8;
        o->hC = o->ang;
        o->ang = func_0019A5C8() % 50 + 10;
        o->speed = func_0019A5C8() % 30 + 16;
        o->h8 = func_0019A5C8() % 35;
        o->life = func_0019A5C8() % 5 + 3;
        o->state = 2;
    }
    if (o->t < o->life) {
        o->c0[3] = 0x80;
    } else if (o->c0[3] > 9) {
        o->c0[3] -= 8;
    } else {
        o->state = 0;
    }
    if (o->t != 0) {
        o->ang += o->speed;
    }
    o->t++;
    return 0;
}

/* shape b082:01E02050, 127 insns, 7 copies: spark update, a variant of b111:01E02160 / b018:01E02950 (random size,
   kind, yellow colour, three random seeds, height, angle, speed, spin and lifetime on spawn; fade out
   after the lifetime; a frame counter and the height move every update). */

typedef struct {
    u8 pad00[6];
    s16 limit;
    s16 f8;
    s16 fA;
    s16 fC;
    s16 speed;
    u8 pad10[0x10];
    s32 f20;
    s32 f24;
    s32 f28;
    u8 pad2C[0x1C];
    f32 f48;
    u8 pad4C[4];
    s16 pos;
    s16 f52;
    s16 age;
    s16 kind;
    s16 state;
    s16 angle;
    u8 pad5C[4];
    u8 col[3];
    u8 alpha;
} Spark_b082_01E02050;

static s32 func_01E02200_b547(void *scene, void *slot) {
    Spark_b082_01E02050 *o = slot;
    (void)scene;


    if (o->state == 1) {
        o->f48 = func_0019A5C8() % 10 + 10;
        o->kind = func_0019A5C8() % 4;
        func_001076F0(o->col, 0x80, 0x80, 0);
        o->f20 = func_0019A5C8() % 0xFFFF;
        o->f24 = func_0019A5C8() % 0xFFFF;
        o->f28 = func_0019A5C8() % 0xFFFF;
        o->f52 = 1;
        o->pos = func_0019A5C8() % 150 + 150;
        o->angle = func_0019A5C8() % 360;
        o->speed = func_0019A5C8() % 3 + 1;
        o->f8 = func_0019A5C8() % 8 + 1;
        o->limit = func_0019A5C8() % 3 + 2;
        o->state = 2;
    }
    if (o->age < o->limit) {
        o->alpha = 0x60;
    } else if (o->alpha > 12) {
        o->alpha -= 11;
    } else {
        o->state = 0;
    }
    o->f52++;
    o->pos += o->speed;
    o->age++;
    return 0;
}

/* shape b547:01E02400, 67 insns, 3 copies: step of a spinning flash: on state 1 sets its colours, size 150 and a random
   angle; fades in by 0x40 for 4 ticks, then out by 9 until it ends; grows by 1 and spins a quarter turn. */

typedef struct {
    u8 pad00[0x20];
    s32 rot[4];
    u8 pad30[0x18];
    f32 size;
    u8 pad4C[8];
    s16 t;
    u8 pad56[2];
    s16 state;
    s16 ang;
    u8 pad5C[4];
    u8 c0[4];
    u8 c1[4];
} Obj_b547_01E02400;

static s32 func_01E02400_b547(void *arg0, void *slot) {
    Obj_b547_01E02400 *o = slot;


    if (o->state == 1) {
        o->size = 150.0f;
        func_001076F0(o->c0, 0xCF, 0xCF, 0xCF);
        func_001076F0(o->c1, 8, 8, 0x80);
        o->ang = func_0019A5C8() % 360;
        o->state = 2;
        o->c1[3] = 0;
    }
    if (o->t < 4) {
        if (o->c0[3] < 0xC0) {
            o->c0[3] += 0x40;
        }
    } else if (o->c0[3] > 10) {
        o->c0[3] -= 9;
    } else {
        o->state = 0;
    }
    o->size += 1.0f;
    func_00205C40(DOTR_EFFECT_PTR(o->rot));
    o->rot[0] += 0x4000;
    o->t++;
    return 0;
}

/* shape b547:01E02510 (b547), 380 insns, 1 copy: the module scene manager (b276:01E01760 form): with a scene id it
   clears the scene, sets the 382-frame countdown, reads four model ids, textures 4:10..15, 4:0 and 5:0..1, the camera
   turn, scale 0.1 and the jitter tables; otherwise it runs the scene script b547:01E01880, every effect handler,
   draws the four effect kinds, counts down and returns the next step by frame (160, 320, 171..314) or 8 when the
   countdown runs out */

typedef struct {
    u8 pad0[0xA];
    s16 hA;
    u8 padC[4];
    Vec4f pos;
    u8 pad20[0x14];
    f32 f34;
    u8 pad38[0xC];
    s32 (*fn)(void *, void *);
    u8 pad48[0xE];
    s16 h56;
    s16 used;
    u8 pad5A[0x16];
} Fx_b547_01E02510;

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
    s32 rm[4];
    u8 padA4[0xC];
    s16 hB0;
    u8 padB2[6];
    s16 hB8;
    u8 padBA[4];
    s16 hBE;
    s16 hC0;
    u8 padC2[0x16];
    u8 crdD8[0x188];
    s32 tex[16];
    Fx_b547_01E02510 fx[150];
    u8 pad4440[0x30];
    s32 tex2[2];
    u8 pad4478[0x18];
    s32 count;
    u8 pad4494[8];
    s32 ot;
    u8 pad44A0[0x1C];
    s16 jA;
    s16 jB;
    s16 jC;
    u8 pad44C2[0xA];
    s16 cam;
    u8 pad44CE[0x20];
    s16 turn;
    s16 id;
    s16 frame;
    s8 jit[0x100];
    s8 jit2[0x100];
    u8 crd[0x16C];
} Scene_b547_01E02510;

static s32 func_01E02510_b547(s32 arg0, s32 id) {
    extern void func_00195108(void *, s32);
    extern void func_00107C10(f32 *table);
    extern u8 *func_00207500(void);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);

    extern s32 func_001F6160(s32 id, void *out);
    extern s32 func_00202BF0(s32, s32);

    extern void func_01E01880_b547();

    extern void func_01E012D0_b547();
    Scene_b547_01E02510 *g = (Scene_b547_01E02510 *)arg0;
    s32 k;
    s32 n;
    Vec4f v;
    s32 rm[4];
    s32 rm2[4];
    s32 rm3[4];
    s32 ang[4];
    s16 i;

    n = 0;
    if (id >= 0) {
        func_00195108(g, 0x4860);
        DOTR_FILL_SINE_ARRAY(g->crd);
        DOTR_FILL_SINE_ARRAY(g->crdD8);
        g->id = id;
        g->count = 382;
        g->jA = dotr_effect_ref16(func_001F53A0(), 0x13, 1);
        g->jB = dotr_effect_ref16(func_001F53A0(), 0x1C, 0);
        g->jC = dotr_effect_ref16(func_001F53A0(), 0xD, 0);
        g->cam = dotr_effect_ref16(func_001F5380(), 1, 1);
        g->tex[15]=2;
        g->tex2[0]=0;
        g->tex2[1]=1;
        func_001F6160(func_001F53A0(), ang);
        g->turn = ang[1] / 180.0f;
        g->sx = 0.1f;
        g->sy = 0.1f;
        g->sz = 0.1f;
        for (i = 0; i < 0x100; i++) {
            g->jit[i] = func_0019A5C8() % 30 - 15;
        }
        for (i = 100; i < 180; i++) {
            g->jit[i] = func_0019A5C8() % 4;
        }
        for (i = 180; i < 0x100; i++) {
            g->jit[i] = func_0019A5C8() % 16 - 8;
        }
        for (i = 0; i < 0x100; i++) {
            g->jit2[i] = func_0019A5C8() % 40 - 20;
        }
        return 0;
    }
    DOTR_SCENE_STEP(func_01E01880_b547, g);
    for (i = 0; i < 150; i++) {
        if (g->fx[i].used != 0) {
            if (g->fx[i].fn != NULL) {
                g->fx[i].fn(g, &g->fx[i]);
            }
        }
    }
    for (i = 0; i < 150; i++) {
        if (g->fx[i].used != 0) {
            n = (s16)(n + 1);
            if (g->fx[i].fn == b547_01E019E0) {
                dotr_orbit_cell(g->rm, g->fx[i].h56);
                g->tex88 = g->tex2[0];
                g->hB8 = 3;
                g->hC0 = g->fx[i].hA;
                g->px = g->fx[i].pos.x;
                g->py = g->fx[i].pos.y + g->fx[i].f34;
                g->pz = g->fx[i].pos.z;
                g->hBE = 0;
                func_01E00D80_b547((void *)g, (void *)&g->fx[i], 0x10, g->jit);
                g->hB8 = 0;
            }
            if (g->fx[i].fn == func_01E02070_b547) {
                dotr_orbit_cell(g->rm, g->fx[i].h56);
                g->tex88 = g->tex2[1];
                g->hB8 = 6;
                g->hC0 = 0;
                g->px = g->fx[i].pos.x;
                g->py = g->fx[i].pos.y;
                g->pz = g->fx[i].pos.z;
                func_01E00D80_b547((void *)g, (void *)&g->fx[i], 0x20, g->jit2);
                g->hB8 = 0;
            }
            if (g->fx[i].fn == func_01E02200_b547) {
                g->tex88 = g->tex[15];
                dotr_orbit_inset(g->rm, g->fx[i].h56);
                g->hB8 = 10;
                g->hB0 = 1;
                func_01E012D0_b547((Obj_b016_01E00920 *)g, (Cam_b016_01E00920 *)&g->fx[i], 0x20, g->jit2);
                g->hB8 = 0;
                g->hB0 = 0;
            }
            if (g->fx[i].fn == func_01E02400_b547) {
                v = g->fx[i].pos;
                func_01E00920_b547((void *)g, (void *)&g->fx[i], 0x21, v);
            }
        }
    }
    if (g->count != 0) {
        g->count--;
    }
    if (g->frame == 160) {
        return 1;
    }
    if (g->frame == 320) {
        return 3;
    }
    if (g->frame > 170 && g->frame < 315) {
        return 6;
    }
    if (g->count <= 0) {
        return 8;
    }
    return 0;
}

/* shape b547:01E02B00, 80 insns: twin of b034:01E05330: take a free effect slot (0x96 of 0x70 bytes), clear
   it, colour it from the scene colour, copy the scene position and value, store the two arguments; returns 1 if a
   slot was found */

typedef struct Slot_b547_01E02B00 {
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
} Slot_b547_01E02B00;

typedef struct Obj_b547_01E02B00 {
    u8 pad0[0x250];
    f32 pos[3];
    u8 padA[0x44];
    Slot_b547_01E02B00 slots[0x96];
    u8 padB[0x54];
    u8 rgba[4];
    u8 padC[0x52];
    s16 fB2B0;
} Obj_b547_01E02B00;

static s32 func_01E02B00_b547(void *pool, s32 arg1, s32 arg2) {
    Obj_b547_01E02B00 *obj = pool;
    extern s32 func_001076F0(void *rgb, s8 r, s8 g, s8 b);

    extern void func_00195108(void *, s32);
    Slot_b547_01E02B00 *s = NULL;
    s16 i;

    for (i = 0; i < 0x96; i++) {
        if (obj->slots[i].used == 0) {
            func_00195108(&obj->slots[i], 0x70);
            obj->slots[i].used = 1;
            s = &obj->slots[i];
            i = 0x96;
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
