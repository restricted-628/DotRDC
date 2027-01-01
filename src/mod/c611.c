#include "common.h"
#include "dreamcast/c611_draw.h"
#define DOTR_C611_FRAME 1

/* shape b000:01E00100, 38 insns, 169 copies: one colour into the four vertices of a quad (q = 1.0) */

typedef struct Src_b000_01E00100 {
    u8 b, g, r, a;
} Src_b000_01E00100;

typedef struct Col_b000_01E00100 {
    u8 r, g, b, a;
    f32 q;
} Col_b000_01E00100;

typedef struct Vtx_b000_01E00100 {
    u8 pad[0x10];
    Col_b000_01E00100 c;
} Vtx_b000_01E00100;


/* static in its module (callers that include this file #define OVL_LOCAL static first) */

static void func_01E00080_c611(Vtx_b000_01E00100 *v, Src_b000_01E00100 *s) {
    v[0].c.r = s->r;
    v[0].c.g = s->g;
    v[0].c.b = s->b;
    v[0].c.a = s->a;
    v[0].c.q = 1.0f;
    v[1].c.r = s->r;
    v[1].c.g = s->g;
    v[1].c.b = s->b;
    v[1].c.a = s->a;
    v[1].c.q = 1.0f;
    v[2].c.r = s->r;
    v[2].c.g = s->g;
    v[2].c.b = s->b;
    v[2].c.a = s->a;
    v[2].c.q = 1.0f;
    v[3].c.r = s->r;
    v[3].c.g = s->g;
    v[3].c.b = s->b;
    v[3].c.a = s->a;
    v[3].c.q = 1.0f;
}

/* shape b000:01E00400, 87 insns, 46 copies: one flat-coloured full-screen quad (GS sprite packet, far z). The tag
   is written through a pointer that went through u32 (a plain &pk gets folded into $sp offsets). */

typedef struct Xyz_b000_01E00400 {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 fog : 8;
} Xyz_b000_01E00400;

typedef struct Pk_b000_01E00400 {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Xyz_b000_01E00400 v[4];
} Pk_b000_01E00400;

typedef struct Src_b000_01E00400 {
    u8 b, g, r, a;
} Src_b000_01E00400;

static inline void b000_01E00400_tag(Pk_b000_01E00400 *p, s32 size, s32 flags, u64 regs) {
    p->flags = flags;
    p->size = size;
    p->regs = regs;
    p->pad4 = 0;
}


/* shape b025:01E016F0, 509 insns, 17 copies: draws a cloud of sprite quads whose offsets follow a wave table: per point,
   amplitude from |tab[i]| / 10, x/y/z from tab[k], tab[k+1], tab[k+2] (or their absolute values, or 0, per
   flag bits), scaled by the frame count; depth-sorted unless flag 0x13 */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_b025_01E016F0;

typedef struct {
    u64 u : 14;
    u64 pad0 : 2;
    u64 v : 14;
    u64 pad1 : 34;
} UV_b025_01E016F0;

typedef struct {
    u64 uv;
    Xyz_b025_01E016F0 p;
} Vtx_b025_01E016F0;

typedef struct {
    u16 size;
    u16 flags;
    s32 pad4;
    u64 regs;
    u8 r, g, b, a;
    f32 q;
    Vtx_b025_01E016F0 v[4];
    u8 tail[0x20];
} Pk_b025_01E016F0;

typedef struct {
    void *texture;
    s32 flags;
    u8 b8, b9, bA, bB;
    s8 *tab;
    s16 u, v, w, h;
    u8 pad18[8];
    f32 size;
    f32 amp;
    s16 count;
    s16 frame;
    u8 phase;
} Wave_b025_01E016F0;

typedef struct {
    u8 pad[0x30];
    f32 view[1];
} Cam_b025_01E016F0;


/* shape c611:01E01050 (c611), 207 insns, 1 copy: the c611 scene manager: on a code (>= 0) clears the scene (0x2A0),
   sets up the slash (texture 15, rect 0x8E,0 0x22x0x40, corners = 20 x the module table, z turn -0x3000), a 256-entry
   random wave table and the wave cloud (rect 0xB0,0x40 32x32, size 3, amp 0.1), a 60-tick timer; else flickers both
   colours randomly, from tick 5 draws the flash, the wave cloud and fades them, draws the slash, returns 8 when the
   timer runs out */

typedef struct Tbl_c611_01E01050 {
    Vec4f v[4];
} Tbl_c611_01E01050;

typedef struct Sl_c611_01E01050 {
    void *texture;
    s32 flags;
    Src_b000_01E00100 color;
    f32 scale;
    s16 u, v, w, h;
    u8 pad18[8];
    Vec4f p[4];
    s32 rot[4];
} Sl_c611_01E01050;

typedef struct Scene_c611_01E01050 {
    u8 cam[0x70];
    Wave_b025_01E016F0 w;
    f32 cam2[4];
    u8 padB0[0x60];
    Sl_c611_01E01050 sl;
    Src_b000_01E00400 col;
    s32 flags;
    s32 timer;
    s32 code;
    s32 t;
    s8 tab[0x100];
    u8 pad294[0xC];
} Scene_c611_01E01050;

static s32 func_01E01050_c611(s32 arg0, s32 code) {
    Scene_c611_01E01050 *g = (Scene_c611_01E01050 *)arg0;
    extern u8 *func_00207500(void);
    extern void func_00195108(void *, s32);
    extern void func_00103890(void *);
    extern s32 func_00103260(s32 *out, s32 id);
    extern s32 func_00103920(void *object, f32 x, f32 y);
    extern Tbl_c611_01E01050 D_01E01400_c611;
    s32 tex __attribute__((aligned(16)));
    Tbl_c611_01E01050 tbl;
    s32 ot;
    s32 i;
    void *texp;

    ot = 0;
    if (code >= 0) {
        func_00195108(g, 0x2A0);
        func_00103890(g);
        func_00103890(g->cam2);
        g->flags = 0;
        g->timer = 60;
        g->code = code;
        g->t = 0;
        g->col.b = g->col.g = g->col.r = 0x80;
        g->col.a = 0xFF;
        tex = 0; /* The render bank holds both views of texture 15. */
        g->sl.flags = 0x80001;
        g->sl.u = 0x8E;
        g->sl.v = 0;
        g->sl.w = 0x22;
        g->sl.h = 0x40;
        g->sl.color.g = g->sl.color.r = 0x80;
        g->sl.color.b = 0xE0;
        g->sl.color.a = 0x80;
        texp = (void *)tex;
        tbl = D_01E01400_c611;
        g->sl.scale = 20.0f;
        g->sl.texture = texp;
        for (i = 0; i < 4; i++) {
            g->sl.p[i].x = g->sl.scale * tbl.v[i].x;
            g->sl.p[i].y = g->sl.scale * tbl.v[i].y;
            g->sl.p[i].z = g->sl.scale * tbl.v[i].z;
        }
        g->sl.rot[2] = -0x2000;
        g->sl.rot[2] = -0x3000;
        for (i = 0; i < 0x100; i++) {
            g->tab[i] = func_0019A5C8() >> 4;
        }
        g->w.texture = (void *)tex;
        g->w.tab = g->tab;
        g->w.flags = 0x20080000;
        g->w.u = 0xB0;
        g->w.v = 0x40;
        g->w.w = 0x20;
        g->w.h = 0x20;
        g->w.bA = 0x80;
        g->w.b9 = 0x80;
        g->w.b8 = 0x80;
        g->w.bB = 0x80;
        g->w.size = 3.0f;
        g->w.amp = 0.1f;
        g->w.frame = 0;
        g->w.count = 0x100;
        g->w.phase = i + 7;
        g->cam2[0] = 2.0f;
        g->cam2[2] = 1.0f;
        g->cam2[1] = 1.0f;
        return 0;
    }
    func_00103920(g, 0.0f, 0.0f);
    func_00103920(g->cam2, 80.0f, 0.0f);
    g->sl.color.r = g->w.bA = func_0019A5C8() % 255;
    g->sl.color.g = g->w.b9 = func_0019A5C8() % 255;
    g->sl.color.b = g->w.b8 = func_0019A5C8() % 255;
    dotr_c611_draw_t d = {
        .red=g->sl.color.r,.green=g->sl.color.g,.blue=g->sl.color.b,
        .table=g->w.tab,.phase=g->w.phase,.size=g->w.size,.amplitude=g->w.amp,
        .slash_view=(const u8 *)g->cam2+0x30,.wave_view=g->cam+0x30,
    };
    if (g->t >= 5) {
        d.flash=g->col.a;
        func_00103470(&g->col.a, 0, 8);
        func_00103470(&g->sl.color.a, 0, 8);
        d.frame=g->w.frame++;
        d.wave_gain=g->w.bB;
        func_00103470(&g->w.bB, 0, 8);
    }
    d.slash_gain=g->sl.color.a;
    const f32 target=-10.0f*g->sl.scale, step=4.0f*g->sl.scale;
    func_00103540(&g->sl.p[2].y,target,step);
    func_00103540(&g->sl.p[3].y,target,step);
    if(d.slash_gain) {
        f32 matrix[16];
        func_0020C630(matrix,g->sl.rot);
        for(unsigned j=0;j<4;++j) {
            func_0020CDD0(d.slash[j],matrix,&g->sl.p[j]);
            d.slash[j][3]=1;
        }
    }
    dotr_practice_c611_frame(&d);
    g->t++;
    if (--g->timer <= 0) {
        return 8;
    }
    return 0;
}

