/* Drive the actual B013 emitter through its shared UV timer. Check the
 * -1 -> 0 transition in the same tick, not against the old life field. */
#include "mod/b013.c"
#include "dreamcast/projected_xyz.h"
#include "dreamcast/geom_transform.h"
#include "../../src/render/effect_billboard.inc"

static unsigned checks, errors, projections, draws, random_calls;
#define CHECK(e) do { ++checks; if (!(e)) ++errors; } while(0)

s32 func_00205440(void *point, void *matrix, void *out, f32 *w) {
    (void)matrix;
    Vec4f *p=point;
    dotr_store_projected_xyz(out, (u16)(100+p->x), (u16)(100+p->y), 123);
    *w=p->z;
    ++projections;
    return 1;
}
/* Model the same projector as the scalar stub above at the four-vector
 * matrix boundary. Count the actual points; invisible particles stay out. */
void dotr_geom_transform_points(void *out, const void *view, const void *src, int n) {
    (void)view;
    float (*to)[4]=out;
    const float (*from)[4]=src;
    CHECK(n==4);
    for(int i=0;i<n;++i) {
        float x=from[i][0],y=from[i][1],w=from[i][2];
        to[i][0]=(100+x)*w/16; to[i][1]=(100+y)*w/16;
        to[i][2]=123*w; to[i][3]=w; ++projections;
    }
}
s32 ExAssignAlpha(void *p,s64 a) { (void)p; (void)a; return 1; }
s32 ExAssignClamp(void *p,s64 a) { (void)p; (void)a; return 1; }
s32 ExAssignTexture(void *p,void *tex,s32 mode) { (void)p; (void)tex; (void)mode; return 1; }
void ExSortPrim(void *p,s32 list,s32 depth) {
    Pkt_b001_01E00A30 *q=p;
    CHECK(list==7 && depth==(s32)draws+2);
    CHECK(q->v[0].x==102+draws && q->v[0].y==105 && q->v[0].z==123);
    ++draws;
}
s32 func_001A23B0(f32 x) { return (s32)x; }
f32 RhMath_Cos(f32 a) { (void)a; return 1; }
f32 RhMath_Sin(f32 a) { (void)a; return 0; }
s32 func_0019A5C8(void) { ++random_calls; return 7; }

__attribute__((noinline)) void dotr_particle_result(void) { __asm__ volatile(""); }
int main(void) {
    union { Emit_b001_01E00A30 e; u8 full_work[0x160]; } work={0};
    Emit_b001_01E00A30 *e=&work.e;
    e->count=3; e->flags=1; e->size=1; e->w=e->h=32;
    const s16 atlas[]={0,0,128,64};
    __builtin_memcpy(&e->fw,atlas,sizeof(atlas));
    ((s16 *)(void *)work.full_work)[0x13c/2]=10;
    for(int i=0;i<3;++i) e->pts[i]=(Pt_b001_01E00A30){i,1,i+1,0,i-2};
    Cam_b001_01E00A30 cam={0};
    Vec_b001_01E00A30 vel={2,3,0,0};
    func_01E01E50_b013(7,&cam,e,&vel);
    CHECK(draws==2 && projections==8 && !random_calls);
    CHECK(e->flags==1 && e->cx==2 && e->cy==3);
    for(int i=0;i<3;++i)
        CHECK(e->pts[i].x==i+2 && e->pts[i].y==4 && e->pts[i].life==i-1);
    dotr_particle_result(); return errors!=0;
}
