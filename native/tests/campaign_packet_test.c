#include <assert.h>
#include <stdbool.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "campaign_assets.h"
#include "stone_projection.h"
static stone_projection_t *stone_projected;
typedef struct {float x,y,z,nx,ny,nz,u,v;} stone_vertex_t;
static stone_vertex_t *stone_vertices;
static const uint16_t *stone_indices;
typedef struct {uint32_t flags;float x,y,z,u,v;uint32_t argb,oargb;} pvr_vertex_t;
typedef struct {float x,y,z,u,v;uint32_t color;} projected_vertex_t;
enum {PVR_CMD_VERTEX=0xe0000000u,PVR_CMD_VERTEX_EOL=0xf0000000u};
typedef struct {unsigned char *bytes;size_t size,capacity,calls;} capture_t;
static capture_t actual,reference;
static void append(capture_t *out,const void *data,size_t bytes) {
    assert(bytes&&!(bytes&31));
    if(out->size+bytes>out->capacity) {
        out->capacity=(out->size+bytes)*2;
        out->bytes=realloc(out->bytes,out->capacity);assert(out->bytes);
    }
    memcpy(out->bytes+out->size,data,bytes);out->size+=bytes;++out->calls;
}
static int pvr_prim(const void *data,size_t bytes) {assert(!((uintptr_t)data&31));append(&actual,data,bytes);return 0;}
static void reference_submit(const projected_vertex_t *p,unsigned count) {
    pvr_vertex_t v[256];assert(count<=256);
    for(unsigned i=0;i<count;++i) {
        float q=1.0f/p[i].z;
        v[i]=(pvr_vertex_t){.flags=i+1==count?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
            .x=320+800*p[i].x*q,.y=(224-800*0.94f*p[i].y*q)*(480.0f/448),
            .z=q,.u=p[i].u,.v=p[i].v,.argb=p[i].color,.oargb=0};
    }
    append(&reference,v,count*sizeof(*v));
}
#include "campaign_packet_impl.inc"
int main(int argc,char **argv) {
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);
    float (*source)[8]=malloc(CAMPAIGN_UNIQUE_VERTEX_COUNT*sizeof(*source));assert(source);
    assert(fread(source,sizeof(*source),CAMPAIGN_UNIQUE_VERTEX_COUNT,f)==CAMPAIGN_UNIQUE_VERTEX_COUNT);
    uint16_t *indices=malloc(CAMPAIGN_VERTEX_COUNT*sizeof(*indices));assert(indices);
    assert(fread(indices,2,CAMPAIGN_VERTEX_COUNT,f)==CAMPAIGN_VERTEX_COUNT&&fgetc(f)==EOF);fclose(f);
    stone_vertices=(void *)source;stone_indices=indices;
    stone_projected=calloc(CAMPAIGN_UNIQUE_VERTEX_COUNT,sizeof(*stone_projected));assert(stone_projected);
    size_t checked=0,clipped=0,old_calls=0,new_calls=0,transforms=0;
    for(unsigned view=0;view<48;++view) {
        stone_batch_active=view<24;
        actual.size=reference.size=actual.calls=reference.calls=0;
        int texture=-1;float angle=(view%24)*.27f,c=cosf(angle),s=sinf(angle);
        shz_mat4x4_t matrix={0};
        matrix.col[0]=shz_vec4_init(c,0,-s,0);matrix.col[1]=shz_vec4_init(0,1,0,0);
        matrix.col[2]=shz_vec4_init(s,0,c,0);matrix.col[3]=shz_vec4_init(0,0,(view%3)*512,1);
        shz_xmtrx_load_4x4(&matrix);
        memset(stone_projected,0xff,CAMPAIGN_UNIQUE_VERTEX_COUNT*sizeof(*stone_projected));
        stone_projection_prepare(stone_projected,source,CAMPAIGN_UNIQUE_VERTEX_COUNT,sizeof(*source));
        for(unsigned j=0;j<CAMPAIGN_STRIP_COUNT;++j) {
            const campaign_strip_t *strip=campaign_strips+j;
            if(texture!=strip->texture) {
                uint32_t h[8] __attribute__((aligned(32)))={0x80840012,strip->texture};
                stone_flush();pvr_prim(h,sizeof(h));append(&reference,h,sizeof(h));texture=strip->texture;
            }
            projected_vertex_t p[256];bool crossing=false;
            for(unsigned i=0;i<strip->count;++i) {
                unsigned id=indices[strip->first+i];assert(id<CAMPAIGN_UNIQUE_VERTEX_COUNT);
                const float *v=source[id];
                shz_vec4_t direct=shz_xmtrx_transform_vec4(shz_vec4_init(v[0],v[1],v[2],1));
                const stone_projection_t *cached=stone_projected+id;
                if(direct.z>=1) {
                    float q=1.0f/direct.z;
                    assert(cached->x==320+800*direct.x*q);
                    assert(cached->y==(224-800*0.94f*direct.y*q)*(480.0f/448));
                    assert(cached->q==q);
                }
                float px=800*direct.x,py=752*direct.y;
                unsigned outside=(direct.z<1?1:0)|(px < -320*direct.z?2:0)|(px>320*direct.z?4:0)|(py < -224*direct.z?8:0)|(py>224*direct.z?16:0);
                assert(cached->tag==outside);
                p[i]=(projected_vertex_t){direct.x,direct.y,direct.z,v[6],v[7],0xff123456u+i*65537u};crossing|=direct.z<1;
            }
            if(!crossing) {
                if(stone_batch_active)stone_submit_indexed(strip->first,strip->count,p);
                else stone_submit(p,strip->count);
                reference_submit(p,strip->count);
            }
            else for(unsigned i=2;i<strip->count;++i) {
                projected_vertex_t tri[3]={p[i-2],p[i-1],p[i]};clipped_triangle(tri);reference_clipped_triangle(tri);++clipped;
            }
            if(!stone_batch_active)assert(!stone_packet_count);
        }
        stone_flush();assert(!stone_packet_count);
        assert(actual.size==reference.size&&!memcmp(actual.bytes,reference.bytes,actual.size));
        checked+=actual.size;old_calls+=reference.calls;new_calls+=actual.calls;
        transforms+=CAMPAIGN_UNIQUE_VERTEX_COUNT;
        shz_mat4x4_t after;shz_xmtrx_store_4x4(&after);assert(!memcmp(&matrix,&after,sizeof(matrix)));
    }
    printf("DOTR CAMPAIGN PACKET PASS views=48 bytes=%zu clipped_triangles=%zu old_calls=%zu actual_calls=%zu scratch_bytes=%zu exact_stream=1 immediate_consumers_preserved=1 GPU=0\n",checked,clipped,old_calls,new_calls,sizeof(stone_packets));
    printf("DOTR STONE PROJECTION PASS transforms=%zu previous=%zu fresh_camera_projection=1 clip_mask=1 reciprocal_packets=exact XMTRX_preserved=1\n",transforms,(size_t)48*CAMPAIGN_VERTEX_COUNT);
    free(stone_projected);free(indices);free(source);free(actual.bytes);free(reference.bytes);return 0;
}
