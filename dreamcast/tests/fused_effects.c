/* SH simulator: exercise the exact-axis paths on real effect callers.
 * General FTRV transforms are covered by the software comparison separately. */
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
__attribute__((noinline)) int effect_result(void) { return failures!=0; }

int main(void) {
    struct { float s[4]; int r[4]; float t[4], matrix[16]; } obj={
        .s={2,-.5f,1.5f}, .t={5,3,8}
    };
    float local[16], ref[16];
    for(unsigned i=0;i<64;++i) {
        for(int j=0;j<3;++j) obj.r[j]=((i>>(2*j))&3)*16384;
        RhGeom_GetScaleRotXYZTransMatrix(local,obj.s,obj.r,obj.t);
        dotr_multiply(ref,parent,local);
        LkSetCoordinate(&obj);
        check(!memcmp(obj.matrix,ref,64));
        S_I_P_IN(obj.matrix,obj.s,obj.r,obj.t);
        check(!memcmp(obj.matrix,ref,64));
    }
    reads=0;
    check(!LkChange2D(&obj,11,17));
    check(reads==1 && obj.r[0]==16384 && obj.r[1]==-16384 && !obj.r[2]);
    check(obj.t[0]==11 && obj.t[1]==17 && obj.t[2]==7);
    RhGeom_GetScaleRotXYZTransMatrix(local,obj.s,obj.r,obj.t);
    dotr_multiply(ref,parent,local);
    check(!memcmp(obj.matrix,ref,64));
    check(LkRotSF(&obj)==-81920 && reads==2 && !memcmp(obj.matrix,ref,64));
    return effect_result();
}
