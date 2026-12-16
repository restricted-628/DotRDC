/* Real stage cache, deterministic model/clip endpoints. */
#include <stdlib.h>
#include <stdint.h>
static _Alignas(32) uint8_t backing[256], op[256], pt[256];
#define aligned_alloc(a,n) ((n)<=sizeof(backing) ? backing : NULL)
#define free(p) ((void)(p))
#define NDEBUG
#include "../graphics/practice_opaque_stage.c"

volatile unsigned checks, errors;
#define CHECK(c) do { ++checks; if(!(c)) ++errors; } while(0)
static unsigned gain=1, moves, tiles, height, animation;
static dotr_practice_stage_cache_t cache;
static dotr_practice_draw_view_t view;
static dotr_practice_model_work_t work;
static dotr_practice_opaque_stage_t stage;
static dotr_practice_model_asset_t asset[3];
static dotr_practice_model_draw_t models[3];

int dotr_duel_prepare_retained_stage(void) { return 1; }
int dotr_duel_capture_base_field(dotr_field_placement_t *p,size_t n) {
    (void)n;
    *p=(dotr_field_placement_t){.model_slot=74,.height=height};
    return 1;
}
int dotr_duel_capture_practice_stage(dotr_field_placement_t *p,size_t n,dotr_field_selection_t *s) {
    s->active=1;
    s->placement.model_slot=74;
    return dotr_duel_capture_base_field(p,n);
}
int dotr_duel_capture_stage_models(dotr_stage_model_placement_t *p,size_t n) {
    (void)n;
    p[0]=(dotr_stage_model_placement_t){.slot=0};
    p[1]=(dotr_stage_model_placement_t){.slot=2,.use_position=true,.position={animation}};
    return 2;
}
int dotr_szmodel_capture_retained_draw(int slot,dotr_retained_draw_inputs_t *out,
                                      const dotr_retained_draw_source_t *s) {
    (void)s;
    out->motion.kind=slot==2 ? DOTR_MODEL_FLOAT : DOTR_MODEL_REST;
    out->lighting.material_gain[0]=gain;
    return 1;
}
int dotr_practice_model_capture(dotr_practice_model_state_t *s,const dotr_practice_model_draw_t *m,
                               const dotr_practice_draw_view_t *v,dotr_practice_model_work_t *w) {
    (void)v; (void)w;
    *s=(dotr_practice_model_state_t){.model=m};
    return 0;
}
int dotr_practice_opaque_append_split(const dotr_practice_model_state_t *s,
    const dotr_practice_draw_view_t *v,const float pos[3],const int rot[3],
    dotr_practice_model_work_t *w,float y,dotr_field_packet_buffer_t *a,dotr_field_packet_buffer_t *b) {
    (void)v;(void)rot;(void)w;(void)y;
    unsigned slot=s->model->asset->slot;
    if(slot==2) { CHECK(pos && pos[0]==animation); ++moves; }
    else ++tiles;
    if(a->bytes+32>a->capacity || b->bytes+32>b->capacity) return -ENOSPC;
    memset((uint8_t *)a->packets+a->bytes,slot==2 ? animation : slot,32);
    memset((uint8_t *)b->packets+b->bytes,slot==2 ? animation : slot,32);
    a->bytes+=32;
    b->bytes+=32;
    return 0;
}
int dotr_practice_projection(pvr_frustum_t *f,const matrix_t *m,float a,float b,float c,float d,
                             float e,float g,float h,float i,float j,float k) {
    (void)f;(void)m;(void)a;(void)b;(void)c;(void)d;(void)e;(void)g;(void)h;(void)i;(void)j;(void)k;
    return 0;
}
int pvr_frustum_clip_triangle(pvr_vertex_t *out,size_t n,const pvr_vertex_t in[3],
                             const pvr_frustum_t *f,uint32_t flags,pvr_frustum_clip_result_t *r) {
    (void)out;(void)n;(void)in;(void)f;(void)flags;
    r->output_vertices=0;
    return 0;
}
static void draw(bool cached, bool short_buffer) {
    dotr_practice_base_loan_t loan={0};
    dotr_practice_selected_tile_t tile={0};
    dotr_field_packet_buffer_t a={op,sizeof(op),0}, b={pt,short_buffer ? 96 : sizeof(pt),0};
    uint8_t fog[4]={0};
    ++animation;
    int rc=dotr_practice_capture_tint_stage(&stage,&view,&work,&a,&b,fog,&tile,&cache,&loan);
    if(short_buffer) {
        CHECK(rc==-ENOSPC && !loan.owner && !cache.borrowers && !a.bytes && !b.bytes);
        return;
    }
    CHECK(!rc && !!loan.owner==cached);
    CHECK(a.bytes+loan.packets.opaque.bytes==128 && b.bytes+loan.packets.cutout.bytes==128);
    CHECK(op[96]==animation && pt[b.bytes-32]==animation);
    CHECK(tile.model_bytes==32 && tile.model_packets==(cached ? backing : op));
    if(cached) CHECK(backing[0]==74 && backing[96]==74 && a.bytes==32 && b.bytes==32);
    dotr_practice_base_release(&loan);
    CHECK(!cache.borrowers);
}
__attribute__((noinline)) void stage_cache_done(void) { __asm__ volatile(""); }
int main(void) {
    asset[0].slot=74; asset[1].slot=0; asset[2].slot=2;
    for(unsigned i=0;i<3;++i) models[i].asset=&asset[i];
    stage.terrain[0]=models; stage.stage[0]=models+1; stage.stage[2]=models+2;
    draw(false,false); draw(true,false); draw(true,false);
    CHECK(tiles==6 && moves==3);
    draw(true,true); draw(true,false);
    CHECK(tiles==6 && moves==5);
    ++gain; draw(false,false); draw(true,false);
    ++height; draw(false,false); draw(true,false);
    view.world_to_view[12]=3; draw(false,false); draw(true,false);
    CHECK(tiles==24 && moves==11);
    stage_cache_done();
    return errors!=0;
}
