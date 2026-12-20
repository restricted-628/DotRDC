#include "practice_batch.h"
#include "render_cache.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
/* Hardware manual 4.3.6: byte position within the two distinct RAM areas. */
static unsigned ram_offset(uintptr_t address,bool oix) {
    return ((address&(oix?0x02000000u:0x2000u))?4096:0)+(address&4095);
}
int main(void) {
    for(unsigned mode=1;mode<=2;++mode) {
        bool seen[8192]={0};uintptr_t base=dotr_render_cache_address(mode);
        for(unsigned i=0;i<8192;++i) {
            unsigned at=ram_offset(base+i,mode==2);assert(!seen[at]);seen[at]=true;
        }
    }
    assert(ram_offset(0x7c001000,true)==ram_offset(0x7c002000,true));
    assert(dotr_render_cache_bits(1)==0x20&&dotr_render_cache_bits(2)==0xa0);
    assert(!dotr_render_cache_bits(0)&&!dotr_render_cache_address(0));
    assert(dotr_render_cache_bits(3)==0x80&&!dotr_render_cache_address(3));
    for(unsigned mode=0;mode<4;++mode)
        assert(!!(dotr_render_cache_bits(mode)&0x20)==!!dotr_render_cache_address(mode));
    enum {N=12};
    uint16_t indices[N]={0,512,0,512,65535,511,65535,511,1024,0,1024,65535};
    pvr_vertex_t corners[N] __attribute__((aligned(32)))={0};
    for(unsigned i=0;i<N;++i)corners[i]=(pvr_vertex_t){.flags=i==N-1?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,.u=i*.03125f,.v=i*.0625f,.argb=0xff010203u+i,.oargb=i};
    pvr_chunk_model_cache_t cache={.vertices=corners,.source_indices=indices};
    practice_batch_span_t span={.first=0,.count=N,.material=0};
    practice_batch_t batch={.cache=&cache,.spans=&span,.count={1,0,0},.capacity=N+1,.projection_capacity=65536};
    pvr_poly_hdr_t header={0};
    pvr_vertex_t reference[N+1] __attribute__((aligned(32))),actual[N+1] __attribute__((aligned(32)));
    pvr_deform_vertex_t *positions=calloc(65536,sizeof(*positions));assert(positions);
    matrix_t matrix __attribute__((aligned(32)))={{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}};
    struct {uint32_t before[8];practice_projected_t entries[512];uint32_t after[8];} guarded __attribute__((aligned(32)));
    memset(&guarded,0xa5,sizeof(guarded));
    practice_projection_workspace_t reuse={.vertices=guarded.entries,.capacity=512,.bounded=true,.generation=65535};
#ifdef __DREAMCAST__
    if(dotr_render_cache_address(DOTR_RENDER_CACHE_MODE))
        reuse.vertices=(practice_projected_t *)dotr_render_cache_address(DOTR_RENDER_CACHE_MODE);
#endif
    for(unsigned frame=0;frame<5;++frame) {
        for(unsigned i=0;i<65536;++i)positions[i].position=(point_t){.x=(float)i+frame,.y=(float)(i%13)-frame,.z=20,.w=1};
        size_t count,vertices,expected_count,expected_vertices;
        assert(!practice_batch_project_positions(&batch,0,&matrix,&header,reference,N+1,&expected_count,&expected_vertices,positions));
        assert(!practice_batch_project_positions_reuse(&batch,0,&matrix,&header,actual,N+1,&count,&vertices,positions,&reuse));
        assert(count==expected_count&&vertices==expected_vertices&&!memcmp(actual,reference,sizeof(actual)));
        assert(reuse.transforms==N); /* All accesses intentionally collide. */
        assert(reuse.generation==frame+1);
    }
    for(unsigned i=0;i<8;++i)assert(guarded.before[i]==0xa5a5a5a5&&guarded.after[i]==0xa5a5a5a5);
    uint32_t generation=reuse.generation;size_t count=17,vertices=19;
    reuse.capacity=3;
    assert(practice_batch_project_positions_reuse(&batch,0,&matrix,&header,actual,N+1,&count,&vertices,positions,&reuse)<0);
    assert(reuse.generation==generation&&count==17&&vertices==19);
    free(positions);
    puts("RENDER CACHE POLICY PASS modes=standard,ORA,OIX,ORA+OIX OIX_only_OCRAM_disabled=1 mapping_bytes=8192 wrong_base_alias_detected=1 collisions=1 source65535=1 generation16_wrap=1 moved_pose=1 corner_UV_color_EOL=1 canaries=1 invalid_capacity_atomic=1 hardware=0");
    return 0;
}
