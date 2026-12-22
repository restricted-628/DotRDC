/* Actual retained strip and card writers; intercept only KOS header compilation. */
#include "../graphics/retained_field.c"
#include "../graphics/duel_card_draw_pvr.c"
#include <stdlib.h>
static _Alignas(32) uint8_t scratch[256];
static void *fixture_alloc(size_t bytes) { return bytes <= sizeof(scratch) ? scratch : NULL; }
#define malloc fixture_alloc
#include "actor_geometry.h"
#undef malloc

volatile unsigned checks, errors;
#define CHECK(test) do { ++checks; if(!(test)) ++errors; } while(0)
static _Alignas(32) struct { pvr_poly_hdr_t h; pvr_vertex_t v[4]; } packets;

uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) { return s->vram != NULL; }
void pvr_poly_cxt_txr(pvr_poly_cxt_t *ctx, pvr_list_t list, int f, int w, int h,
                      pvr_ptr_t p, pvr_filter_mode_t mode) {
    CHECK(list == PVR_LIST_TR_POLY && f && p && w == 128 && h == 256 && mode == PVR_FILTER_BILINEAR);
    memset(ctx, 0, sizeof(*ctx));
}
void pvr_poly_compile(pvr_poly_hdr_t *h, const pvr_poly_cxt_t *ctx) {
    *h = (pvr_poly_hdr_t){0};
    h->m1.depth_cmp = ctx->depth.comparison;
    h->m1.depth_write_dis = ctx->depth.write == PVR_DEPTHWRITE_DISABLE;
}
static void compare_color(void) {
    const pvr_vertex_t base = {.oargb=0x123456};
    const pvr_chunk_model_cache_t cache = {.vertices=&base};
    const dotr_retained_field_mesh_t mesh = {&cache,1,NULL};
    for(unsigned i=0; i<256; ++i) {
        const unsigned a = (i+71)&255;
        const dotr_model_vertex_t p = {.rgba={i,i^0x56,255-i,a},.fog=i};
        pvr_vertex_t out;
        write_vertex(&out,&mesh,0,0,&p,16,PVR_CMD_VERTEX);
        CHECK(out.argb == (a<<24 | i<<16 | (i^0x56)<<8 | (255-i)));
        CHECK(out.oargb == ((255-i)<<24 | 0x123456));
        for(unsigned j=0; j<256; ++j) {
            const uint32_t add = j | (255-j)<<8 | (j^85)<<16;
            uint32_t expected = out.argb & 0xff000000u;
            for(unsigned shift=0; shift<24; shift+=8) {
                unsigned sum = ((out.argb>>shift)&255) + ((add>>shift)&255);
                expected |= (sum>255 ? 255 : sum)<<shift;
            }
            CHECK(add_rgb(out.argb,add)==expected);
        }
    }
}
/* One already drawn record must survive both refusal and a clipped exact fit. */
static void compare_pressure(void) {
    const pvr_chunk_cached_strip_t strip = {.vertex_count=4};
    const uint16_t indices[] = {0,1,2,3};
    const pvr_vertex_t base[4] = {0};
    const pvr_chunk_model_cache_t cache = {.strips=&strip,.strip_count=1,.vertex_count=4,
                                           .source_indices=indices,.vertices=base};
    const dotr_retained_field_mesh_t mesh = {&cache,4,NULL};
    pvr_poly_hdr_t header = {0};
    header.m0.list_type = PVR_LIST_TR_POLY;
    const pvr_poly_hdr_t *materials[] = {&header};
    const dotr_model_vertex_t projected[4] = {0};
    bool visible[] = {true,true,true,true};
    const dotr_field_mixed_t mixed = {.borrow_opaque=true};
    const dotr_field_counts_t full = {.blend=5};
    _Alignas(32) uint8_t bytes[192] = {0};
    dotr_field_packet_buffer_t op={bytes,64,0}, tr={bytes+64,96,32}, pt={bytes+160,32,0};
    memset(tr.packets,0x56,32);
    CHECK(dotr_retained_field_emit_actor(&mesh,projected,visible,materials,16,&mixed,
                                          &op,&pt,&tr,NULL,&full)==-ENOSPC);
    CHECK(op.capacity==64 && tr.packets==bytes+64 && tr.bytes==32 && bytes[64]==0x56);
    visible[3]=false;
    CHECK(!dotr_retained_field_emit_actor(&mesh,projected,visible,materials,16,&mixed,
                                           &op,&pt,&tr,NULL,&full));
    CHECK(!op.capacity && tr.packets==bytes && tr.bytes==160 && tr.capacity==160);
    CHECK(bytes[0]==0x56 && bytes[31]==0x56 && !pt.bytes);
}
static void compare_actor(void) {
    pvr_chunk_cached_strip_t strips[2] = {
        {.first_vertex=0,.vertex_count=5}, {.first_vertex=5,.vertex_count=3}
    };
    strips[1].state.diffuse_argb = 0x75000000;
    const uint16_t indices[] = {0,1,2,3,4, 2,4,1};
    pvr_vertex_t base[8] = {0};
    const pvr_chunk_model_cache_t cache = {.strips=strips,.strip_count=2,.vertex_count=8,
                                            .source_indices=indices,.vertices=base};
    pvr_poly_hdr_t headers[2] = {0};
    headers[1].m0.list_type = PVR_LIST_TR_POLY;
    const pvr_poly_hdr_t *materials[2] = {headers,headers+1};
    const bool visible[5] = {false,true,true,true,true};
    dotr_model_vertex_t projected[5] = {0};
    for(unsigned i=0; i<5; ++i) projected[i].q = i*.125f;
    const dotr_field_mixed_t fx = {.sheets={{1,2,.25f,.5f,.5f}}};
    for(unsigned varying=0; varying<2; ++varying) {
        for(unsigned i=0; i<8; ++i)
            base[i]=(pvr_vertex_t){.u=i*.125f,.v=i*.25f,.oargb=0x112233u+i*varying};
        dotr_actor_geometry_t *actor=NULL;
        CHECK(!dotr_field_pack_actor(&actor,&cache));
        if(!actor) return;
        CHECK(!!actor->offsets == varying);
        const dotr_retained_field_mesh_t meshes[] = {{&cache,5,NULL},{NULL,5,actor}};
        _Alignas(32) uint8_t bytes[2][3][192] = {0};
        for(unsigned i=0; i<2; ++i) {
            dotr_field_packet_buffer_t dst[3];
            for(unsigned j=0; j<3; ++j)
                dst[j]=(dotr_field_packet_buffer_t){bytes[i][j],192,0};
            CHECK(!dotr_retained_field_emit_mixed(meshes+i,projected,visible,materials,
                                                   16,&fx,dst,dst+1,dst+2));
            CHECK(dst[0].bytes==192 && !dst[1].bytes && dst[2].bytes==128);
        }
        CHECK(!memcmp(bytes[0],bytes[1],sizeof(bytes[0])));
        strips[1].vertex_count=4;
        CHECK(dotr_field_pack_actor(&actor,&cache)==-EBADMSG);
        strips[1].vertex_count=3;
    }
}
__attribute__((noinline)) void layers_done(void) { __asm__ volatile(""); }
int main(void) {
    compare_color();
    compare_pressure();
    compare_actor();
    for(unsigned i = 0; i < 256; ++i) {
        unsigned c = i >= 128 ? 255 : 2 * i;
        CHECK(stage_modulate(0x7f0080ffu | i << 16) == (0x7f00ffffu | c << 16));
        CHECK(stage_modulate(0x80800040u | i << 8) == (0x80ff0080u | c << 8));
        CHECK(stage_modulate(0xff7fff00u | i) == (0xfffeff00u | c));
    }
    const pvr_chunk_cached_strip_t strip = {.vertex_count=3};
    const uint16_t indices[] = {0,0,0};
    const pvr_vertex_t v[3] = {0};
    const pvr_chunk_model_cache_t cache = {.strips=&strip, .strip_count=1, .vertex_count=3,
                                          .source_indices=indices, .vertices=v};
    const dotr_retained_field_mesh_t mesh = {&cache,1,NULL};
    const dotr_model_vertex_t p = {.rgba={101,101,101,128}, .fog=240, .q=0.25f};
    pvr_poly_hdr_t h = {0};
    const pvr_poly_hdr_t *material = &h;
    const bool visible = true;
    h.m2.shading = PVR_TXRENV_MODULATE;
    for(int pass=0; pass<4; ++pass) {
        h.m0.txr_en = pass != 1;
        if(pass==3) h.m2.shading = PVR_TXRENV_REPLACE;
        dotr_field_packet_buffer_t dst = {&packets, sizeof(packets), 0};
        CHECK(!(pass==2 ? dotr_retained_field_emit_split : dotr_retained_stage_emit_split)
              (&mesh,&p,&visible,&material,16,&dst,NULL));
        CHECK(dst.bytes == 128 && packets.v[0].argb == (pass==0 ? 0x80cacaca : 0x80656565));
        CHECK(packets.v[2].z==0.25f && packets.v[2].oargb==0x0f000000);
    }
    pvr_txr_surface_t s = {.width=128, .height=256, .format=PVR_TXR_SURFACE_ARGB1555,
                           .vram=(pvr_ptr_t)&packets};
    dotr_duel_card_binding_t b;
    CHECK(!dotr_duel_card_bind(&b,&s,false,PVR_LIST_TR_POLY,true));
    CHECK(b.header.m1.depth_cmp == PVR_DEPTHCMP_GEQUAL && !b.header.m1.depth_write_dis);
    CHECK(!dotr_duel_card_bind_effect(&b,&s,false,DOTR_CARD_HAND_FOREGROUND));
    dotr_duel_card_draw_t card = {.count=4};
    for(int i=0;i<4;++i) card.corners[i].reciprocal_w = 0.125f * (i+1);
    size_t used=0;
    CHECK(!dotr_duel_card_append(&card,&b,&packets,sizeof(packets),&used));
    CHECK(used==160 && packets.h.m1.depth_cmp==PVR_DEPTHCMP_ALWAYS && packets.h.m1.depth_write_dis);
    CHECK(packets.v[0].z==0.125f && packets.v[1].z==0.25f && packets.v[2].z==0.5f);
    /* A pulse reuses a single face without carrying the offset into the
     * next card that reuses this same compiled header. */
    card.mode=DOTR_CARD_HAND_FOREGROUND;
    card.material=(dotr_duel_card_material_t){.face=DOTR_CARD_FACE,.tint_mode=1,.tint={96,32,64,0}};
    for(int i=0;i<4;++i) card.corners[i].argb=0x80ffffff;
    dotr_duel_card_material_t base;
    for(int step=16;step>=0;--step) {
        card.material.tint[3]=step*8;
        const dotr_duel_card_material_t *texture=dotr_hand_texture(&card,&base,&b.offset_rgb);
        CHECK(!texture->tint_mode || !texture->tint[3]);
        CHECK(card.material.tint_mode==1 && card.material.tint[3]==step*8);
        unsigned expected=0;
        for(int i=0;i<3;++i) {
            const unsigned d=(card.material.tint[i]*step*8/128)/8;
            expected=(expected<<8) | ((d<<3) | (d>>2));
        }
        used=0;
        CHECK(!dotr_duel_card_append(&card,&b,&packets,sizeof(packets),&used));
        CHECK(used==160 && packets.h.m0.oargb_en==!!expected && !b.header.m0.oargb_en);
        for(int i=0;i<4;++i)
            CHECK(packets.v[i].argb==0x80ffffff && packets.v[i].oargb==expected);
    }
    card.material.tint[3]=128;
    card.corners[0].argb=0xff00ffff;
    CHECK(dotr_hand_texture(&card,&base,&b.offset_rgb)==&card.material && !b.offset_rgb);
    card.corners[0].argb=0xffffffff;
    card.material.tint_mode=2;
    CHECK(dotr_hand_texture(&card,&base,&b.offset_rgb)==&card.material && !b.offset_rgb);
    card.material.tint_mode=1;
    card.mode=DOTR_CARD_BOARD_DRAW;
    CHECK(dotr_hand_texture(&card,&base,&b.offset_rgb)==&card.material && !b.offset_rgb);
    layers_done();
    return errors != 0;
}
