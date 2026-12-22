/* Native camera and scalar provider. Retain the old packet and double
 * checks for a separately compiled reference, never the game link. */
#include "common.h"

extern f32 D_00325DF0, D_00325DF4, D_00325DF8, D_00325DFC;
static volatile unsigned checks, failures;
#define CHECK(x) do { ++checks; if (!(x)) ++failures; } while (0)

#ifndef DOTR_DREAMCAST_GAME
typedef union { u32 u[24]; f32 f[24]; } Packet;
static _Alignas(16) Packet pkt;
static f32 colors[3][4] = {{99,1,2,3}, {77,3,5,7}, {55,11,13,17}};
static f32 dirs[3][4] = {{1,2,4,88}, {2,1,5,66}, {7,3,1,44}};
#endif

__attribute__((noinline)) int scratch_result(void) { return failures != 0; }

int main(void) {
#ifdef DOTR_DREAMCAST_GAME
    CHECK(dotr_depth_float(0x1000001ULL) == 0x1p24f);
    CHECK(dotr_depth_float(~0ULL) == 0x1p64f);
    CHECK(dotr_f2i_sat(0x1p31f) == 0x7fffffff);
    CHECK(dotr_f2u_sat(-1.0f) == 0);
    CHECK(dotr_sqrtf(4.0f) == 2.0f);
#else
    s32 p = (s32)&pkt;
    /* Call the game's double arithmetic, not the host math library. Compare
       packed bits so a wrong NaN payload or signed zero can't pass. */
    fp_union_d pinf={.value_raw=0x7ff0000000000000ULL}, result;
    const u64 qnan=0x7ff8000000000000ULL;
#define PACKED(expr, bits) do { result.value=(expr); CHECK(result.value_raw==(bits)); } while (0)
    PACKED(func_001A2918(1.5,-2.5),0xc00e000000000000ULL);
    PACKED(func_001A2918(0.0,-2.5),0x8000000000000000ULL);
    PACKED(func_001A2918(pinf.value,-2.5),0xfff0000000000000ULL);
    PACKED(func_001A2918(pinf.value,0.0),qnan);
    PACKED(func_001A2918(0.0,pinf.value),qnan);
    PACKED(func_001A2858(pinf.value,-pinf.value),qnan);
    PACKED(func_001A28B0(pinf.value,pinf.value),qnan);
    PACKED(func_001A2BC8(0.0,0.0),qnan);
    PACKED(func_001A2BC8(pinf.value,pinf.value),qnan);
    PACKED(func_001A2BC8(3.0,2.0),0x3ff8000000000000ULL);
#undef PACKED
#endif
    /* Look through the real camera stack. Clip a triangle wholly outside
       each of the six planes, then one crossing the right edge at x=5. */
    RhView_SetScreen(10,0,0,0,0);
    RhView_SetClipZ(1,10);
    Ex3d_InitClipPlane();
    const s32 offsets[8][3]={{0,0,0},{-20,0,0},{20,0,0},{0,-20,0},
                             {0,20,0},{0,0,-5},{0,0,6},{0,0,0}};
    for (int i=0; i<8; ++i) {
        _Alignas(16) f32 v[8][12]={{0}}, clipped[8][12]={{0}};
        for (int j=0; j<3; ++j) {
            v[j][0]=offsets[i][0]+(j==1 ? (i==7 ? 10 : 1) : 0);
            v[j][1]=offsets[i][1]+(j==2);
            v[j][2]=5+offsets[i][2];
            v[j][3]=1;
        }
        int n=Ex3d_ViewClip(3,v,0,(s32)clipped,0);
        CHECK(n==(i==7 ? 4 : i==0 ? 3 : 0));
        if (i==7) {
            int edge=0;
            for (int j=0; j<n; ++j) edge+=v[j][0]==5 && v[j][2]==5;
            CHECK(edge==2);
        }
    }
#ifndef DOTR_DREAMCAST_GAME
    /* Cold BSS, and no reset or packet output on an invalid light. */
    CHECK(vu1DrawMethod == 0);
    CHECK(RhVu1Mac_SetFogOnOff(&pkt, 1, 1) == pkt.u+8);
    for (unsigned i=4; i<8; ++i) CHECK(pkt.u[i] == 0);
    for (unsigned i=0; i<24; ++i) pkt.u[i] = 0x91919191u;
    CHECK(RhVu1Mac_SetStraightLightToVu1_Ex(p, colors[0], NULL, 0) == p);
    for (unsigned i=0; i<24; ++i) CHECK(pkt.u[i] == 0x91919191u);

    for (int i=2; i>=0; --i)
        CHECK(RhVu1Mac_SetStraightLightToVu1_Ex(0,colors[i],dirs[i],i) == 0);
    CHECK(RhVu1Mac_SetStraightLightToVu1_Ex(p,NULL,NULL,3) == p+80);
    CHECK(pkt.u[0] == 0x10000004 && pkt.u[1] == 0 && pkt.u[2] == 0 && pkt.u[3] == 0x6c04003f);
    for (unsigned c=0; c<4; ++c) {
        for (unsigned r=0; r<4; ++r) {
            f32 expect=0;
            if (r<3 && c<3)
                for (unsigned i=0; i<3; ++i) expect+=colors[i][1+r]*dirs[i][c];
            CHECK(pkt.f[4+4*c+r] == expect);
        }
    }
    CHECK(pkt.u[20] == 0x91919191u);
    CHECK(RhVu1Mac_SetStraightLightToVu1_Ex(0,NULL,NULL,-1) == 0);
    CHECK(RhVu1Mac_SetStraightLightToVu1_Ex(p,NULL,NULL,3) == p+80);
    for (unsigned i=4; i<20; ++i) CHECK(pkt.u[i] == 0);

    /* Divergent ranges and nonzero near values distinguish both coefficient
       pairs. Toggle all four combinations without re-submitting parameters. */
    CHECK(RhVu1Mac_SetFogParameterEx(&pkt, 2,17,4,9) == pkt.u+8);
    CHECK(pkt.f[4] == 51 && pkt.f[5] == 204 && pkt.f[6] == 17 && pkt.f[7] == 289);
    CHECK(D_00325DF0 == 2 && D_00325DF4 == 17 && D_00325DF8 == 4 && D_00325DFC == 9);
    for (unsigned i=0; i<4; ++i) {
        CHECK(RhVu1Mac_SetFogOnOff(&pkt,i&1,i&2) == pkt.u+8);
        CHECK(pkt.u[0] == 0x10000001 && pkt.u[1] == 0 && pkt.u[2] == 0x10000000 && pkt.u[3] == 0x6c014053);
        CHECK(pkt.f[4] == (i&2 ? 51 : 0) && pkt.f[5] == (i&2 ? 204 : 0));
        CHECK(pkt.f[6] == (i&1 ? 17 : 0) && pkt.f[7] == (i&1 ? 289 : 255));
    }
    CHECK(RhVu1Mac_ChangeDrawMethod(&pkt,0x60) == pkt.u+8 && vu1DrawMethod == 0x60 && pkt.u[4] == 0x274);
    CHECK(RhVu1Mac_ChangeDrawMethod(&pkt,0x20) == pkt.u+8 && vu1DrawMethod == 0x20 && pkt.u[4] == 0x1a4);
#endif
    return scratch_result();
}
