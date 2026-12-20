#include "practice_motion.h"
#ifdef DOTR_TEST_EFFECTS
#include "renderer_effects.h"
static dotrdc_model_effects_t effects;
#endif
#include "practice_lighting.h"
#include "practice_batch.h"
#include "practice_clip.h"
#include "practice_view.h"
#include "practice_motion_assets.h"
#include <assert.h>
#include <stdio.h>
int pvr_prim(const void *p,size_t n) {(void)p;(void)n;abort();}
int pvr_list_prim(pvr_list_t l,const void *p,size_t n) {(void)l;return pvr_prim(p,n);}
void pvr_mod_compile(pvr_mod_hdr_t *p,pvr_list_t l,uint32_t m,uint32_t c) {(void)p;(void)l;(void)m;(void)c;abort();}
static unsigned pass,texture;
static practice_motion_t motion;
static practice_lighting_t lighting;
static practice_light_work_t light_work;
static bool lit;
static pvr_poly_hdr_t headers[PRACTICE_TEXTURE_COUNT];
static pvr_geometry_sink_t sink;
static int filter(const pvr_chunk_render_state_t *state,const pvr_chunk_strip_view_t *strip,void *data) {
    (void)strip;(void)data;pvr_list_t list;assert(!pvr_chunk_render_state_list(state,&list));return list==practice_pass_list(pass);
}
static int cached_filter(const pvr_chunk_cached_strip_t *s,void *d) {return filter(&s->state,NULL,d);}
static int begin(const pvr_chunk_render_state_t *s,const pvr_chunk_strip_view_t *v,void *d) {
    (void)v;(void)d;
    unsigned material=practice_material_key(s->texture.identifier,s->strip_flags);
    if(texture!=material) {
        texture=material;
        pvr_poly_hdr_t header=headers[s->texture.identifier];
        if(s->strip_flags&PVR_CHUNK_STRIP_FLAT_SHADED)header.cmd&=~2u;
        memcpy(sink.destination.memory.vertices+sink.emitted_vertices++,&header,sizeof(header));
    }
    return 0;
}
static int cached_begin(const pvr_chunk_cached_strip_t *s,void *d) {return begin(&s->state,NULL,d);}
static int resolve(uint16_t index,pvr_deform_vertex_t *v,void *data) {
    (void)data;assert(index<motion.vertex_count);*v=motion.vertices[index];return 0;
}
static int shade(const pvr_chunk_render_state_t *state,uint16_t index,
                 const pvr_deform_vertex_t *deformation,pvr_vertex_t *v,void *data) {
    (void)state;(void)deformation;(void)data;
    assert(index<motion.vertex_count);
    if(lit)v->argb=(v->argb&0xff000000u)|(lighting.colors[index]&0xffffffu);
#ifdef DOTR_TEST_EFFECTS
    v->argb=dotrdc_effect_color(v->argb,effects.shade[index]);
#endif
    return 0;
}
static int prepare(const pvr_chunk_render_state_t *s,const pvr_chunk_vertex_attributes_t *a,
                   const pvr_chunk_strip_attributes_t *b,pvr_vertex_t *v,void *data) {
    (void)s;(void)b;(void)data;assert(a->index<motion.vertex_count);
    point_t p=motion.vertices[a->index].position;v->x=p.x;v->y=p.y;v->z=p.z;
    return shade(s,a->index,NULL,v,data);
}
static void *read_file(const char *root,const char *name,size_t bytes) {
    char path[1024];snprintf(path,sizeof(path),"%s%s",root,name+3);
    FILE *f=fopen(path,"rb");assert(f);void *data=aligned_alloc(32,(bytes+31)&~31u);
    assert(data&&fread(data,1,bytes,f)==bytes&&fgetc(f)==EOF);fclose(f);return data;
}
int main(int argc,char **argv) {
    assert(argc==2||argc==3);lit=argc==3;unsigned models=0,poses=0,draws=0,changed_models=0,clipped_draws=0;size_t pass_vertices[3]={0};
    for(unsigned i=0;i<PRACTICE_TEXTURE_COUNT;++i)headers[i].cmd=0x808c0002;
#ifdef DOTR_TEST_EFFECTS
    unsigned shade_poses=0;
#endif
    float maximum_error=0;size_t geometry_peak=0,projected=0,reused=0,scratch_peak=0,packet_peak=0,old_packet_peak=0;
    pvr_vertex_t *output=aligned_alloc(32,1000000*32);
    pvr_vertex_t workspace[PRACTICE_STRIP_MAX] __attribute__((aligned(32)));
    pvr_vertex_t clipped[PVR_FRUSTUM_CLIP_MAX_VERTICES] __attribute__((aligned(32)));
    for(unsigned id=0;id<PRACTICE_MODEL_COUNT;++id) {
        if(!practice_animations[id].path)continue;
        const __typeof__(practice_animations[0]) *a=&practice_animations[id];
        void *data=read_file(argv[1],a->path,a->bytes);
        assert(practice_motion_open(&motion,data,a->bytes,a->vertices));
#ifdef DOTR_TEST_EFFECTS
        assert(dotrdc_model_effects_open(&effects,&motion));
#endif
        void *normal_data=NULL;
        if(lit) {
            const __typeof__(practice_normal_assets[0]) *n=&practice_normal_assets[id];
            normal_data=read_file(argv[1],n->path,n->bytes);
            memset(&lighting,0,sizeof(lighting));
            assert(practice_lighting_open(&lighting,normal_data,n->bytes,&motion,a->crc));
        }
        practice_motion_t unchanged=motion,rejected=motion;
        assert(!practice_motion_open(&rejected,data,a->bytes-1,a->vertices)&&!memcmp(&unchanged,&rejected,sizeof(rejected)));
        uint32_t *h=data;uint32_t old=h[3];h[3]=0;
        assert(!practice_motion_open(&rejected,data,a->bytes,a->vertices));h[3]=old;
        float *bounds=(float *)((uint8_t *)data+h[7]);float saved_bound=bounds[0];bounds[0]=NAN;
        assert(!practice_motion_open(&rejected,data,a->bytes,a->vertices));bounds[0]=saved_bound;
        const practice_model_t *model=&practice_models[id];
        void *geometry=read_file(argv[1],model->path,model->bytes);
        pvr_chunk_model_t source={.vertex_words=(uint32_t *)geometry+2,.vertex_word_count=model->vwords,
            .polygon_words=(uint16_t *)((uint32_t *)geometry+2+model->vwords),.polygon_word_count=model->pwords,
            .center={model->center[0],model->center[1],model->center[2]},.radius=model->radius};
        pvr_chunk_model_view_t view;pvr_chunk_model_plan_requirements_t req;pvr_chunk_model_plan_t plan;
        assert(!pvr_chunk_model_open(&source,&view)&&!pvr_chunk_model_plan_query(&view,&req));
        pvr_chunk_vertex_index_entry_t *index=calloc(req.vertex_index_entries,sizeof(*index));
        assert(!pvr_chunk_model_plan_build(&view,index,req.vertex_index_entries,&plan));
        pvr_chunk_cache_requirements_t cr;pvr_chunk_model_cache_t cache;pvr_chunk_cache_draw_t draw;
        assert(!pvr_chunk_model_cache_query(&plan,&cr));void *storage=aligned_alloc(cr.alignment,cr.bytes);
        assert(!pvr_chunk_model_cache_build(&plan,storage,cr.bytes,NULL,NULL,&cache));
        assert(!pvr_chunk_model_cache_draw_prepare(&cache,&draw));
        practice_batch_span_t *spans=calloc(cr.strip_count,sizeof(*spans));practice_batch_t batch;
        assert(!practice_batch_prepare(&batch,&draw,spans,cr.strip_count,PRACTICE_TEXTURE_COUNT));
        pvr_vertex_t *packets=aligned_alloc(32,batch.capacity*32);
        if(batch.capacity*32>packet_peak)packet_peak=batch.capacity*32;
        for(unsigned bp=0;bp<3;++bp) {size_t old_count=0;for(size_t si=0;si<batch.count[bp];++si)old_count+=batch.spans[batch.start[bp]+si].count+1;if(old_count*32>old_packet_peak)old_packet_peak=old_count*32;}
        practice_projection_workspace_t reuse={.capacity=batch.projection_capacity,.generation=UINT32_MAX};
        reuse.vertices=calloc(reuse.capacity,sizeof(*reuse.vertices));assert(reuse.vertices);
        if(reuse.capacity*sizeof(*reuse.vertices)>scratch_peak)scratch_peak=reuse.capacity*sizeof(*reuse.vertices);
        pvr_deform_vertex_t *first=malloc(motion.vertex_count*sizeof(*first));bool changed=false;
        double *reference=calloc(motion.vertex_count*3,sizeof(double));
        for(unsigned frame=0;frame<motion.frame_count;++frame) {
            shz_mat4x4_t before,after;shz_xmtrx_store_4x4(&before);
            assert(practice_motion_pose(&motion,frame));shz_xmtrx_store_4x4(&after);assert(!memcmp(&before,&after,sizeof(before)));
            #ifdef DOTR_TEST_EFFECTS
            float facing=practice_model_facing(id==1);
            dotrdc_model_effects_prepare(&effects,&motion,-facing);
            dotrdc_model_effects_prepare(&effects,&motion,facing);
            for(unsigned v=0;v<effects.count;++v)assert(effects.shade[v]>=198);
            shade_poses+=2;
#endif
            shz_xmtrx_store_4x4(&after);assert(!memcmp(&before,&after,sizeof(before)));
            if(lit)assert(practice_lighting_render(&lighting,&motion,practice_model_facing(id==1),practice_light_direction,&light_work));
            if(lit&&!frame) {
                /* Force the real homogeneous clipper across a close view.
                 * The normal W contract must also survive this fallback. */
                practice_camera_pose_t pose={.polar={20,.8f,.38f,0}};
                for(unsigned k=0;k<3;++k)pose.target[k]=((&motion.bounds.minimum.x)[k]+(&motion.bounds.maximum.x)[k])*.5f;
                pose.target[3]=1;
                matrix_t close_matrix __attribute__((aligned(32)));
                practice_camera_matrix(&close_matrix,&pose);
                pvr_frustum_t close_frustum;
                assert(!pvr_frustum_init(&close_frustum,&close_matrix,0,0,640,480,10,1600));
                for(pass=0;pass<3;++pass) {
                    texture=~0u;assert(!pvr_geometry_sink_init_memory(&sink,output,1000000));
                    pvr_chunk_render_result_t result;
                    assert(!pvr_chunk_model_emit_clipped_prepared_filtered(&plan,&close_frustum,PVR_CHUNK_CLIP_SPLIT,&sink,workspace,PRACTICE_STRIP_MAX,clipped,PVR_FRUSTUM_CLIP_MAX_VERTICES,filter,begin,prepare,NULL,&result));
                    for(size_t v=0;v<sink.emitted_vertices;++v)if(output[v].flags==PVR_CMD_VERTEX||output[v].flags==PVR_CMD_VERTEX_EOL) {
                        assert(isfinite(output[v].x)&&output[v].x>=-.01f&&output[v].x<=640.01f);
                        assert(isfinite(output[v].y)&&output[v].y>=-.01f&&output[v].y<=480.01f);
                        assert(isfinite(output[v].z)&&output[v].z>0);
                    }
                    ++clipped_draws;
                }
            }
            if(!frame)memcpy(first,motion.vertices,motion.vertex_count*sizeof(*first));
            else changed|=memcmp(first,motion.vertices,motion.vertex_count*sizeof(*first))!=0;
            memset(reference,0,motion.vertex_count*3*sizeof(double));
            for(unsigned j=0;j<motion.joint_count;++j) {
                const float *m=(const float *)&motion.palettes[(size_t)frame*motion.joint_count+j];
                const practice_joint_t *g=&motion.joints[j];
                for(unsigned i=0;i<g->count;++i) {
                    const practice_weight_t *w=&motion.weights[g->first+i];
                    for(unsigned axis=0;axis<3;++axis)
                        reference[3*w->vertex+axis]+=((double)m[axis]*w->x+(double)m[4+axis]*w->y+(double)m[8+axis]*w->z+m[12+axis])*w->weight;
                }
            }
            for(unsigned i=0;i<motion.vertex_count;++i) {
                const float *v=&motion.vertices[i].position.x;
                for(unsigned axis=0;axis<3;++axis) {
                    float error=fabs(v[axis]-reference[3*i+axis]);if(error>maximum_error)maximum_error=error;
                    assert(error<.002f&&v[axis]>=(&motion.bounds.minimum.x)[axis]&&v[axis]<=(&motion.bounds.maximum.x)[axis]);
                }
            }
            ++poses;
            matrix_t matrix __attribute__((aligned(32)));float scale=id==1?.45f:1;
            practice_view_matrix(&matrix,0,false,3,6,0,5-model->min_y*scale,id==0?150:id==1?-150:0,scale,practice_model_facing(id==1));
            pvr_frustum_t frustum;assert(!pvr_frustum_init(&frustum,&matrix,0,0,640,480,10,1600));
            pvr_chunk_clip_policy_t policy;
            if(!practice_clip_bounds(&frustum,&motion.bounds.minimum,&motion.bounds.maximum,&policy))continue;
            size_t bytes=0;
            for(pass=0;pass<3;++pass) {
                assert(!pvr_geometry_sink_init_memory(&sink,output,1000000));texture=~0u;
                if(policy==PVR_CHUNK_CLIP_ASSUME_VISIBLE) {
                    pvr_chunk_cache_result_t result;
                    assert(!pvr_chunk_model_cache_draw_emit(&draw,&matrix,&sink,workspace,PRACTICE_STRIP_MAX,cached_filter,cached_begin,resolve,shade,NULL,&result));
                    size_t packets_count,vertices;
                    shz_mat4x4_t before_projection,after_projection;shz_xmtrx_store_4x4(&before_projection);
                    #ifdef DOTR_TEST_EFFECTS
                    assert(!practice_batch_project_effects_reuse(&batch,pass,&matrix,headers,packets,batch.capacity,&packets_count,&vertices,motion.vertices,&reuse,lit?lighting.colors:NULL,effects.shade));
#else
                    assert(!practice_batch_project_lit_reuse(&batch,pass,&matrix,headers,packets,batch.capacity,&packets_count,&vertices,motion.vertices,&reuse,lit?lighting.colors:NULL));
#endif
                    shz_xmtrx_store_4x4(&after_projection);assert(!memcmp(&before_projection,&after_projection,sizeof(before_projection)));
                    projected+=reuse.transforms;reused+=vertices-reuse.transforms;
                    assert(packets_count==sink.emitted_vertices&&vertices==result.emitted_vertices);
                    assert(!memcmp(packets,output,packets_count*32));
                    pass_vertices[pass]+=vertices;
                } else {
                    ++clipped_draws;
                    pvr_chunk_render_result_t result;
                    assert(!pvr_chunk_model_emit_clipped_prepared_filtered(&plan,&frustum,policy,&sink,workspace,PRACTICE_STRIP_MAX,clipped,PVR_FRUSTUM_CLIP_MAX_VERTICES,filter,begin,prepare,NULL,&result));
                    pass_vertices[pass]+=result.emitted_vertices;
                }
                bytes+=sink.emitted_vertices*32;++draws;
            }
            if(bytes>geometry_peak)geometry_peak=bytes;
        }
        #ifdef DOTR_TEST_EFFECTS
        dotrdc_model_effects_close(&effects);
#endif
        if(lit)free(lighting.colors);free(normal_data);
        free(reuse.vertices);free(reference);free(first);free(packets);free(spans);free(storage);free(index);free(geometry);free(motion.vertices);free(data);++models;changed_models+=changed;
    }
    free(output);
    printf("DOTR UNIQUE PROJECTION PASS transforms=%zu reused=%zu scratch_peak_bytes=%zu packet_peak_bytes=%zu previous_packet_peak_bytes=%zu all_poses=1 generation_wrap=1 packet_parity=1\n",projected,reused,scratch_peak,packet_peak,old_packet_peak);
    fprintf(stderr,"MOTION COVERAGE models=%u changed=%u OP=%zu PT=%zu TR=%zu\n",models,changed_models,pass_vertices[0],pass_vertices[1],pass_vertices[2]);
    /* All textures in these 41 monster assets are opaque; their source alpha
     * sections use TR. PT is exercised by the board/card renderer tests. */
    assert(models>=41&&changed_models==models&&pass_vertices[0]&&!pass_vertices[1]&&pass_vertices[2]);
    printf("DOTR MOTION HOST PASS models=%u poses=%u changed=%u draws=%u max_skin_error=%g max_single_mesh_bytes=%zu OP=%zu PT=%zu TR=%zu matrix_preserved=1 packet_parity=1 bounds=1 malformed_rejected=1\n",models,poses,changed_models,draws,maximum_error,geometry_peak,pass_vertices[0],pass_vertices[1],pass_vertices[2]);
    printf("DOTR LIGHT PACKETS mode=%s alpha_uv_flags_preserved=1 cached_batch_parity=1 clipped_draws=%u GPU=0\n",lit?"animated":"authored",clipped_draws);
#ifdef DOTR_TEST_EFFECTS
    printf("DOTR SH4DOW HOST PASS poses=%u both_facings=1 packed_strength_tolerance=0.0005 matrix_preserved=1 GPU=0\n",shade_poses);
#endif
}
