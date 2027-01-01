#include "common.h"
#define DOTR_NATIVE_FIELD_GLOW
#include "dreamcast/field_glow.h"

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

static s32 func_01E00080_c501(s32 arg0, Src_b000_01E00400 *c) {
    (void)arg0;
    dotr_practice_field_glow_flash(c->r,c->g,c->b,c->a);
    return 0;
}

/* shape c501:01E001E0, 459 insns, 2 copies: draws a frame of 4 gouraud quads around an object's 4 corner points (c610:01E00120
   family: outer edge pushed out by 1/6 in x and z only), and when the object's alpha is 0xFF a second frame of
   the plain corners against corners lifted by the object's height; visibility flagged on the object (bits
   20..23), drawn when all four project */

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_c501_01E001E0;

typedef struct {
    s16 tag;
    s16 count;
    s32 pad;
    u64 regs;
    struct {
        u8 r, g, b, a;
        f32 q;
        Xyz_c501_01E001E0 p;
    } v[4];
    u8 tail[8];
} Pkt_c501_01E001E0;

typedef struct {
    u8 pad0[4];
    s32 flags;
    u8 b, g, r, a;
    f32 h;
    Vec4f pts[4];
} Frame_c501_01E001E0;

typedef struct {
    u8 pad0[0x30];
    f32 m[16];
} Cam_c501_01E001E0;

static s32 func_01E001E0_c501(s32 ot, Frame_c501_01E001E0 *o, Cam_c501_01E001E0 *cam) {
    (void)ot;
    const u8 bgra[4]={o->b,o->g,o->r,o->a};
    dotr_practice_field_glow_frame(&o->flags,bgra,o->h,o->pts,cam->m);
    return 0;
}

/* shape c501:01E00910, 165 insns, 1 copy: c501's scene manager: with a scene id (>= 0) it sets up the scene (60-frame
   countdown, grey colour, the sprite and its 24-scaled quad template, the camera view numbers); otherwise it steps
   it: from frame 8 it draws the sprite fading in by 16, grows the glow by 2 to 30 once full, fades the colour out in
   the last 8 frames; returns 2 on frame 32 and 8 when the countdown runs out. The scene comes in as `s32 arg0` cast
   to a local (puts g in s0 before ot) */

typedef struct Quad_c501_01E00910 {
    Vec4f v[4];
} Quad_c501_01E00910;

typedef struct Scene_c501_01E00910 {
    u8 pad0[0x20];
    Vec4f v20;
    u8 pad30[0x40];
    s32 w70;
    s32 w74;
    u8 col78[4];
    f32 glow;
    Vec4f quad[4];
    u8 padC0[0x40];
    u32 flags;
    s32 count;
    s32 frame;
    s32 id;
    s32 cam0;
    s32 cam1;
    u8 col[4];
} Scene_c501_01E00910;

s32 dotr_c501_scene_step(void *arg0, s32 id) {
    Scene_c501_01E00910 *g = (Scene_c501_01E00910 *)arg0;
    extern Quad_c501_01E00910 D_01E00C00_c501;
    extern s32 func_00103260();
    s32 t[4];
    Quad_c501_01E00910 q;
    s32 ot;
    s32 i;

    ot = 0;
    if (id >= 0) {
        func_00195108(g, 0x120);
        g->flags = 0;
        g->count = 60;
        g->frame = 0;
        g->id = id;
        g->col[0] = 0x80;
        g->col[1] = 0x80;
        g->col[2] = 0x80;
        g->col[3] = 0xFF;
        func_00103890(g);
        g->w70 = 0; /* Both primitives are untextured. */
        g->w74 = 0;
        g->col78[2] = 0x40;
        g->col78[1] = 0x50;
        g->col78[0] = 0x60;
        g->col78[3] = 0;
        q = D_01E00C00_c501;
        for (i = 0; i < 4; i++) {
            g->quad[i].x = 24.0f * q.v[i].x;
            g->quad[i].y = q.v[i].y;
            g->quad[i].z = 24.0f * q.v[i].z;
        }
        g->glow = 0.0f;
        /* The retail getter reads the current effect target, not a slot. */
        g->cam0 = func_001F5380() & 0xFF;
        g->cam1 = func_001F5380() >> 8;
        func_001E10F0(g->cam0, g->cam1, 0, &g->v20);
        return 0;
    }
    func_001038D0(g);
    if (g->count > 7) {
        func_01E001E0_c501(ot, (void *)&g->w70, (void *)g);
        if (g->col78[3] < 0xF0) {
            g->col78[3] += 16;
        } else {
            g->col78[3] = 0xFF;
        }
    }
    if (!func_00104520(g->flags, 0x1F)) {
        if (g->col78[3] == 0xFF) {
            if (g->glow < 30.0f) {
                g->glow += 2.0f;
            } else {
                g->glow = 30.0f;
            }
            if (g->count < 8) {
                if (!func_00103470(&g->col[3], 0, 0x20)) {
                    g->flags |= 0x80000000;
                }
                func_01E00080_c501(ot, (void *)g->col);
            }
        }
    }
    g->frame++;
    g->count--;
    if (g->frame == 32) {
        return 2;
    }
    if (g->count <= 0) {
        return 8;
    }
    return 0;
}
