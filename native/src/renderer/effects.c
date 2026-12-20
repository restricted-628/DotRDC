/* DotRDC Renderer: SH4DER energy shading and SH4DOW soft self-shadow adapter.
 * Skeleton groups are conservative visual proxies, not PS2 shadow recovery.
 * All allocations occur at scene load; base lighting is never modified. */
#include "renderer_effects.h"
#include <assert.h>
bool dotrdc_model_effects_open(dotrdc_model_effects_t *e,const practice_motion_t *m) {
    if(!e||!m||!m->vertex_count||m->vertex_count>UINT16_MAX)return false;
    unsigned bones=m->joint_count<SH4DOW_BONE_NONE?m->joint_count:SH4DOW_BONE_NONE;
    dotrdc_model_effects_t n={.count=m->vertex_count,.groups=bones+1};
    n.vertices=malloc((n.count+n.groups+1)*sizeof(*n.vertices));
    n.shade=malloc(n.count);
    uint8_t *owner=malloc(n.count);
    float *best=calloc(n.count,sizeof(float));
    if(!n.vertices||!n.shade||!owner||!best) {
        free(n.vertices);free(n.shade);free(owner);free(best);return false;
    }
    memset(owner,bones,n.count);memset(n.shade,255,n.count);
    /* Group by strongest supported influence once. The final group holds
     * vertices with no supported bone ID and still receives other shadows. */
    for(unsigned j=0;j<bones;++j)
        for(unsigned i=0;i<m->joints[j].count;++i) {
            const practice_weight_t *w=&m->weights[m->joints[j].first+i];
            if(w->weight>best[w->vertex]){best[w->vertex]=w->weight;owner[w->vertex]=(uint8_t)j;}
        }
    uint16_t next[SH4DOW_BONE_NONE+1]={0};
    for(unsigned i=0;i<n.count;++i)++next[owner[i]];
    n.group_offsets=n.vertices+n.count;
    unsigned first=0;
    for(unsigned g=0;g<n.groups;++g) {
        n.group_offsets[g]=first;
        first+=next[g];
        next[g]=n.group_offsets[g];
    }
    n.group_offsets[n.groups]=first;
    for(unsigned i=0;i<n.count;++i)n.vertices[next[owner[i]]++]=i;
    free(owner);free(best);*e=n;return true;
}
void dotrdc_model_effects_close(dotrdc_model_effects_t *e) {
    free(e->vertices);free(e->shade);memset(e,0,sizeof(*e));
}
void dotrdc_model_effects_prepare(dotrdc_model_effects_t *e,const practice_motion_t *m,float facing) {
    if(e->generation==m->generation&&e->facing==facing)return;
    /* A receiving ball encloses the posed group, including blended
     * vertices. Keep its radius independent of the limb's cast radius. */
    struct {float center[3],radius;} balls[SH4DOW_BONE_NONE+1];
    sh4dow_limb_t limbs[12];unsigned count=0;
    for(unsigned g=0;g<e->groups;++g) {
        unsigned start=e->group_offsets[g],end=e->group_offsets[g+1];
        if(start==end)continue;
        const point_t *first=&m->vertices[e->vertices[start]].position;
        float lo[3]={first->x,first->y,first->z},hi[3]={first->x,first->y,first->z};
        for(unsigned i=start+1;i<end;++i) {
            const point_t *p=&m->vertices[e->vertices[i]].position;
            float xyz[3]={p->x,p->y,p->z};
            for(unsigned k=0;k<3;++k) {
                if(xyz[k]<lo[k])lo[k]=xyz[k];
                if(xyz[k]>hi[k])hi[k]=xyz[k];
            }
        }
        float span[3],extent=0;sh4dow_limb_t l={.bone=(uint8_t)g};
        for(unsigned k=0;k<3;++k) {
            span[k]=hi[k]-lo[k];
            l.position[k]=balls[g].center[k]=lo[k]+span[k]*.5f;
            extent=shz_fmaxf(extent,shz_fmaxf(shz_fabsf(lo[k]),shz_fabsf(hi[k])));
        }
        balls[g].radius=.5f*shz_sqrtf(span[0]*span[0]+span[1]*span[1]+span[2]*span[2])+
                         (1+extent)*.0001f; /* Keep projected edge cases inside after rounding. */
        if(g+1==e->groups)continue;
        /* Narrowest cross-section prevents long wings becoming huge spheres. */
        float small=shz_fminf(span[0],shz_fminf(span[1],span[2]));
        float middle=span[0]+span[1]+span[2]-small-shz_fmaxf(span[0],shz_fmaxf(span[1],span[2]));
        l.radius=.25f*(small+middle);if(l.radius<=.001f)continue;
        unsigned slot=count;
        if(count==12){slot=0;for(unsigned j=1;j<count;++j)if(limbs[j].radius<limbs[slot].radius)slot=j;if(l.radius<=limbs[slot].radius)continue;}
        else ++count;
        limbs[slot]=l;
    }
    sh4dow_params_t params;sh4dow_params_default(&params);
    float height=m->bounds.maximum.y-m->bounds.minimum.y;
    params.length=shz_fmaxf(height,.01f);params.fade_in=.1f;params.dark=.22f;
    const float direction[3]={.3f*facing,-1,.2f*facing};
    sh4dow_frame_t frame;
    if(sh4dow_prepare(&frame,&params,limbs,count,direction)>0) {
        shz_mat4x4_t saved;shz_xmtrx_store_4x4(&saved);
        sh4dow_load_xmtrx(&frame);
#ifdef DOTR_TEST_EFFECTS
        const sh4dow_axes_t axes=sh4dow_axes(&frame);
#endif
        for(unsigned g=0;g<e->groups;++g) {
            unsigned start=e->group_offsets[g],end=e->group_offsets[g+1];
            if(start==end)continue;
            unsigned owner=g+1==e->groups?SH4DOW_BONE_NONE:g;
            float center[3];
            sh4dow_project(&frame,balls[g].center[0],balls[g].center[1],balls[g].center[2],center);
            sh4dow_packed_t packed;
            sh4dow_ball_pack(&frame,center[0],center[1],center[2],balls[g].radius,owner,&packed);
            for(unsigned i=start;i<end;++i) {
                unsigned vertex=e->vertices[i];
                const point_t *p=&m->vertices[vertex].position;
                float strength=packed.solid?1:0;
                if(packed.count&&!packed.solid) {
                    shz_vec3_t q=shz_xmtrx_transform_point3(shz_vec3_init(p->x,p->y,p->z));
                    strength=sh4dow_strength_packed(&packed,q.x,q.y,q.z);
                }
#ifdef DOTR_TEST_EFFECTS
                float reference=sh4dow_strength(&frame,&axes,p->x,p->y,p->z,owner);
                assert(shz_fabsf(strength-reference)<.0005f);
#endif
                e->shade[vertex]=(uint8_t)(255*(1-params.dark*strength)+.5f);
            }
        }
        shz_xmtrx_load_4x4(&saved);
    } else memset(e->shade,255,e->count);
    e->generation=m->generation;e->facing=facing;
}
void dotrdc_energy_prepare(sh4der_blade_frame_t *frame,unsigned tick) {
    sh4der_blade_params_t p;sh4der_blade_params_default(&p);
    /* DotR's bolt owns timing, tint and fade; use SH4DER only for its inner
     * energy profile. Coordinates below are normalized along each ribbon. */
    sh4der_blade_prepare(frame,&p,tick,1);
}
uint32_t dotrdc_energy_color(const sh4der_blade_frame_t *frame,float along,uint32_t color) {
    unsigned energy=(unsigned)(255*sh4der_blade_intensity(frame,along*.35f,0,.008f)+.5f);
    return dotrdc_effect_color(color,192+((energy&255)*63+127)/255);
}
