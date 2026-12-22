/* Link with the three production module translation units. Test doubles only:
 * the six tagged points per module aren't retail geometry; depths are input
 * from a projection witness, not a model of the renderer. */
#include "marker_types.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef NDEBUG
#error "The marker witness needs assertions enabled"
#endif

Tri_c606_01E00080 D_01E00380_c606, D_01E00380_c607, D_01E00380_c608;
static const f32 depths[] = {1.25f, 98.75f, 20.5f, 8.0f, 6.0f, 5.5f};
static dotr_marker_state *state;
static int source, tick, clipped, projections[6], nproj, submissions[2], nsub;
static int phase;
static void *world, *rotation, *target;

s32 func_00207500(void) { assert(phase++ == 0); return 771; }
void func_001F53B0(s32 which, void *out) {
    assert(phase++ == 1 && which == 0);
    target = out;
}
void func_0020EB40(void *out) { assert(phase++ == 2); world = out; }
void func_0020C940(void *r, void *scale, void *angles, void *pos) {
    assert(phase++ == 3 && !scale && angles == state && pos == target);
    assert(state->w4 == 0x800 * tick && !state->w0 && !state->w8 && !state->wC);
    rotation = r;
}
void func_0020BC00(void *a, void *b) {
    assert(phase++ == 4 && a == world && b == rotation && a != b);
}
s32 func_002086D0(void *packet, s64 value) {
    u16 hdr[2]; u32 pad; u64 regs;
    memcpy(hdr, packet, 4);
    memcpy(&pad, (u8 *)packet + 4, 4);
    memcpy(&regs, (u8 *)packet + 8, 8);
    assert(phase++ == 5 && hdr[0] == 6 && hdr[1] == 0x13 && pad == 0);
    assert(regs == 0x414141 && value == (((s64)0x80 << 32) | 0x48));
    return 1;
}
s32 func_00205440(void *point, void *matrix, void *xyz, f32 *depth) {
    const Vec_c606_01E00080 *v = point;
    int index = (int)v->x;
    assert(phase == 6 && index >= 0 && index < 6 && nproj < 6);
    assert(v->y == source && matrix == world);
    projections[nproj++] = index;
    if (clipped & (1 << index)) return 0;
    u64 packed = (u64)(index + 10);
    memcpy(xyz, &packed, 8);
    *depth = depths[index];
    return 1;
}
void func_002075F0(void *packet, s32 ot, s32 z) {
    const u8 *v = (u8 *)packet + 16;
    assert(phase == 6 && ot == 771 && nsub < 2);
    int first = projections[nproj - 1] - 2;
    assert(first == 0 || first == 3);
    for (int i = 0; i < 3; i++, v += 16) {
        u64 xyz; f32 q;
        memcpy(&xyz, v + 8, 8); memcpy(&q, v + 4, 4);
        assert(v[0] == (i == 0 ? 0x80 : 0x20));
        assert(v[1] == (i == 1 ? 0x80 : 0x20));
        assert(v[2] == (i == 2 ? 0x80 : 0x20));
        assert(v[3] == 0x80 && q == 1.0f && xyz == (u64)(first + i + 10));
    }
    assert(z == (first == 0 ? 40 : 6)); /* mean, then truncate */
    submissions[nsub++] = first;
}

static void check(int (*step)(dotr_marker_state *, int), Tri_c606_01E00080 *points, int id) {
    dotr_marker_state s = {9, 8, 7, 6, 5};
    source = id; state = &s;
    for (int k = 0; k < 6; ++k) {
        points->v[k].x = k; points->v[k].y = id;
    }
    phase = 0;
    assert(step(&s, id) == 0 && phase == 1 && s.timer == 60);
    assert(!s.w0 && !s.w4 && !s.w8 && !s.wC);
    for (tick = 1; tick <= 60; tick++) {
        phase = nproj = nsub = 0;
        /* Sweep first/middle/last rejection and both independent triangles. */
        clipped = tick % 8 == 0 ? 0x12 : (tick % 8 == 7 ? 0 : 1 << (tick % 8 - 1));
        int result = step(&s, -1);
        assert(result == (tick == 60 ? 8 : 0) && s.timer == 60 - tick && phase == 6);
        int pi = 0, si = 0;
        for (int first = 0; first < 6; first += 3) {
            for (int i = first; i < first + 3; i++) {
                assert(pi < nproj && projections[pi++] == i);
                if (clipped & (1 << i)) break;
                if (i == first + 2) assert(si < nsub && submissions[si++] == first);
            }
        }
        assert(pi == nproj && si == nsub);
    }
    phase = 0;
    assert(step(&s, 0) == 0 && phase == 1 && !s.w4 && s.timer == 60);
}

int main(void) {
    check(dotr_c606_step, &D_01E00380_c606, 606);
    check(dotr_c607_step, &D_01E00380_c607, 607);
    check(dotr_c608_step, &D_01E00380_c608, 608);
    puts("C606/C607/C608: 180 ticks, geometry selection, clipped order, depth and lifetime PASS");
    return 0;
}
