#include "practice_lighting.h"
#include "practice_motion_assets.h"
#include <assert.h>
#include <stdio.h>
static void *read_asset(const char *root,const char *name,size_t bytes) {
    char path[2048];snprintf(path,sizeof(path),"%s%s",root,name+3);
    FILE *f=fopen(path,"rb");assert(f);
    void *data=aligned_alloc(32,(bytes+31)&~31u);assert(data);
    assert(fread(data,1,bytes,f)==bytes&&fgetc(f)==EOF);fclose(f);return data;
}
static unsigned channel(double value) {return (unsigned)(fmin(1,fmax(0,value))*255+.5);}
int main(int argc,char **argv) {
    assert(argc==2);unsigned models=0,poses=0;size_t samples=0;double error=0;
    practice_light_work_t *work=aligned_alloc(32,sizeof(*work));assert(work);
    for(unsigned id=0;id<sizeof(practice_animations)/sizeof(*practice_animations);++id) {
        const __typeof__(practice_animations[0]) *a=practice_animations+id;
        if(!a->path)continue;
        const __typeof__(practice_normal_assets[0]) *b=practice_normal_assets+id;
        void *motion_data=read_asset(argv[1],a->path,a->bytes),*normal_data=read_asset(argv[1],b->path,b->bytes);
        practice_motion_t m;assert(practice_motion_open(&m,motion_data,a->bytes,a->vertices));
        practice_lighting_t n;assert(practice_lighting_open(&n,normal_data,b->bytes,&m,a->crc));
        practice_lighting_t optimized;assert(practice_lighting_open(&optimized,normal_data,b->bytes,&m,a->crc));
        practice_lighting_t rejected=n;
        assert(!practice_lighting_open(&rejected,normal_data,b->bytes-1,&m,a->crc)&&!memcmp(&n,&rejected,sizeof(n)));
        assert(!practice_lighting_open(&rejected,normal_data,b->bytes,&m,a->crc^1));
        uint32_t *h=normal_data,old=h[10];h[10]=UINT32_MAX;
        assert(!practice_lighting_open(&rejected,normal_data,b->bytes,&m,a->crc));h[10]=old;
        uint16_t *ids=(void *)n.indices,saved=ids[1];ids[1]=ids[0];
        assert(!practice_lighting_open(&rejected,normal_data,b->bytes,&m,a->crc));ids[1]=saved;
        double *reference=calloc((size_t)m.vertex_count*3,sizeof(double));assert(reference);
        uint32_t *saved_colors=malloc(m.vertex_count*4);assert(saved_colors);
        for(unsigned frame=0;frame<m.frame_count;++frame) {
            assert(practice_motion_pose(&m,frame));memset(reference,0,m.vertex_count*3*sizeof(double));
            for(unsigned joint=0;joint<m.joint_count;++joint) {
                const float *p=(const float *)&m.palettes[(size_t)frame*m.joint_count+joint];
                const float *normal=(const float *)&n.palettes[(size_t)frame*m.joint_count+joint];
                double a=p[0],b=p[4],c=p[8],d=p[1],e=p[5],f=p[9],g=p[2],h=p[6],i=p[10];
                double inverse[9]={e*i-f*h,f*g-d*i,d*h-e*g,c*h-b*i,a*i-c*g,b*g-a*h,b*f-c*e,c*d-a*f,a*e-b*d};
                double determinant=a*inverse[0]+b*inverse[1]+c*inverse[2];assert(fabs(determinant)>1e-20);
                for(unsigned k=0;k<9;++k)inverse[k]/=determinant;
                /* Independent inverse-transpose contract: M^T*N == I. */
                for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c) {
                    double v=0,magnitude=0;for(unsigned k=0;k<3;++k){double term=(double)p[r*4+k]*normal[c*4+k];v+=term;magnitude+=fabs(term);}
                    /* Some authored joints flatten an axis by 100000:1.
                     * Bound cancellation error relative to the products;
                     * normalized direction accuracy is checked separately. */
                    assert(fabs(v-(r==c))<.000002*fmax(1,magnitude));
                }
                const practice_joint_t *group=m.joints+joint;
                for(unsigned k=0;k<group->count;++k) {
                    unsigned at=group->first+k;const practice_weight_t *weight=m.weights+at;
                    for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)
                        reference[3*weight->vertex+r]+=inverse[3*r+c]*n.normals[at][c]/4096*weight->weight;
                }
            }
            for(unsigned v=0;v<m.vertex_count;++v) {
                double *p=reference+3*v,len=sqrt(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]);
                if(len)for(unsigned k=0;k<3;++k)p[k]/=len;
            }
            for(unsigned side=0;side<2;++side) {
                float facing=side?1:-1;shz_mat4x4_t before,after;shz_xmtrx_store_4x4(&before);
                assert(practice_lighting_pose(&n,&m,facing,practice_light_direction,work));
                shz_xmtrx_store_4x4(&after);assert(!memcmp(&before,&after,sizeof(before)));
                for(unsigned mat=0;mat<n.material_count;++mat) {
                    const practice_joint_t *g=n.groups+mat;const practice_light_material_t *material=n.materials+mat;
                    for(unsigned k=0;k<g->count;++k) {
                        unsigned index=n.indices[g->first+k];const double *v=reference+3*index;
                        const vector_t *actual=&m.vertices[index].normal;
                        for(unsigned c=0;c<3;++c) {double e=fabs((&actual->x)[c]-v[c]);if(e>error)error=e;assert(e<.0001);}
                        double dl=0,dot=0;for(unsigned c=0;c<3;++c){double d=practice_light_direction[c];dl+=d*d;dot+=v[c]*(c==1?1:facing)*d;}
                        dot=fmax(0,dot/sqrt(dl));assert((n.colors[index]>>24)==255);
                        for(unsigned c=0;c<3;++c) {
                            int expected=channel(material->ambient[c]+material->diffuse[c]*dot);
                            int got=(n.colors[index]>>(16-8*c))&255;assert(abs(got-expected)<=1);
                        }
                        ++samples;
                    }
                }
                memcpy(saved_colors,n.colors,m.vertex_count*4);
                assert(practice_lighting_render(&optimized,&m,facing,practice_light_direction,work));
                assert(!memcmp(optimized.colors,saved_colors,m.vertex_count*4));
                if(optimized.constant_colors)assert(optimized.constant_ready&&!optimized.last_normal_generation);
                memset(work,0xa5,sizeof(*work)); /* Cached pose must not consult stale workspace. */
                assert(practice_lighting_pose(&n,&m,facing,practice_light_direction,work));
                assert(!memcmp(saved_colors,n.colors,m.vertex_count*4));
            }
            ++poses;
        }
        /* A culled intervening pose clears motion normals. Returning to the
         * previous frame on the opposite side must still rebuild them. */
        assert(practice_motion_pose(&m,0)&&practice_lighting_pose(&n,&m,1,practice_light_direction,work));
        assert(practice_motion_pose(&m,1)&&practice_motion_pose(&m,0));
        assert(practice_lighting_pose(&n,&m,-1,practice_light_direction,work));
        assert(n.last_normal_generation==m.generation);
        /* Nonzero diffuse must select the full path, including facing changes.
         * This fixture alteration is restored before releasing either view. */
        practice_light_material_t *material=(void *)n.materials;
        float diffuse[3];memcpy(diffuse,material->diffuse,sizeof(diffuse));
        material->diffuse[0]=.25f;material->diffuse[1]=.35f;material->diffuse[2]=.5f;
        practice_lighting_t dynamic;assert(practice_lighting_open(&dynamic,normal_data,b->bytes,&m,a->crc));
        assert(!dynamic.constant_colors);
        for(unsigned side=0;side<2;++side) {
            float facing=side?1:-1;n.last_light_generation=0;
            assert(practice_lighting_pose(&n,&m,facing,practice_light_direction,work));
            assert(practice_lighting_render(&dynamic,&m,facing,practice_light_direction,work));
            assert(!memcmp(n.colors,dynamic.colors,m.vertex_count*4));
            assert(dynamic.last_normal_generation==m.generation);
        }
        memcpy(material->diffuse,diffuse,sizeof(diffuse));free(dynamic.colors);
        free(saved_colors);free(reference);free(optimized.colors);free(n.colors);free(m.vertices);free(normal_data);free(motion_data);++models;
    }
    free(work);
    printf("ANIMATED LIGHTING HOST PASS models=%u poses=%u samples=%zu normal_error=%g inverse_transpose=1 sides=2 prepared_materials=1 cached_pose=1 malformed_rejected=1 XMTRX_preserved=1 constant_color_parity=1 nonzero_diffuse_fallback=1 GPU=0 OIX_execution=0\n",models,poses,samples,error);
    return 0;
}
