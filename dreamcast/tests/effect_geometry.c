#include "common.h"

static volatile unsigned failures, cases;
static int count, visible, calls;
static f32 vertices[4][4], matrix[16], average;
static u8 packet[64];
f32 g_vec_temp[16];

/* Projection boundary: the caller's copy may be modified by the projector. */
s32 Ex3d_RotTransPersAutoCalcQ(void *input, void *work, void *m, void *p, f32 *w) {
    failures += work != g_vec_temp || m != matrix || p != packet || w != &average;
    failures += ((u32)input & 15) != 0;
    for (int i=0; i<count; ++i) for (int k=0; k<4; ++k)
        failures += ((f32 *)input)[4*i+k] != vertices[i][k];
    ((f32 *)input)[0] = 77.0f;
    if (visible) *w = 42.0f;
    ++calls;
    return visible;
}

__attribute__((noinline)) int dotr_geometry_result(void) { return failures != 0; }
int main(void) {
    for (int i=0; i<4; ++i) for (int k=0; k<4; ++k)
        vertices[i][k] = (f32)(i*12-k*3);
    for (int off=0; off<4; ++off) for (count=3; count<=4; ++count)
        for (visible=0; visible<=1; ++visible) {
            _Alignas(16) u8 storage[4][32];
            for (int i=0; i<count; ++i)
                __builtin_memcpy(storage[i]+off, vertices[i], 16);
            average = -9.0f;
            calls = 0;
            int res = count==3 ?
                GRotTransPers_3(storage[0]+off, storage[1]+off, storage[2]+off,
                                matrix, packet, &average) :
                GRotTransPers_4(storage[0]+off, storage[1]+off, storage[2]+off,
                                storage[3]+off, matrix, packet, &average);
            failures += res!=visible || calls!=1 || average!=(visible?42.0f:-9.0f);
            failures += __builtin_memcmp(storage[0]+off, vertices[0], 16)!=0;
            ++cases;
        }
    return dotr_geometry_result();
}
