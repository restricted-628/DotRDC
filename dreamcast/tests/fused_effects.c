/* SH simulator: exact-axis effect callers plus optional FTRV conformance. */
#include <stdint.h>
#include <string.h>
#include "dreamcast/matrix_math.h"
#include "dreamcast/model_placement.h"

extern void RhGeom_GetScaleRotXYZTransMatrix(void *, void *, void *, void *);
extern void S_I_P_IN(void *, void *, void *, void *);
extern int LkChange2D(void *, float, float);
extern int LkRotSF(void *);
extern void LkSetCoordinate(void *);
static volatile unsigned cases, failures, reads;
static const float parent[16] = {
    1,-2,3,4, 5,6,-7,8, 9,10,11,12, 13,14,15,16
};
void RhView_GetWorldScreenMatrix(void *out) {
    ++reads;
    memcpy(out,parent,64);
}
float Ex3d_GetLookVector(void *out) {
    int look[4]={16384,-81920,0,0};
    memcpy(out,look,sizeof(look));
    return 0;
}
void Ex3d_GetPointOnScreen(void *out,float x,float y) {
    float p[4]={x,y,7,1};
    memcpy(out,p,sizeof(p));
}
static void check(int ok) { ++cases; failures+=!ok; }
static int same_transform(const float *a, const float *b) {
    for (int i=0;i<16;i++)
        if (!(__builtin_fabsf(a[i]-b[i]) < 0.00004f)) return 0;
    return 1;
}
__attribute__((noinline)) int effect_result(void) { return failures!=0; }

#ifdef DOTR_TEST_FTRV
#include <sh4zam/shz_xmtrx.h>
extern void RhGeom_SetMatrix(void *);
extern void RhGeom_MulMatrixVectorArray(void *, void *, void *, int);

/* GNU sh-elf-run has no CRT here. Give the test a stack, then report
 * failures via the simulator's exit syscall, not the Dreamcast ABI. */
__asm__(".text\n.global ftrv_start\nftrv_start:\n"
        "mov.l 1f,r15\nmov.l 2f,r0\njsr @r0\nnop\n"
        "mov r0,r5\nmov #1,r4\ntrapa #34\n"
        ".align 2\n1: .long 0xf0000\n2: .long _main\n");

static void check_ftrv(void) {
    /* Exact operands, non-identity translation, directions and general W.
     * A simulator that only prints FTRV cannot pass this test. */
    float translation[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 5,-3,7,1};
    const float vectors[16]={1,2,3,1, 2,-2,4,0, 4,3,2,-1, 0,1,-1,2};
    float expected[16], actual[16];
    shz_mat4x4_t saved, after;
    memcpy(&saved,parent,sizeof saved);
    shz_xmtrx_load_4x4(&saved);
    RhGeom_SetMatrix(translation);
    dotr_multiply(expected,translation,vectors);
    memcpy(actual,vectors,sizeof actual);
    RhGeom_MulMatrixVectorArray(actual,NULL,actual,4);
    shz_xmtrx_store_4x4(&after);
    for(int i=0;i<16;i++) check(__builtin_fabsf(actual[i]-expected[i]) < 0.00004f);
    check(!memcmp(&saved,&after,sizeof saved));

    /* Quarter turns alone never take the fused XMTRX rotation branch. */
    float scale[4]={2,-.5f,1.5f}, offset[4]={5,3,8};
    for(int k=0;k<256;k++) {
        int rotation[4]={k*251+1, -k*117-21, k*63+145};
        float local[16];
        RhGeom_GetScaleRotXYZTransMatrix(local,scale,rotation,offset);
        dotr_multiply(expected,parent,local);
        memcpy(actual,parent,sizeof actual);
        dotr_apply_trs(actual,actual,scale,rotation,offset);
        shz_xmtrx_store_4x4(&after);
        check(!memcmp(&saved,&after,sizeof saved));
        for(int i=0;i<16;i++)
            check(__builtin_fabsf(actual[i]-expected[i]) < 0.00004f);
    }
}
#endif

int main(void) {
#ifdef DOTR_TEST_FTRV
    check_ftrv();
#endif
    struct { float s[4]; int r[4]; float t[4], matrix[16]; } obj={
        .s={2,-.5f,1.5f}, .t={5,3,8}
    };
    float local[16], ref[16];
    for(unsigned i=0;i<64;++i) {
        for(int j=0;j<3;++j) obj.r[j]=((i>>(2*j))&3)*16384;
        RhGeom_GetScaleRotXYZTransMatrix(local,obj.s,obj.r,obj.t);
        dotr_multiply(ref,parent,local);
        LkSetCoordinate(&obj);
        check(same_transform(obj.matrix,ref));
        S_I_P_IN(obj.matrix,obj.s,obj.r,obj.t);
        check(same_transform(obj.matrix,ref));
    }
    reads=0;
    check(!LkChange2D(&obj,11,17));
    check(reads==1 && obj.r[0]==16384 && obj.r[1]==-16384 && !obj.r[2]);
    check(obj.t[0]==11 && obj.t[1]==17 && obj.t[2]==7);
    RhGeom_GetScaleRotXYZTransMatrix(local,obj.s,obj.r,obj.t);
    dotr_multiply(ref,parent,local);
    check(same_transform(obj.matrix,ref));
    check(LkRotSF(&obj)==-81920 && reads==2 && same_transform(obj.matrix,ref));
#ifdef DOTR_TEST_FTRV
    if(cases!=150+256*17) return 2;
#endif
    return effect_result();
}
