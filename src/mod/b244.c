#include "common.h"
#include "dreamcast/effect_billboard.h"
#include "dreamcast/effect_spot_projection.h"

/* Module-private calls and slot addresses target this overlay's own functions. */
extern s32 b244_01E003B0(s32, void *, void *) __asm__("_func_01E003B0_b244");
extern s32 b244_01E00910(s32, void *, void *, void *) __asm__("_func_01E00910_b244");
extern s32 b244_01E01360(s32, void *, void *) __asm__("_func_01E01360_b244");
extern s32 b244_01E021A0(s32, void *, void *, void *) __asm__("_func_01E021A0_b244");
extern void b244_01E030A0(void *, s32, s32) __asm__("_func_01E030A0_b244");
extern void b244_01E031E0(void *, s32, s32) __asm__("_func_01E031E0_b244");
extern void b244_01E03300(void *, s32, s32) __asm__("_func_01E03300_b244");
extern void b244_01E035B0(void *, s32, s32) __asm__("_func_01E035B0_b244");

#include "dreamcast/battle_fountain.h"

/* shape b015:01E01620, 110 insns, 54 copies: scatter the particles on a random ring (flag 0x1D) or at a spawn point */

typedef struct {
    f32 x, y, z;
    u8 c;
    u8 d;
    s16 t;
} Part_b015_01E01620;

typedef struct {
    u8 pad00[4];
    s32 flags;
    u8 pad08[3];
    u8 c;
    Part_b015_01E01620 *parts;
    u8 pad10[0x18];
    f32 radius;
    s16 count;
} Obj_b015_01E01620;

static s32 func_01E011A0_b244(Obj_b015_01E01620 *obj, s32 life, f32 y) {
    f32 v[4];
    s32 a;
    s32 n;
    s32 i;
    f32 r;

    n = (s32)(10.0f * obj->radius);
    for (i = 0; i < obj->count; i++) {
        if (func_00104520(obj->flags, 0x1D) != 0) {
            a = func_0019A5C8() % 0x10000;
            r = 0.1f * (f32)(func_0019A5C8() % n);
            obj->parts[i].y = y;
            obj->parts[i].z = r * func_0020B480(a);
            obj->parts[i].x = r * func_0020B550(a);
        } else {
            func_001043F0(v, y);
            obj->parts[i].x = v[0];
            obj->parts[i].y = v[1];
            obj->parts[i].z = v[2];
        }
        obj->parts[i].t = -(func_0019A5C8() % life);
        obj->parts[i].c = obj->c;
        obj->parts[i].d = 0;
    }
    return 0;
}


typedef struct {
    f32 x, y, z;
    u8 c;
    u8 d;
    s16 e;
} Pt_b025_01E01EF0;

typedef struct {
    f32 x, y, z, w;
} Vec_b025_01E01EF0;

typedef struct {
    u8 pad00[7];
    u8 col;
    u8 pad08[0x2E];
    s16 life;
    s16 max;
    s16 used;
} Trail_b025_01E01EF0;

static s32 func_01E020C0_b244(Trail_b025_01E01EF0 *o, Pt_b025_01E01EF0 *pts, Vec_b025_01E01EF0 *pos) {
    s32 k;

    if (o->used <= o->max - 1) {
        o->used++;
    }
    for (k = o->used; k > -1; k--) {
        if (pts[k].e > o->life) {
            o->used = k;
        }
    }
    for (k = o->used; k > 0; k--) {
        pts[k].x = pts[k - 1].x;
        pts[k].y = pts[k - 1].y;
        pts[k].z = pts[k - 1].z;
        pts[k].d = pts[k - 1].d;
        pts[k].e = pts[k - 1].e;
        pts[k].c = pts[k - 1].c;
    }
    pts[0].x = pos->x;
    pts[0].y = pos->y;
    pts[0].z = pos->z;
    pts[0].d = 0;
    pts[0].e = 0;
    pts[0].c = o->col;
    return 0;
}


/* shape b244:01E02B40 (b244), 344 insns, 1 copy: b244 scene manager: with a code it clears the scene (0x47D0), resets
   its 19 matrices, keeps joint 0x2F, a 202-tick timer, the code, colour (0x70,0xB0,0xE0,0xFF), six groups starting
   30+25i and fading 60+25i, their points, bands, spots and line particles (LkPrim_SetLineParticle, 12, 4.0);
   otherwise it moves the six actors, runs the auto-blur from tick 30 to 184 and the flash after, steps every group,
   and returns 2 / 1 at ticks 185 / 50, 6 from 60 to 184, 8 when the timer ends */

typedef struct {
    s32 tex;
    u8 c[4];
    s32 flags;
    f32 size;
    s16 uv[8];
    u8 pad20[0x10];
    f32 rate;
    s16 a;
    s16 b;
    s16 c34;
    s16 d;
    s16 e;
    u8 pad3E[2];
} Spot_b244_01E02B40;

typedef struct {
    s32 zero;
    u8 c[4];
    f32 scale;
    s16 n;
    s16 k;
} Pt_b244_01E02B40;

typedef struct {
    s16 uv[8];
    u8 pad10[0x20];
    f32 scale;
    u8 c[4];
    s32 mode;
    u8 pad3C[0xC];
    s16 s[6];
    u8 pad54[0xC];
} Band_b244_01E02B40;

typedef struct {
    s32 tex;
    u8 pad4[4];
    f32 scale;
    u8 c[4];
    f32 x, y, z;
    u8 pad1C[4];
} Aux_b244_01E02B40;

typedef struct {
    u8 pad0[0x20];
    u8 m[0x50];
} Mat_b244_01E02B40;

typedef struct {
    s32 tex;
    s32 flags;
    u8 c[4];
    u8 *parts;
    s16 uv[8];
    f32 f20;
    f32 f24;
    f32 radius;
    s16 count;
    u8 life;
    u8 f2F;
} Grp_b244_01E02B40;

typedef struct {
    u8 m0[0x70];
    Spot_b244_01E02B40 spot[6];
    u8 *list[6];
    u8 pad208[8];
    u8 buf[6][0x180];
    Mat_b244_01E02B40 ma[6];
    Pt_b244_01E02B40 pt[6];
    Band_b244_01E02B40 band[6];
    Aux_b244_01E02B40 aux[6];
    Mat_b244_01E02B40 mb[6];
    Mat_b244_01E02B40 mc[6];
    Grp_b244_01E02B40 grp[6];
    u8 parts[6][0x800];
    s32 flag[6];
    s32 start[6];
    s32 fade[6];
    s32 timer;
    s32 t;
    s32 code;
    s32 joint;
    u8 c[4];
} Scene_b244_01E02B40;

/* scatters one group's line particles (inline: written as a direct call the group address loads before 4.0f) */
static inline void Set_b244_01E02B40(void *p) {
    func_01E011A0_b244((Obj_b015_01E01620 *)p, 12, 4.0f);
}

static s32 func_01E02B40_b244(s32 arg0, s32 code) {
    Scene_b244_01E02B40 *g = (Scene_b244_01E02B40 *)arg0;


    extern u8 *func_00207500(void);
    extern void func_00195108(void *, s32);
    extern void func_00103890(void *);
    extern void func_001038D0(void *);
    extern s32 func_001039A0(void *obj);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F5560(s32, s32, s32);
    extern s32 func_001F5F90(s32, void *);
    extern s32 func_00103290(s32 *out, s32 id);
    s32 tx[4] = {0}; /* Material identity belongs to the resident. */
    s32 t;
    s32 ot;
    s32 i;

    ot = 0;
    if (code >= 0) {
        func_00195108(g, 0x47D0);
        func_00103890(g);
        for (i = 0; i < 6; i++) {
            func_00103890(&g->ma[i]);
            func_00103890(&g->mb[i]);
            func_00103890(&g->mc[i]);
        }
        g->joint = func_001F5560(func_001F53A0(), 0x2F, 1);
        g->timer = 202;
        g->t = 1;
        g->code = code;
        g->c[2] = 0xE0;
        g->c[1] = 0xB0;
        g->c[0] = 0x70;
        g->c[3] = 0xFF;
        for (i = 0; i < 6; i++) {
            g->flag[i] = 30;
            g->start[i] = i * 25 + 30;
            g->fade[i] = i * 25 + 60;
        }
        for (i = 0; i < 6; i++) {
            g->pt[i].zero = 0;
            g->pt[i].c[2] = 0xE0;
            g->pt[i].c[1] = 0xB0;
            g->pt[i].c[0] = 0x70;
            g->pt[i].c[3] = 0xFF;
            g->pt[i].scale = 4.0f;
            g->pt[i].n = 0x24;
            g->pt[i].k = 0;
        }
        for (i = 0; i < 6; i++) {
            g->band[i].mode = 3;
            g->band[i].uv[0] = 0;
            g->band[i].uv[1] = 0;
            g->band[i].uv[2] = 0x40;
            g->band[i].uv[3] = 0x40;
            g->band[i].uv[4] = 0;
            g->band[i].uv[5] = 0;
            g->band[i].uv[6] = 0x80;
            g->band[i].uv[7] = 0x80;
            g->band[i].scale = 1.0f;
            g->band[i].c[2] = 0x80;
            g->band[i].c[1] = 0x80;
            g->band[i].c[0] = 0x80;
            g->band[i].c[3] = 0x80;
            g->band[i].s[0] = 0;
            g->band[i].s[1] = 2;
            g->band[i].s[2] = 3;
            g->band[i].s[3] = 4;
            g->band[i].s[4] = 0;
            g->band[i].s[5] = 999;
            t = tx[0];
            g->aux[i].z = 0.0f;
            g->aux[i].y = 0.0f;
            g->aux[i].x = 0.0f;
            g->aux[i].scale = 3.0f;
            g->aux[i].tex = t;
            g->aux[i].c[2] = 0x80;
            g->aux[i].c[1] = 0x80;
            g->aux[i].c[0] = 0x80;
            g->aux[i].c[3] = 0x80;
        }
        g->list[0] = g->buf[0];
        g->list[1] = g->buf[1];
        g->list[2] = g->buf[2];
        g->list[3] = g->buf[3];
        g->list[4] = g->buf[4];
        g->list[5] = g->buf[5];
        for (i = 0; i < 6; i++) {
            g->spot[i].tex = tx[0];
            g->spot[i].c[2] = 0x80;
            g->spot[i].c[1] = 0x80;
            g->spot[i].c[0] = 0x80;
            g->spot[i].c[3] = 0x80;
            g->spot[i].flags = 0x8003;
            g->spot[i].size = 20.0f;
            g->spot[i].uv[0] = 0x60;
            g->spot[i].uv[1] = 0;
            g->spot[i].uv[2] = 0x20;
            g->spot[i].uv[3] = 0x20;
            g->spot[i].uv[4] = 0x60;
            g->spot[i].uv[5] = 0;
            g->spot[i].uv[6] = 0x80;
            g->spot[i].uv[7] = 0x40;
            g->spot[i].rate = 0.05f;
            g->spot[i].a = 0;
            g->spot[i].b = 0x10;
            g->spot[i].c34 = 0x18;
            g->spot[i].d = 0;
            g->spot[i].e = 1;
        }
        g->grp[0].parts = g->parts[0];
        g->grp[1].parts = g->parts[1];
        g->grp[2].parts = g->parts[2];
        g->grp[3].parts = g->parts[3];
        g->grp[4].parts = g->parts[4];
        g->grp[5].parts = g->parts[5];
        for (i = 0; i < 6; i++) {
            g->grp[i].tex = tx[0];
            g->grp[i].flags = 0x20000003;
            g->grp[i].c[2] = 0x80;
            g->grp[i].c[1] = 0x80;
            g->grp[i].c[0] = 0x80;
            g->grp[i].c[3] = 0x80;
            g->grp[i].f20 = 0.3f;
            g->grp[i].f24 = 10.0f;
            g->grp[i].uv[0] = 0;
            g->grp[i].uv[1] = 0;
            g->grp[i].uv[2] = 0x20;
            g->grp[i].uv[3] = 0x20;
            g->grp[i].uv[4] = 0;
            g->grp[i].uv[5] = 0;
            g->grp[i].uv[6] = 0x80;
            g->grp[i].uv[7] = 0x40;
            g->grp[i].radius = 5.0f;
            g->grp[i].count = 0x80;
            g->grp[i].life = 8;
            g->grp[i].f2F = 0;
            Set_b244_01E02B40(&g->grp[i]);
        }
        return 0;
    }
    for (i = 0; i < 6; i++) {
        func_001F5F90(func_001F5380(), g->mb[i].m);
        b244_01E030A0(g, ot, i);
    }
    func_001038D0(g);
    for (i = 0; i < 6; i++) {
        func_001039A0(&g->ma[i]);
        func_001039A0(&g->mb[i]);
        func_001038D0(&g->mc[i]);
    }
    if (g->t >= 30 && g->t < 185) {
        dotr_fountain_history();
    }
    if (g->t >= 185) {
        dotr_fountain_flash(g->c);
        func_00103470(&g->c[3], 0, 0x10);
    }
    for (i = 0; i < 6; i++) {
        b244_01E031E0(g, ot, i);
        b244_01E03300(g, ot, i);
        b244_01E035B0(g, ot, i);
    }
    g->t++;
    g->timer--;
    if (g->t == 185) {
        return 2;
    }
    if (g->t == 50) {
        return 1;
    }
    if (g->t >= 60 && g->t < 185) {
        return 6;
    }
    if (g->timer <= 0) {
        return 8;
    }
    return 0;
}


/* shape b244:01E030A0, 78 insns: move one of the scene's actors: before its start time it sits on the scene joint, after it it steps along its path (func_00104490 with a countdown) and runs shape b244:01E020C0; then copies its position and applies the camera (func_00103DB0) */

typedef struct {
    f32 x, y, z, w;
} V4_b244_01E030A0;

typedef struct {
    V4_b244_01E030A0 p;
    u8 pad10[0x60];
} Ent_b244_01E030A0;

typedef struct {
    u8 pad0[0x10];
    V4_b244_01E030A0 p;
    u8 pad20[0x50];
} Cam_b244_01E030A0;

typedef struct {
    u8 pad0[0x40];
} Path_b244_01E030A0;

typedef union {
    struct {
        u8 pad[0x70];
        Path_b244_01E030A0 path[6];
        Pt_b025_01E01EF0 *points[6];
    } d;
    struct {
        u8 pad[0xB30];
        Ent_b244_01E030A0 a[6];
    } a;
    struct {
        u8 pad[0x1130];
        Ent_b244_01E030A0 b[5];
    } b;
    struct {
        u8 pad[0x13C0];
        Cam_b244_01E030A0 c[6];
    } c;
    struct {
        u8 pad[0x4770];
        s32 t[6];
        s32 start[6];
        u8 pad47A0[0x1C];
        s32 now;
        u8 pad47C0[4];
        s32 joint;
    } s;
} Scene_b244_01E030A0;

static void func_01E030A0_b244(Scene_b244_01E030A0 *g, s32 arg1, s32 i) {

    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_001F5F90(s32, void *);

    extern s32 func_00103DB0(void *, void *, void *);
    V4_b244_01E030A0 m;

    if (g->s.now < g->s.start[i]) {
        func_001F5620(func_001F53A0(), g->s.joint, &g->a.a[i]);
    } else {
        func_00104490(&g->a.a[i], &g->b.b[i], g->s.t[i]);
        if (g->s.t[i] != 0) {
            g->s.t[i]--;
        }
        /* Init fills these six addresses with its six 0x180-byte point buffers. */
        _Static_assert(__builtin_offsetof(Scene_b244_01E030A0, d.points) == 0x1f0 &&
                       __builtin_offsetof(Scene_b244_01E02B40, list) == 0x1f0, "trail point table");
        func_01E020C0_b244((void *)&g->d.path[i], g->d.points[i], (void *)&g->a.a[i]);
    }
    func_001F5F90(func_001F53A0(), &m);
    g->c.c[i].p = g->a.a[i].p;
    func_00103DB0(&m, &g->b.b[i], &g->c.c[i]);
}

/* shape b244:01E031E0, 70 insns: updates effect group i once the scene timer reaches its start - 1: builds its matrix
   from its point (b244:01E003B0) and its band (b244:01E00910); past its fade time shrinks the matrix and fades both
   alphas (16 and 8 a frame) */

typedef struct {
    u8 pad0[7];
    u8 a;
    u8 pad8[8];
} Pt_b244_01E031E0;

typedef struct {
    u8 pad0[0x37];
    u8 a;
    u8 pad38[0x28];
} Band_b244_01E031E0;

typedef struct {
    u8 pad0[0xB10];
    f32 m[6][0x1C];
    Pt_b244_01E031E0 pt[6];
    Band_b244_01E031E0 band[6];
    u8 aux[6][0x20];
    u8 pad1110[0x4788 - 0x1110];
    s32 start[6];
    s32 fade[6];
    u8 pad47B8[4];
    s32 t;
} Scene_b244_01E031E0;

static void func_01E031E0_b244(Scene_b244_01E031E0 *s, s32 arg1, s32 i) {


    extern s32 func_00103470(u8 *p, u8 target, s32 step);

    if (s->t >= s->start[i] - 1) {
        dotr_fountain_spot(&s->pt[i], (const u8 *)s->m[i] + 0x30);
        dotr_fountain_band(&s->band[i], s->aux[i], (const u8 *)s->m[i] + 0x30);
        if (s->t >= s->fade[i]) {
            f32 r = 5.0f;

            func_001033D0(s->m[i], r, 0.2f);
            func_00103470(&s->pt[i].a, 0, 0x10);
            func_00103470(&s->band[i].a, 0, 8);
        }
    }
}

/* shape b244:01E03300, 171 insns: one burst group's step: from its start time (ctx+0x4788 per group) to scene time 184 updates the group (b244:01E01360), clears its flags after ctx+0x47A0, scales every live point by 1.2 and re-throws those above 30 (height 4, a random 0..10*f28 tenths along a random angle, delay 0..11); then updates the second list (b244:01E021A0) and clears each of its entries' flags */

typedef struct {
    f32 x, y, z;
    s16 pad;
    s16 e;
} Pt_b244_01E03300;

typedef struct {
    u8 pad0[0xB];
    u8 c;
    Pt_b244_01E03300 *pts;
    u8 pad10[0x18];
    f32 f28;
    s16 n;
    u8 pad2E[2];
} Grp_b244_01E03300;

typedef struct {
    u8 pad0[0x3A];
    s16 n;
    u8 pad3C[4];
} Grp2_b244_01E03300;

typedef struct {
    u8 pad0[0xC];
    u8 c[4];
} Ent_b244_01E03300;

typedef struct {
    u8 pad0[0x70];
    Grp2_b244_01E03300 g2[6];
    Ent_b244_01E03300 *ents[6];
    u8 pad208[0x13B0 - 0x208];
    u8 x[6][0x70];
    Grp_b244_01E03300 grp[6];
    u8 pad1770[0x4788 - 0x1770];
    s32 start[6];
    s32 t2[6];
    u8 pad47B8[4];
    s32 time;
} Ctx_b244_01E03300;

static void func_01E03300_b244(Ctx_b244_01E03300 *g, s32 arg1, s32 k) {


    extern f32 func_0020B480(s32);
    extern f32 func_0020B550(s32);
    s32 i;
    s32 r;
    s32 h;
    s32 a;
    f32 f;

    if (g->time >= g->start[k] && g->time < 185) {
        dotr_fountain_lines(&g->grp[k], (const u8 *)g->x[k] + 0x30);
        i = 0;
        if (g->time > g->t2[k]) {
            func_00103470(&g->grp[k].c, 0, 8);
        }
        for (i = 0; i < g->grp[k].n; i++) {
            if (g->grp[k].pts[i].e >= 0) {
                g->grp[k].pts[i].x *= 1.2f;
                g->grp[k].pts[i].y *= 1.2f;
                g->grp[k].pts[i].z *= 1.2f;
                if (g->grp[k].pts[i].y > 30.0f) {
                    r = 10.0f * g->grp[k].f28;
                    a = func_0019A5C8() % 0x10000;
                    f = 0.1f * (func_0019A5C8() % r);
                    g->grp[k].pts[i].y = 4.0f;
                    g->grp[k].pts[i].z = f * func_0020B480(a);
                    g->grp[k].pts[i].x = f * func_0020B550(a);
                    g->grp[k].pts[i].e = -(func_0019A5C8() % 12);
                }
            }
        }
        dotr_fountain_trail(&g->g2[k], g->ents[k], (const u8 *)g + 0x30);
        for (i = 0; i < g->g2[k].n; i++) {
            func_00103470(g->ents[k][i].c, 0, 8);
        }
    }
}

/* shape b244:01E035B0, 45 insns: if slot idx's flag (s32 at 0x4770) is clear, reset its animation (0x70-byte rows at
   0xB10, 10.0 / 1.0) and clear its three byte tables (0x10 rows at 0xDB7, 0x60 rows at 0xE47, 0x40 rows at 0x77) */

typedef struct {
    u8 pad0[0x4770];
    s32 flag[1];
} Game_b244_01E035B0;

static void func_01E035B0_b244(Game_b244_01E035B0 *g, s32 arg1, s32 idx) {

    f32 s;

    if (g->flag[idx] == 0) {
        LkIncrVec((u8 *)g + idx * 0x70 + 0xB10, 10.0f, 1.0f);
        func_00103470((u8 *)g + idx * 0x10 + 0xDB7, 0, 0x10);
        func_00103470((u8 *)g + idx * 0x60 + 0xE47, 0, 8);
        func_00103470((u8 *)g + idx * 0x40 + 0x77, 0, 5);
    }
}
