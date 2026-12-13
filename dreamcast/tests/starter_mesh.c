/* Real Compact cache, material binding and strip emission; controlled
 * texture addresses and an all-visible projection to measure packet demand. */
#include "practice_actor_mesh.h"
#include "practice_actor_atlas.h"
#include "actor_probe.inc"
#include "body_offsets.inc"
#include <string.h>

extern uint8_t bodies[];
static _Alignas(32) uint8_t pool[2*1024*1024], opaque[768*1024], punch[32*1024];
static dotr_model_vertex_t vertices[7040];
static bool visible[7040];
static unsigned cursor, live;
static volatile unsigned checks, errors, line, results[12][4];
#define CHECK(x) do { ++checks; if(!(x)) { if(!errors) line=__LINE__; ++errors; } } while(0)
_Static_assert(DOTR_STARTER_ACTORS == 12, "expected eleven starters and one probe");

int hardware_sys_mode(int *region) { (void)region; return HW_TYPE_RETAIL; }
void *__wrap_aligned_alloc(size_t align, size_t size) {
    CHECK(align && align <= 32 && size <= sizeof(pool)-cursor);
    if(size > sizeof(pool)-cursor) return NULL;
    void *p = pool+cursor;
    cursor += (size+31)&~31u;
    ++live;
    return p;
}
void *__wrap_malloc(size_t size) { return __wrap_aligned_alloc(32,size); }
void *__wrap_calloc(size_t n, size_t size) {
    if(n && size > SIZE_MAX/n) return NULL;
    void *p = __wrap_malloc(n*size);
    return p ? memset(p,0,n*size) : NULL;
}
void __wrap_free(void *p) {
    if(p) {
        CHECK(live);
        if(!--live) cursor=0;
    }
}

static void run(unsigned n, const dotr_practice_actor_plan_t *p) {
    results[n][0] = p->physical_id;
    dotr_practice_actor_view_t view = {.plan=p, .slot=30};
    for(unsigned i=0; i<5; ++i)
        view.body[i] = (dotr_practice_span_t){bodies+body_offsets[n][i],
                            dotr_actor_extents[p->body[i]].logical_bytes};
    view.body[DOTR_ACTOR_BOUNDS] = (dotr_practice_span_t){p->inline_bounds,
        sizeof(float)+sizeof(dotr_model_node_sphere_t)*p->node_count};
    pvr_txr_surface_t surfaces[DOTR_ACTOR_SURFACES];
    pvr_chunk_texture_binding_t bindings[DOTR_ACTOR_SURFACES];
    const dotr_actor_atlas_t *atlas = p->animation ? p->animation->atlas : NULL;
    uintptr_t addr = 0xa4100000u;
    for(unsigned i=0; i<p->surface_count; ++i) {
        unsigned w=p->surface[i].width, h=p->surface[i].height;
        if(atlas && i==p->animation->surface)
            w=h=atlas->side;
        CHECK(!pvr_txr_surface_bind(surfaces+i,(pvr_ptr_t)addr,2*w*h,w,h,
            PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false));
        addr += 2*w*h;
        bindings[i]=(pvr_chunk_texture_binding_t){.identifier=i,.surface=surfaces+i};
    }
    const pvr_chunk_texture_table_t table={bindings,p->surface_count};
    CHECK(!pvr_chunk_texture_table_open(&table,&view.textures));
    pvr_poly_cxt_t base;
    pvr_poly_cxt_col(&base,PVR_LIST_OP_POLY);
    base.depth.comparison=PVR_DEPTHCMP_GEQUAL;
    base.gen.fog_type=PVR_FOG_VERTEX;
    base.gen.specular=true;
    base.txr.env=PVR_TXRENV_MODULATE;
    dotr_practice_actor_mesh_t *mesh=NULL;
    int rc=dotr_practice_actor_mesh_open(&mesh,&view,&base);
    CHECK(!rc && mesh);
    if(rc) { results[n][1]=-rc; return; }
    const dotr_practice_model_draw_t *draw=dotr_practice_actor_mesh_draw(mesh);
    const pvr_chunk_model_cache_t *cache=draw->mesh.cache;
    results[n][1]=cache->strip_count;
    CHECK(draw->mesh.projected_count <= 7040);
    CHECK(draw->has_cutout == (p->physical_id==365));
    unsigned pt=0, corners=0;
    for(size_t i=0; i<cache->strip_count; ++i) {
        unsigned list=draw->materials[i]->m0.list_type;
        CHECK(list==PVR_LIST_OP_POLY || list==PVR_LIST_PT_POLY);
        if(list==PVR_LIST_PT_POLY) {
            ++pt;
            corners+=cache->strips[i].vertex_count;
            CHECK(i>=947 && i<973);
        }
    }
    if(p->physical_id==365) CHECK(pt==26 && corners==138);
    dotr_field_packet_buffer_t op={opaque,sizeof(opaque),0}, cut={punch,sizeof(punch),0};
    if(atlas)
        rc=dotr_actor_atlas_emit(atlas,atlas->base,p->surface+p->animation->surface,
             &draw->mesh,vertices,visible,draw->materials,16,&op);
    else
        rc=dotr_retained_field_emit_split(&draw->mesh,vertices,visible,draw->materials,16,&op,&cut);
    CHECK(!rc && op.bytes+cut.bytes>=cache->vertex_count*32);
    CHECK(!!cut.bytes==!!pt);
    CHECK(op.bytes+cut.bytes <= 256*1024);
    if(p->physical_id==365)
        CHECK(op.bytes==217472 && cut.bytes==4448);
    results[n][2]=op.bytes;
    results[n][3]=cut.bytes;
    dotr_practice_actor_mesh_close(mesh);
    CHECK(!live);
}

__attribute__((noinline)) void mesh_result(void) { __asm__ volatile(""); }
int main(void) {
    memset(visible,1,sizeof(visible));
    unsigned total=sizeof(dotr_actor_plans)/sizeof(*dotr_actor_plans);
    for(unsigned i=0; i<DOTR_STARTER_ACTORS; ++i)
        run(i,&dotr_actor_plans[total-DOTR_STARTER_ACTORS+i]);
    mesh_result();
    return errors!=0;
}
