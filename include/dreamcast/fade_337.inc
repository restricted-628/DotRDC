/* This native drawing routine is instantiated separately in each owning overlay. */
static s32 DOTR_LOCAL_FADE(void *timer, s32 tex) {
    typedef struct {
        s16 tag;
        s16 count;
        s32 pad;
        u64 regs;
    } Hdr;
    typedef struct {
        u8 r, g, b, a;
        f32 q;
        u64 x : 16;
        u64 y : 16;
        u64 z : 24;
        u64 f : 8;
    } Vtx;
    typedef struct {
        Hdr h;
        Vtx v[4];
        u8 tail[8];
    } Pkt;
    typedef struct {
        u8 cur;
        u8 pad1;
        u8 max;
        u8 pad3;
        u8 flags;
    } Obj;
    _Static_assert(sizeof(Hdr)==16 && sizeof(Vtx)==16 && sizeof(Pkt)==88, "fade packet layout");
    Obj *o = timer;
    s32 h, d;
    Pkt p __attribute__((aligned(8)));
    u8 a;
    u8 mode;
    u8 k;
    f32 w;
    f32 s;

    if (ShFx_isTimer(o) == 0) {
        return 0;
    }
#ifdef DOTR_BATTLE_NATIVE_SCENE
    (void)tex;
    dotr_mesh_begin(&p, DOTR_MESH_COLOR);
#else
    p.h.count = 0x14;
    p.h.tag = 8;
    p.h.regs = 0x41414141;
    p.h.pad = 0;
#endif
    mode = o->flags;
    switch (mode & 7) {
    case 1:
        a = func_001A23B0(128.0f / o->max * o->cur);
        break;
    case 2:
        a = ((o->max - o->cur) << 7) / o->max;
        break;
    case 4:
    default:
        a = 0x80;
        break;
    }
    if (o->cur == 1 && (mode & 0x80)) {
        o->cur = o->max;
        if (o->flags & 1) {
            o->flags = 2;
        } else {
            o->flags = 1;
        }
    }
    if (o->flags & 8) {
        a >>= 1;
    }
    p.v[0].b = p.v[1].b = p.v[2].b = p.v[3].b = 0xFF;
    p.v[0].g = p.v[1].g = p.v[2].g = p.v[3].g = 0xFF;
    p.v[0].r = p.v[1].r = p.v[2].r = p.v[3].r = 0xFF;
    p.v[0].q = p.v[1].q = p.v[2].q = p.v[3].q = 1.0f;
    p.v[0].z = p.v[1].z = p.v[2].z = p.v[3].z = 0xFFFFFF;
#ifndef DOTR_BATTLE_NATIVE_SCENE
    ExAssignAlpha(&p, 0x48);
#endif
    if (o->flags & 0x10) {
        h = o->max >> 1;
        s = h;
        s = 7168.0f / s;
        d = o->max - o->cur;
        k = (0x80 / h) * (d >> 1);
        if (h < d) {
            p.v[0].a = p.v[1].a = k;
            d = o->max >> 1;
        } else {
            p.v[0].a = p.v[1].a = 0;
        }
        p.v[2].a = p.v[3].a = 0x80;
        p.v[0].x = p.v[2].x = 0x6C00;
        p.v[1].x = p.v[3].x = 0x9400;
        w = s * d;
        p.v[0].y = p.v[1].y = func_001A23B0(32768.0f - w);
        p.v[2].y = p.v[3].y = func_001A23B0(32768.0f);
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_b_mesh_emit(&p, 0);
#else
        ExSortPrim((void *)&p, tex, 0);
#endif
        p.v[2].a = p.v[3].a = p.v[1].a;
        p.v[1].a = p.v[0].a = 0x80;
        p.v[0].y = p.v[1].y = func_001A23B0(32768.0f);
        p.v[2].y = p.v[3].y = func_001A23B0(32768.0f + w);
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_b_mesh_emit(&p, 0);
#else
        ExSortPrim((void *)&p, tex, 0);
#endif
    } else {
        p.v[0].a = p.v[1].a = p.v[2].a = p.v[3].a = a;
        if (o->flags & 0x20) {
            p.v[2].a = p.v[3].a = 0;
        }
        if (o->flags & 0x40) {
            p.v[0].a = p.v[1].a = 0;
        }
        p.v[0].x = p.v[2].x = 0x6C00;
        p.v[1].x = p.v[3].x = 0x9400;
        p.v[0].y = p.v[1].y = 0x7200;
        p.v[2].y = p.v[3].y = 0x8E00;
#ifdef DOTR_BATTLE_NATIVE_SCENE
        dotr_b_mesh_emit(&p, 0);
#else
        ExSortPrim((void *)&p, tex, 0);
#endif
    }
    return 1;
}
