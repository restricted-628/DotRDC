/* Use the game's resident prototypes and address-to-name map. */
#include "common.h"
#include "../../dreamcast/effects/marker_types.h"
#define MARKER_PACKET(p) (p)

/* shape c606:01E00080 (c606), 182 insns, 3 copies: a spinning two-triangle marker: on start clears the angles and
   sets a 60-tick timer; each tick turns it by 0x800, builds its matrix at the point from func_001F53B0(0) and sends
   two gouraud triangles (red, green, blue corners) from the module's six points, each at its mean depth; ends with 8
   when the timer runs out. Parameters copied under opt_propagation off; the packet (with a trailing u64) and the
   depths are aligned(8), which lays the frame out like the original */


typedef struct {
    u8 r, g, b, a;
    f32 q;
} Col_c606_01E00080;

typedef struct {
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} Xyz_c606_01E00080;

typedef struct {
    Col_c606_01E00080 c;
    Xyz_c606_01E00080 p;
} Vtx_c606_01E00080;

typedef struct {
    s16 tag;
    u16 count;
    s32 pad;
    u64 regs;
    Vtx_c606_01E00080 v[3];
    u64 end;
} Pkt_c606_01E00080;

DOTR_CHECK_MARKER_PACKET(Pkt_c606_01E00080, Vtx_c606_01E00080);


#pragma opt_propagation off

s32 dotr_c606_step(Obj_c606_01E00080 *arg0, s32 arg1) {
    extern Tri_c606_01E00080 D_01E00380_c606;
    Tri_c606_01E00080 pts;
    Vec_c606_01E00080 pos;
    f32 r[16];
    f32 m[16];
    f32 d[3] __attribute__((aligned(8)));
    Pkt_c606_01E00080 pkt __attribute__((aligned(8)));
    Obj_c606_01E00080 *o;
    s32 t;
    s32 mode;

    mode = arg1;
    o = arg0;
    if (mode >= 0) {
        o->w0 = 0;
        o->w4 = 0;
        o->w8 = 0;
        o->wC = 0;
        o->timer = 60;
        return 0;
    }
    func_001F53B0(0, &pos);
    o->w4 += 0x800;
    func_0020EB40(m);
    func_0020C940(r, 0, o, &pos);
    func_0020BC00(m, r);
    dotr_practice_marker_triangles(D_01E00380_c606.v, m);
    if (--o->timer <= 0) {
        return 8;
    }
    return 0;
}

#pragma opt_propagation reset
