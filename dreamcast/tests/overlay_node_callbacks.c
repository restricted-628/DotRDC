/* The real spawn, allocator and indirect updates; only model positions are
 * supplied by the test. No packet or visual claims. */
#ifdef DOTR_B515
#include "mod/b515.c"
typedef Scene_b515_01E01570 Scene;
#define spawn func_01E00E90_b515
#define first b515_01E01130
#define second b515_01E013C0
#define allocate b515_01E01BD0
enum {before=119,each=4};
#else
#include "mod/b595.c"
typedef Scene_b595_01E017E0 Scene;
#define spawn func_01E00E90_b595
#define first b595_01E01060
#define second b595_01E01420
#define allocate b595_01E01D50
enum {before=66,each=2};
#endif
static Scene scene;
static unsigned cases, failures;
static void check(int yes) { ++cases; failures+=!yes; }
s32 SzEffect_GetFrom(void) { return 6; }
s32 SzEffect_GetTarget(void) { return 3; }
s32 SzEffect_GetRef2(s32 id,s32 joint,void *out) {
    f32 *v=out; check(id==6); v[0]=1;v[1]=2;v[2]=3;v[3]=1; return 1;
}
s32 SzEffect_GetModelPos2(s32 id,void *out) {
    f32 *v=out; check(id==3);v[0]=11;v[1]=12;v[2]=13;v[3]=1;return 1;
}
__attribute__((noinline)) int node_result(void) { return failures!=0; }
int main(void) {
    scene.timer=before;
    spawn((void *)&scene);
    for(int i=0;i<500;++i) {
        check(!!scene.node[i].used==(i<2*each));
        if(i>=2*each) continue;
        u8 *node=(void *)&scene.node[i];
        dotr_node_fn expected=i<each?first:second;
        check(scene.node[i].fn==expected);
        if(scene.node[i].fn!=expected) continue;
        check(scene.node[i].fn(&scene,node)==0);
        check(scene.node[i].used==2 && *(s16 *)(node+0x54)==1);
#ifdef DOTR_B515
        check(*(f32 *)(node+0x48)==(i<each?35:43));
        check(node[0x60]==255 && node[0x61]==255 && node[0x62]==128);
#else
        check(*(f32 *)(node+0x48)==15);
        check(node[0x60]==(i<each?128:255) && node[0x61]==(i<each?255:128) && node[0x62]==128);
#endif
    }
    for(int i=0;i<500;++i) scene.node[i].used=1;
    check(!allocate(&scene,first,0));
    scene.node[499].used=0;
    check(allocate(&scene,second,0) && scene.node[499].fn==second && scene.node[499].used==1);
    return node_result();
}
