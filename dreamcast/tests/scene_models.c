#include "scene_models.h"
extern void map_fixture(void);
#include <errno.h>
#include <string.h>

extern int battleLoadedStage;
static volatile unsigned cases,failed,first_line;
static unsigned samples[84],placements[84],specials[3],loading;
static dotr_scene_models_t models;
static dotr_practice_model_work_t work;
static dotr_practice_model_draw_t binding[84];
static dotr_practice_model_asset_t assets[84];
static _Alignas(32) unsigned char packets[3][8192];
#define CHECK(v) do { ++cases; if(!(v)){ ++failed; if(!first_line) first_line=__LINE__; } } while(0)

int SzModel_IsModelLoading(int slot) { return slot==(int)loading; }
int dotr_practice_draw_capture_view(dotr_practice_draw_view_t *view) {
    memset(view,0,sizeof(*view));
    view->view=(dotr_model_view_t){.width=640,.height=448,.near_depth=1,.far_depth=512};
    return 0;
}
int dotr_szmodel_capture_scaled_draw(int slot,dotr_retained_draw_inputs_t *in,
                                    const dotr_retained_draw_source_t *source,const float *scale) {
    CHECK(source==&binding[slot].source);
    if(scale) CHECK(slot!=7 && battleLoadedStage==7 && scale[0]==1.5f);
    ++samples[slot];
    *in=(dotr_retained_draw_inputs_t){0};
    return 1;
}
int dotr_practice_model_prepare(dotr_practice_model_state_t *out,const dotr_practice_model_draw_t *model,
                               const dotr_practice_draw_view_t *view,dotr_practice_model_work_t *w,
                               const dotr_retained_draw_inputs_t *input) {
    CHECK(view && w==&work && input);
    *out=(dotr_practice_model_state_t){.model=model};
    out->lighting.light.depth_fog=true;
    out->lighting.light.fog_rgba[1]=55;
    return 0;
}
int dotr_practice_model_project(const dotr_practice_model_state_t *state,
        const dotr_practice_draw_view_t *view,const float *pos,const int *rot,
        dotr_practice_model_work_t *w) {
    unsigned slot=state->model->asset->slot;
    if(slot==40 || slot==41) {
        static dotr_model_vertex_t points[3];
        static bool valid[3];
        CHECK(state->homogeneous && !pos && !rot && w==&work);
        ++placements[slot];
        /* Two on-screen corners and one beyond the far plane. The old
         * visible-run cut would discard this entire triangle. */
        points[0]=(dotr_model_vertex_t){.screen={20000,60000,200}};
        points[1]=(dotr_model_vertex_t){.screen={100000,60000,200}};
        points[2]=(dotr_model_vertex_t){.screen={192000,60000,600}};
        memset(valid,1,sizeof valid);
        w->project=(retained_model_work_t){.vertices=points,.accepted=valid,.vertex_capacity=3};
    } else
        CHECK(state->model==&binding[8] && view && w==&work && !state->homogeneous);
    return 1;
}
int dotr_retained_field_emit_mixed(const dotr_retained_field_mesh_t *mesh,
        const dotr_model_vertex_t *vertices,const bool *visible,const pvr_poly_hdr_t *const *materials,
        float y,const dotr_field_mixed_t *mix,dotr_field_packet_buffer_t *op,
        dotr_field_packet_buffer_t *pt,dotr_field_packet_buffer_t *tr) {
    CHECK(mesh==&binding[8].mesh && y==16 && op && pt);
    if(binding[8].sheet_phase)
        CHECK(mix==binding[8].sheet_phase && mix->sheets[3].end==12);
    else
        CHECK(!mix->sheets[0].end && !mix->sheets[1].end);
    if(tr->capacity-tr->bytes<32) return -ENOSPC;
    tr->bytes+=32;
    return 0;
}
int dotr_practice_opaque_append_split(const dotr_practice_model_state_t *state,
        const dotr_practice_draw_view_t *view,const float *pos,const int *rot,
        dotr_practice_model_work_t *w,float y,dotr_field_packet_buffer_t *op,dotr_field_packet_buffer_t *pt) {
    CHECK(y==16 && view && op && pt && w==&work);
    unsigned slot=state->model->asset->slot;
    ++placements[slot];
    if(slot==62) CHECK(pos && !rot);
    if(op->capacity-op->bytes<32) return -ENOSPC;
    op->bytes+=32;
    return 0;
}
int dotr_practice_alpha_append(const dotr_practice_model_state_t *state,
        const dotr_practice_draw_view_t *view,const float *pos,dotr_practice_model_work_t *w,
        float y,void *dst,size_t size,size_t *written) {
    CHECK(state->model->asset->slot==61 && pos && view && dst && size>=32 && y==16 && w==&work);
    *written+=32;
    return 0;
}
int dotr_battle_capture_mirror(dotr_battle_mirror_t *out) {
    *out=(dotr_battle_mirror_t){.count=3,.slots={15,7,16}};
    return 1;
}
static int special(void *ctx,const dotr_stage_draw_t *draw,const dotr_practice_draw_view_t *view,
                   dotr_scene_model_frame_t *f) {
    CHECK(ctx==&work && view && f && draw->kind!=DOTR_STAGE_MODEL);
    if(draw->kind==DOTR_STAGE_MIRROR)
        CHECK(draw->mirror && draw->mirror->slots[0]==draw->slot && draw->mirror->count==3);
    ++specials[draw->kind];
    return 0;
}

__attribute__((noinline)) int scene_result(void) { return failed; }
int main(void) {
    models.work=&work;
    models.context=&work;
    models.special=special;
    for(int slot=0;slot<84;++slot) {
        assets[slot].slot=slot;
        binding[slot].asset=&assets[slot];
        binding[slot].list=PVR_LIST_OP_POLY;
        models.slots[slot]=&binding[slot];
    }
    dotr_scene_model_frame_t empty={
        .opaque={packets[0],8192,0},.cutout={packets[1],8192,0},.ordered={packets[2],8192,0}
    };
    dotr_scene_model_frame_t frame;
    for(battleLoadedStage=0;battleLoadedStage<10;++battleLoadedStage) {
        frame=empty;
        memset(samples,0,sizeof(samples));
        memset(placements,0,sizeof(placements));
        CHECK(!dotr_scene_capture_battle(&frame,&models));
        CHECK(frame.opaque.bytes && frame.has_fog && frame.fog_rgba[1]==55);
        if(battleLoadedStage==7)
            CHECK(samples[14]==1 && placements[14]==28 && placements[13]==12);
        if(battleLoadedStage==4)
            CHECK(samples[13]==10 && placements[13]==10 && specials[DOTR_STAGE_MIRROR]==1);
    }
    CHECK(specials[DOTR_STAGE_SHADOW]==6);
    battleLoadedStage=0;
    binding[8].blend_packets=true;
    frame=empty;
    CHECK(!dotr_scene_capture_battle(&frame,&models) && frame.ordered.bytes==32 && frame.opaque.bytes);
    frame=empty;
    frame.ordered.capacity=0;
    CHECK(dotr_scene_capture_battle(&frame,&models)==-ENOSPC && !frame.opaque.bytes);
    static const dotr_practice_actor_binding_t actor;
    binding[8].packed=&actor;
    frame=empty;
    CHECK(dotr_scene_capture_battle(&frame,&models)==-ENOTSUP && !frame.opaque.bytes);
    binding[8].fixed_actor_textures=true;
    frame=empty;
    CHECK(!dotr_scene_capture_battle(&frame,&models) && frame.ordered.bytes==32 && frame.opaque.bytes);
    const dotr_field_mixed_t phase={.sheets={[3]={.end=12}}};
    binding[8].sheet_phase=&phase;
    binding[8].blend_packets=false;
    frame=empty;
    CHECK(!dotr_scene_capture_battle(&frame,&models) && frame.ordered.bytes==32 && frame.opaque.bytes);
    binding[8].sheet_phase=NULL;
    binding[8].packed=NULL;
    binding[8].fixed_actor_textures=false;
    binding[8].blend_packets=false;
    frame=empty;
    models.special=NULL;
    battleLoadedStage=4;
    CHECK(dotr_scene_capture_battle(&frame,&models)==-ENOTSUP && !frame.opaque.bytes);
    battleLoadedStage=0;
    loading=9;
    CHECK(dotr_scene_capture_battle(&frame,&models)==-EBUSY && !frame.opaque.bytes);
    loading=0;
    frame.opaque.capacity=32;
    CHECK(dotr_scene_capture_battle(&frame,&models)==-ENOSPC && !frame.opaque.bytes);
    frame=empty;
    frame.ordered.packets=packets[1];
    CHECK(dotr_scene_capture_map(&frame,&models)==-EINVAL);
    frame=empty;
    models.slots[34]=NULL;
    CHECK(dotr_scene_capture_map(&frame,&models)==-ENODATA && !frame.opaque.bytes);
    models.slots[34]=&binding[35];
    CHECK(dotr_scene_capture_map(&frame,&models)==-ESTALE && !frame.opaque.bytes);
    models.slots[34]=&binding[34];
    binding[61].list=PVR_LIST_TR_POLY;
    static pvr_vertex_t corners[3]={{0},{0},{.v=1}};
    static uint16_t indices[]={0,1,2};
    pvr_chunk_cached_strip_t strip={.vertex_count=3,.state.diffuse_argb=0xcbffffff};
    pvr_chunk_model_cache_t cache={.strip_count=1,.strips=&strip,.vertices=corners,
                                    .source_indices=indices,.vertex_count=3};
    pvr_poly_hdr_t water={0};
    water.m0.list_type=PVR_LIST_TR_POLY;
    const pvr_poly_hdr_t *materials[]={&water};
    for(unsigned i=40;i<=41;++i) {
        binding[i].mesh=(dotr_retained_field_mesh_t){&cache,3,NULL};
        binding[i].materials=materials;
    }
    map_fixture();
    CHECK(!dotr_scene_capture_map(&frame,&models));
    CHECK(placements[40]==1 && placements[41]==1);
    CHECK(frame.ordered.bytes==(1+2*7)*32 && frame.opaque.bytes>64*32);
    for(unsigned i=0;i<2;++i) {
        const pvr_vertex_t *q=(const pvr_vertex_t *)frame.ordered.packets+2+7*i;
        unsigned edges=0;
        for(unsigned j=0;j<6;++j) {
            CHECK((q[j].argb>>24)==0xcb && q[j].y>=116 && q[j].y<=316);
            if(q[j].z<.002f) {
                CHECK(q[j].z>=1.f/512 && q[j].v>0 && q[j].v<1);
                ++edges;
            }
        }
        CHECK(edges>=2);
    }
    CHECK(samples[62]==1 && placements[62]==64);
    return scene_result();
}
