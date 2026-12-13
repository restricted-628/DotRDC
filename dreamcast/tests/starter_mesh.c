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
static _Alignas(32) uint8_t translucent[112*1024];
static volatile unsigned checks, errors, line, results[17][5];
#define CHECK(x) do { ++checks; if(!(x)) { if(!errors) line=__LINE__; ++errors; } } while(0)
_Static_assert(DOTR_STARTER_ACTORS == 17, "expected every starter");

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
        if(p->secondary && p->secondary->surface == i)
            CHECK(!pvr_txr_surface_bind_vq(surfaces+i,(pvr_ptr_t)addr,6144,128,128,
                PVR_TXR_SURFACE_ARGB1555,256,false));
        else CHECK(!pvr_txr_surface_bind(surfaces+i,(pvr_ptr_t)addr,2*w*h,w,h,
            PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false));
        addr += 2*w*h;
        bindings[i]=(pvr_chunk_texture_binding_t){.identifier=i,.surface=surfaces+i};
    }
    const pvr_chunk_texture_table_t table={bindings,p->surface_count};
    CHECK(!pvr_chunk_texture_table_open(&table,&view.textures));
    pvr_chunk_texture_binding_t alternate[DOTR_ACTOR_SURFACES];
    pvr_txr_surface_t blink;
    if(p->animation && !atlas) {
        unsigned index=p->animation->surface;
        memcpy(alternate,bindings,p->surface_count*sizeof(*bindings));
        CHECK(!pvr_txr_surface_bind(&blink,(pvr_ptr_t)addr,32768,128,128,
            PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false));
        alternate[index].surface=&blink;
        const pvr_chunk_texture_table_t other={alternate,p->surface_count};
        CHECK(!pvr_chunk_texture_table_open(&other,&view.animated_textures));
    }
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
    if(p->animation && !atlas) {
        const dotr_practice_model_draw_t *alt=dotr_practice_actor_mesh_animated_draw(mesh);
        CHECK(alt && alt->has_cutout==draw->has_cutout && alt->has_blend==draw->has_blend);
        CHECK(alt && alt->mesh.cache==draw->mesh.cache && alt->materials!=draw->materials);
        if(alt) draw=alt;
    }
    const pvr_chunk_model_cache_t *cache=draw->mesh.cache;
    results[n][1]=cache->strip_count;
    CHECK(draw->mesh.projected_count <= 7040);
    CHECK(draw->has_cutout == (p->physical_id==365 || p->physical_id==612));
    unsigned alpha[256]={0};
    switch(p->physical_id) {
        case 95: alpha[126]=28; alpha[177]=52; break;
        case 152: alpha[227]=37; break;
        case 539: alpha[177]=382; break;
        case 612: alpha[126]=139; alpha[151]=135; alpha[177]=44; break;
        case 670: alpha[151]=1532; alpha[203]=50; break;
    }
    unsigned pt=0, corners=0;
    for(size_t i=0; i<cache->strip_count; ++i) {
        unsigned list=draw->materials[i]->m0.list_type;
        CHECK(list==PVR_LIST_OP_POLY || list==PVR_LIST_PT_POLY || list==PVR_LIST_TR_POLY);
        if(list==PVR_LIST_PT_POLY) {
            CHECK(!draw->materials[i]->m2.txralpha_dis && draw->materials[i]->m2.shading==PVR_TXRENV_MODULATE);
            ++pt;
            corners+=cache->strips[i].vertex_count;
            if(p->physical_id==365) CHECK(i>=947 && i<973);
        }
    }
    if(p->physical_id==365) CHECK(pt==26 && corners==138);
    if(p->physical_id==612) CHECK(corners==406);
    dotr_field_packet_buffer_t op={opaque,sizeof(opaque),0}, cut={punch,sizeof(punch),0};
    dotr_field_packet_buffer_t tr={translucent,sizeof(translucent),0};
    if(draw->has_cutout || draw->has_blend) {
        dotr_field_mixed_t mixed={.additive=0x010203};
        if(p->secondary)
            CHECK(!dotr_actor_sheet_view(&mixed,p,7));
        tr.capacity=0;
        if(draw->has_blend) {
            CHECK(dotr_retained_field_emit_mixed(&draw->mesh,vertices,visible,draw->materials,
                16,&mixed,&op,&cut,&tr)==-ENOSPC);
            CHECK(!op.bytes && !cut.bytes && !tr.bytes);
        }
        tr.capacity=sizeof(translucent);
        rc=dotr_retained_field_emit_mixed(&draw->mesh,vertices,visible,draw->materials,
            16,&mixed,&op,&cut,&tr);
        CHECK(!!tr.bytes==draw->has_blend);
        unsigned first=0, moving=0;
        for(size_t j=0; j<cache->strip_count; ++j)
            if(cache->strips[j].state.texture.identifier==8 && p->secondary)
                { first=cache->strips[j].first_vertex; break; }
        for(size_t j=0; j<tr.bytes; j+=32) {
            pvr_vertex_t v;
            memcpy(&v,translucent+j,sizeof(v));
            if(v.flags!=PVR_CMD_VERTEX && v.flags!=PVR_CMD_VERTEX_EOL) {
                pvr_poly_hdr_t h;
                memcpy(&h,translucent+j,sizeof(h));
                CHECK(h.m1.depth_write_dis && h.m2.alpha && h.m0.list_type==PVR_LIST_TR_POLY);
                CHECK(h.m2.shading==PVR_TXRENV_MODULATEALPHA && !h.m2.txralpha_dis && h.m0.oargb_en);
                CHECK(h.m2.blend_src==PVR_BLEND_SRCALPHA && h.m2.blend_dst==PVR_BLEND_INVSRCALPHA);
                continue;
            }
            unsigned a=v.argb>>24;
            CHECK(alpha[a]>0 && v.oargb==0xff010203);
            --alpha[a];
            if(p->secondary && a==151) {
                const pvr_vertex_t *src=cache->vertices+first+moving++;
                CHECK(v.u==src->u+38.0f/128 && v.v==src->v*0.5f+68.0f/128);
            }
        }
        if(p->secondary) CHECK(moving==1532);
        for(size_t j=0; j<cut.bytes; j+=32) {
            pvr_vertex_t v;
            memcpy(&v,punch+j,sizeof(v));
            if(v.flags==PVR_CMD_VERTEX || v.flags==PVR_CMD_VERTEX_EOL)
                CHECK(v.oargb==0xff010203);
        }
    } else if(atlas)
        rc=dotr_actor_atlas_emit(atlas,atlas->base,p->surface+p->animation->surface,
             &draw->mesh,vertices,visible,draw->materials,16,&op);
    else
        rc=dotr_retained_field_emit_split(&draw->mesh,vertices,visible,draw->materials,16,&op,&cut);
    for(unsigned a=0;a<256;++a) CHECK(!alpha[a]);
    CHECK(!rc && op.bytes+cut.bytes+tr.bytes>=cache->vertex_count*32);
    CHECK(!!cut.bytes==!!pt);
    CHECK(op.bytes+cut.bytes <= 256*1024);
    if(p->physical_id==365)
        CHECK(op.bytes==217472 && cut.bytes==4448);
    results[n][2]=op.bytes;
    results[n][3]=cut.bytes;
    results[n][4]=tr.bytes;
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
