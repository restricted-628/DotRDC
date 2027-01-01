#include "common.h"

#include "dreamcast/battle_jitter.h"

/* shape b278:01E00E90, 230 insns: b517:01E015D0 cousin: size 25 growing 2.5, drift (-30..29)/60, sink 1/80 of the
   camera gap, alpha held for 80 ticks while the scene count is under 240, fading by 15; it also reads the camera
   point once more each tick. As b517:01E015D0: b098:01E014D0's smoke-puff source in blue (0x80, 0x80, 0xFF), size 35 growing
   2 a tick, drift (-20..19)/50 in x and /60 in y and z between ticks 11 and 69, a fall toward the joint at
   ctx+0xB228 spread over 55 ticks; while the scene counter at ctx+0xB25E is below 235 it fades in by 0xC0 for 70
   ticks, otherwise (and after) it fades out by 11 */

typedef struct {
    u8 pad0[0xB228];
    s16 v;
    u8 padB22A[0xB25E - 0xB22A];
    s16 count;
} Ctx_b278_01E00E90;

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
} Obj_b278_01E00E90;

static s32 func_01E00E90_b278(Ctx_b278_01E00E90 *ctx, Obj_b278_01E00E90 *o) {

    extern s32 func_001F5380(void);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5F90(s32, void *);
    extern s32 func_001F5620(s32, s32, void *);
    f32 a[4];
    f32 b[4];
    f32 c[4];

    if (o->state == 1) {
        o->f48 = 25.0f;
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
        o->f30 = func_0019A5C8() % 60 - 30;
        o->f34 = func_0019A5C8() % 60 - 30;
        o->f38 = func_0019A5C8() % 60 - 30;
        o->f30 /= 60.0f;
        o->f34 /= 60.0f;
        o->f38 /= 60.0f;
        func_001F5F90(func_001F5380(), a);
        func_001F5620(func_001F53A0(), ctx->v, b);
        o->f3C = (a[2] - b[2]) / 80.0f;
        o->state = 2;
    }
    if (ctx->count < 240) {
        if (o->t < 80) {
            if (o->col[3] < 0xC0) {
                o->col[3] += 0xC0;
            }
        } else if (o->col[3] > 16) {
            o->col[3] -= 15;
        } else {
            o->state = 0;
        }
    } else if (o->col[3] > 16) {
        o->col[3] -= 15;
    } else {
        o->state = 0;
    }
    if (o->t > 10 && o->t < 70) {
        o->x += o->f30;
        o->y += o->f34;
        o->z += o->f38;
    }
    func_001F5F90(func_001F5380(), c);
    if (o->t != 0) {
        o->z += o->f3C;
        o->f48 += 2.5f;
    }
    o->t++;
    return 0;
}

/* shape b278:01E01230, 360 insns, 1 copy: the module's scene manager (b388:01E01710 family): with a scene id (>= 0) it
   clears the scene, sets the 260-frame countdown, reads four model ids, textures 5:0..1 and the camera turn, scale 0.1
   and the jitter tables (0..255: -15..14; 100..179: +-0..3; 180..255: -8..7; second table -20..19); otherwise it counts
   frames, from 65 to 180 spawns three b278:01E00E90 sparks at joint A a frame, runs every effect's handler, draws the
   sparks, counts down and returns the next step by frame (120, 250, 131..244) or 8 when the countdown runs out */

typedef struct {
    u8 pad0[0x10];
    Vec4f pos;
    u8 pad20[0x24];
    s32 (*fn)();
    u8 pad48[0xE];
    s16 h56;
    s16 used;
    u8 pad5A[0x16];
} Fx_b278_01E01230;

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
    u8 padA4[0x14];
    s16 hB8;
    u8 padBA[4];
    s16 hBE;
    s16 hC0;
    u8 padC2[0x16];
    u8 crdD8[0x178];
    Vec4f spawn;
    u8 pad260[0x40];
    Fx_b278_01E01230 fx[400];
    u8 padB1A0[0x30];
    s32 tex[2];
    u8 padB1D8[0x18];
    s32 count;
    u8 padB1F4[8];
    s32 ot;
    u8 padB200[0x28];
    s16 jA;
    s16 jB;
    s16 jC;
    u8 padB22E[0xA];
    s16 cam;
    u8 padB23A[0x20];
    s16 turn;
    s16 id;
    s16 frame;
    s8 jit[0x100];
    s8 jit2[0x100];
    u8 crd[0x170];
} Scene_b278_01E01230;

struct Obj_b038_01E01E10;
static s32 func_01E017D0_b278(struct Obj_b038_01E01E10 *, s32, s32);
static s32 func_01E01230_b278(s32 arg0, s32 id) {
    extern void func_00195108(void *, s32);
    extern void func_00107C10(f32 *table);
    extern u8 *func_00207500(void);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);

    extern s32 func_001F6160(s32 id, void *out);
    extern s32 func_001F5620(s32, s32, void *);
    extern s32 func_00202BF0(s32, s32);


    extern s32 func_01E00E90_b278();

    Scene_b278_01E01230 *g = (Scene_b278_01E01230 *)arg0;
    s32 n;
    s32 rm[4];
    s32 ang[4];
    s16 i;
    s16 m;

    n = 0;
    if (id >= 0) {
        func_00195108(g, 0xB5D0);
        DOTR_FILL_SINE_ARRAY(g->crd);
        DOTR_FILL_SINE_ARRAY(g->crdD8);
        g->id = id;
        g->count = 260;
        g->jA = dotr_effect_ref16(func_001F53A0(), 0xD, 1);
        g->jB = dotr_effect_ref16(func_001F53A0(), 0x1C, 0);
        g->jC = dotr_effect_ref16(func_001F53A0(), 0xD, 0);
        g->cam = dotr_effect_ref16(func_001F5380(), 1, 1);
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
    g->frame++;
    if (g->frame >= 65 && g->frame < 181) {
        if (g->frame < 100) {
            m = 3;
        } else {
            m = 3;
        }
        for (i = 0; i < m; i++) {
            func_001F5620(func_001F53A0(), g->jA, &g->spawn);
            /* Store the native callback address in the slot's 32-bit word. */
            _Static_assert(sizeof(g->fx[0].fn) == sizeof(s32) &&
                           __builtin_offsetof(__typeof__(g->fx[0]), fn) == 0x44, "callback word");
            func_01E017D0_b278((void *)g, (s32)func_01E00E90_b278, 0);
        }
    }
    for (i = 0; i < 400; i++) {
        if (g->fx[i].used != 0) {
            if (g->fx[i].fn != NULL) {
                g->fx[i].fn(g, &g->fx[i]);
            }
        }
    }
    for (i = 0; i < 400; i++) {
        if (g->fx[i].used != 0) {
            n = (s16)(n + 1);
            if (g->fx[i].fn == func_01E00E90_b278) {
                g->px = g->fx[i].pos.x;
                g->py = g->fx[i].pos.y;
                g->pz = g->fx[i].pos.z;
                g->hBE = 0;
                dotr_jitter_node(&g->fx[i], (const void *)g->crdD8, g->jit,
                                 g->px, g->py, g->pz, g->fx[i].h56, 1, 5, 0);
            }
        }
    }
    if (g->count != 0) {
        g->count--;
    }
    if (g->frame == 120) {
        return 1;
    }
    if (g->frame == 250) {
        return 3;
    }
    if (g->frame > 130 && g->frame < 245) {
        return 6;
    }
    if (g->count <= 0) {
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

static s32 func_01E017D0_b278(Obj_b038_01E01E10 *obj, s32 arg1, s32 arg2) {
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
