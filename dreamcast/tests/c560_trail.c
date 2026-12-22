/* C560's real spawn/update and ring builder; stop at projection/sorting. */
#include "../../src/mod/c560.c"

static struct { u32 pre; Scene_c560_01E02720 scene; u32 post; } owner;
static volatile unsigned failures, projections, sorts, setups;
static void *packet;
static int pass;
static u8 texture, order;
/* Private work buffer for the controlled projection provider. */
_Alignas(16) dotr_overlay_projection_work_t dotr_overlay_projection_work;
u8 *ExGetMyOT(void) { return &order; }
s32 ExAssignAlpha(void *p,s64 a) {
    packet=p; ++setups; failures+=a!=((s64)0x80<<32|0x48); return 0;
}
s32 ExAssignTexture(void *p,void *tex,s32 mode) {
    ++setups; failures+=packet!=p || tex!=&texture || mode!=1; return 0;
}
s32 Ex3d_RotTransPersAuto(void *q,void *scratch,void *m,void *p,f32 *depth) {
    Pkt_c560_01E01E40 *pk=p; Vec4f *v=q;
    failures+=p!=packet || scratch!=(void *)SCRATCHPAD_ADDR ||
        m!=(u8 *)&owner.scene.cx+0x30 || pk->count!=0x834 || pk->tag!=12;
    for(int i=0;i<4;++i) {
        failures+=v[i].z!=30 || pk->v[i].c.u.c.a!=(i<2 ? (pass ? 70 : 0) : (pass ? 0 : 70));
    }
    *depth=1; return ++projections & 1;
}
void ExSortPrim(void *p,s32 ot,s32 z) {
    Pkt_c560_01E01E40 *pk=p;
    failures+=p!=packet || ot!=(s32)&order || z!=0;
    for(int i=0;i<4;++i) failures+=pk->v[i].p.z!=0xffffff;
    ++sorts;
}
__attribute__((noinline)) int dotr_c560_result(void) { return failures != 0; }
int main(void) {
    Scene_c560_01E02720 *g=&owner.scene;
    Ctx_c560_01E02520 *ctx=(void *)&g->ctx;
    Ent_c560_01E02520 *a=&ctx->ent[0], *b=&ctx->ent[1];
    owner.pre=1; owner.post=2;
    g->ctx.tex=(s32)&texture;
    ctx->col.a=64; ctx->f1E6=1; ctx->f4C=18;
    failures+=C560_SPAWN_RING(&g->ctx)!=1 || a->f48!=1 || ctx->last!=a ||
        a->prev!=0 || a->f4!=18 || a->f14!=31;
    func_01E02520_c560(ctx,a,10);
    failures+=a->f54!=0 || a->f4!=14 || a->f14!=27 || a->col0.a!=70 ||
        ctx->last!=b || a->next!=b || b->prev!=a || b->f48!=2 || b->f14!=40;
    for(pass=0;pass<2;++pass)
        func_01E01E40_c560((void *)&g->ctx,(void *)&g->ctx.ent[pass],(void *)&g->cx);
    for(int i=2;i<20;++i) failures+=C560_SPAWN_RING(ctx)!=1 || ctx->ent[i].f48!=i+1;
    failures+=C560_SPAWN_RING(ctx)!=0 || ctx->last!=&ctx->ent[19] ||
        owner.pre!=1 || owner.post!=2 || projections!=20 || sorts!=10 || setups!=4;
    return dotr_c560_result();
}
