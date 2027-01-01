#include "common.h"
#include "dreamcast/homing_draw.h"
#include "dreamcast/effect_billboard.h"


typedef struct {
    u8 pad00[0xC];
    s16 x;
    s16 y;
    u8 pad10[6];
    s16 width;
    u8 pad18[2];
    s16 base;
    u8 pad1C[4];
    s16 digit[5];
    s16 pos[5];
    s16 h34;
    s16 h36;
    s32 w38;
} Num_c508_01E013C0;

static s32 func_01E01540_c509(Num_c508_01E013C0 *o, s16 x, s16 y, s32 n) {
    s32 k;

    o->x = x;
    o->y = y;
    o->h36 = 0;
    o->h34 = 0;
    o->w38 = 0;
    if (n >= 0) {
        o->digit[0] = 11;
    } else {
        o->digit[0] = 10;
        n = -n;
    }
    if (n > 999) {
        o->digit[1] = n / 1000;
        o->digit[2] = n % 1000 / 100;
        o->digit[3] = n % 100 / 10;
        o->digit[4] = n % 10;
    } else if (n > 99) {
        o->digit[1] = n / 100;
        o->digit[2] = n % 100 / 10;
        o->digit[3] = n % 10;
        o->digit[4] = -1;
    } else if (n > 9) {
        o->digit[1] = n / 10;
        o->digit[2] = n % 10;
        o->digit[3] = -1;
        o->digit[4] = -1;
    } else {
        o->digit[1] = n % 10;
        o->digit[2] = -1;
        o->digit[3] = -1;
        o->digit[4] = -1;
    }
    for (k = 0; k < 5; k++) {
        o->pos[k] = o->base + o->width * o->digit[k];
    }
    return 0;
}

typedef struct {
    u16 u : 14;
    u16 pu : 2;
    u16 v : 14;
    u16 pv : 2;
    s32 pad;
} Uv_c508_01E015C0;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_c508_01E015C0;

typedef struct {
    Uv_c508_01E015C0 uv;
    Xyz_c508_01E015C0 p;
} Vtx_c508_01E015C0;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Vtx_c508_01E015C0 v[4];
    u8 tail[0x20];
} Pkt_c508_01E015C0;

typedef struct {
    u8 b, g, r, a;
} Src_c508_01E015C0;

typedef struct {
    void *tex;
    s32 flags;
    Src_c508_01E015C0 c;
    s16 w;
    s16 h;
    s16 u;
    s16 v;
    s16 du;
    s16 dv;
    s16 u0;
    s16 v0;
    u8 pad1C[4];
    s16 digit[5];
    s16 anim[5];
    s16 x;
    s16 h36;
    s32 frame;
} Num_c508_01E015C0;

typedef struct {
    s32 x;
    s32 y;
    s32 pad;
    s32 off;
} Pos_c508_01E015C0;

static s32 func_01E01740_c509(s32 obj, Num_c508_01E015C0 *o, Pos_c508_01E015C0 *pos) {
    extern s32 func_00104520(s32, s32);
    Pkt_c508_01E015C0 pkt __attribute__((aligned(8)));
    s32 i;
    s32 x;
    s32 half;
    s32 n;
    s32 t;

    if (o->digit[2] < 0) {
        n = 2;
        x = o->x - o->w;
    } else if (o->digit[3] < 0) {
        n = 3;
        x = o->x - (o->w + (o->w >> 1));
    } else if (o->digit[4] < 0) {
        n = 4;
        x = o->x - o->w * 2;
    } else {
        n = 5;
        x = o->x - ((o->w >> 1) + o->w * 2);
    }
    half = o->h >> 1;
    for (i = 0; i < n; i++) {
        o->u = o->u0;
        if (func_00104520(o->flags, 9) != 0 && func_00104520(o->flags, i + 10) == 0) {
            o->v = o->anim[i];
            if (o->v >= o->dv * 12) {
                o->anim[i] = 0;
                o->v = 0;
            }
            o->anim[i] += 8;
        } else {
            o->v = o->v0 + o->dv * o->digit[i];
        }
        if (func_00104520(o->flags, 0x1C) != 0) {
            if (n % 2 == 0) {
                if ((t = x + o->w * i) <= -o->w * 2) {
                    pos->off = -pos->y;
                } else if (t <= -o->w) {
                    pos->off = -pos->y >> 1;
                } else if (t >= o->w) {
                    pos->off = pos->y;
                } else if (t >= 0) {
                    pos->off = pos->y >> 1;
                } else {
                    pos->off = 0;
                }
            } else {
                s32 d;
                if (-(o->w + (o->w >> 1)) > (d = x + o->w * i)) {
                    pos->off = -pos->y;
                } else if (d < -o->w >> 1) {
                    pos->off = -pos->y >> 1;
                } else if (d >= o->w + (o->w >> 1)) {
                    pos->off = pos->y;
                } else if (d >= o->w >> 1) {
                    pos->off = pos->y >> 1;
                } else {
                    pos->off = 0;
                }
            }
        }
        const int left=pos->off+pos->x+0x800+x+o->w*i, top=pos->y+0x800-half;
        dotr_homing_quad_t q={.r=o->c.r,.g=o->c.g,.b=o->c.b,.u0=o->u,.v0=o->v,
                              .u1=o->u+o->du,.v1=o->v+o->dv};
        for(int j=0;j<4;++j) {
            q.point[j]=(dotr_billboard_corner_t){(uint16_t)((left+((j&1)?o->w:0))*16),
                (uint16_t)((top+((j&2)?2*half:0))*16),0xffffff,1.0f};
            q.alpha[j]=o->c.a;
        }
        dotr_practice_homing_quad(DOTR_HOMING_NUMBER15,0,&q);
    }
    o->frame++;
    if (func_00104520(o->flags, 0xF) == 0) {
        if (o->frame == 4) {
            o->flags |= 0x400;
        } else if (o->frame == 8) {
            o->flags |= 0x800;
        } else if (o->frame == 12) {
            o->flags |= 0x1000;
        } else if (o->frame == 16) {
            o->flags |= 0x2000;
        } else if (o->frame == 20) {
            o->flags |= 0x4000;
        }
    }
    return 0;
}

/* OVL_WARM */

typedef struct {
    f32 x, y, z, w;
} Vec_c509_01E01EE0;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_c509_01E01EE0;

typedef struct {
    u8 r, g, b, a;
    f32 q;
    Xyz_c509_01E01EE0 p;
} Vtx_c509_01E01EE0;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    Vtx_c509_01E01EE0 v[4];
    u64 tail;
} Pkt_c509_01E01EE0;

typedef struct {
    s32 n;
    f32 x[8];
    f32 y[8];
    f32 z[8];
    Vec_c509_01E01EE0 pts[28];
} Curve_c509_01E01EE0;

typedef struct {
    Vec_c509_01E01EE0 hist[8];
    u8 pad80[4];
    f32 width;
    u8 b, g, r, a;
    s32 n;
} Trail_c509_01E01EE0;

static s32 func_01E01EE0_c509(Trail_c509_01E01EE0 *t, u8 *cam, Vec_c509_01E01EE0 *pos, Vec_c509_01E01EE0 *out) {
    extern s32 func_00207F60(void);
    extern void func_001036E0(void *, void *, void *);
    extern s32 func_00102550(void *effect);
    extern s32 func_00205440(void *, void *, void *, f32 *);
    extern f32 func_001018E0(f32, f32);
    extern s32 func_00104520(s32, s32);
    extern s32 func_00101600(void *);
    extern void func_002075F0(void *, s32, s32);
    extern u8 *func_00207500(void);
    extern void func_00207FD0(s32, s32, s32);
    s32 n4 __attribute__((aligned(16)));
    s32 mask __attribute__((aligned(16)));
    u8 fade __attribute__((aligned(16)));
    s32 s;
    Xyz_c509_01E01EE0 *nxt;
    Vec_c509_01E01EE0 *h;
    Curve_c509_01E01EE0 c;
    Xyz_c509_01E01EE0 xy[28];
    f32 dep[28];
    f32 w[28];
    Pkt_c509_01E01EE0 pkt __attribute__((aligned(8)));
    s32 i;
    s32 j;
    s32 k;

    mask = 0;
    n4 = (t->n + 2) * 4;
    fade = t->a / 28;
    if (t->n != 0) {
        for (i = 6, h = &t->hist[6]; i > -1; i--, h--) {
            h[1] = h[0];
            if (i == 0) {
                h->x = pos->x;
                h->y = pos->y;
                h->z = pos->z;
            }
        }
    } else {
        t->hist[2].x = t->hist[0].x;
        t->hist[2].y = t->hist[0].y;
        t->hist[2].z = t->hist[0].z;
        t->hist[0].x = pos->x;
        t->hist[0].y = pos->y;
        t->hist[0].z = pos->z;
        func_001036E0(t, &t->hist[2], &t->hist[1]);
    }
    c.n = t->n + 3;
    for (i = 0; i < t->n + 3; i++) {
        c.x[i] = t->hist[i].x;
        c.y[i] = t->hist[i].y;
        c.z[i] = t->hist[i].z;
    }
    func_00102550(&c);
    for (i = 0; i < n4; i++) {
        out[i].x = c.pts[i].x;
        out[i].y = c.pts[i].y;
        out[i].z = c.pts[i].z;
        if (func_00205440(&out[i], cam + 0x30, &xy[i], &dep[i]) != 0) {
            mask |= 1 << i;
        }
        if(!(mask & (1 << i))) continue;
        w[i] = (28 - i) * (0.0357f * func_001018E0(t->width, dep[i]));
    }
#include "dreamcast/homing_trail.inc"
    if (t->n + 3 < 8) {
        t->n++;
    }
    return 0;
}

/* shape c509:01E02700 (c509), 794 insns, 1 copy: c509 scene manager: code >= 0 sets up three homing shots (camera at
   the func_001F53A0 grid cell, trail, three 3-emitter sets), the number (-(code & 0xFFFF), green or red), the hit
   sprite and the start speeds turned toward the target; else steers each shot to its target (straight for 5 ticks),
   draws its trail, bursts on arrival (8 when code >> 16), the counter while flag 0 runs, 2 once all three land; 8
   when done */

typedef struct {
    f32 x, y, z;
    u8 padC[0x14];
    Vec4f pos;
    u8 pad30[0x40];
} Cam_c509_01E02700;

typedef struct {
    Vec4f hist[8];
    s32 f80;
    f32 width;
    u8 c[4];
    s32 n;
    Vec4f pos;
} Trail_c509_01E02700;

typedef struct {
    s16 uv[8];
    u8 pad10[0x20];
    f32 size;
    u8 c[4];
    s32 flags;
    u8 pad3C[0xC];
    s16 h48;
    s16 h4A;
    s16 h4C;
    s16 h4E;
    s16 h50;
    s16 h52;
    u8 pad54[0xC];
} Spr_c509_01E02700;

typedef struct {
    s32 tex;
    s32 flags;
    f32 scale;
    u8 c[4];
    f32 x, y, z;
    u8 pad1C[4];
} Part_c509_01E02700;

typedef struct {
    f32 x, y, z;
    s16 pad;
    s16 life;
} Pt_c509_01E02700;

typedef struct {
    s32 tex;
    s32 flags;
    u8 c[4];
    f32 size;
    f32 cx, cy, cz;
    s32 w1C;
    s16 uv[8];
    Pt_c509_01E02700 pts[16];
    s16 count;
    s16 h132;
    s16 h134;
    s16 h136;
    s16 h138;
    s16 step;
    s16 h13C;
    s16 h13E;
    s16 h140;
    u8 pad142[0xE];
} Emit_c509_01E02700;

typedef struct {
    s32 tex;
    s32 flags;
    u8 c[4];
    s16 x, y;
    s16 uv[8];
    u8 pad20[0x20];
} Num_c509_01E02700;

typedef struct {
    s32 x, y, z, w;
} Pos_c509_01E02700;

typedef struct {
    Cam_c509_01E02700 c0;
    Trail_c509_01E02700 trail[3];
    Cam_c509_01E02700 cam[3];
    Spr_c509_01E02700 spr;
    Part_c509_01E02700 part;
    Emit_c509_01E02700 emA[3];
    Emit_c509_01E02700 emB[3];
    Emit_c509_01E02700 emC[3];
    Num_c509_01E02700 num;
    Pos_c509_01E02700 pos;
    Vec4f tp[3];
    Vec4f vel[3];
    f32 radius;
    s32 timer;
    s32 mode;
    s32 t;
    s32 flags;
    s32 cnt;
    s32 cx;
    s32 cz;
    Vec4f buf[3][28];
    Vec4f *ptrs[3];
    u8 pad160C[4];
} Scene_c509_01E02700;
typedef Spr_c509_01E02700 HomingSprite;
typedef Part_c509_01E02700 HomingPart;
typedef Emit_c509_01E02700 HomingEmitter;
typedef Pt_c509_01E02700 HomingPoint;
#include "dreamcast/homing_sprites.inc"
#define HOMING_TEXTURE(out, id) ((out)[0]=(id))

static s32 func_01E02700_c509(s32 arg0, s32 code) {
    Scene_c509_01E02700 *g = (Scene_c509_01E02700 *)arg0;
    extern u8 *func_00207500(void);
    extern void func_00195108(void *, s32);
    extern void func_00103890(void *);
    extern void func_001038D0(void *);
    extern s32 func_001039A0(void *obj);
    extern s32 func_00103260(s32 *out, s32 id);
    extern s32 func_001F53A0(void);
    extern s32 func_001F5380(void);
    extern void func_001F53B0(s32, void *);
    extern s32 func_001F53C0(s32 what, s32 unit, void *out);
    extern s32 func_00104520(s32, s32);
    extern s32 func_00103470(u8 *, u8, s32);
    extern s32 func_0019A5C8(void);
    Vec4f v;
    s32 tx[4];
    f32 m[16];
    Vec4f d;
    s32 ang[4];
    u8 r;
    u8 gr;
    s32 n;
    u8 b;
    s32 i;
    s32 j;
    s32 k;
    s32 ot;
    s32 t;

    ot = 0; /* The native recorder owns draw ordering. */
    if (code >= 0) {
        func_00195108(g, 0x1610);
        func_00103890(&g->cam[0]);
        func_00103890(&g->cam[1]);
        func_00103890(&g->cam[2]);
        func_00103890(&g->c0);
        g->t = 0;
        g->timer = 0xB4;
        g->flags = 0;
        g->cnt = 4;
        n = -(code & 0xFFFF);
        if (code >> 16) {
            g->mode = 1;
        } else {
            g->mode = 0;
        }
        g->cx = func_001F53A0() & 0xFF;
        g->cz = func_001F53A0() >> 8;
        if (n >= 0) {
            r = 0x60;
            gr = 0xB0;
            b = 0x70;
        } else {
            r = 0xB0;
            gr = 0x50;
            b = 0x60;
        }
        g->pos.x = g->pos.y = g->pos.z = g->pos.w = 0;
        HOMING_TEXTURE(tx, 0);
        for (i = 0; i < 3; i++) {
            g->emA[i].tex = tx[0];
            g->emA[i].flags = 7;
            g->emA[i].cx = 0.0f;
            g->emA[i].cy = 15.0f;
            g->emA[i].cz = 0.0f;
            g->emA[i].w1C = 0;
            g->emA[i].uv[0] = 0;
            g->emA[i].uv[1] = 0;
            g->emA[i].uv[4] = 0;
            g->emA[i].uv[5] = 0;
            g->emA[i].uv[2] = 0x20;
            g->emA[i].uv[3] = 0x20;
            g->emA[i].uv[6] = 0x80;
            g->emA[i].uv[7] = 0x40;
            g->emA[i].size = 20.0f;
            g->emA[i].count = 8;
            g->emA[i].step = 3;
            g->emA[i].h13C = 1;
            g->emA[i].h140 = 8;
            g->emA[i].h136 = 10;
            g->emA[i].h138 = 10;
            g->emA[i].c[2] = 0x80;
            g->emA[i].c[1] = 0x80;
            g->emA[i].c[0] = 0x80;
            g->emA[i].c[3] = 0x60;
            for (j = 0; j < g->emA[i].count; j++) {
                g->emA[i].pts[j].x = g->emA[i].cx + (f32)(func_0019A5C8() % 20 - 10);
                g->emA[i].pts[j].y = g->emA[i].cy + (f32)(func_0019A5C8() % 16 - 4);
                g->emA[i].pts[j].z = g->emA[i].cz;
                g->emA[i].pts[j].life = -g->emA[i].step * j;
                g->emA[i].pts[j].pad = 0;
                g->emA[i].h13E = g->emA[i].h140 - 1;
            }
        }
        HOMING_TEXTURE(tx, 0xF);
        for (i = 0; i < 3; i++) {
            g->emB[i].tex = tx[0];
            g->emB[i].flags = 0x485;
            g->emB[i].cx = 0.0f;
            g->emB[i].cy = 20.0f;
            g->emB[i].cz = 0.0f;
            g->emB[i].w1C = 0;
            g->emB[i].uv[0] = 0xF0;
            g->emB[i].uv[1] = 0;
            g->emB[i].uv[4] = 0xF0;
            g->emB[i].uv[5] = 0;
            g->emB[i].uv[2] = 0x10;
            g->emB[i].uv[3] = 0x10;
            g->emB[i].uv[6] = 0x100;
            g->emB[i].uv[7] = 0x100;
            g->emB[i].size = 10.0f;
            g->emB[i].count = 8;
            g->emB[i].step = 3;
            g->emB[i].h13C = 1;
            g->emB[i].h140 = 8;
            g->emB[i].h136 = 0x1E;
            g->emB[i].h138 = 0x1E;
            g->emB[i].c[2] = 0x80;
            g->emB[i].c[1] = 0x80;
            g->emB[i].c[0] = 0x80;
            g->emB[i].c[3] = 0x60;
            for (j = 0; j < g->emB[i].count; j++) {
                g->emB[i].pts[j].x = g->emB[i].cx + (f32)(func_0019A5C8() % 20 - 10);
                g->emB[i].pts[j].y = g->emB[i].cy + (f32)(func_0019A5C8() % 16 - 4);
                g->emB[i].pts[j].z = g->emB[i].cz;
                g->emB[i].pts[j].life = -g->emB[i].step * j;
                g->emB[i].pts[j].pad = 0;
                g->emB[i].h13E = g->emB[i].h140 - 1;
            }
        }
        g->num.flags = 0x40200;
        g->num.tex = tx[0];
        g->num.uv[0] = 0;
        g->num.uv[1] = 0;
        g->num.uv[2] = 0xA;
        g->num.uv[3] = 0x10;
        g->num.uv[4] = 0;
        g->num.uv[5] = 8;
        g->num.uv[6] = 0x100;
        g->num.uv[7] = 0x100;
        g->num.c[2] = r;
        g->num.c[1] = gr;
        g->num.c[0] = b;
        g->num.c[3] = 0x80;
        func_01E01540_c509((Num_c508_01E013C0 *)&g->num, 0x1E, 0x30, n);
        HOMING_TEXTURE(tx, 7);
        g->spr.flags = 0x801;
        g->spr.uv[0] = 0;
        g->spr.uv[1] = 0;
        g->spr.uv[2] = 0x40;
        g->spr.uv[3] = 0x40;
        g->spr.uv[4] = 0;
        g->spr.uv[5] = 0;
        g->spr.uv[6] = 0x80;
        g->spr.uv[7] = 0x40;
        g->spr.size = 1.0f;
        g->spr.c[2] = 0x80;
        g->spr.c[1] = 0x80;
        g->spr.c[0] = 0x80;
        g->spr.c[3] = 0x80;
        g->spr.h48 = 0;
        g->spr.h4A = 0;
        g->spr.h4C = 0;
        g->spr.h4E = 1;
        g->spr.h50 = 0;
        g->spr.h52 = 0x3E7;
        t = tx[0];
        g->part.x = g->part.y = g->part.z = 0.0f;
        g->part.scale = 5.0f;
        g->part.tex = t;
        g->part.c[2] = 0x80;
        g->part.c[1] = 0x80;
        g->part.c[0] = 0x80;
        g->part.c[3] = 0x80;
        HOMING_TEXTURE(tx, 1);
        for (i = 0; i < 3; i++) {
            g->emC[i].flags = 0x40000001;
            g->emC[i].tex = tx[0];
            g->emC[i].cx = 0.0f;
            g->emC[i].cy = 0.0f;
            g->emC[i].cz = 0.0f;
            g->emC[i].w1C = 0;
            g->emC[i].uv[0] = 0;
            g->emC[i].uv[1] = 0;
            g->emC[i].uv[2] = 0x18;
            g->emC[i].uv[3] = 0x20;
            g->emC[i].uv[4] = 0;
            g->emC[i].uv[5] = 0;
            g->emC[i].uv[6] = 0x80;
            g->emC[i].uv[7] = 0x40;
            g->emC[i].size = 20.0f;
            g->emC[i].count = 8;
            g->emC[i].step = 1;
            g->emC[i].h13C = 1;
            g->emC[i].h140 = 10;
            g->emC[i].c[2] = 0x80;
            g->emC[i].c[1] = 0x80;
            g->emC[i].c[0] = 0x80;
            g->emC[i].c[3] = 0x20;
            g->emC[i].h132 = 0;
            for (j = 0; j < g->emC[i].count; j++) {
                g->emC[i].pts[j].x = g->emC[i].cx + (f32)(func_0019A5C8() % 20 - 10);
                g->emC[i].pts[j].y = g->emC[i].cy + (f32)(func_0019A5C8() % 16 - 4);
                g->emC[i].pts[j].z = g->emC[i].cz;
                g->emC[i].pts[j].life = -g->emC[i].step * j;
                g->emC[i].pts[j].pad = 0;
                g->emC[i].h13E = g->emC[i].h140 - 1;
            }
        }
        func_001F53B0(2, &g->c0.pos);
        g->ptrs[0] = g->buf[0];
        g->ptrs[1] = g->buf[1];
        g->ptrs[2] = g->buf[2];
        func_001E10F0(g->cx, g->cz, 0, &g->cam[0].pos);
        func_001E10F0(g->cx, g->cz, 0, &g->cam[1].pos);
        func_001E10F0(g->cx, g->cz, 0, &g->cam[2].pos);
        func_001F53C0(1, func_001F5380(), &g->tp[0]);
        func_001F53C0(1, func_001F5380(), &g->tp[1]);
        func_001F53C0(1, func_001F5380(), &g->tp[2]);
        g->radius = 30.0f;
        d.x = g->tp[0].x - g->cam[0].pos.x;
        d.z = g->tp[0].z - g->cam[0].pos.z;
        d.y = d.w = 0.0f;
        func_00103A30((f32 *)&d, ang);
        g->vel[0].x = 0.0f;
        g->vel[0].y = 12.0f;
        g->vel[0].z = 0.0f;
        g->vel[1].x = 8.4853f;
        g->vel[1].y = 8.4853f;
        g->vel[1].z = 0.0f;
        g->vel[2].x = -8.4853f;
        g->vel[2].y = 8.4853f;
        g->vel[2].z = 0.0f;
        func_0020C750(m, &g->vel[0], ang[1]);
        func_0020CDD0(&d, m, &g->vel[1]);
        g->vel[1].x = d.x;
        g->vel[1].y = d.y;
        g->vel[1].z = d.z;
        func_0020CDD0(&d, m, &g->vel[2]);
        g->vel[2].x = d.x;
        g->vel[2].y = d.y;
        g->vel[2].z = d.z;
        for (i = 0; i < 3; i++) {
            g->trail[i].f80 = 0;
            g->trail[i].c[2] = 0x80;
            g->trail[i].c[1] = 0x70;
            g->trail[i].c[0] = 0x50;
            g->trail[i].c[3] = 0x40;
            for (k = 0; k < 8; k++) {
                g->trail[i].hist[k].x = g->cam[i].pos.x;
                g->trail[i].hist[k].y = g->cam[i].pos.y;
                g->trail[i].hist[k].z = g->cam[i].pos.z;
            }
            g->trail[i].n = 0;
            g->trail[i].width = 500.0f;
        }
        return 0;
    }
    for (i = 0; i < 3; i++) {
        func_001F53C0(1, func_001F5380(), &g->tp[i]);
        if (!func_00104520(g->flags, i + 10)) {
            if (g->t < 5) {
                g->cam[i].pos.x += g->vel[i].x;
                g->cam[i].pos.y += g->vel[i].y;
                g->cam[i].pos.z += g->vel[i].z;
            } else {
                func_00103EC0((f32 *)&g->cam[i].pos, (f32 *)&g->tp[i], (f32 *)&g->vel[i], 0xA00);
            }
            g->trail[i].pos.x = g->tp[i].x + g->cam[i].pos.x;
            g->trail[i].pos.y = g->tp[i].y + g->cam[i].pos.y;
            g->trail[i].pos.z = g->tp[i].z + g->cam[i].pos.z;
            g->trail[i].pos.w = 0.0f;
        }
        func_001039A0(&g->cam[i]);
        g->emC[i].h132 = (func_001037C0((u8 *)g, (s32)&g->trail[i], (s32)&g->trail[i].hist[1]) * 360) >> 16;
    }
    func_001038D0(g);
    if (func_00104520(g->flags, 0x1F)) {
        return 8;
    }
    if (func_00104520(g->flags, 0)) {
        if (g->cnt != 0) {
            g->cnt--;
        } else {
            g->flags |= 0x1C00;
        }
    }
    if (g->mode == 0) {
        if (func_00104520(g->flags, 0)) {
            func_01E01740_c509(ot, (Num_c508_01E015C0 *)&g->num, (Pos_c508_01E015C0 *)&g->pos);
        }
    }
    for (i = 0; i < 3; i++) {
        if (func_0020D100((f32 *)&g->trail[i].pos, (f32 *)&g->cam[i].pos) < g->radius) {
            g->flags |= 1 << (i + 10);
            if (g->mode == 1 && !func_00104520(g->flags, 0x1F)) {
                g->flags |= 0x80000000;
                return 8;
            }
        }
        if (!func_00104520(g->flags, 0x1F)) {
            if (func_00104520(g->flags, i + 10)) {
                v.x = v.y = v.z = 0.0f;
                homing_particles(&g->emA[i],g->cam[i].pad30,&v);
                func_00103470(&g->emA[i].c[3], 0, 8);
                v.x = v.y = v.z = 1.01f;
                homing_particles(&g->emB[i],g->cam[i].pad30,&v);
                if (!func_00103470(&g->emB[i].c[3], 0, 2)) {
                    return 8;
                }
            } else {
                v.x = v.y = v.z = 0.0f;
                homing_particles(&g->emC[0],g->cam[i].pad30,&v);
                homing_hit(&g->spr,&g->part,g->cam[i].pad30);
            }
        }
        func_01E01EE0_c509((Trail_c509_01E01EE0 *)&g->trail[i], (u8 *)g, (Vec_c509_01E01EE0 *)&g->cam[i].pos,
                           (Vec_c509_01E01EE0 *)g->ptrs[i]);
    }
    if (g->mode == 0 && !func_00104520(g->flags, 0)) {
        if (func_00104520(g->flags, 10) || func_00104520(g->flags, 11) || func_00104520(g->flags, 12)) {
            g->flags |= 1;
            return 2;
        }
    }
    g->t++;
    if (--g->timer <= 0) {
        return 8;
    }
    return 0;
}
