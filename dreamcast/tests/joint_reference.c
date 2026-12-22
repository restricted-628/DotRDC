#include "common.h"
#include "reference_bodies.inc"

Obj_0031ABB0 *modelSlots[84];
static _Alignas(16) u8 model[0x220];
static unsigned lookups;
static volatile unsigned checks, failures;
static void check(int ok) { ++checks; failures += !ok; }
DotrEffectState dotrEffectState;
static Scene_b537_01E01BA0 scene;
static unsigned spawns;
static unsigned positions, colours, random_calls;
static int testing_children;
s32 func_0019A5C8(void) { ++random_calls; return 0; }
s32 OBJ_RGB_IN(void *dst, s8 r, s8 g, s8 b) {
    u8 *p=dst;
    ++colours; p[0]=r; p[1]=g; p[2]=b; return 0;
}
s32 SzModel_GetPos(s32 model_id, void *dst) {
    Vec4f *v=dst;
    check(model_id==((positions++%2)==0 ? 82 : 83));
    *v=(Vec4f){0,0,model_id==82?320:0,1};
    return 1;
}
/* Stop at the actual spawn boundary; no child effect is simulated here. */
void b537_01E01820(void) {}
s32 b537_01E021C0(Scene_b537_01E013B0 *s, void *child, s32 arg) {
    check((void *)s==(void *)&scene && child==b537_01E01820 && arg==0);
    check(s->side==(s16)(spawns%2) && s->x==3 && s->y==13 && s->z==-3);
    ++spawns;
    return 1;
}
s32 SzDuel_GetUnitModelID(s32 side,s32 unit) {
    ++lookups;
    check(side==2 && (unit==9 || unit==10));
    return unit==10 ? 83 : testing_children ? 82 : -1;
}
static int read_ref(int unit, int ref, Vec4f *v) {
    return func_001F5620(unit,ref,DOTR_REF_DEST(v));
}
__attribute__((noinline)) int dotr_ref_result(void) { return failures!=0; }
int main(void) {
    struct { u32 guard0; Vec4f v; u32 guard1; } out = {0x789abcde, {2,3,4,5}, 0x23456789};
    const Vec4f identity={0,0,0,1};
    check(!read_ref(-1,0,&out.v) && !__builtin_memcmp(&out.v,&identity,16));
    check(!read_ref(0x300,0,&out.v) && !read_ref(0x20b,0,&out.v) && !lookups);
    check(!read_ref(0x209,0,&out.v) && !read_ref(0x20a,0,&out.v));
    modelSlots[83]=(void *)model;
    for (int j=0;j<8;++j) {
        Vec4f p={j,j*4,-j,17-j};
        __builtin_memcpy(model+0xa0+j*16,&p,16);
        check(!read_ref(0x20a,j,&out.v));
        model[0x20c]=0x20;
        check(!read_ref(0x20a,j,&out.v));
        model[0x1b0+2*j+1]=0x80;
        model[0x1f2]=0x80;
        check(!read_ref(0x20a,j,&out.v) && !__builtin_memcmp(&out.v,&identity,16));
        model[0x1f2]=0;
        check(read_ref(0x20a,j,&out.v) && !__builtin_memcmp(&out.v,&p,16));
        check(out.guard0==0x789abcde && out.guard1==0x23456789);
        model[0x20c]=0;
    }
    model[0x20c]=0x20;
    check(!read_ref(0x20a,-1,&out.v) && !read_ref(0x20a,8,&out.v));
    out.v.x=123;
    check(!SzModel_GetRef(84,0,&out.v) && !SzModel_GetRef(-1,0,&out.v) && out.v.x==123);
    u8 point[8]={0};
    effectSource=0x20a; effectTarget=0x209;
    ShFx_AdjustPoint(point,&out.v);
    check(out.v.x==123);
    point[5]=1; point[6]=3;
    ShFx_AdjustPoint(point,&out.v);
    check(out.v.x==3 && out.v.y==12 && out.v.z==-3 && out.v.w==14);
    point[5]=2;
    ShFx_AdjustPoint(point,&out.v);
    check(!__builtin_memcmp(&out.v,&identity,16));
    scene.model[0]=3; scene.model[1]=4; scene.timer=0x85;
    for(int tick=0x86;tick<=0x94;++tick) {
        unsigned expected=spawns+((tick>=0x87 && tick<0x94)?2:0);
        DOTR_SCENE_STEP(func_01E013B0_b537,&scene);
        check(scene.timer==tick && spawns==expected);
    }
    check(spawns==26 && out.guard0==0x789abcde && out.guard1==0x23456789);
    /* Use both real child bodies, at opposite ends of the manager's array.
     * An inactive matching slot and an active unrelated slot must not tick. */
    scene.node[0].fn=func_01E014C0_b537; scene.node[0].used=1;
    scene.node[1].fn=func_01E014C0_b537;
    scene.node[2].used=2;
    scene.node[149].fn=func_01E01820_b537; scene.node[149].used=1;
    scene.ang=1;
    testing_children=1;
    update_children(&scene);
    Fx_b537_01E014C0 *dark=(void *)&scene.node[0];
    Fx_b537_01E01820 *light=(void *)&scene.node[149];
    check(positions==4 && colours==2 && random_calls==9);
    check(dark->tick==1 && dark->mode==2 && dark->z==2 && dark->col[0]==0x50);
    check(light->tick==1 && light->mode==2 && light->z==5 && light->col[0]==0xa0);
    check(dark->col[3]==16 && light->col[3]==16);
    update_children(&scene);
    check(positions==8 && colours==2 && random_calls==9);
    check(dark->tick==2 && dark->z==4 && dark->f38==6);
    check(light->tick==2 && light->z==7 && light->f38==6);
    check(dark->col[3]==32 && light->col[3]==32);
    check(((Fx_b537_01E014C0 *)(void *)&scene.node[1])->tick==0);
    check(((Fx_b537_01E01820 *)(void *)&scene.node[2])->tick==0);
    return dotr_ref_result();
}
