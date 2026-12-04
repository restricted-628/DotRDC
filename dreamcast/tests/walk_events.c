/* Linked to the original wrapper's native ShFx_Walk, exported only in the
 * disposable test object. The caller supplies model/bone observations. */
#include "common.h"
#include "events.h"
typedef struct {
    void *emit, *part;
    s16 *frames[8];
    u8 bone[8], emit_count, part_count, kind, other_bone;
    s16 lo, hi;
    f32 x0, x1, y;
} Walk;
extern s32 walk(Walk *,u16) __asm__(ENTRY_SYMBOL);
static Walk obj;
static _Alignas(16) u8 emit[4][0x38];
static unsigned visited, nrefs, mode;
static volatile unsigned checks, failures;
static void check(int ok) { ++checks; failures += !ok; }
s32 SzEffect_GetFrom(void) { return 31; }
s32 SzEffect_GetRef2(s32 id,s32 bone,void *out) {
    Vec4f *v=out;
    check(id==31 && bone>=10 && bone<14);
    visited=16*visited+(unsigned)bone-9;
    ++nrefs; v->x=0; v->y=bone; v->z=0; v->w=1;
    return mode!=0;
}
/* With an empty particle pool the direction routines must never be reached. */
f32 func_001A6A88(f32 x) { check(0); return x; }
f32 func_001A6898(f32 x) { check(0); return x; }
__attribute__((noinline)) int walk_result(void) { return failures!=0; }
int main(void) {
    obj.emit=emit; obj.kind=7;
    for(unsigned i=0;i<NSLOTS;i++) { obj.frames[i]=slots[i]; obj.bone[i]=10+i; }
    /* Missing bone, successful emission with an empty particle pool, and
     * allocation refusal. Test every frame, including zero and after EOF. */
    for(mode=0;mode<3;mode++) for(unsigned f=0;f<sizeof masks;f++) {
        __builtin_memset(emit,0,sizeof emit);
        obj.emit_count=mode==2 ? 0 : 4;
        visited=nrefs=0;
        unsigned order=0,n=0;
        for(unsigned i=0;i<NSLOTS;i++) if(masks[f]&(1u<<i)) {
            order=16*order+i+1; ++n;
            if(mode==2) break;
        }
        int ret=walk(&obj,f);
        check(ret==!(mode==2 && n)); check(visited==order); check(nrefs==n);
        for(unsigned i=0;i<4;i++) {
            int active=mode==1 && i<n;
            check(emit[i][0]==active);
            if(active) {
                check(emit[i][4]==4 && emit[i][29]==4 && emit[i][31]==7);
                for(unsigned k=0;k<4;k++) check(((s16 *)(void *)(emit[i]+12))[k]==-1);
            }
        }
    }
    return walk_result();
}
