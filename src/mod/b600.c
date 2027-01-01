#include "common.h"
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

static s32 func_01E00250_b600(Obj_b015_01E01620 *obj, s32 life, f32 y) {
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

/* shape b047:01E01170, 61 insns, 6 copies: sets up a ring: n points (at most 0x24) on the unit circle, then gives
   every item the object's alpha. */

typedef struct {
    f32 x, y;
} Pt_b047_01E01170;

typedef struct {
    u8 pad0[0xC];
    u8 a;
    u8 padD[3];
} Item_b047_01E01170;

typedef struct {
    s32 owner;
    u8 pad4[3];
    u8 a;
    u8 pad8[0x18];
    Pt_b047_01E01170 pts[0x24];
    s16 n;
    u8 pad142[6];
    Item_b047_01E01170 *items;
    s16 count;
} Obj_b047_01E01170;

static s32 func_01E01170_b600(Obj_b047_01E01170 *o, s32 owner) {
    s32 i;
    s32 ang;
    s32 step;

    o->owner = owner;
    if (o->n > 0x24) {
        o->n = 0x24;
    }
    step = 0x10000 - 0x10000 / o->n;
    for (i = 0, ang = 0; i < o->n; i++) {
        o->pts[i].x = func_0020B480(ang);
        o->pts[i].y = func_0020B550(ang);
        ang += step;
    }
    for (i = 0; i < o->count; i++) {
        o->items[i].a = o->a;
    }
    return 0;
}

/* shape b600:01E01990 (b600), 343 insns, 1 copy: b600's scene manager: with a code it clears the scene and its two
   models, two joints, a 421-tick countdown, grey 0x80, a pink beam (texture from 0x103290, rect 0x80 x 0x80, 20
   segments) and a 256-point spark cloud (texture 15, rect 0x20 at (0xB0, 0x60)); otherwise it aims the second model
   between the camera and joint 1 until tick 390, fades the scene grey out until 400 then back, tints the screen until
   96, from 173 draws the flickering beam (fading after 400), from 197 lights the cloud, grows each live point by 1.3
   and re-rolls it past life 16; returns 2 at 400, 1 at 187, 6 from 197 to 399, 8 when the countdown runs out; the
   tint colours one u8 c[8] passed as c, &c[4], the screen handle fetched before them, tex aligned(8) */

typedef struct Pt_b600_01E01990 {
    f32 x, y, z;
    u8 a;
    u8 padD;
    s16 life;
} Pt_b600_01E01990;

typedef struct Game_b600_01E01990 {
    u8 m0[0x70];
    s32 tex;
    u8 b, g, r, a;
    s32 w78;
    f32 f7C;
    s16 rect[8];
    u8 pad90[0x120];
    s16 h1B0;
    s16 h1B2;
    f32 f1B4;
    void *p1B8;
    s16 h1BC;
    s16 seg;
    f32 f1C0;
    u8 pad1C4[0x40C];
    u8 m5D0[0x10];
    Vec4f v5E0;
    Vec4f v5F0;
    u8 pad600[0x40];
    u8 m640[0x20];
    u8 m660[0x50];
    s32 tex2;
    s32 w6B4;
    u8 b2, g2, r2, a2;
    void *p6BC;
    s16 rect2[8];
    f32 f6D0;
    f32 f6D4;
    f32 f6D8;
    s16 count2;
    u8 b6DE;
    u8 b6DF;
    Pt_b600_01E01990 pts[256];
    s32 count;
    s32 clock;
    s32 code;
    s32 j0;
    s32 j1;
    union { s32 word; u8 low; } grey;
} Game_b600_01E01990;
typedef union {
    Game_b600_01E01990 scene;
} DrawStorage_b600;
_Static_assert(__builtin_offsetof(Game_b600_01E01990, tex) == 0x70 &&
               __builtin_offsetof(Game_b600_01E01990, m5D0) == 0x5D0 &&
               __builtin_offsetof(Game_b600_01E01990, m640) == 0x640 &&
               __builtin_offsetof(Game_b600_01E01990, tex2) == 0x6B0 &&
               __builtin_offsetof(Game_b600_01E01990, grey) == 0x16F4,
               "beam, cloud and fade storage");

static s32 func_01E01990_b600(s32 arg0, s32 code) {
    DrawStorage_b600 *storage = (DrawStorage_b600 *)arg0;
    Game_b600_01E01990 *g = &storage->scene;
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_00103290(s32 *out, s32 id);
    extern s32 func_00103260(s32 *out, s32 id);
    extern s32 func_001F5F90(s32 id, void *destination);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_00103DB0(void *, void *, void *);
    extern s32 func_00103470(u8 *p, u8 target, s32 step);
    extern s32 func_001032C0(u8 *p, u8 target, u8 step);

    extern s32 func_001F71A0(s32 id, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5);
    extern s32 func_001043F0(void *out, f32 length);
    s32 tex __attribute__((aligned(8)));
    u8 c[8];
    f32 m[4];
    f32 b[4];
    Vec4f v;
    f32 *pb;
    s32 i;

    if (code >= 0) {
        func_00195108(g, 0x1700);
        func_00103890(g);
        func_00103890(g->m5D0);
        func_00103890(g->m640);
        g->j0 = func_001F5560(func_001F53A0(), 3, 1);
        g->j1 = func_001F5560(func_001F53A0(), 1, 0);
        g->count = 421;
        g->clock = 1;
        g->code = code;
        g->grey.word = 0x80;
        tex = 0;
        g->tex = tex;
        g->r = 0x80;
        g->g = 0x40;
        g->b = 0x60;
        g->a = 0x80;
        g->w78 = 0;
        g->f7C = 2.5f;
        g->h1B0 = 0x20;
        g->h1B2 = 0;
        g->f1B4 = 2.0f;
        g->rect[0] = 0;
        g->rect[1] = 0;
        g->rect[2] = 0x80;
        g->rect[3] = 0x80;
        g->rect[4] = 0;
        g->rect[5] = 0;
        g->rect[6] = 0x80;
        g->rect[7] = 0x80;
        g->p1B8 = g->pad1C4 + 0xC;
        g->h1BC = 20;
        g->seg = 0;
        g->f1C0 = 1.0f;
        func_01E01170_b600((void *)&g->tex, tex);
        g->tex2 = tex;
        g->w6B4 = 3;
        g->r2 = 0x80;
        g->g2 = 0x40;
        g->b2 = 0x60;
        g->a2 = 0;
        g->f6D0 = 0.3f;
        g->f6D4 = 11.0f;
        g->rect2[0] = 0xB0;
        g->rect2[1] = 0x60;
        g->rect2[2] = 0x20;
        g->rect2[3] = 0x20;
        g->rect2[4] = 0xB0;
        g->rect2[5] = 0x60;
        g->rect2[6] = 0x100;
        g->rect2[7] = 0x100;
        g->p6BC = g->pts;
        g->f6D8 = 10.0f;
        g->count2 = 0x100;
        g->b6DE = 1;
        g->b6DF = 0;
        func_01E00250_b600((void *)&g->tex2, 12, 3.0f);
        return 0;
    }
    if (g->clock < 390) {
        func_001F5F90(func_001F5380(), m);
        func_001F5620(func_001F53A0(), g->j1, pb = (f32 *)(u32)b);
        func_00103DB0(m, pb, &g->v5E0);
        func_001F5620(func_001F53A0(), g->j0, &g->v5F0);
    }
    func_001F5F90(func_001F5380(), g->m660);
    func_001038D0(g);
    func_001038D0(g->m5D0);
    func_001038D0(g->m640);
    if (g->clock < 400) {
        func_00103470(&g->grey.low, 0x20, 4);
    } else {
        func_001032C0(&g->grey.low, 0x80, 4);
    }
    func_001F6D00(g->grey.low);
    if (g->clock >= 173) {
        dotr_fountain_history();
    }
    if (g->clock < 96) {
        s32 e = func_001F53A0();
        c[4] = 0x80;
        c[5] = 0x80;
        c[6] = 0x80;
        c[3] = 0x80;
        c[0] = 0x80;
        c[1] = 0x80;
        c[2] = 0x80;
        c[7] = 0;
        dotr_motion_blur_colors(e, 3, 0, c, &c[4], 0);
    }
    if (g->clock >= 173) {
        g->b = func_0019A5C8() % 64 + 64;
        dotr_fountain_beam(&g->tex, g->pad600);
        if (g->clock > 400) {
            func_00103470(&g->a, 0, 0x10);
        }
        g->seg++;
    }
    if (g->clock == 197) {
        g->a2 = 0x80;
    }
    dotr_fountain_lines(&g->tex2, g->m660 + 0x10);
    if (g->clock > 392) {
        func_00103470(&g->a2, 0, 8);
    }
    for (i = 0; i < g->count2; i++) {
        if (g->pts[i].life < 0) {
            continue;
        }
        g->pts[i].x *= 1.3f;
        g->pts[i].y *= 1.3f;
        g->pts[i].z *= 1.3f;
        if (g->pts[i].life > 16) {
            func_001043F0(&v, 1.0f);
            g->pts[i].y = v.y;
            g->pts[i].z = v.z;
            g->pts[i].x = v.x;
            g->pts[i].life = -(func_0019A5C8() % 12);
            if (g->clock >= 197) {
                g->pts[i].a = 0x80;
            } else {
                g->pts[i].a = 0;
            }
        }
    }
    g->clock++;
    g->count--;
    if (g->clock == 400) {
        return 2;
    }
    if (g->clock == 187) {
        return 1;
    }
    if (g->clock >= 197 && g->clock < 400) {
        return 6;
    }
    if (g->count <= 0) {
        return 8;
    }
    return 0;
}
