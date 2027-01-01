#include "common.h"

/* A slot stores the address of its scene/slot callback; the draw pass
   compares that same native address, not an EE address or a wrapper. */
typedef s32 (*DotrSlotCallback)(void *, void *);
static s32 func_01E00A70_b636(void *, void *);
static s32 func_01E00C50_b636(void *, void *);
static s32 func_01E00E60_b636(void *, void *);
static s32 func_01E01650_b636(void *, DotrSlotCallback, s32);

#include "dreamcast/battle_jitter.h"
typedef struct {
    s16 x, y, z;
    s16 pad6;
    s16 tab;
    s16 dy;
    s16 dz;
    s16 padE;
    s32 rx, ry, rz;
    u8 pad1C[0xC];
    u8 tex[8];
    s16 scale;
    u8 pad32[6];
    s16 size;
} Obj_b045_01E00E30;

static void b636_sway(const Obj_b045_01E00E30 *o,const void *sine,const s8 *noise,
                      unsigned frame,unsigned sheet,unsigned count) {
    dotr_battle_jitter_t d={
        .sine=sine, .samples=noise, .base=o->tab, .half=o->size, .scale=o->scale,
        .origin={o->x+o->tab/10.0f,o->y+o->dy/10.0f,o->z+o->dz/10.0f,1},
        .frame=frame, .count=count, .additive=1, .pattern=DOTR_JITTER_SWAY0+sheet
    };
    __builtin_memcpy(d.rgba,o->tex,4);
    dotr_battle_jitter_emit(&d);
}

/* shape b636:01E00850, 136 insns: scene spawn step: red scene colour; t++; frame 51 stores joint B's point; frames
   52..64 copy it into the spawn point (six times); before frame 106 one 0x1E00A70 a tick at joint A raised 1; frames
   107..304 one 0x1E00C50 at joint A raised 4, plus one 0x1E00E60 every fourth frame */

typedef struct {
    u8 pad0[0x2D0];
    Vec4f pos;
    u8 pad2E0[0x33E0];
    Vec4f pt;
    u8 pad36D0[0xD4];
    u8 col[4];
    u8 pad37A8[0x40];
    s16 ja;
    s16 jb;
    u8 pad37EC[0x12];
    s16 t;
} Scene_b636_01E00850;

static void func_01E00850_b636(Scene_b636_01E00850 *g) {
    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    Vec4f v;
    s32 i;

    g->col[0] = 0x80;
    g->col[1] = 0;
    g->col[2] = 0;
    g->col[3] = 0;
    g->t++;
    if (g->t == 0x33) {
        func_001F5620(func_001F53A0(), g->jb, &g->pt);
    }
    if (g->t > 0x33 && g->t < 0x41) {
        func_001F5620(func_001F53A0(), g->jb, &v);
        for (i = 0; i < 6; i++) {
            g->pos.x = g->pt.x;
            g->pos.y = g->pt.y;
            g->pos.z = g->pt.z;
        }
    }
    if (g->t < 0x6A) {
        func_001F5620(func_001F53A0(), g->ja, &v);
        g->pos.x = v.x;
        g->pos.y = 1.0f + v.y;
        g->pos.z = v.z;
        func_01E01650_b636(g, func_01E00A70_b636, 0);
    }
    if (g->t > 0x6A && g->t < 0x131) {
        func_001F5620(func_001F53A0(), g->ja, &v);
        g->pos.x = v.x;
        g->pos.y = 4.0f + v.y;
        g->pos.z = v.z;
        func_01E01650_b636(g, func_01E00C50_b636, 0);
    }
    if (g->t % 4 == 1 && g->t > 0x6A && g->t < 0x131) {
        func_001F5620(func_001F53A0(), g->ja, &v);
        g->pos.x = v.x;
        g->pos.y = 4.0f + v.y;
        g->pos.z = v.z;
        func_01E01650_b636(g, func_01E00E60_b636, 0);
    }
}

/* func_001076F0 takes plain ints here (functions.h says s8): hide that prototype */

/* OVL_WARM */

/* shape b636:01E00A70, 119 insns: spark pinned to a scene object with random spin and life; bigger early in the scene */

typedef struct Sp_b636_01E00A70 {
    s16 x, y, z;
    s16 life;
    s16 h8;
    u8 padA[4];
    s16 spin;
    u8 pad10[4];
    s32 f14;
    u8 pad18[0x10];
    u8 c28[4];
    u8 c2C[4];
    s16 rot;
    s16 age;
    s16 h34;
    s16 state;
    s16 h38;
    s16 h3A;
} Sp_b636_01E00A70;

typedef struct Scn_b636_01E00A70 {
    u8 pad0[0x37E8];
    s16 id;
    u8 pad37EA[0x14];
    s16 timer;
} Scn_b636_01E00A70;

static s32 func_01E00A70_b636(void *owner, void *slot) {
    Scn_b636_01E00A70 *w = owner;
    Sp_b636_01E00A70 *o = slot;
    extern s32 func_001076F0(void *rgb, s8 r, s8 g, s8 b);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5620(s32, s32, void *);
    Vec4f v;

    if (o->state == 1) {
        if (w->timer < 0x54) {
            o->h38 = 0x19;
        } else {
            o->h38 = 5;
        }
        o->h34 = func_0019A5C8() % 8;
        o->f14 = func_0019A5C8() % 0xFFFF;
        func_001076F0(o->c28, 0x30, 8, 0x80);
        o->rot = 0;
        o->h3A = func_0019A5C8() % 360;
        o->spin = func_0019A5C8() % 25 + 10;
        o->h8 = func_0019A5C8() % 10;
        o->life = func_0019A5C8() % 7 + 2;
        o->state = 2;
    }
    if (o->age < o->life) {
        if (o->c28[3] < 0x61) {
            o->c28[3] += 0x30;
        }
    } else if (o->c28[3] > 0x10) {
        o->c28[3] -= 0xA;
    } else {
        o->state = 0;
    }
    if (o->age != 0) {
        o->rot += o->spin;
    }
    o->age++;
    func_001F5620(func_001F53A0(), w->id, &v);
    o->x = (s32)v.x;
    o->y = (s32)v.y;
    o->z = (s32)v.z;
    return 0;
}

/* shape b636:01E00C50, 130 insns: a blue spark (size 100 growing 5, frame 0..7, random turn, f30 growing 10..34, f8 0..9) held 11..18 ticks (alpha up by 48), then down by 10; h4 sways by 5 x the sine of the model angle - 180 */

typedef struct {
    u8 pad0[0x3A04];
    u8 trig[1];
} Game_b636_01E00C50;

typedef struct {
    u8 pad0[4];
    s16 h4;
    s16 hold;
    s16 f8;
    u8 padA[4];
    s16 speed;
    u8 pad10[4];
    s32 rot;
    u8 pad18[0x10];
    u8 col[4];
    u8 pad2C[4];
    s16 f30;
    s16 tick;
    s16 f34;
    s16 mode;
    s16 f38;
    s16 f3A;
} Fx_b636_01E00C50;

static s32 func_01E00C50_b636(void *owner, void *slot) {
    Game_b636_01E00C50 *g = owner;
    Fx_b636_01E00C50 *o = slot;

    extern s32 func_001F53A0(void);
    extern s32 func_001F6160(s32 id, void *out);

    s32 ang[4];
    s32 d;

    if (o->mode == 1) {
        o->f38 = 100;
        o->f34 = func_0019A5C8() % 8;
        o->rot = func_0019A5C8() % 65535;
        func_001076F0(o->col, 0x30, 8, 0x80);
        o->f30 = 0;
        o->f3A = func_0019A5C8() % 360;
        o->speed = func_0019A5C8() % 25 + 10;
        o->f8 = func_0019A5C8() % 10;
        o->hold = func_0019A5C8() % 8 + 11;
        o->mode = 2;
    }
    if (o->tick < o->hold) {
        if (o->col[3] <= 0x60) {
            o->col[3] += 0x30;
        }
    } else if (o->col[3] > 16) {
        o->col[3] -= 10;
    } else {
        o->mode = 0;
    }
    if (o->tick != 0) {
        o->f30 += o->speed;
    }
    o->tick++;
    func_001F6160(func_001F53A0(), ang);
    d = (s16)(5.0f * -dotr_table_angle32(g->trig, (s16)(ang[1] / 180.0f) - 180, 1));
    o->h4 += d;
    o->f38 += 5;
    return 0;
}

/* shape b636:01E00E60, 130 insns: b636:01E00C50 in red (size 110, held 12..19 ticks, sway 6) */

typedef struct {
    u8 pad0[0x3A04];
    u8 trig[1];
} Game_b636_01E00E60;

typedef struct {
    u8 pad0[4];
    s16 h4;
    s16 hold;
    s16 f8;
    u8 padA[4];
    s16 speed;
    u8 pad10[4];
    s32 rot;
    u8 pad18[0x10];
    u8 col[4];
    u8 pad2C[4];
    s16 f30;
    s16 tick;
    s16 f34;
    s16 mode;
    s16 f38;
    s16 f3A;
} Fx_b636_01E00E60;

static s32 func_01E00E60_b636(void *owner, void *slot) {
    Game_b636_01E00E60 *g = owner;
    Fx_b636_01E00E60 *o = slot;

    extern s32 func_001F53A0(void);
    extern s32 func_001F6160(s32 id, void *out);

    s32 ang[4];
    s32 d;

    if (o->mode == 1) {
        o->f38 = 110;
        o->f34 = func_0019A5C8() % 8;
        o->rot = func_0019A5C8() % 65535;
        func_001076F0(o->col, 0x80, 8, 0x30);
        o->f30 = 0;
        o->f3A = func_0019A5C8() % 360;
        o->speed = func_0019A5C8() % 25 + 10;
        o->f8 = func_0019A5C8() % 10;
        o->hold = func_0019A5C8() % 8 + 12;
        o->mode = 2;
    }
    if (o->tick < o->hold) {
        if (o->col[3] <= 0x60) {
            o->col[3] += 0x30;
        }
    } else if (o->col[3] > 16) {
        o->col[3] -= 10;
    } else {
        o->mode = 0;
    }
    if (o->tick != 0) {
        o->f30 += o->speed;
    }
    o->tick++;
    func_001F6160(func_001F53A0(), ang);
    d = (s16)(6.0f * -dotr_table_angle32(g->trig, (s16)(ang[1] / 180.0f) - 180, 1));
    o->h4 += d;
    o->f38 += 5;
    return 0;
}

/* shape b636:01E01070, 41 insns: look up the textures: group 4 cells 0-2, group 4 cells 13-15, group 5
   cells 0-2 (variant of b205:01E02370) */

typedef struct {
    u8 pad0[0x340];
    s32 tex[16];
    u8 pad380[0x3400];
    s32 tex5[3];
} Scene_b636_01E01070;


/* shape b636:01E01120 (b636), 330 insns, 1 copy: b636 scene manager (b069:01E01210 / b538:01E00EA0 family): with a
   scene id (>= 0) it clears the scene, resets both camera blocks, keeps the id, sets the 355-frame countdown, zeroes
   three fades, takes eight model handles, loads textures and fills two 256-entry jitter tables (A: -15..14; B: 0..99
   -6..5, 100..179 -2..1, 180..255 -4..3); otherwise it runs the spawn step and every live node update, then draws
   each live node with its texture, rect and jitter table, counts down and returns 1 / 4 / 2 / 6 at frames 105 / 325 /
   315 / 116..309, 8 once the countdown runs out */

typedef struct {
    u8 pad0[0x24];
    DotrSlotCallback fn;
    u8 pad28[0xC];
    s16 frame;
    s16 used;
    u8 pad38[8];
} Slot_b636_01E01120;

typedef struct {
    u8 pad0[0x80];
    s32 ot;
    u8 pad84[4];
    s32 tex88;
    u8 pad8C[8];
    Vec4f rect;
    u8 padA4[0x14];
    s16 hB8;
    u8 padBA[0x1E];
    u8 crdD8[0x238];
    s32 w310;
    s32 w314;
    s32 w318;
    u8 pad31C[0x478 - 0x31C];
    union {
        Slot_b636_01E01120 slot[200];
        union { Slot_b636_01E01120 physical; Obj_b045_01E00E30 object; } draw[200];
    };
    u8 pad3678[0x108];
    s32 tex[3];
    u8 pad378C[0x37A0 - 0x378C];
    s32 timer;
    u8 pad37A4[8];
    s32 ot2;
    u8 pad37B0[0x37E8 - 0x37B0];
    s16 joint[8];
    u8 pad37F8[4];
    s16 code;
    s16 step;
    u8 pad3800[2];
    s8 noiseA[0x100];
    s8 noiseB[0x100];
    u8 pad3A02[2];
    u8 crd3A04[1];
} Scene_b636_01E01120;
_Static_assert(__builtin_offsetof(Scene_b636_01E01120, draw) == 0x478 &&
               sizeof(((Scene_b636_01E01120 *)0)->draw[0]) == 0x40, "effect slot layout");
typedef union {
    Scene_b636_01E01120 scene;
    Scene_b636_01E00850 spawn;
    Scene_b636_01E01070 texture;
} DrawStorage_b636;

static s32 func_01E01120_b636(s32 arg0, s32 code) {
    DrawStorage_b636 *storage = (DrawStorage_b636 *)arg0;
    Scene_b636_01E01120 *g = &storage->scene;
    extern u8 *func_00207500(void);
    extern void func_00195108(void *, s32);
    extern void func_00107C10(f32 *table);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);

    extern s32 func_001F5F90(s32, void *);

    f32 pos[4];
    s32 n;
    s32 i;

    n = 0;
    if (code >= 0) {
        enum { sine_workspace_size = 0x3B70 };
        func_00195108(g, sine_workspace_size);
        DOTR_FILL_SINE_WORK_FIELD(g, crd3A04, sine_workspace_size);
        DOTR_FILL_SINE_ARRAY(g->crdD8);
        g->code = code;
        g->timer = 355;
        g->w310 = 0;
        g->w314 = 0;
        g->w318 = 0;
        g->joint[0] = dotr_effect_ref16(func_001F53A0(), 0x11, 1);
        g->joint[1] = dotr_effect_ref16(func_001F53A0(), 5, 0);
        g->joint[2] = dotr_effect_ref16(func_001F53A0(), 6, 0);
        g->joint[3] = dotr_effect_ref16(func_001F53A0(), 0xD, 0);
        g->joint[4] = dotr_effect_ref16(func_001F53A0(), 0xE, 0);
        g->joint[5] = dotr_effect_ref16(func_001F53A0(), 0xF, 0);
        g->joint[6] = dotr_effect_ref16(func_001F53A0(), 0x17, 0);
        g->joint[7] = dotr_effect_ref16(func_001F53A0(), 0x1A, 0);
        for (i = 0; i < 0x100; i++) {
            g->noiseA[i] = func_0019A5C8() % 30 - 15;
        }
        for (i = 0; i < 0x100; i++) {
            g->noiseB[i] = func_0019A5C8() % 30 - 15;
        }
        for (i = 100; i < 180; i++) {
            g->noiseB[i] = func_0019A5C8() % 4 - 2;
        }
        for (i = 0; i < 100; i++) {
            g->noiseB[i] = func_0019A5C8() % 12 - 6;
        }
        for (i = 180; i < 0x100; i++) {
            g->noiseB[i] = func_0019A5C8() % 8 - 4;
        }
        return 0;
    }
    func_01E00850_b636(&storage->spawn);
    for (i = 0; i < 200; i++) {
        if (g->slot[i].used != 0) {
            if (g->slot[i].fn == func_01E00A70_b636) {
                func_01E00A70_b636(g, &g->slot[i]);
            }
            if (g->slot[i].fn == func_01E00C50_b636) {
                func_01E00C50_b636(g, &g->slot[i]);
            }
            if (g->slot[i].fn == func_01E00E60_b636) {
                func_01E00E60_b636(g, &g->slot[i]);
            }
        }
    }
    func_001F5F90(func_001F5380(), pos);
    for (i = 0; i < 200; i++) {
        if (g->slot[i].used != 0) {
            n++;
            if (g->slot[i].fn == func_01E00A70_b636) {
                b636_sway(&g->draw[i].object,g->crdD8,g->noiseB,g->slot[i].frame,0,6);
            }
            if (g->slot[i].fn == func_01E00C50_b636) {
                b636_sway(&g->draw[i].object,g->crdD8,g->noiseA,g->slot[i].frame,1,18);
            }
            if (g->slot[i].fn == func_01E00E60_b636) {
                b636_sway(&g->draw[i].object,g->crdD8,g->noiseA,g->slot[i].frame,2,12);
            }
        }
    }
    if (g->timer != 0) {
        g->timer--;
    }
    if (g->step == 105) {
        return 1;
    }
    if (g->step == 325) {
        return 4;
    }
    if (g->step == 315) {
        return 2;
    }
    if (g->step > 115 && g->step < 310) {
        return 6;
    }
    if (g->timer <= 0) {
        return 8;
    }
    return 0;
}

/* shape b636:01E01650, 72 insns: twin of b046:01E03E20: take the first free slot of the 200-slot pool, clear it, give
   it the scene's colour twice, the scene matrix, the scene's value 0x37FA and the two arguments; returns 1 if a
   slot was found */

typedef struct {
    u8 pad[0x20];
    s32 b;
    s32 a;
    u8 c0[4];
    u8 c1[4];
    s16 v;
    u8 pad32[0x4];
    s16 used;
    u8 pad38[0x8];
} Slot_b636_01E01650;

typedef struct {
    u8 pad[0x2D0];
    u8 m[0x1A8];
    Slot_b636_01E01650 s[200];
    u8 pad3678[0x12C];
    u8 r, g, b, a;
    u8 pad37A8[0x52];
    s16 v;
} Pool_b636_01E01650;

static s32 func_01E01650_b636(void *owner, DotrSlotCallback callback, s32 b) {
    Pool_b636_01E01650 *o = owner;
    s32 a = (s32)callback;
    extern void func_00195108(void *, s32);


    Slot_b636_01E01650 *s = NULL;
    s16 i;
    s32 ret;

    for (i = 0; i < 200; i++) {
        if (o->s[i].used == 0) {
            func_00195108(&o->s[i], 0x40);
            o->s[i].used = 1;
            s = &o->s[i];
            i = 200;
        }
    }
    if (s != NULL) {
        func_001076F0(s->c0, o->r, o->g, o->b);
        s->c0[3] = o->a;
        func_001076F0(s->c1, o->r, o->g, o->b);
        s->c1[3] = o->a;
        func_00106AB0(s, o->m, 0);
        ret = 1;
        s->v = o->v;
        s->b = b;
        s->a = a;
    } else {
        ret = 0;
    }
    return ret;
}
