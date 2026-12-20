/* Actual exported streams through the fork's host renderer; no GPU claim. */
#include <dc/pvr_chunk_render.h>
#include <dc/pvr_chunk_cache.h>
#include "practice_assets.h"
#include "practice_catalog.h"
#include "practice_view.h"
#include "practice_clip.h"
#include "practice_batch.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void pvr_mod_compile(pvr_mod_hdr_t *p,pvr_list_t l,uint32_t m,uint32_t c) {(void)p;(void)l;(void)m;(void)c;abort();}
int pvr_prim(const void *p,size_t n) {(void)p;(void)n;abort();}
int pvr_list_prim(pvr_list_t l,const void *p,size_t n) {(void)l;return pvr_prim(p,n);}
static unsigned current_texture,header_count;
static int begin(const pvr_chunk_render_state_t *s,const pvr_chunk_strip_view_t *v,void *p) {
    (void)v;(void)p;assert(s->texture.identifier<PRACTICE_TEXTURE_COUNT);
    if(current_texture!=s->texture.identifier) {current_texture=s->texture.identifier;++header_count;}return 0;
}
static int list_filter(const pvr_chunk_render_state_t *s,const pvr_chunk_strip_view_t *v,void *p) {
    (void)v;pvr_list_t list;assert(pvr_chunk_render_state_list(s,&list)==0);return list==*(const pvr_list_t *)p;
}
static int cached_begin(const pvr_chunk_cached_strip_t *s,void *p) {return begin(&s->state,NULL,p);}
static int cached_filter(const pvr_chunk_cached_strip_t *s,void *p) {return list_filter(&s->state,NULL,p);}
static pvr_geometry_sink_t *packet_sink;
static pvr_poly_hdr_t headers[PRACTICE_TEXTURE_COUNT];
static int packet_begin(const pvr_chunk_cached_strip_t *s,void *p) {
    (void)p;
    unsigned material=practice_material_key(s->state.texture.identifier,s->state.strip_flags);
    if(current_texture!=material) {
        current_texture=material;
        pvr_poly_hdr_t header=headers[s->state.texture.identifier];
        if(s->state.strip_flags&PVR_CHUNK_STRIP_FLAT_SHADED)header.cmd&=~2u;
        assert(packet_sink->emitted_vertices<packet_sink->destination.memory.capacity);
        memcpy(packet_sink->destination.memory.vertices+packet_sink->emitted_vertices++,&header,sizeof(header));
    }
    return 0;
}
int main(int argc,char **argv) {
    assert(argc==2||argc==3);bool quick=argc==3,all_views=!quick||!strcmp(argv[2],"--models");
    /* Screen guard admission must never admit a near/far-W crossing. */
    for(unsigned plane=0;plane<3;++plane) {
        float depth=plane==0?10:plane==1?1600:10000;
        matrix_t m __attribute__((aligned(32)))={{1,0,0,0},{0,1,0,0},{320,240,0,1},{320*depth,240*depth,0,depth}};
        pvr_frustum_t f;pvr_chunk_clip_policy_t policy;
        assert(pvr_frustum_init(&f,&m,0,0,640,480,10,1600)==0);
        bool visible=practice_clip_policy(2,&f,&policy);
        if(plane<2)assert(visible&&policy==PVR_CHUNK_CLIP_SPLIT);else assert(!visible);
    }
    pvr_vertex_t *output=aligned_alloc(32,1000000*sizeof(*output));assert(output);
    pvr_vertex_t workspace[PRACTICE_STRIP_MAX] __attribute__((aligned(32)));
    pvr_vertex_t clipped[PVR_FRUSTUM_CLIP_MAX_VERTICES] __attribute__((aligned(32)));
    unsigned views=0,cache_views=0;size_t total_bound=0;
    pvr_vertex_t *cache_output=aligned_alloc(32,1000000*sizeof(*cache_output));assert(cache_output);
    pvr_chunk_model_plan_t plans[PRACTICE_MODEL_COUNT];
    void *buffers[PRACTICE_MODEL_COUNT],*indices[PRACTICE_MODEL_COUNT];
    for(unsigned id=0;id<PRACTICE_MODEL_COUNT;++id) {
        const practice_model_t *a=&practice_models[id];char path[1024];snprintf(path,sizeof(path),"%s%s",argv[1],a->path+3);
        FILE *f=fopen(path,"rb");assert(f);void *b=malloc(a->bytes);assert(b&&fread(b,1,a->bytes,f)==a->bytes&&fgetc(f)==EOF);fclose(f);
        pvr_chunk_model_t model={.vertex_words=(uint32_t *)b+2,.vertex_word_count=a->vwords,.polygon_words=(uint16_t *)((uint32_t *)b+2+a->vwords),.polygon_word_count=a->pwords,.center={a->center[0],a->center[1],a->center[2]},.radius=a->radius};
        pvr_chunk_model_view_t view;pvr_chunk_model_plan_requirements_t req;pvr_chunk_model_plan_t plan;
        assert(pvr_chunk_model_open(&model,&view)==0);assert(pvr_chunk_model_plan_query(&view,&req)==0);
        pvr_chunk_vertex_index_entry_t *index=calloc(req.vertex_index_entries,sizeof(*index));assert(index&&pvr_chunk_model_plan_build(&view,index,req.vertex_index_entries,&plan)==0);
        void *cache_storage=NULL;pvr_chunk_cache_draw_t draw;
        {
            pvr_chunk_cache_requirements_t cr;pvr_chunk_model_cache_t cache;
            assert(pvr_chunk_model_cache_query(&plan,&cr)==0);
            cache_storage=aligned_alloc(cr.alignment,cr.bytes);assert(cache_storage);
            assert(pvr_chunk_model_cache_build(&plan,cache_storage,cr.bytes,NULL,NULL,&cache)==0);
            assert(pvr_chunk_model_cache_draw_prepare(&cache,&draw)==0);
            printf("PRACTICE DRAW CACHE model=%u bytes=%zu strips=%zu vertices=%zu\n",id,cr.bytes,cr.strip_count,cr.vertex_count);
        }
        practice_batch_t batch;
        practice_batch_span_t *spans=calloc(draw.cache.strip_count,sizeof(*spans));assert(spans);
        assert(practice_batch_prepare(&batch,&draw,spans,draw.cache.strip_count,PRACTICE_TEXTURE_COUNT)==0);
        printf("PRACTICE SCRATCH model=%u packets=%zu projected=%zu\n",id,batch.capacity*32,batch.projection_capacity*sizeof(practice_projected_t));
        pvr_vertex_t *packets=aligned_alloc(32,batch.capacity*32);assert(packets);
        practice_projection_workspace_t reuse={.capacity=batch.projection_capacity};reuse.vertices=calloc(reuse.capacity,sizeof(*reuse.vertices));assert(reuse.vertices);
        for(unsigned h=0;h<PRACTICE_TEXTURE_COUNT;++h)memset(headers+h,h%255,32);
        size_t peak_vertices=0,peak_strips=0;
        for(unsigned zoom=0;zoom<(all_views?4u:1u);++zoom)for(unsigned focus=0;focus<(all_views?2u:1u);++focus)for(unsigned cz=0;cz<(all_views?7u:1u);cz+=3)for(unsigned cx=0;cx<(all_views?7u:1u);cx+=3)for(unsigned placement=0;placement<(id==3?2u:1u);++placement) {
            matrix_t m __attribute__((aligned(32)));
            float scale=id==1?.45f:1;
            practice_view_matrix(&m,zoom,focus,cx,cz,0,id==2||id>=PRACTICE_STAGE_FIRST?0:5-a->min_y*scale,id==0?150:id==1?-150:id==3?100-50*(int)placement:0,scale,id==2||id==PRACTICE_WALL_MODEL||id>=PRACTICE_STAGE_FIRST?1:practice_model_facing(id==1));
            pvr_frustum_t frustum;assert(pvr_frustum_init(&frustum,&m,0,0,640,480,10,1600)==0);
            pvr_chunk_clip_policy_t policy;if(!practice_clip_policy(id,&frustum,&policy))continue;
            pvr_geometry_sink_t sink;pvr_chunk_render_result_t result;assert(pvr_geometry_sink_init_memory(&sink,output,1000000)==0);
            int rc=pvr_chunk_model_emit_clipped_prepared(&plan,&frustum,policy,&sink,workspace,PRACTICE_STRIP_MAX,clipped,PVR_FRUSTUM_CLIP_MAX_VERTICES,begin,NULL,NULL,&result);if(rc<0) {fprintf(stderr,"render failed model=%u zoom=%u focus=%u cursor=%u,%u errno=%d records=%zu strips=%zu vertices=%zu\n",id,zoom,focus,cx,cz,errno,result.consumed_records,result.emitted_strips,result.emitted_vertices);return 1;}
            if(cache_storage&&policy==PVR_CHUNK_CLIP_ASSUME_VISIBLE) {
                pvr_geometry_sink_t cs;pvr_chunk_cache_result_t rr;
                assert(pvr_geometry_sink_init_memory(&cs,cache_output,1000000)==0);
                assert(pvr_chunk_model_cache_draw_emit(&draw,&m,&cs,workspace,PRACTICE_STRIP_MAX,NULL,cached_begin,NULL,NULL,NULL,&rr)==0);
                assert(rr.emitted_vertices==result.emitted_vertices&&rr.emitted_strips==result.emitted_strips);
                for(size_t j=0;j<rr.emitted_vertices;++j) {
                    const pvr_vertex_t *a=&output[j],*b=&cache_output[j];
                    assert(a->flags==b->flags&&a->argb==b->argb&&a->oargb==b->oargb);
                    assert(fabsf(a->x-b->x)<.001f&&fabsf(a->y-b->y)<.001f&&fabsf(a->z-b->z)<.0001f);
                    assert(a->u==b->u&&a->v==b->v);
                }
                ++cache_views;
                for(unsigned pass=0;pass<3;++pass) {
                    pvr_list_t list=practice_pass_list(pass);
                    assert(pvr_geometry_sink_init_memory(&cs,cache_output,1000000)==0);
                    packet_sink=&cs;current_texture=~0u;
                    assert(pvr_chunk_model_cache_draw_emit(&draw,&m,&cs,workspace,PRACTICE_STRIP_MAX,cached_filter,packet_begin,NULL,NULL,&list,&rr)==0);
                    size_t count,vertices;
                    shz_mat4x4_t before,after;shz_xmtrx_store_4x4(&before);
                    assert(practice_batch_project_positions_reuse(&batch,pass,&m,headers,packets,batch.capacity,&count,&vertices,NULL,&reuse)==0);
                    shz_xmtrx_store_4x4(&after);assert(!memcmp(&before,&after,sizeof(before)));
                    assert(vertices==rr.emitted_vertices&&count==cs.emitted_vertices);
                    assert(!memcmp(cache_output,packets,count*32));
                    size_t old_capacity=reuse.capacity;uint32_t old_generation=reuse.generation;reuse.capacity=0;
                    assert(practice_batch_project_positions_reuse(&batch,pass,&m,headers,packets,batch.capacity,&count,&vertices,NULL,&reuse)<0&&reuse.generation==old_generation);reuse.capacity=old_capacity;
                    errno=0;
                    assert(practice_batch_project(&batch,pass,&m,headers,packets,batch.capacity-1,&count,&vertices)<0&&errno==EINVAL);
                }
            }
            if(!zoom&&!focus&&!cz&&!cx&&!placement) {
                pvr_geometry_sink_t split;pvr_chunk_render_result_t rr;size_t count=0;
                assert(pvr_geometry_sink_init_memory(&split,cache_output,1000000)==0);
                for(unsigned pass=0;pass<3;++pass) {
                    pvr_list_t list=practice_pass_list(pass);
                    if(policy==PVR_CHUNK_CLIP_ASSUME_VISIBLE) {
                        pvr_chunk_cache_result_t cr;
                        assert(pvr_chunk_model_cache_draw_emit(&draw,&m,&split,workspace,PRACTICE_STRIP_MAX,cached_filter,cached_begin,NULL,NULL,&list,&cr)==0);
                        count+=cr.emitted_vertices;
                    } else {
                        assert(pvr_chunk_model_emit_clipped_prepared_filtered(&plan,&frustum,policy,&split,workspace,PRACTICE_STRIP_MAX,clipped,PVR_FRUSTUM_CLIP_MAX_VERTICES,list_filter,begin,NULL,&list,&rr)==0);
                        count+=rr.emitted_vertices;
                    }
                }
                assert(count==result.emitted_vertices);
                /* OP/PT separation intentionally changes cross-list order.
                 * Exact packet order/bytes within each list are checked above. */
            }
            if(!focus)assert(result.emitted_vertices>0);
            for(size_t i=0;i<result.emitted_vertices;++i)assert(isfinite(output[i].x)&&isfinite(output[i].y)&&isfinite(output[i].z)&&output[i].z>=1.0f/1600-.00001f&&output[i].z<=.10001f&&output[i].x>=-1024.01f&&output[i].x<=1664.01f&&output[i].y>=-1024.01f&&output[i].y<=1504.01f);
            if(result.emitted_vertices>peak_vertices)peak_vertices=result.emitted_vertices;
            if(result.emitted_strips>peak_strips)peak_strips=result.emitted_strips;
            ++views;
        }
        size_t bound=32*(peak_vertices+peak_strips)*(id==2?49:1);total_bound+=bound;
        printf("PRACTICE MODEL %u sampled_peak_vertices=%zu sampled_peak_strips=%zu sampled_bytes=%zu\n",id,peak_vertices,peak_strips,bound);
        free(reuse.vertices);free(packets);free(spans);free(cache_storage);plans[id]=plan;buffers[id]=b;indices[id]=index;
    }
    printf("PRACTICE INDEPENDENT MODEL PEAK SUM %zu bytes (not simultaneous)\n",total_bound);
    /* Sample every zoom and center-column focus with the combat opponents,
     * all 49 tiles, both leaders and Celtic Guardian in the same frame. */
    size_t frame_peak=0;unsigned frames=0;
    for(unsigned opponent=4;opponent<(quick?4u:PRACTICE_STAGE_FIRST+1);++opponent)for(unsigned zoom=0;zoom<4;++zoom)for(unsigned focus=0;focus<8;++focus)for(unsigned placement=0;placement<4;++placement) {
        if(opponent==PRACTICE_WALL_MODEL)continue;
        bool posture=opponent==PRACTICE_STAGE_FIRST;
        size_t bytes=0;header_count=0;current_texture=~0u;
        for(unsigned instance=0;instance<60;++instance) {
            unsigned id=instance<49?2:instance==49?0:instance==50?1:instance==51?3:posture?14:opponent;
            float x=instance<49?((int)(instance%7)-3)*50.0f:0;
            float z=instance<49?((int)(instance/7)-3)*50.0f:id==0?150:id==1?-100:id==3?100-50*(int)placement:0;
            if(posture&&instance==51)z=-50; /* Celtic Guardian after direct attack */
            if(posture&&instance==52)z=100; /* posture demonstrator, player side */
            bool stage=instance>=53;
            if(stage) {
                unsigned slot=instance<56?instance-53:3+(instance-56)/2;
                id=PRACTICE_STAGE_FIRST+slot;
                x=slot<3?0:((instance-56)%2?-180:180);z=slot<3?0:(slot==4?180:-180);
            }
            float scale=id==1?.45f:1;
            matrix_t m __attribute__((aligned(32)));
            practice_view_matrix(&m,zoom,focus!=0,3,focus?focus-1:0,x,id==2||stage?0:5-practice_models[id].min_y*scale,z,scale,id==2||stage?1:practice_model_facing(id==1||(instance==52&&!posture)));
            pvr_frustum_t frustum;assert(pvr_frustum_init(&frustum,&m,0,0,640,480,10,1600)==0);
            pvr_chunk_clip_policy_t policy;if(!practice_clip_policy(id,&frustum,&policy))continue;
            pvr_geometry_sink_t sink;pvr_chunk_render_result_t result;assert(pvr_geometry_sink_init_memory(&sink,output,1000000)==0);
            assert(pvr_chunk_model_emit_clipped_prepared(&plans[id],&frustum,policy,&sink,workspace,PRACTICE_STRIP_MAX,clipped,PVR_FRUSTUM_CLIP_MAX_VERTICES,begin,NULL,NULL,&result)==0);
            bytes+=32*result.emitted_vertices;
        }
        bytes+=32*header_count; /* same texture-header reuse as the native emitter */
        if(bytes+128*1024>=1536*1024)fprintf(stderr,"FRAME BUDGET model=%u zoom=%u focus=%u placement=%u bytes=%zu\n",opponent,zoom,focus,placement,bytes);
        assert(bytes+128*1024<1536*1024);
        if(bytes>frame_peak)frame_peak=bytes;
        ++frames;
    }
    for(unsigned id=0;id<PRACTICE_MODEL_COUNT;++id) {free(indices[id]);free(buffers[id]);}
    if(!quick)printf("DOTR PRACTICE FULL FRAME PASS frames=%u geometry_peak_bytes=%zu ui_reserve=131072 buffer_bytes=1572864\n",frames,frame_peak);
    assert(cache_views>0);free(cache_output);printf("DOTR DRAW CACHE PARITY PASS views=%u\n",cache_views);
    printf("DOTR NATIVE BATCH PARITY PASS views=%u three_lists=1 exact_packets=1 xmtrx_preserved=1 capacity_rejected=1\n",cache_views);
    free(output);printf("DOTR PRACTICE HOST RENDER PASS views=%u models=%u\n",views,PRACTICE_MODEL_COUNT);return 0;
}
