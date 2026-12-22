/* Execute the scheduler and both pool allocators with the owner's actual
 * event lists. Only the skeleton query and trig inputs are controlled. */
#include "../../src/mod/b032.c"

extern s16 D_01E06090_b032[], D_01E060A0_b032[];
static volatile unsigned failures, refs;
static unsigned lookups, loads;
static u8 ot;
static struct { u32 before; Scene_b032_01E05550 g; u32 after; } scene;
_Static_assert(sizeof(Scene_b032_01E05550)==0x1c00, "scene clear extent");
static unsigned directions;
static struct {
    u32 before;
    Emit_b010_01E010E0 emit[2];
    Part_b010_01E010E0 part[6];
    u32 after;
} arena;
_Static_assert(sizeof(arena.part[0]) == 0x28 && sizeof(arena.emit[0]) == 0x38, "pool stride");
_Static_assert(sizeof(Tbl_b091_01E00410)==72 && sizeof(Uvs_b091_01E00410)==24 &&
    sizeof(Tab_b032_01E02820)==96 && sizeof(Tex_b035_01E00410)==24 &&
    sizeof(Tex_b532_01E00080)==24 && sizeof(W_tbl_func_01E047A0_b032)==96, "B032 constants");

s32 SzEffect_GetFrom(void) { return 9; }
s32 SzEffect_GetTarget(void) { return 12; }
u8 *ExGetMyOT(void) { return &ot; }
s32 SzEffect_GetModelRot2(s32 id, void *out) {
    failures += id!=9 || out!=&scene.g.cam;
    return 1;
}
s32 SzText_LoadRequest(s32 group, s32 id) {
    failures += loads==0 ? (group!=4 || id!=15) : (group!=5 || id!=(int)loads-1);
    ++loads; return 1;
}
s32 SzEffect_SetRefID2(s32 unit, s32 ref, s32 id) {
    failures += unit!=9 || id!=(lookups==0);
    ++lookups;
    return ref==0x36 ? 1 : (ref==0x30 ? 2 : 3);
}
s32 SzEffect_GetRef2(s32 id, s32 bone, void *out) {
    Vec4f *v = out;
    failures += id != 9 || (bone != 1 && bone != 2);
    ++refs;
    v->x = 10; v->y = bone; v->z = -10; v->w = 1;
    return 1;
}
f32 func_001A6A88(f32 x) { failures += !(x >= 0 && x <= 6.284f); ++directions; return 0; }
f32 func_001A6898(f32 x) { failures += !(x >= 0 && x <= 6.284f); return 1; }
__attribute__((noinline)) int dotr_b032_result(void) { return failures != 0; }
int main(void) {
    Obj_b010_01E010E0 o;
    scene.before=0x12345678; scene.after=0xabcdef89;
    __builtin_memset(&scene.g,0xa5,sizeof(scene.g));
    failures += func_01E05550_b032(&scene.g,0)!=0 || loads!=3 || lookups!=6;
    __builtin_memcpy(&o,&scene.g.walk,sizeof(o));
    failures += o.frames[0]!=D_01E06090_b032 || o.frames[1]!=D_01E060A0_b032 ||
        (void*)o.emits!=scene.g.emits || (void*)o.parts!=scene.g.parts ||
        o.emit_kind!=32 || o.part_kind!=50 || o.bone[0]!=1 || o.bone[1]!=2;
    /* First execute the actual initialized pools without any overrides. */
    s16 first = D_01E06090_b032[0];
    failures += func_01E010E0_b032(&o,first)!=1 || refs!=1 || directions!=4 ||
        o.emits[0].idx[3]!=3 || o.parts[3].pad0[0]!=32;
    failures += scene.before!=0x12345678 || scene.after!=0xabcdef89;
    /* Repeat with bounded capacity to force both particle and emitter exhaustion. */
    refs=0; directions=0;
    o.emits=arena.emit; o.parts=arena.part; o.emit_kind=2; o.part_kind=6; o.kind=7; o.lo=0;
    arena.before=0x12345678; arena.after=0xabcdef89;
    /* The two lists share a later event; do not embed the source tables. */
    s16 tick = o.frames[0][2];
    failures += tick != o.frames[1][1] || tick <= 1;
    failures += func_01E010E0_b032(&o, tick-1) != 1 || refs != 0;
    failures += func_01E010E0_b032(&o, tick) != 1 || refs != 2 || directions != 6;
    for(int j=0; j<2; ++j) {
        Emit_b010_01E010E0 *e=&arena.emit[j];
        failures += e->pool != arena.part || e->count != 4 || e->kind != 7 ||
            e->depth != j+1 || e->type != 4 || e->pool_kind != 6;
        for(int k=0; k<4; ++k) {
            int i=j*4+k;
            failures += e->idx[k] != (i<6 ? i : -1);
            if(i<6) {
                Part_b010_01E00DC0 p;
                __builtin_memcpy(&p,&arena.part[i],sizeof(p));
                failures += p.pad0[0]!=32 || p.pad0[1]>3 || p.pad0[2]!=32 ||
                    ((u8)p.flag & ~0x30u) || p.x!=10.15f || p.y!=j+1 || p.z!=-10 ||
                    p.vx!=.25f || p.vy!=.3f || p.vz!=0 || p.ax!=-.25f/32 ||
                    p.ay!=0 || p.az!=0;
            }
        }
    }
    failures += func_01E010E0_b032(&o,tick) != 0 || refs != 3 || directions != 6;
    failures += arena.before!=0x12345678 || arena.after!=0xabcdef89;
    return dotr_b032_result();
}
