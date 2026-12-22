#include "common.h"
static volatile unsigned cases, failures;
static int group;
static unsigned fail_groups;
#define CHECK(x) do { if (!(x)) { ++failures; fail_groups|=1u<<group; } } while(0)
static int closef(f32 a,f32 b) { f32 d=a-b; return d<0.0001f && d>-0.0001f; }
s32 RhBase_GetScreenSize(s32 *x,s32 *y){ *x=640; *y=448; return 1; }
s32 RhBase_GetScreenCenter(s32 *x,s32 *y){ *x=2048; *y=2048; return 1; }
s32 RhBase_GetZMinMax(s32 *x,s32 *y){ *x=1; *y=0xffffff; return 1; }
f32 RhBase_GetAspectY(s32 *p){ (void)p; return 1; }
__attribute__((noinline)) int dotr_camera_result(void){return failures!=0;}
int main(void) {
    _Alignas(16) f32 m[16],s[16],t[16],v[8]={1,2,3,1, 4,5,6,0}, o[8];
    _Alignas(16) u8 view[0x90]={0};
    const f32 scale[4]={2,3,4,1}, pos[4]={10,20,30,1};
    s32 rot[4]={0,0,0x4000,0};
    CHECK(RhGeom_Init()==1);
    for(int i=0;i<16;++i) {
        RhGeom_UnitMatrix(m); CHECK(m[i]==(i%5==0)); m[i]=42;
        RhGeom_SetMatrix(m); RhGeom_GetMatrix(t); CHECK(t[i]==42);
    }
    ++cases; ++group;
    RhGeom_UnitMatrix(s); s[0]=2; s[5]=3; s[10]=4;
    RhGeom_GetTransMatrix(t,(f32 *)pos);
    RhGeom_SetMatrix(t); RhGeom_PushMatrix(0); RhGeom_MulMatrix(0,s);
    RhGeom_MulMatrixVectorArray(o,NULL,v,2);
    CHECK(o[0]==12 && o[1]==26 && o[2]==42 && o[3]==1 && o[4]==8 && o[5]==15 && o[6]==24 && o[7]==0);
    RhGeom_PopMatrix(); RhGeom_GetMatrix(m); CHECK(!__builtin_memcmp(t,m,64));
    RhGeom_MulMatrixRev(0,(s32)s); RhGeom_MulMatrixVector(o,NULL,v);
    CHECK(o[0]==22 && o[1]==66 && o[2]==132 && o[3]==1 && RhGeom_Related==0);
    ++cases; ++group;
    RhGeom_SetMatrix(NULL);
    RhGeom_ScaleRotXYZTransMatrix(NULL,(f32 *)scale,rot,(f32 *)pos); RhGeom_GetMatrix(m);
    RhGeom_GetScaleRotXYZTransMatrix(t,(void *)scale,rot,(void *)pos);
    for(int i=0;i<16;++i) CHECK(closef(m[i],t[i]));
    RhGeom_MulMatrixVector(o,t,v); CHECK(o[0]==4 && o[1]==22 && o[2]==42 && o[3]==1);
    ++cases; ++group;
    { f32 axis[]={0,0,1,0}; RhGeom_UnitMatrix(m); RhGeom_RotVectorMatrix((s32)m,axis,0x4000);
      RhGeom_MulMatrixVector(o,m,v); CHECK(closef(o[0],-2)&&closef(o[1],1)&&closef(o[2],3)); }
    CHECK(closef(RhMath_SinI(0x2000),0.70710678f) && closef(RhMath_CosI(-0x2000),0.70710678f));
    CHECK(RhGeom_RotationInterpolate(0xff00,0x100,0.5f,0.5f)==65536);
    ++cases; ++group;
    CHECK(RhView_Init()==1); RhView_GetCurView(view); CHECK(((f32 *)view)[23]==0 && ((f32 *)view)[22]==-1);
    CHECK(RhView_Set(view)==1);
    RhView_GetWorldViewMatrix(m); RhGeom_GetMatrix(t);
    CHECK(!__builtin_memcmp(m,t,64)); RhGeom_MulMatrix(t,InvertView);
    for(int i=0;i<16;++i) CHECK(closef(t[i],i%5==0));
    ++cases; ++group;
    RhView_GetWorldScreenMatrix(m); RhView_GetViewScreenMatrix(s);
    RhView_GetWorldViewMatrix(t); RhGeom_MulMatrix(s,t);
    for(int i=0;i<16;++i) CHECK(closef(m[i],s[i]));
    ++cases; ++group;
    {f32 x,y; CHECK(RhView_PushStack()==1 && RhView_PushStack()==0);
     RhView_SetScreen(321,400,300,91,73); RhView_GetScreenCenter(&x,&y); CHECK(x==91 && y==73);
     CHECK(RhView_PopStack()==1 && RhView_PopStack()==0);
     RhView_GetScreenCenter(&x,&y); CHECK(x==320 && y==224);}
    ++cases; ++group;
    { struct {u16 n, flags; u32 pad; u64 types; u16 x,y; u32 z;} pkt={1,0,0,4,0,0,0};
      f32 point[]={20,30,100,0}, work[4], depth=-1; RhGeom_UnitMatrix(m);
      CHECK(Ex3d_RotTransPersAuto(point,work,m,&pkt,&depth)==1 && pkt.x==320 && pkt.y==480 && pkt.z==100 && depth==1);
      point[0]=-10; depth=-1; CHECK(Ex3d_RotTransPersAuto(point,work,m,&pkt,&depth)==0 && depth==-1 && RhGeom_Related==0); }
    ++cases; ++group;
    { f32 zero[]={0,0,0,1}, normal[]={0,1,0,0};
      ((f32 *)view)[17]=10; RhView_Set(view);
      _Alignas(16) u8 saved[0x90]; CHECK(RhView_PushFakeMirror(zero,normal,saved)==1);
      CHECK(closef(((f32 *)saved)[17],-10)); CHECK(RhView_PushFakeMirror(zero,normal,saved)==0);
      CHECK(RhView_PopFakeMirror(saved)==1 && viewStackIndex==0 && RhView_PopFakeMirror(saved)==0);}
    ++cases;
    return dotr_camera_result();
}
