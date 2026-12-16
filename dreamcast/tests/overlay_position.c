/* Compare the implicit-W SH4ZAM path to full homogeneous transforms,
 * including the public controller's packed coordinates and untouched flags. */
#include "common.h"
#include "dreamcast/geom_transform.h"
#include "dreamcast/projected_xyz.h"
#define equal(a,b,n) (__builtin_memcmp((a),(b),(n))==0)

static volatile unsigned cases, failures;
#define CHECK(x) do { ++cases; if(!(x)) ++failures; } while(0)

static float view[16];
void RhView_GetWorldScreenMatrix(void *out) { memcpy(out,view,sizeof view); }

static void project(float *src, int implicit) {
    float got_w=-5, want_w=-5;
    unsigned char got[12], want[12];
    memset(got,0xa5,sizeof got);
    memset(want,0xa5,sizeof want);
    float v[4]={src[0],src[1],src[2],1};
    RhGeom_MulMatrixVector(v,view,v);
    float q=1.f/v[3], x=v[0]*q, y=v[1]*q, z=v[2]*q;
    int ok=x>=0 && x<=4095 && y>=0 && y<=4095 && z>=1 && z<=16777215;
    if(ok) {
        dotr_store_projected_xyz(want+2,(int)(16*x),(int)(16*y),(int)z);
        want_w=v[3];
    }
    CHECK(Ex3d_RotTransPers(src,implicit ? NULL : view,got+2,&got_w)==ok);
    CHECK(equal(got,want,sizeof got) && equal(&got_w,&want_w,4));
}

__attribute__((noinline)) int points_result(void) { return failures!=0; }
int main(void) {
    dotr_geom_transform_points(NULL,NULL,NULL,0);
    unsigned state=17;
    for(int n=0;n<512;++n) {
        for(int j=0;j<16;j++) {
            state=1664525u*state+1013904223u;
            view[j]=(int)(state>>16)*0x1p-16f-.5f;
        }
        view[12]=2048; view[13]=1024; view[14]=65536; view[15]=1;
        float src[4][4],expected[4][4];
        for(int i=0;i<4;i++) {
            for(int j=0;j<3;j++) {
                state=1664525u*state+1013904223u;
                src[i][j]=(int)(state>>16)*0x1p-12f-8.f;
            }
            src[i][3]=1;
        }
        dotr_geom_transform_batch(expected,view,src,4);
        for(int i=0;i<4;i++) {
            src[i][3]=-123;
            project(src[i],i&1);
        }
        _Alignas(16) unsigned char m[68],buf[68];
        int a=n&3, b=(n>>2)&3;
        memcpy(m+a,view,64);
        memcpy(buf+b,src,64);
        dotr_geom_transform_points(buf+b,m+a,buf+b,4);
        CHECK(equal(buf+b,expected,64));
    }
    return points_result();
}
