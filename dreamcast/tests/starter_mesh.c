/* Real Compact cache, material binding and strip emission; controlled
 * texture addresses and an all-visible projection to measure packet demand. */
#include "practice_actor_mesh.h"
#include "board_lod.h"
#include "actor_sheet.h"
#include "practice_actor_page.h"
#include "practice_actor_atlas.h"
#include "practice_actor_plan.inc"
#include "body_offsets.inc"
#include <string.h>

extern uint8_t bodies[];
static _Alignas(32) uint8_t pool[2*1024*1024], opaque[(768+112)*1024], punch[112*1024];
static dotr_model_vertex_t vertices[7040];
static bool visible[7040];
static unsigned cursor, live;
#define PROBE_COUNT (sizeof(body_offsets)/sizeof(*body_offsets))
#ifdef BOARD_LOD_PROBE
#define RESULT_WIDTH 6
#else
#define RESULT_WIDTH 5
#endif
static volatile unsigned checks, errors, line, results[PROBE_COUNT][RESULT_WIDTH];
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

static void run(unsigned n, const dotr_practice_actor_plan_t *p,
                const dotr_model_extent_t *ranges, const uint8_t *identifiers,
                const uint8_t *books) {
    results[n][0] = p->physical_id;
    dotr_practice_actor_view_t view = {.plan=p, .slot=30};
    dotr_sheet_state_t sheet;
    dotr_texture_cursor_t cursors[DOTR_SHEET_TRACKS];
    if(p->program && p->program->tracks_count) {
        CHECK(!dotr_actor_sheet_init(&sheet,cursors,p->program));
        view.sheet=&sheet;
    }
    for(unsigned i=0; i<5; ++i)
        view.body[i] = (dotr_practice_span_t){bodies+body_offsets[n][i],
                            ranges[p->body[i]].logical_bytes};
    view.body[DOTR_ACTOR_BOUNDS] = (dotr_practice_span_t){p->inline_bounds,
        sizeof(float)+sizeof(dotr_model_node_sphere_t)*p->node_count};
#ifdef BOARD_LOD_PROBE
    if(!p->inline_bounds) view.body[DOTR_ACTOR_BOUNDS].data = bodies+body_offsets[n][5];
    dotr_practice_span_t resident[DOTR_ACTOR_MOTIONS] = {0};
    view.resident = resident;
#endif
    pvr_txr_surface_t surfaces[DOTR_ACTOR_SURFACES];
    pvr_chunk_texture_binding_t bindings[DOTR_ACTOR_SURFACES];
    const dotr_actor_atlas_t *atlas = p->animation ? p->animation->atlas : NULL;
    uintptr_t addr = 0xa4100000u;
    for(unsigned i=0; i<p->surface_count; ++i) {
        unsigned w=p->surface[i].width, h=p->surface[i].height;
        bool graded=false;
        for(unsigned j=0;p->program && j<p->program->image_count;++j) {
            const dotr_sheet_image_t *img=p->program->images+j;
            if(img->surface==i) { w=img->width; h=img->height; graded=img->graded; }
        }
        if(atlas && i==p->animation->surface)
            w=h=atlas->side;
        if(p->tertiary && (p->secondary->surface == i || p->tertiary->surface == i))
            w=h=128;
        if(books && books[i])
            CHECK(!pvr_txr_surface_bind_vq(surfaces+i,(pvr_ptr_t)addr,
                ranges[DOTR_PAGE_IMAGES+i].stored_bytes,w,h,PVR_TXR_SURFACE_ARGB1555,4u*books[i],false));
        else if(p->secondary && p->secondary->surface == i && !p->tertiary)
            CHECK(!pvr_txr_surface_bind_vq(surfaces+i,(pvr_ptr_t)addr,6144,128,128,
                PVR_TXR_SURFACE_ARGB1555,256,false));
        else CHECK(!pvr_txr_surface_bind(surfaces+i,(pvr_ptr_t)addr,2*w*h,w,h,
            graded ? PVR_TXR_SURFACE_ARGB4444 : PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false));
        addr += 2*w*h;
        bindings[i]=(pvr_chunk_texture_binding_t){.identifier=identifiers ? identifiers[i] : i,
                                                  .surface=surfaces+i};
    }
    const pvr_chunk_texture_table_t table={bindings,p->surface_count};
    CHECK(!pvr_chunk_texture_table_open(&table,&view.textures));
    pvr_chunk_texture_binding_t alternate[DOTR_ACTOR_SURFACES];
    const dotr_actor_cycle_t *cycle=p->animation ? p->animation->cycle : NULL;
    pvr_txr_surface_t blink, other_blink;
    if(p->animation && !atlas && (!cycle || cycle->second)) {
        unsigned index=p->animation->surface;
        memcpy(alternate,bindings,p->surface_count*sizeof(*bindings));
        unsigned w=p->surface[index].width, h=p->surface[index].height;
        CHECK(!pvr_txr_surface_bind(&blink,(pvr_ptr_t)addr,2*w*h,w,h,
            PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false));
        alternate[index].surface=&blink;
        if(cycle) {
            index=cycle->second;
            addr+=2*w*h;
            w=p->surface[index].width;
            h=p->surface[index].height;
            CHECK(!pvr_txr_surface_bind(&other_blink,(pvr_ptr_t)addr,2*w*h,w,h,
                PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false));
            alternate[index].surface=&other_blink;
        }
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
#ifdef BOARD_LOD_PROBE
    CHECK(draw->mesh.actor && draw->mesh.actor!=draw->board_lod);
    const float m[16] = {[10]=1, [14]=235};
    const float pos[3] = {0,0,4}, near[3] = {0}, far[3] = {0,0,1};
    CHECK(!dotr_board_distant(20,false,m,pos,near));
    CHECK(dotr_board_distant(31,false,m,pos,far));
    CHECK(!dotr_board_distant(32,false,m,pos,far));
    CHECK(!dotr_board_distant(20,true,m,pos,far));
    CHECK(!dotr_board_distant(30,false,m,pos,NULL));
    const dotr_actor_geometry_t *tier=draw->board_lod;
    if(tier)
        results[n][5]=(sizeof(*tier)+tier->strip_count*sizeof(*tier->strips)+tier->vertex_count*
            (sizeof(*tier->uv)+sizeof(*tier->indices)+(tier->offsets ? 4 : 0))+31)&~31u;
    for(unsigned j=0; j<3; ++j) {
        dotr_retained_field_mesh_t shape=draw->mesh;
        if(tier && dotr_board_distant(20,false,m,pos,j==1 ? far : near)) shape.actor=tier;
        dotr_field_packet_buffer_t op={opaque,sizeof(opaque),0}, pt={punch,sizeof(punch),0};
        dotr_field_packet_buffer_t tr={opaque+768*1024,112*1024,0};
        op.capacity=768*1024;
        dotr_field_mixed_t mixed={0};
        CHECK(!dotr_retained_field_emit_actor(&shape,vertices,visible,draw->materials,
            16,&mixed,&op,&pt,&tr,NULL,NULL));
        unsigned bytes=op.bytes+pt.bytes+tr.bytes;
        if(!j) results[n][1]=bytes;
        else if(j==1) {
            results[n][2]=op.bytes;
            results[n][3]=pt.bytes;
            results[n][4]=tr.bytes;
            CHECK(draw->board_lod ? bytes<results[n][1] : bytes==results[n][1]);
        } else CHECK(bytes==results[n][1]);
    }
    dotr_practice_actor_mesh_close(mesh);
    CHECK(!live);
    return;
#endif
    CHECK(draw->fixed_actor_textures == (!atlas && !p->secondary && !p->tertiary));
    if(p->animation && !atlas && (!cycle || cycle->second)) {
        const dotr_practice_model_draw_t *alt=dotr_practice_actor_mesh_animated_draw(mesh);
        CHECK(alt && alt->has_cutout==draw->has_cutout && alt->blend_packets==draw->blend_packets);
        CHECK(alt && alt->mesh.cache==draw->mesh.cache && alt->materials!=draw->materials);
        CHECK(alt && alt->fixed_actor_textures==draw->fixed_actor_textures);
        if(alt) draw=alt;
    }
    const pvr_chunk_model_cache_t *cache=draw->mesh.cache;
    results[n][1]=cache->strip_count;
    CHECK(draw->mesh.projected_count <= 7040);
    CHECK(draw->joint_count <= DOTR_ACTOR_MAX_JOINTS && p->node_count <= DOTR_ACTOR_MAX_NODES);
    CHECK(draw->has_cutout == (p->physical_id==365 || p->physical_id==612 || p->physical_id==53 || p->physical_id==668 || p->physical_id==677));
    unsigned alpha[256]={0}, added[256]={0};
#ifdef FIELD_MESH_PROBE
    memcpy(alpha,expected_alpha[n][0],sizeof(alpha));
    memcpy(added,expected_alpha[n][1],sizeof(added));
#else
    switch(p->physical_id) {
        case 95: alpha[126]=28; alpha[177]=52; break;
        case 152: alpha[227]=37; break;
        case 539: alpha[177]=382; break;
        case 612: alpha[126]=139; alpha[151]=135; alpha[177]=44; break;
        case 670: alpha[151]=1532; alpha[203]=50; break;
        case 682: alpha[126]=618; alpha[203]=168; alpha[76]=20; break;
    }
#endif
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
    const dotr_field_counts_t full={draw->opaque_packets,draw->cutout_packets,draw->blend_packets};
    dotr_field_packet_buffer_t op={opaque,768*1024,0}, cut={punch,sizeof(punch),0};
    dotr_field_packet_buffer_t tr={opaque+op.capacity,112*1024,0};
    if(draw->has_cutout || draw->blend_packets || view.sheet) {
        dotr_field_mixed_t mixed = draw->sheet_phase ? *draw->sheet_phase : (dotr_field_mixed_t){0};
        mixed.additive=0x010203;
        CHECK(mixed.program==view.sheet);
        if(p->secondary)
            CHECK(!dotr_actor_sheet_view(mixed.sheets,p,p->secondary,7));
        if(p->tertiary)
            CHECK(!dotr_actor_sheet_view(mixed.sheets+1,p,p->tertiary,4));
        tr.capacity=0;
        if(draw->blend_packets) {
            CHECK(dotr_retained_field_emit_mixed(&draw->mesh,vertices,visible,draw->materials,
                16,&mixed,&op,&cut,&tr)==-ENOSPC);
            CHECK(!op.bytes && !cut.bytes && !tr.bytes);
        }
        tr.capacity=112*1024;
        mixed.borrow_opaque=true;
        if(p->physical_id==551) {
            /* A full opaque span must refuse the transfer without moving
             * an older actor. A retry with slack must preserve its prefix. */
            op.bytes=op.capacity;
            tr.bytes=32;
            memset(tr.packets,0x55,tr.bytes);
            CHECK(dotr_retained_field_emit_mixed(&draw->mesh,vertices,visible,draw->materials,
                16,&mixed,&op,&cut,&tr)==-ENOSPC);
            CHECK(op.bytes==op.capacity && !cut.bytes && tr.bytes==32 &&
                  tr.packets==opaque+768*1024 && tr.capacity==112*1024);
            op.bytes=0;
            CHECK(!dotr_retained_field_emit_mixed(&draw->mesh,vertices,visible,draw->materials,
                16,&mixed,&op,&cut,&tr));
            CHECK(tr.capacity>112*1024 && tr.bytes==tr.capacity);
            for(unsigned k=0;k<32;++k) CHECK(((uint8_t *)tr.packets)[k]==0x55);
            op.bytes=cut.bytes=tr.bytes=0;
            op.capacity=768*1024;
            tr.packets=opaque+op.capacity;
            tr.capacity=112*1024;
        }
        rc=dotr_retained_field_emit_actor(&draw->mesh,vertices,visible,draw->materials,
            16,&mixed,&op,&cut,&tr,NULL,&full);
        CHECK(tr.packets==opaque+op.capacity && op.capacity+tr.capacity==sizeof(opaque));
        CHECK(op.bytes<=op.capacity && tr.bytes<=tr.capacity);
        CHECK(tr.bytes==32u*draw->blend_packets);
        if(p->physical_id==682) {
            /* Both animated spans are opaque and precede the first
             * translucent strip. Compare each emitted UV with the
             * immutable source, including both boundaries. */
            unsigned k=0;
            for(size_t j=0; j<op.bytes && k<cache->strips[398].first_vertex; j+=32) {
                pvr_vertex_t v;
                memcpy(&v,opaque+j,sizeof(v));
                if(v.flags!=PVR_CMD_VERTEX && v.flags!=PVR_CMD_VERTEX_EOL) continue;
                const pvr_vertex_t *src=cache->vertices+k;
                if(k<cache->strips[327].first_vertex)
                    CHECK(v.u==src->u && v.v==src->v);
                else {
                    float dv=k<cache->strips[355].first_vertex ? 69.0f : 35.0f;
                    CHECK(v.u==src->u+38.0f/128 && v.v==src->v*0.5f+dv/128);
                }
                ++k;
            }
            CHECK(k==cache->strips[398].first_vertex);
        }
        unsigned first=0, moving=0;
        for(size_t j=0; j<cache->strip_count; ++j)
            if(cache->strips[j].state.texture.identifier==8 && p->secondary)
                { first=cache->strips[j].first_vertex; break; }
        unsigned *expected = NULL;
        unsigned inversions=0;
        for(size_t j=0; j<tr.bytes; j+=32) {
            pvr_vertex_t v;
            memcpy(&v,(uint8_t *)tr.packets+j,sizeof(v));
            if(v.flags!=PVR_CMD_VERTEX && v.flags!=PVR_CMD_VERTEX_EOL) {
                pvr_poly_hdr_t h;
                memcpy(&h,(uint8_t *)tr.packets+j,sizeof(h));
                if(h.m2.blend_src==PVR_BLEND_INVDESTCOLOR) {
                    CHECK(p->physical_id==679 && h.m2.blend_dst==PVR_BLEND_ZERO && h.m1.depth_write_dis);
                    CHECK(inversions ? j>160 : j==0);
                    CHECK(j+160<=tr.bytes);
                    ++inversions;
                    j+=128;
                    expected=NULL;
                    continue;
                }
                CHECK(h.m1.depth_write_dis && h.m2.alpha && h.m0.list_type==PVR_LIST_TR_POLY);
                CHECK(h.m2.shading==PVR_TXRENV_MODULATEALPHA && !h.m2.txralpha_dis && h.m0.oargb_en);
                CHECK(h.m2.blend_src==PVR_BLEND_SRCALPHA &&
                      (h.m2.blend_dst==PVR_BLEND_INVSRCALPHA || h.m2.blend_dst==PVR_BLEND_ONE));
                expected = h.m2.blend_dst==PVR_BLEND_ONE ? added : alpha;
                continue;
            }
            unsigned a=v.argb>>24;
            CHECK(expected && expected[a]>0 && v.oargb==0xff010203);
            if(expected) --expected[a];
            if(p->secondary && a==151) {
                const pvr_vertex_t *src=cache->vertices+first+moving++;
                CHECK(v.u==src->u+38.0f/128 && v.v==src->v*0.5f+68.0f/128);
            }
        }
        CHECK(inversions==(p->physical_id==679 ? 2u : 0u));
        if(p->physical_id==670) CHECK(moving==1532);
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
    for(unsigned a=0;a<256;++a) CHECK(!alpha[a] && !added[a]);
    CHECK(!rc && op.bytes+cut.bytes+tr.bytes>=cache->vertex_count*32);
    CHECK(!!cut.bytes==!!pt);
    CHECK(cut.bytes==32u*draw->cutout_packets && op.bytes==32u*draw->opaque_packets);
    CHECK(op.bytes+cut.bytes <= 415520);
    if(p->physical_id==372)
        CHECK(op.bytes==270944);
    if(p->physical_id==386)
        CHECK(op.bytes==270880);
    if(p->physical_id==365)
        CHECK(op.bytes==217472 && cut.bytes==4448);
    results[n][2]=op.bytes;
    results[n][3]=cut.bytes;
    results[n][4]=tr.bytes;
    if(p->physical_id==372 || p->physical_id==614 || p->physical_id==671 ||
       p->physical_id==668 || p->physical_id==512 || p->physical_id==679) {
        /* Two sides can play the same card. Exercise each peak twice
         * into one live frame, including the already shifted TR list. */
        const size_t first_op=op.bytes, first_tr=tr.bytes;
        const size_t first_cut=cut.bytes;
        dotr_field_mixed_t pair=draw->sheet_phase ? *draw->sheet_phase : (dotr_field_mixed_t){0};
        pair.borrow_opaque=true;
        pair.additive=0x010203;
        if(p->physical_id==671) {
            op.capacity=2*first_op+64*1024;
            tr.packets=opaque+op.capacity;
            tr.capacity=sizeof(opaque)-op.capacity;
        }
        if(first_tr || first_cut || draw->sheet_phase)
            rc=dotr_retained_field_emit_mixed(&draw->mesh,vertices,visible,draw->materials,
                16,&pair,&op,&cut,&tr);
        else
            rc=dotr_retained_field_emit_split(&draw->mesh,vertices,visible,draw->materials,16,&op,&cut);
        CHECK(!rc && op.bytes==2*first_op && cut.bytes==2*first_cut && tr.bytes==2*first_tr);
        CHECK(op.capacity+tr.capacity==sizeof(opaque) && tr.packets==opaque+op.capacity);
        CHECK(!memcmp(opaque,opaque+first_op,first_op));
        if(first_cut) CHECK(!memcmp(punch,punch+first_cut,first_cut));
        if(first_tr) CHECK(!memcmp(tr.packets,(uint8_t *)tr.packets+first_tr,first_tr));
        if(p->physical_id==668) {
            /* The ordinary board has just 32 KiB of cutout storage.
             * Preserve live sorted, ordered and cutout prefixes, even
             * when the second body forces all three to move again. */
            const size_t k=1024;
            op=(dotr_field_packet_buffer_t){opaque,656*k,0};
            tr=(dotr_field_packet_buffer_t){opaque+656*k,112*k,128};
            dotr_field_packet_buffer_t field={opaque+768*k,80*k,4096};
            cut=(dotr_field_packet_buffer_t){opaque+848*k,32*k,32};
            memset(tr.packets,0x51,tr.bytes);
            memset(field.packets,0xa3,field.bytes);
            memset(cut.packets,0xd4,cut.bytes);
            pair.borrow_opaque=false;
            op.bytes=op.capacity-first_op;
            CHECK(dotr_retained_field_emit_actor(&draw->mesh,vertices,visible,draw->materials,
                16,&pair,&op,&cut,&tr,&field,&full)==-ENOSPC);
            CHECK(op.capacity==656*k && tr.packets==opaque+656*k && cut.bytes==32);
            op.bytes=0;
            for(unsigned i=1;i<=2;++i) {
                CHECK(!dotr_retained_field_emit_actor(&draw->mesh,vertices,visible,draw->materials,
                    16,&pair,&op,&cut,&tr,&field,&full));
                CHECK(op.bytes==i*first_op && cut.bytes==32+i*first_cut && cut.capacity==cut.bytes);
                CHECK(tr.packets==opaque+op.capacity && field.packets==opaque+op.capacity+tr.capacity);
                CHECK(cut.packets==(uint8_t *)field.packets+field.capacity &&
                      (uint8_t *)cut.packets+cut.capacity==opaque+sizeof opaque);
                CHECK(!memcmp((uint8_t *)cut.packets+32,punch,i*first_cut));
                CHECK(*(uint8_t *)cut.packets==0xd4);
                for(unsigned j=0;j<tr.bytes;++j) CHECK(((uint8_t *)tr.packets)[j]==0x51);
                for(unsigned j=0;j<field.bytes;++j) CHECK(((uint8_t *)field.packets)[j]==0xa3);
            }
        }
    }
    if(cycle) {
        const dotr_practice_model_draw_t *base_draw=dotr_practice_actor_mesh_draw(mesh);
        CHECK(!dotr_practice_actor_mesh_phase(mesh,cycle->phases));
        for(unsigned phase=0;phase<cycle->phases;++phase) {
            const dotr_practice_model_draw_t *d=dotr_practice_actor_mesh_phase(mesh,phase);
            CHECK(d && d->mesh.cache==cache && d->fixed_actor_textures);
            if(!d) continue;
            op.bytes=cut.bytes=tr.bytes=0;
            const dotr_field_mixed_t still={0};
            CHECK(!dotr_retained_field_emit_mixed(&d->mesh,vertices,visible,d->materials,16,
                  d->sheet_phase ? d->sheet_phase : &still,&op,&cut,&tr));
            CHECK(results[n][2]==op.bytes && results[n][3]==cut.bytes && results[n][4]==tr.bytes);
            size_t offset[2]={0};
            for(size_t j=0;j<cache->strip_count;++j) {
                const pvr_chunk_cached_strip_t *s=cache->strips+j;
                unsigned id=s->state.texture.identifier;
                unsigned list=d->materials[j]->m0.list_type==PVR_LIST_TR_POLY;
                const uint8_t *packets=list ? tr.packets : opaque;
                const pvr_poly_hdr_t *expected=base_draw->materials[j];
                float du=0,dv=0;
                if(cycle->second) {
                    if(((phase&1) && id==p->animation->surface) || ((phase&2) && id==cycle->second))
                        expected=draw->materials[j];
                } else if(p->physical_id==8) {
                    /* check_compact_monsters verifies the remapped spans
                     * against the original tables. Check the authored UV
                     * math here, independent of the runtime phase code. */
                    CHECK(cycle->count==3);
                    if(j<cycle->spans[0].end) dv=(phase%3)*85/256.0f;
                    else if(j<cycle->spans[1].end) dv=(phase%3)*41/128.0f;
                    else if(j>=cycle->spans[2].first && j<cycle->spans[2].end) {
                        du=(phase%2)*0.5f;
                        dv=(phase/2)*85/256.0f;
                    }
                } else {
                    CHECK(p->physical_id==548 && cycle->count==4);
                    if(j>=cycle->spans[0].first && j<cycle->spans[3].end)
                        dv=j<cycle->spans[2].end ? phase*42/128.0f : phase*85/256.0f;
                }
                /* The fully alternate table has a separate header pool.
                 * Even unchanged materials have different addresses. */
                CHECK(!memcmp(d->materials[j],expected,sizeof(*expected)));
                if(cycle->second)
                    CHECK(!!memcmp(d->materials[j],base_draw->materials[j],sizeof(*expected)) ==
                          (expected!=base_draw->materials[j]));
                for(unsigned k=0;k<s->vertex_count;++k) {
                    pvr_vertex_t v;
                    memcpy(&v,packets+offset[list],32);
                    if(v.flags!=PVR_CMD_VERTEX && v.flags!=PVR_CMD_VERTEX_EOL) {
                        CHECK(!k && !memcmp(packets+offset[list],expected,32));
                        offset[list]+=32;
                        memcpy(&v,packets+offset[list],32);
                    }
                    const pvr_vertex_t *src=cache->vertices+s->first_vertex+k;
                    CHECK(v.u==src->u+du && v.v==src->v+dv);
                    offset[list]+=32;
                }
            }
            CHECK(offset[0]==op.bytes && offset[1]==tr.bytes);
        }
    }
    dotr_practice_actor_mesh_close(mesh);
    CHECK(!live);
}

__attribute__((noinline)) void mesh_result(void) { __asm__ volatile(""); }
int main(void) {
    memset(visible,1,sizeof(visible));
#ifdef BOARD_LOD_PROBE
    for(unsigned i=0; i<PROBE_COUNT; ++i)
        run(i,&dotr_actor_plans[model_indices[i]],dotr_actor_extents,NULL,NULL);
#elif defined(FIELD_MESH_PROBE)
    extern uint8_t pages[];
    for(unsigned i=0; i<PROBE_COUNT; ++i) {
        const dotr_actor_page_ref_t *ref=field_pages+page_indices[i];
        const dotr_actor_page_t *page=(const void *)(pages+ref->range.offset);
        dotr_practice_actor_plan_t plan;
        int result=dotr_actor_page_open(&plan,ref,page,ref->range.logical_bytes);
        CHECK(!result);
        if(!result)
            run(i,&plan,page->extent,page->identifier,page->book_quads);
    }
#else
    unsigned total=sizeof(dotr_actor_plans)/sizeof(*dotr_actor_plans);
    const unsigned start=total-DOTR_STARTER_ACTORS-DOTR_OPPONENT_ACTORS+PROBE_OFFSET;
    for(unsigned i=0; i<PROBE_COUNT; ++i)
        run(i,&dotr_actor_plans[start+i],dotr_actor_extents,NULL,NULL);
#endif
    mesh_result();
    return errors!=0;
}
