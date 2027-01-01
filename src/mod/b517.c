#include "common.h"

/* Store and compare the same native callback that receives the shared scene/slot records. */
static s32 func_01E020A0_b517(void *, s32, s32);
static s32 func_01E015D0_b517(void *, void *);
static s32 func_01E01960_b517(void *, void *);
#define b517_01E020A0(scene, fn, arg) func_01E020A0_b517((scene), (s32)(fn), (arg))
#define b517_01E015D0 func_01E015D0_b517
#define b517_01E01960 func_01E01960_b517
#define b517_01E00920(scene, slot, mode, table) func_01E00920_b517((void *)(scene), (void *)(slot), (mode), (void *)(table))
#define b517_01E00E90(scene, slot, mode, table) func_01E00E90_b517((void *)(scene), (void *)(slot), (mode), (void *)(table))
#define b517_01E01440 func_01E01440_b517

#include "dreamcast/battle_jitter.h"

/* shape b517:01E01440, 98 insns: count 0xB25E up; from 0x3E to 0xCD, twice a tick, place the scene 0.5 below model
   point 0xB228 and run b517:01E015D0; at 0x3E run b517:01E01960 at points 0xB22A and 0xB22C; all through
   b517:01E020A0 */

typedef struct {
    u8 pad0[0x250];
    f32 pos[3];
    u8 pad25C[0xB228 - 0x25C];
    s16 point;
    s16 point2;
    s16 point3;
    u8 padB22E[0x30];
    s16 count;
} Scene_b517_01E01440;

static void func_01E01440_b517(Scene_b517_01E01440 *g) {


    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    s16 n;
    s16 i;

    g->count++;
    if (g->count >= 0x3E && g->count < 0xCE) {
        if (g->count < 100) {
            n = 2;
        } else {
            n = 2;
        }
        for (i = 0; i < n; i++) {
            func_001F5620(func_001F53A0(), g->point, g->pos);
            g->pos[1] -= 0.5f;
            b517_01E020A0(g, b517_01E015D0, 0);
        }
    }
    if (g->count == 0x3E) {
        func_001F5620(func_001F53A0(), g->point2, g->pos);
        b517_01E020A0(g, b517_01E01960, 0);
        func_001F5620(func_001F53A0(), g->point3, g->pos);
        b517_01E020A0(g, b517_01E01960, 0);
    }
}

/* shape b517:01E015D0, 227 insns: b098:01E014D0's smoke-puff source in blue (0x80, 0x80, 0xFF), size 35 growing
   2 a tick, drift (-20..19)/50 in x and /60 in y and z between ticks 11 and 69, a fall toward the joint at
   ctx+0xB228 spread over 55 ticks; while the scene counter at ctx+0xB25E is below 235 it fades in by 0xC0 for 70
   ticks, otherwise (and after) it fades out by 11 */

typedef struct {
    u8 pad0[0xB228];
    s16 v;
    u8 padB22A[0xB25E - 0xB22A];
    s16 count;
} Ctx_b517_01E015D0;

typedef struct {
    u8 pad00[6];
    s16 h6;
    s16 h8;
    s16 hA;
    s16 hC;
    s16 hE;
    f32 x, y, z;
    u8 pad1C[0x14];
    f32 f30;
    f32 f34;
    f32 f38;
    f32 f3C;
    u8 pad40[8];
    f32 f48;
    u8 pad4C[4];
    s16 h50;
    s16 h52;
    s16 t;
    s16 h56;
    s16 state;
    s16 h5A;
    s16 h5C;
    u8 pad5E[2];
    u8 col[4];
} Obj_b517_01E015D0;

static s32 func_01E015D0_b517(void *scene, void *slot) {
    Ctx_b517_01E015D0 *ctx = scene;
    Obj_b517_01E015D0 *o = slot;

    extern s32 func_001F5380(void);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5F90(s32, void *);
    extern s32 func_001F5620(s32, s32, void *);
    f32 a[4];
    f32 b[4];

    if (o->state == 1) {
        o->f48 = 35.0f;
        o->h56 = (func_0019A5C8() >> 4) % 8;
        func_001076F0(o->col, 0x80, 0x80, 0xFF);
        o->h5A = func_0019A5C8() % 360;
        o->h5C = func_0019A5C8() % 360;
        if (func_0019A5C8() % 2 != 0) {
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
        o->f30 /= 50.0f;
        o->f34 /= 60.0f;
        o->f38 /= 60.0f;
        func_001F5F90(func_001F5380(), a);
        func_001F5620(func_001F53A0(), ctx->v, b);
        o->f3C = (a[2] - b[2]) / 55.0f;
        o->state = 2;
    }
    if (ctx->count < 235) {
        if (o->t < 70) {
            if (o->col[3] < 0xC0) {
                o->col[3] += 0xC0;
            }
        } else if (o->col[3] > 12) {
            o->col[3] -= 11;
        } else {
            o->state = 0;
        }
    } else if (o->col[3] > 12) {
        o->col[3] -= 11;
    } else {
        o->state = 0;
    }
    if (o->t > 10 && o->t < 70) {
        o->x += o->f30;
        o->y += o->f34;
        o->z += o->f38;
    }
    if (o->t != 0) {
        o->z += o->f3C;
        o->f48 += 2.0f;
    }
    o->t++;
    return 0;
}

/* shape b402:01E01F20, 108 insns: a white spark: f48 100, f56 3, f50 10..24, random f5A, spin 10, f8 1..8, life
   30..44; alpha 0xC0 during the life, then fades by 11; f50 grows by the spin each tick after the first; with f52
   1 the colour flickers white/grey */

typedef struct {
    u8 pad0[6];
    s16 life;
    s16 f8;
    s16 fA;
    s16 fC;
    s16 spin;
    u8 pad10[0x38];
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
} Fx_b402_01E01F20;

static s32 func_01E01960_b517(void *scene, void *slot) {
    s32 arg0 = (s32)scene;
    Fx_b402_01E01F20 *o = slot;


    if (o->mode == 1) {
        o->f48 = 100.0f;
        o->f56 = 3;
        func_001076F0(o->col, 0xFF, 0xFF, 0xFF);
        o->f50 = func_0019A5C8() % 15 + 10;
        o->f5A = func_0019A5C8() % 360;
        o->spin = 10;
        o->f8 = func_0019A5C8() % 8 + 1;
        o->life = func_0019A5C8() % 15 + 30;
        o->mode = 2;
    }
    if (o->tick < o->life) {
        o->col[3] = 0xC0;
    } else if (o->col[3] > 0xC) {
        o->col[3] -= 11;
    } else {
        o->mode = 0;
    }
    if (o->tick != 0) {
        o->f50 += o->spin;
    }
    o->tick++;
    if (o->f52 == 1) {
        if (o->tick % 2 == 1) {
            func_001076F0(o->col, 0xFF, 0xFF, 0xFF);
        } else {
            func_001076F0(o->col, 0x80, 0x80, 0x80);
        }
    }
    return 0;
}

/* shape b517:01E01B10 (b517), 356 insns, 1 copy: the module's main: with arg >= 0 it clears the scene, builds both
   trig tables, notes the mode and a 260-tick life, picks four joints, loads textures 10-15, 0 and 5:0-1, notes the
   camera's side, sets the scale to 0.1 and fills the offset tables (-15..14, a flat run 100..179, -8..7 above;
   -20..19); otherwise it runs the event step, updates the 400 effects and draws the two kinds with texture 5:0 and
   the offset table, and returns 1, 3 or 6 at the script's beats or 8 when the life ends */

typedef struct {
    u8 pad0[0x10];
    Vec4f v10;
    u8 pad20[0x24];
    s32 (*fn)(void *, void *);
    u8 pad48[0xE];
    s16 frame;
    s16 live;
    u8 pad5A[0x16];
} Fx_b517_01E01B10;

typedef struct {
    u8 pad0[0x10];
    f32 scale[3];
    u8 pad1C[4];
    f32 v20[3];
    u8 pad2C[0x54];
    s32 ot;
    u8 pad84[4];
    s32 tex;
    u8 pad8C[8];
    f32 rect[4];
    u8 padA4[0xC];
    s16 hB0;
    u8 padB2[6];
    s16 hB8;
    u8 padBA[4];
    s16 hBE;
    s16 hC0;
    u8 padC2[0x16];
    u8 trigD8[0x188];
    s32 texs[16];
    Fx_b517_01E01B10 fx[400];
    u8 padB1A0[0xB1D0 - 0x2A0 - 400 * 0x70];
    s32 tex2[2];
    u8 padB1D8[0x18];
    s32 life;
    u8 padB1F4[8];
    s32 ot2;
    u8 padB200[0x28];
    s16 joint[3];
    u8 padB22E[0xA];
    s16 joint3;
    u8 padB23A[0x20];
    s16 side;
    s16 mode;
    s16 timer;
    s8 rnd[256];
    s8 rnd2[256];
    u8 trig[1];
} Scene_b517_01E01B10;

static s32 func_01E01B10_b517(s32 arg0, s32 arg) {
    Scene_b517_01E01B10 *g = (Scene_b517_01E01B10 *)arg0;
    extern void func_00195108(void *, s32);
    extern void func_00107C10(f32 *table);
    extern s32 func_00202BF0(s32, s32);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern s32 func_001F5560(s32, s32, s32);
    extern s32 func_001F6160(s32 id, void *out);


    s16 n;
    s16 i;
    s32 k;
    f32 r[4];
    f32 r2[4];
    s32 cam[4];

    n = 0;
    if (arg >= 0) {
        enum { sine_workspace_size = 0xB5D0 };
        func_00195108(g, sine_workspace_size);
        DOTR_FILL_SINE_WORK_FIELD(g, trig, sine_workspace_size);
        DOTR_FILL_SINE_ARRAY(g->trigD8);
        g->mode = arg;
        g->life = 260;
        g->joint[0] = func_001F5560(func_001F53A0(), 0x1D, 1);
        g->joint[1] = func_001F5560(func_001F53A0(), 0x2F, 0);
        g->joint[2] = func_001F5560(func_001F53A0(), 0x3F, 0);
        g->joint3 = func_001F5560(func_001F5380(), 1, 1);
        func_001F6160(func_001F53A0(), cam);
        g->side = cam[1] / 180.0f;
        g->scale[0] = 0.1f;
        g->scale[1] = 0.1f;
        g->scale[2] = 0.1f;
        for (i = 0; i < 256; i++) {
            g->rnd[i] = func_0019A5C8() % 30 - 15;
        }
        for (i = 100; i < 180; i++) {
            g->rnd[i] = 0;
        }
        for (i = 180; i < 256; i++) {
            g->rnd[i] = func_0019A5C8() % 16 - 8;
        }
        for (i = 0; i < 256; i++) {
            g->rnd2[i] = func_0019A5C8() % 40 - 20;
        }
        return 0;
    }
    DOTR_SCENE_STEP(b517_01E01440, g);
    for (i = 0; i < 400; i++) {
        if (g->fx[i].live != 0 && g->fx[i].fn != NULL) {
            g->fx[i].fn(g, &g->fx[i]);
        }
    }
    for (i = 0; i < 400; i++) {
        if (g->fx[i].live != 0) {
            n++;
            if (g->fx[i].fn == b517_01E015D0) {
                g->hC0 = 5;
                dotr_jitter_node(&g->fx[i], g->trigD8, g->rnd, g->fx[i].v10.x,
                    g->fx[i].v10.y, g->fx[i].v10.z, g->fx[i].frame, 1, 5, 0);
            }
            if (g->fx[i].fn == b517_01E01960) {
                dotr_spinning_node(&g->fx[i], g->trigD8, g->rnd, g->fx[i].v10.x,
                    g->fx[i].v10.y, g->fx[i].v10.z, g->fx[i].frame, 10, g->hC0, 0,
                    DOTR_JITTER_CLOUD);
            }
        }
    }
    if (g->life != 0) {
        g->life--;
    }
    if (g->timer == 80) {
        return 1;
    }
    if (g->timer == 250) {
        return 3;
    }
    if (g->timer > 90 && g->timer < 240) {
        return 6;
    }
    if (g->life <= 0) {
        return 8;
    }
    return 0;
}

/* shape b038:01E01E10, 98 insns, 8 copies (b236:01E02330's code, generated by chatG/ovl/gen236.py): take a free effect slot (0x190 of 0x70 bytes), clear it, colour it from the
   owner's colour, place it at the owner's position; returns 1, or 0 if every slot is in use */

typedef struct Slot_b038_01E01E10 {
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
} Slot_b038_01E01E10;

typedef struct Obj_b038_01E01E10 {
    u8 pad0[0x250];
    f32 pos[3];
    u8 padA[0x2a0 - 0x250 - 12];
    Slot_b038_01E01E10 slots[0x190];
    u8 padB[0xb1f4 - 0x2a0 - 0x190 * 0x70];
    u8 rgba[4];
    u8 padC[0xb256 - 0xb1f4 - 4];
    s16 fB2B0;
} Obj_b038_01E01E10;

static s32 func_01E020A0_b517(void *pool, s32 arg1, s32 arg2) {
    Obj_b038_01E01E10 *obj = pool;
    extern s32 func_001076F0(void *rgb, s8 r, s8 g, s8 b);

    extern void func_00195108(void *, s32);
    Slot_b038_01E01E10 *s = NULL;
    s16 i;

    for (i = 0; i < 0x190; i++) {
        if (obj->slots[i].used == 0) {
            func_00195108(&obj->slots[i], 0x70);
            obj->slots[i].used = 1;
            s = &obj->slots[i];
            i = 0x190;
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
