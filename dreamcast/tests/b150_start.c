/* Only the new scene's entry in start mode. No renderer or loader is linked. */
#include "mod/b150.c"

typedef Scene_b150_01E00080 Scene;
_Static_assert(sizeof(Scene) == 0xd560, "B150 clear extent");
static struct { u8 before[16]; Scene scene; u8 after[16]; } arena;
static Scene expected;
static u8 textures[2], drawlist;
static volatile unsigned calls, failures;
static void event(unsigned n) { failures += calls++ != n; }
u8 *ExGetMyOT(void) { event(0); return &drawlist; }
s32 SzEffect_GetFrom(void) {
    event(1);
    /* The real clear must precede unit/texture setup. */
    const volatile u8 *p = (const volatile u8 *)&arena.scene;
    for (unsigned i=0; i<sizeof(Scene); ++i) failures += p[i] != 0;
    return 0x10a;
}
s32 SzEffect_GetTarget(void) { event(2); return 0x201; }
s32 GGet_ModelPosZSign(s32 unit) { event(3); failures += unit!=0x10a; return -1; }
s32 SzText_LoadRequest(s32 category, s32 id) {
    failures += category!=5 || (u32)id>=2;
    event(4+(unsigned)id);
    return (u32)id<2 ? (s32)&textures[id] : 0;
}
s32 SzEffect_GetModelPos2(s32 unit, void *out) {
    event(6); failures += unit!=0x201 || out!=&arena.scene.tgt;
    *(Vec4f *)out=(Vec4f){7,-4,2,1};
    return 1;
}
s32 SzEffect_SetRefID2(s32 unit, s32 ref, s32 id) {
    failures += unit!=0x10a || (u32)id>1 || ref!=(id ? 0x1b : 0x1c);
    event(id ? 7 : 8); return 10+id;
}
__attribute__((noinline)) int dotr_b150_result(void) { return failures!=0; }
int main(void) {
    volatile u8 *bytes=(volatile u8 *)&arena;
    for (unsigned i=0;i<sizeof(arena);++i) bytes[i]=0xa5;
    failures += func_01E00080_b150((s32)&arena.scene, 0) != 0;
    expected.unitA=0x10a; expected.unitB=0x201; expected.obj=-1;
    expected.tex[0]=&textures[0]; expected.tex[1]=&textures[1];
    expected.tgt=(Vec4f){7,-4,2,1}; expected.m[0]=11; expected.m[1]=10;
    for(unsigned i=0;i<sizeof(Scene);++i)
        failures += ((volatile u8 *)&arena.scene)[i] != ((u8 *)&expected)[i];
    for(unsigned i=0;i<16;++i) failures += arena.before[i]!=0xa5 || arena.after[i]!=0xa5;
    return dotr_b150_result();
}
