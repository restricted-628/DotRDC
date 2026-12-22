#include "common.h"

static volatile unsigned failures,cases;
#define CHECK(x) do { if(!(x)) ++failures; } while(0)
static int near(float a,float b) { return a-b<0.0002f && b-a<0.0002f; }
__attribute__((noinline)) int dotr_facing_result(void) { return failures!=0; }
int main(void) {
    static const f32 axes[6][3]={{0,1,0},{1,0,0},{0,0,1},{0,-1,0},{-1,0,0},{0,0,-1}};
    /* Retail atan2f(+0,-1) supplies pi 0x40490fda; game divides by
     * 2*pi 0x40c90fdb then truncates, so the half turn is 0x7fff. */
    static const s32 angles[6][2]={{0,0},{16384,16384},{16384,0},{32767,0},{16384,49152},{16384,32767}};
    for(int i=0;i<6;++i) for(int off=0;off<4;++off) {
        _Alignas(16) u8 src[16],dst[68];
        s32 a[3]; f32 m[16],e[16];
        __builtin_memcpy(src+off,axes[i],12);
        __builtin_memset(dst,0x5a,sizeof(dst)); ShFx_Vec2Rot(src+off,dst+off);
        __builtin_memcpy(a,dst+off,12);
        CHECK(a[0]==angles[i][0] && a[1]==angles[i][1] && a[2]==0 && dst[off+12]==0x5a);
        ShFx_Vec2Mat(src+off,dst+off); RhGeom_GetRotXYZMatrix(e,a);
        CHECK(!__builtin_memcmp(dst+off,e,64) && dst[off+64]==0x5a);
        GVec2RotMat_Z(m,src+off);
        for(int k=0;k<3;++k) CHECK(near(m[8+k],axes[i][k]));
        ++cases;
    }
    for(int parts=0;parts<2;++parts) for(int i=0;i<4;++i) {
        u8 timer[6]={0x55,0,0,0,0x75,0xaa};
        s32 count=(s32[]){0,0x18c,-1,0x102}[i];
        if(parts) ShFx_initPartsTimer(timer+1,count,258);
        else ShFx_initTimer(timer+1,count,258,0x1ff);
        CHECK(timer[1]==(u8)count && timer[2]==2 && timer[3]==(u8)count);
        CHECK(timer[0]==0x55 && timer[4]==(parts?0x75:0xff) && timer[5]==0xaa);
        for(int tick=0;tick<(u8)count+4;++tick) {
            int fired=parts?ShFx_isPartsTimer(timer+1):ShFx_isTimer(timer+1);
            CHECK(fired==(tick>=2 && tick<2+(u8)count));
        }
        ++cases;
    }
    return dotr_facing_result();
}
