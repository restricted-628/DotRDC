#include "common.h"

static volatile unsigned cases, failures;
#define CHECK(x) do { if (!(x)) ++failures; } while (0)
static int near(f32 a, f32 b) {
    f32 difference=a-b;
    return difference<1e-9f && difference>-1e-9f;
}
__attribute__((noinline)) int dotr_lights_result(void) { return failures != 0; }

int main(void) {
    f32 world[16], light[16], saved[28], output[29];
    f32 scale[]={2,3,4,0}, trans[]={5,7,11,99};
    s32 rot[]={0,0,0x4000,0};
    const f32 k=1.0f/32760.0f;
    RhGeom_Init();
    RhGeom_UnitMatrix(world);
    world[0]=2; world[5]=-3; world[10]=4; world[3]=7;
    RhGeom_SetMatrix(world); RhGeomEx_SetMatrixForPointLight();
    output[28]=12345; RhGeomEx_GetMatrix(output);
    CHECK(!__builtin_memcmp(world,output,64) && output[28]==12345);
    for(int i=0;i<12;++i) CHECK(near(output[16+i],i==0||i==10?k:i==5?-k:0));
    ++cases;

    RhGeom_UnitMatrix(light); light[12]=5;
    RhGeomEx_SetMatrixForStraightLight(light); RhGeomEx_GetMatrix(saved);
    CHECK(saved[0]==37 && saved[3]==7 && saved[12]==5);
    CHECK(!__builtin_memcmp(saved+16,output+16,48));
    ++cases;

    RhGeomEx_PushMatrix(); RhGeom_SetMatrix(NULL); RhGeomEx_SetMatrixForPointLight();
    RhGeom_PushMatrix((s32)world); RhGeom_PopMatrix();
    RhGeomEx_GetMatrix(output); CHECK(output[0]==1 && near(output[21],k));
    RhGeomEx_PopMatrix(); RhGeomEx_GetMatrix(output);
    CHECK(!__builtin_memcmp(saved,output,112) && RhGeom_Related==0);
    ++cases;

    RhGeom_SetMatrix(NULL); RhGeomEx_SetMatrixForPointLight();
    RhGeomEx_ScaleRotXYZTransMatrix(scale,rot,trans); RhGeomEx_GetMatrix(output);
    CHECK(output[1]==2 && output[4]==-3 && output[10]==4 && output[15]==1);
    CHECK(output[12]==5 && output[13]==7 && output[14]==11);
    CHECK(near(output[17],k) && near(output[20],-k) && near(output[26],k));
    ++cases;

    RhGeom_SetMatrix(world); RhGeomEx_ScaleRotXYZTransMatrix(scale,NULL,NULL);
    RhGeom_GetMatrix(output); CHECK(output[3]==14);
    RhGeom_SetMatrix(world); RhGeom_ScaleRotXYZTransMatrix(NULL,scale,NULL,NULL);
    RhGeom_GetMatrix(output); CHECK(output[3]==7);
    world[0]=world[1]=world[2]=0; RhGeom_SetMatrix(world);
    RhGeomEx_SetMatrixForPointLight(); RhGeomEx_GetMatrix(output);
    for(int i=16;i<20;++i) CHECK(output[i]==0);
    ++cases;

    for(int i=0;i<128;++i) {
        world[12]=(f32)i; RhGeom_SetMatrix(world); RhGeomEx_PushMatrix();
    }
    CHECK(RhGeom_Related==128);
    for(int i=127;i>=0;--i) {
        RhGeomEx_PopMatrix(); RhGeomEx_GetMatrix(output); CHECK(output[12]==(f32)i);
    }
    CHECK(RhGeom_Related==0 && output[28]==12345);
    ++cases;
    return dotr_lights_result();
}
