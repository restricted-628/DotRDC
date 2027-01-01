#include "common.h"

#include "dreamcast/battle_jitter.h"

/* shape b515:01E00E90, 165 insns: the module's spawn step: ticks the timer (0xDE1E); from frame 120 to 380 it spawns
   0x1E01130 at three (odd frames) or four joints, the first list on odd frames and the second on even ones; from
   frame 28 to 340 the same with 0x1E013C0 */

typedef struct {
    u8 pad0[0x250];
    Vec4f pos;
    u8 pad260[0xDDE8 - 0x260];
    s16 ja[3];
    s16 jb[4];
    u8 padDDF6[0x28];
    s16 t;
} Scene_b515_01E00E90;

/* The allocator stores the callback at +0x44. Register and compare the
 * same typed adapter; the update loop passes the scene and the node. */
typedef s32 (*dotr_node_fn)(void *, void *);
static s32 b515_01E01130(void *,void *);
static s32 b515_01E013C0(void *,void *);
static s32 b515_01E01BD0(void *,dotr_node_fn,s32);
static void func_01E00E90_b515(Scene_b515_01E00E90 *s) {
    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    s16 i;
    s16 n;

    s->t++;
    if (s->t >= 120 && s->t < 381) {
        if (s->t % 2 == 1) {
            n = 3;
        } else {
            n = 4;
        }
        for (i = 0; i < n; i++) {
            if (s->t % 2 == 1) {
                func_001F5620(func_001F53A0(), s->ja[i], &s->pos);
            } else {
                func_001F5620(func_001F53A0(), s->jb[i], &s->pos);
            }
            b515_01E01BD0(s, b515_01E01130, 0);
        }
    }
    if (s->t >= 28 && s->t < 341) {
        if (s->t % 2 == 1) {
            n = 3;
        } else {
            n = 4;
        }
        for (i = 0; i < n; i++) {
            if (s->t % 2 == 1) {
                func_001F5620(func_001F53A0(), s->ja[i], &s->pos);
            } else {
                func_001F5620(func_001F53A0(), s->jb[i], &s->pos);
            }
            b515_01E01BD0(s, b515_01E013C0, 0);
        }
    }
}

/* shape b515:01E01130, 164 insns: yellow (0xFF, 0xFF, 0x80) ember (size 35 growing 4.3, frame 0..7, angle 0..359) drifting (-20..19)/50 x and /60 y/z, sinking 0.2, and closing a fortieth of the camera-to-point z gap each tick; alpha up by 0xC0 for 47 ticks, then down by 14 */

typedef struct {
    u8 pad0[0xDDE8];
    s16 id;
} Ctx_b515_01E01130;

typedef struct {
    u8 pad0[0x10];
    f32 x, y, z;
    u8 pad1C[0x14];
    f32 vx, vy, vz;
    f32 dz;
    u8 pad40[8];
    f32 f48;
    u8 pad4C[4];
    s16 f50;
    s16 f52;
    s16 tick;
    s16 f56;
    s16 mode;
    s16 f5A;
    s16 f5C;
    u8 pad5E[2];
    u8 col[4];
} Fx_b515_01E01130;

static s32 func_01E01130_b515(Ctx_b515_01E01130 *g, Fx_b515_01E01130 *o) {

    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_001F5F90(s32, void *);
    f32 c[4];
    f32 t[4];

    if (o->mode == 1) {
        o->f48 = 35.0f;
        o->f56 = (func_0019A5C8() >> 4) % 8;
        func_001076F0(o->col, 0xFF, 0xFF, 0x80);
        o->f5A = 0;
        o->f5C = func_0019A5C8() % 360;
        o->f50 = 0;
        o->f52 = 0;
        o->vx = func_0019A5C8() % 40 - 20;
        o->vy = func_0019A5C8() % 40 - 20;
        o->vz = func_0019A5C8() % 40 - 20;
        o->vx /= 50.0f;
        o->vy /= 60.0f;
        o->vz /= 60.0f;
        func_001F5F90(func_001F5380(), c);
        func_001F5620(func_001F53A0(), g->id, t);
        o->dz = (c[2] - t[2]) / 40.0f;
        o->mode = 2;
    }
    if (o->tick < 47) {
        if (o->col[3] < 0xC0) {
            o->col[3] += 0xC0;
        }
    } else if (o->col[3] > 15) {
        o->col[3] -= 14;
    } else {
        o->mode = 0;
    }
    if (o->tick != 0) {
        o->x += o->vx;
        o->y += o->vy;
        o->y -= 0.2f;
        o->z += o->vz;
    }
    if (o->tick != 0) {
        o->z += o->dz;
        o->f48 += 4.3f;
    }
    o->tick++;
    return 0;
}

/* shape b515:01E013C0, 107 insns: b593:01E020C0 family: a yellow spark (size 40 growing 3, random frame 0..7) spinning a random 2..9 a tick from 10..59 (old angle moved to +0xC), random 0..7 at +0xA, size 0..34, held 2..5 ticks at 0x80, then out by 8 and ends */

typedef struct {
    s16 h0;
    s16 h2;
    s16 h4;
    s16 h6;
    s16 h8;
    s16 hA;
    s16 hC;
    s16 hE;
    f32 f10, f14, f18;
    u8 pad1C[4];
    s32 w20;
    u8 pad24[0xC];
    f32 f30;
    f32 f34;
    u8 pad38[0x10];
    f32 f48;
    u8 pad4C[4];
    s16 h50;
    s16 h52;
    s16 t;
    s16 kind;
    s16 mode;
    s16 h5A;
    u8 pad5C[4];
    u8 col[4];
    u8 col2[4];
} Obj_b515_01E013C0;

static s32 func_01E013C0_b515(s32 arg0, Obj_b515_01E013C0 *o) {


    if (o->mode == 1) {
        o->f48 = 40.0f;
        o->kind = func_0019A5C8() % 8;
        func_001076F0(o->col, 0xFF, 0xFF, 0x80);
        o->h5A = func_0019A5C8() % 360;
        o->hA = func_0019A5C8() % 8;
        o->hC = o->h50;
        o->h50 = func_0019A5C8() % 50 + 10;
        o->hE = func_0019A5C8() % 8 + 2;
        o->h8 = func_0019A5C8() % 35;
        o->h6 = func_0019A5C8() % 4 + 2;
        o->mode = 2;
    }
    if (o->t < o->h6) {
        o->col[3] = 0x80;
    } else if (o->col[3] > 9) {
        o->col[3] -= 8;
    } else {
        o->mode = 0;
    }
    if (o->t != 0) {
        o->h50 += o->hE;
    }
    o->f48 += 3.0f;
    o->t++;
    return 0;
}

/* shape b515:01E01570 (b515), 407 insns, 1 copy: b515 scene manager, the code of b595:01E017E0 (b069:01E01210 family)
   with seven page models, a 449-frame countdown, a zeroed 100..179 band in the second jitter table, the second sprite
   kind drawn in mode 6 with that table, and returns 1 / 4 / 3 / 6 at frames 190 / 445 / 440 / 201..429, 8 once the
   countdown runs out */

typedef struct {
    u8 pad0[0x10];
    f32 x, y, z;
    u8 pad1C[0x28];
    dotr_node_fn fn;
    u8 pad48[0xE];
    s16 h56;
    s16 used;
    u8 pad5A[0x16];
} Node_b515_01E01570;
_Static_assert(sizeof(Node_b515_01E01570)==0x70 &&
    __builtin_offsetof(Node_b515_01E01570,fn)==0x44,"update slot layout");
static s32 b515_01E01130(void *scene,void *slot) { return func_01E01130_b515(scene,slot); }
static s32 b515_01E013C0(void *scene,void *slot) { return func_01E013C0_b515((s32)scene,slot); }

typedef struct {
    u8 pad0[0x10];
    f32 sc[3];
    u8 pad1C[4];
    f32 px, py, pz;
    u8 pad2C[0x54];
    s32 ot2;
    u8 pad84[4];
    s32 tex88;
    u8 pad8C[8];
    Vec4f rect;
    u8 padA4[0x14];
    s16 hB8;
    u8 padBA[4];
    s16 hBE;
    s16 hC0;
    u8 padC2[0x16];
    u8 camD8[0x1C8];
    Node_b515_01E01570 node[500];
    u8 padDD60[0xDD90 - 0xDD60];
    s32 tex5[2];
    u8 padDD98[0x18];
    s32 count;
    u8 padDDB4[8];
    s32 ot;
    u8 padDDC0[0x28];
    s16 model[7];
    u8 padDDF6[2];
    s16 model2;
    u8 padDDFA[0x20];
    s16 ang;
    s16 id;
    s16 timer;
    s8 rnd[256];
    s8 rnd2[256];
} Scene_b515_01E01570;

static s32 func_01E01570_b515(s32 arg0, s32 id) {
    Scene_b515_01E01570 *g = (Scene_b515_01E01570 *)arg0;
    extern void func_00195108(void *, s32);
    extern void func_00107C10(f32 *table);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);

    extern s32 func_00202BF0(s32, s32);
    extern s32 func_001F6160(s32 id, void *out);

    extern void func_01E00920_b515();
    extern void func_01E00E90_b515();


    s16 n;
    Vec4f r1;
    Vec4f r2;
    s32 iv[4];
    s32 i;
    s16 k;

    n = 0;
    if (id >= 0) {
        enum { sine_workspace_size = 0xE190 };
        func_00195108(g, sine_workspace_size);
        DOTR_FILL_SINE_WORK_OFFSET(g, 0xE020, sine_workspace_size);
        DOTR_FILL_SINE_ARRAY(g->camD8);
        g->id = id;
        g->count = 449;
        g->model[0] = dotr_effect_ref16(func_001F53A0(), 0x32, 1);
        g->model[1] = dotr_effect_ref16(func_001F53A0(), 0x35, 0);
        g->model[2] = dotr_effect_ref16(func_001F53A0(), 0x38, 0);
        g->model[3] = dotr_effect_ref16(func_001F53A0(), 0x41, 0);
        g->model[4] = dotr_effect_ref16(func_001F53A0(), 0x4A, 0);
        g->model[5] = dotr_effect_ref16(func_001F53A0(), 0x50, 0);
        g->model[6] = dotr_effect_ref16(func_001F53A0(), 0x5C, 0);
        g->model2 = dotr_effect_ref16(func_001F5380(), 1, 1);
        func_001F6160(func_001F53A0(), iv);
        g->ang = iv[1] / 180.0f;
        g->sc[0] = 0.1f;
        g->sc[1] = 0.1f;
        g->sc[2] = 0.1f;
        for (k = 0; k < 256; k++) {
            g->rnd[k] = func_0019A5C8() % 30 - 15;
        }
        for (k = 100; k < 180; k++) {
            g->rnd[k] = func_0019A5C8() % 4;
        }
        for (k = 180; k < 256; k++) {
            g->rnd[k] = func_0019A5C8() % 16 - 8;
        }
        for (k = 0; k < 256; k++) {
            g->rnd2[k] = func_0019A5C8() % 40 - 20;
        }
        for (k = 100; k < 180; k++) {
            g->rnd2[k] = 0;
        }
        return 0;
    }
    DOTR_SCENE_STEP(func_01E00E90_b515, g);
    for (k = 0; k < 500; k++) {
        if (g->node[k].used != 0) {
            if (g->node[k].fn != 0) {
                g->node[k].fn(g, &g->node[k]);
            }
        }
    }
    for (k = 0; k < 500; k++) {
        if (g->node[k].used != 0) {
            n++;
            if (g->node[k].fn == b515_01E01130) {
                g->px = g->node[k].x;
                g->py = g->node[k].y;
                g->pz = g->node[k].z;
                g->hBE = 0;
                dotr_jitter_node(&g->node[k], (const void *)g->camD8, g->rnd,
                                 g->px, g->py, g->pz, g->node[k].h56, 1, 5, 0);
            }
            if (g->node[k].fn == b515_01E013C0) {
                g->px = g->node[k].x;
                g->py = g->node[k].y;
                g->pz = g->node[k].z;
                dotr_jitter_node(&g->node[k], (const void *)g->camD8, g->rnd2,
                                 g->px, g->py, g->pz, g->node[k].h56, 6, 0, 0);
            }
        }
    }
    if (g->count != 0) {
        g->count--;
    }
    if (g->timer == 190) {
        return 1;
    }
    if (g->timer == 445) {
        return 4;
    }
    if (g->timer == 440) {
        return 3;
    }
    if (g->timer > 200 && g->timer < 430) {
        return 6;
    }
    if (g->count <= 0) {
        return 8;
    }
    return 0;
}

/* shape b515:01E01BD0, 98 insns, 2 copies (b236:01E02330's code, generated by chatG/ovl/gen236.py): take a free effect slot (0x1f4 of 0x70 bytes), clear it, colour it from the
   owner's colour, place it at the owner's position; returns 1, or 0 if every slot is in use */

typedef struct Slot_b515_01E01BD0 {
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
} Slot_b515_01E01BD0;

typedef struct Obj_b515_01E01BD0 {
    u8 pad0[0x250];
    f32 pos[3];
    u8 padA[0x2a0 - 0x250 - 12];
    Slot_b515_01E01BD0 slots[0x1f4];
    u8 padB[0xddb4 - 0x2a0 - 0x1f4 * 0x70];
    u8 rgba[4];
    u8 padC[0xde16 - 0xddb4 - 4];
    s16 fB2B0;
} Obj_b515_01E01BD0;

static s32 func_01E01BD0_b515(Obj_b515_01E01BD0 *obj, s32 arg1, s32 arg2) {
    extern s32 func_001076F0(void *rgb, s8 r, s8 g, s8 b);

    extern void func_00195108(void *, s32);
    Slot_b515_01E01BD0 *s = NULL;
    s16 i;

    for (i = 0; i < 0x1f4; i++) {
        if (obj->slots[i].used == 0) {
            func_00195108(&obj->slots[i], 0x70);
            obj->slots[i].used = 1;
            s = &obj->slots[i];
            i = 0x1f4;
        }
    }
    if (s != NULL) {
        func_001076F0(s->c60, obj->rgba[0], obj->rgba[1], obj->rgba[2]);
        s->c60[3] = obj->rgba[3];
        func_001076F0(s->c64, obj->rgba[0], obj->rgba[1], obj->rgba[2]);
        s->c64[3] = obj->rgba[3];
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
static s32 b515_01E01BD0(void *scene,dotr_node_fn fn,s32 arg) {
    _Static_assert(sizeof(Slot_b515_01E01BD0)==0x70 &&
        __builtin_offsetof(Slot_b515_01E01BD0,f44)==0x44,"spawn slot layout");
    return func_01E01BD0_b515(scene,(s32)fn,arg);
}
