/* Compile twice: execute the recovered packet producer and the typed
 * member entry against the same resident matrix, trig and color inputs. */
#include "mod/b540.c"
#include "b540_spot_sample.h"
#ifndef DOTR_B540_NATIVE_SPOT
struct sample reference[36][3];
unsigned triangles, oracle_errors;
s32 LkCheckFlag(s32 flags,s32 bit) { return (flags>>bit)&1; }
s32 ExAssignAlpha(void *p,s64 a) {
    (void)p; oracle_errors+=a!=(((s64)0x80<<32)|0x48); return 0;
}
void ExSortPrim(void *p,s32 ot,s32 key) {
    if(ot!=7 || key!=0 || triangles>=36) { ++oracle_errors; return; }
    const Pkt_b540_01E00250 *pk=p;
    for(unsigned j=0;j<3;++j) {
        const Vtx_b540_01E00250 *v=&pk->v[j];
        reference[triangles][j]=(struct sample){v->xyz.x,v->xyz.y,v->xyz.z,v->r,v->g,v->b,v->a};
    }
    ++triangles;
}
#define STEP original_spot
#else
#define STEP native_spot
#endif
int STEP(float m[16], unsigned gain) {
    Cam_b540_01E00250 cam;
    __builtin_memcpy(cam.view,m,sizeof(cam.view));
    Disc_b540_01E00250 d={.flags=0x80000,.r=128,.g=64,.b=64,.a=gain,.radius=30,.count=36};
    return func_01E00250_b540(7,&d,&cam);
}
