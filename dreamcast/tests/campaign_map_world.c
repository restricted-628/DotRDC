/* Real map and leader ownership, controlled data and PVR endpoints. */
#include "campaign_map_world.h"
#include "campaign_map_fade.h"
#include "campaign_cloud.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x)) { if(!first) first=__LINE__; ++failures; } } while(0)
static unsigned busy, published, held, draws, ticks, submitted, completed, actor_ready;
static int reserve, draw_error;
static _Alignas(32) char storage[3][256];
static dotr_practice_actor_slot_t *pinned;
static unsigned opponent, prepares;
static const dotr_campaign_map_ui_t ui;
static unsigned after, captures;
int dotr_map_fx_poll(void) { return 0; }
int dotr_map_fx_close(void) { CHECK(!held); return 0; }
int dotr_map_fx_capture(dotr_field_packet_buffer_t *fx,float x,float y) {
    (void)x; (void)y;
    CHECK(!fx->bytes);
    ++captures;
    if(fx->capacity>=32) {
        memset(fx->packets,0x5a,32);
        fx->bytes=32;
    }
    return 0;
}
int dotr_campaign_map_after(const dotr_campaign_map_ui_t *input) {
    CHECK(input==&ui && held && ticks);
    ++after;
    return 0;
}
static dotr_practice_model_work_t work;
static dotr_practice_draw_view_t *camera;
static unsigned mixed, renders, allocations, passes, runs, palette_calls, wrong_ticket;
static bool rival;
static _Alignas(32) pvr_vertex_t packets[4][32];
static _Alignas(32) uint16_t pixels[16*16];
static _Alignas(32) unsigned char vmu[2048];
extern const unsigned char source_vmu[];
__asm__(".section .rodata\n.balign 32\n_source_vmu:\n.incbin \"VMU.PVR\"\n.text");
static unsigned vmu_live, uploads;
static bool uploading;

static void strip(dotr_field_packet_buffer_t *s, int x, unsigned n, bool invert) {
    pvr_poly_hdr_t h = {.cmd=PVR_CMD_POLYHDR};
    if(invert) {
        h.m2.blend_src=PVR_BLEND_INVDESTCOLOR;
        h.m2.blend_dst=PVR_BLEND_ZERO;
    }
    pvr_vertex_t *v=(void *)((char *)s->packets+s->bytes);
    memcpy(v,&h,32);
    for(unsigned i=0;i<n;++i)
        v[i+1]=(pvr_vertex_t){.flags=i==n-1?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
            .x=x+(i&1 ? 11 : 0),.y=66+(i&2 ? 9 : 0),.argb=0x456789ab,.z=.75f};
    s->bytes+=32*(n+1);
}

int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,
        pvr_txr_surface_format_t fmt,pvr_txr_surface_layout_t layout,bool mips) {
    if(w==32) {
        CHECK(!vmu_live && h==32 && fmt==PVR_TXR_SURFACE_ARGB1555 && layout==PVR_TXR_SURFACE_TWIDDLED && !mips);
        *s=(pvr_txr_surface_t){.width=w,.height=h,.vram=vmu};
        vmu_live=1;
        return 0;
    }
    CHECK(w==16 && h==16 && fmt==PVR_TXR_SURFACE_RGB565 && layout==PVR_TXR_SURFACE_LINEAR && !mips);
    CHECK(!allocations);
    ++allocations;
    *s=(pvr_txr_surface_t){.width=w,.height=h,.vram=pixels};
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    if(s->vram==vmu) {
        CHECK(!held && vmu_live);
        vmu_live=0;
        return;
    }
    CHECK(allocations==1 && s->vram==pixels && completed);
    --allocations;
}
int pvr_txr_surface_upload(const pvr_txr_surface_t *s,const void *src,size_t bytes,pvr_txr_transfer_t type) {
    CHECK(s->vram==vmu && vmu_live && type==PVR_TXR_TRANSFER_DMA && !((uintptr_t)src&31));
    CHECK(bytes==sizeof vmu && !memcmp(src,source_vmu,sizeof vmu));
    ++uploads;
    return 0;
}
int pvr_render_ticket_wait(const pvr_render_ticket_t *t,pvr_render_stage_t stage,unsigned ms) {
    CHECK(t->id==17 && stage==PVR_RENDER_STAGE_COMPLETE && ms);
    return 0;
}
int pvr_wait_ready(void) { return 0; }
int pvr_txr_surface_begin_render(const pvr_txr_surface_t *s,uint32_t w,uint32_t h) {
    CHECK(s->vram==pixels && w==12 && h==10 && palette_calls);
    passes=runs=0;
    ++renders;
    return 0;
}
void pvr_fog_vertex_color(float r,float g,float b) { CHECK(r==1 && g==0 && b==0); }
int pvr_scene_next_pass(void) { ++passes; return 0; }
int pvr_list_begin(pvr_list_t list) {
    const pvr_list_t expected[]={PVR_LIST_OP_POLY,PVR_LIST_PT_POLY,PVR_LIST_TR_POLY,PVR_LIST_TR_POLY};
    CHECK(runs<4 && list==expected[runs] && passes==(runs ? runs-1 : 0));
    ++runs;
    return 0;
}
int pvr_list_finish(void) { return 0; }
int pvr_prim(const void *data,size_t bytes) {
    const pvr_vertex_t *v=data;
    CHECK(!((uintptr_t)data&31) && bytes<=16*32 && !(bytes&31));
    for(unsigned i=0;i<bytes/32;++i) {
        if(v[i].flags!=PVR_CMD_VERTEX && v[i].flags!=PVR_CMD_VERTEX_EOL) continue;
        CHECK(v[i].argb==0x456789ab && v[i].z==.75f);
        /* SH-4 maps the fractional rival sample at 403.2 to 0x41100001.
         * The integer field crop must still be exact. */
        CHECK((v[i].x==0 || v[i].x==11) &&
              (v[i].y==0 || v[i].y==9 || (rival && v[i].y==0x1.200002p+3f)));
    }
    return 0;
}
int pvr_scene_finish_tracked(pvr_render_ticket_t *ticket) {
    CHECK(passes==3 && runs==4);
    *ticket=(pvr_render_ticket_t){.id=14,.to_texture=true,.width=12,.height=10,
                                   .target=pixels,.stride=wrong_ticket ? 32 : 16};
    return 0;
}
int pvr_render_ticket_get_stage(const pvr_render_ticket_t *ticket,pvr_render_stage_t *stage) {
    CHECK(ticket->id==14);
    *stage=completed ? PVR_RENDER_STAGE_COMPLETE : PVR_RENDER_STAGE_RENDERING;
    return 0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    if(s->vram==vmu) return PVR_TXRFMT_ARGB1555;
    CHECK(s->vram==pixels);
    return PVR_TXRFMT_RGB565;
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,pvr_list_t list,int fmt,int w,int h,
                      pvr_ptr_t tex,pvr_filter_mode_t filter) {
    uploading=tex==vmu;
    CHECK(list==PVR_LIST_TR_POLY && filter==PVR_FILTER_NONE);
    if(uploading) CHECK(w==32 && h==32 && fmt==PVR_TXRFMT_ARGB1555);
    else CHECK(fmt==PVR_TXRFMT_RGB565 && w==16 && h==16 && tex==pixels);
    *c=(pvr_poly_cxt_t){0};
}
void pvr_poly_compile(pvr_poly_hdr_t *hdr,const pvr_poly_cxt_t *c) {
    CHECK(c->depth.write==PVR_DEPTHWRITE_DISABLE &&
          c->depth.comparison==(uploading ? PVR_DEPTHCMP_GEQUAL : PVR_DEPTHCMP_ALWAYS) &&
          c->blend.src==PVR_BLEND_SRCALPHA && c->blend.dst==PVR_BLEND_INVSRCALPHA &&
          c->txr.env==PVR_TXRENV_MODULATEALPHA);
    memset(hdr,0,32);
}

void *malloc(size_t bytes) {
    CHECK(busy<7 && bytes<=sizeof storage[0]);
    for(int i=0;i<3;i++) if(!(busy&(1u<<i))) {
        busy|=1u<<i;
        return storage[i];
    }
    return NULL;
}
void free(void *p) {
    for(int i=0;i<3;i++) if(p==storage[i]) {
        CHECK(busy&(1u<<i));
        busy&=~(1u<<i);
        return;
    }
    CHECK(0);
}
static int verify(const void *p,size_t n,const uint8_t hash[32]) {
    (void)p; (void)n; (void)hash;
    return 0;
}
void pvr_poly_cxt_col(pvr_poly_cxt_t *base,pvr_list_t list) {
    CHECK(list==PVR_LIST_OP_POLY);
    *base=(pvr_poly_cxt_t){0};
}
int dotr_practice_actor_slot_begin(dotr_practice_actor_slot_t *slot,unsigned index,unsigned kind,
    unsigned xax,unsigned physical,uint32_t medium,dotr_model_verify_t hash) {
    if(index==20 || index==21 || index==25) {
        CHECK(slot && slot->board && kind==4 && medium==8 && hash==verify);
        return 0;
    }
    CHECK(slot && (index==30 || index==31) && kind==5 && xax==737 && physical==671 && medium==8 && hash==verify);
    return 0;
}
const dotr_practice_palette_t *dotr_practice_actor_select_palette(
    const dotr_practice_actor_slot_t *left,const dotr_practice_actor_slot_t *right,
    const dotr_practice_palette_t *profiles,size_t count) {
    (void)left; (void)right; (void)profiles; (void)count;
    CHECK(count > 0);
    return profiles;
}
int dotr_practice_actor_slot_prepare_mesh(dotr_practice_actor_slot_t *slot,uint32_t medium,
    const pvr_poly_cxt_t *base,const dotr_practice_palette_t *palette) {
    if(slot->board) { ++prepares; return 0; }
    CHECK(slot && medium==8 && base->depth.comparison==PVR_DEPTHCMP_GEQUAL);
    ++prepares;
    CHECK(palette && !palette->hud && !palette->count && palette->pairs && palette->pair_count);
    return actor_ready ? 0 : -EAGAIN;
}
int dotr_practice_actor_slot_acquire(dotr_practice_actor_slot_t *slot,uint32_t medium,
    const dotr_practice_actor_view_t **view,uint32_t *lease) {
    static const dotr_practice_actor_plan_t plan={.xax=737};
    static const dotr_practice_actor_view_t assets={.slot=30,.plan=&plan,.motion={{.frames=12}}};
    CHECK(slot && medium==8);
    *view=&assets;
    *lease=5;
    return 0;
}
const dotr_practice_actor_mesh_t *dotr_practice_actor_slot_mesh(
    const dotr_practice_actor_slot_t *slot,uint32_t lease) {
    CHECK(slot && lease==5);
    return (const void *)slot;
}
const dotr_practice_model_draw_t *dotr_practice_actor_mesh_draw(const dotr_practice_actor_mesh_t *mesh) {
    static const float pivot[3]={1,2,3};
    static const dotr_practice_model_asset_t asset={.slot=30,.node_count=7};
    static const dotr_practice_model_draw_t model={.asset=&asset,.source.center_offset=pivot};
    CHECK(mesh);
    return &model;
}
int dotr_practice_actor_slot_release(dotr_practice_actor_slot_t *s,uint32_t lease) {
    CHECK(s && lease==5);
    return 0;
}
int dotr_szmodel_publish_practice_actor(int slot,unsigned xax,const dotr_model_node_sphere_t *root,
    size_t nodes, const float pivot[3], const uint32_t frames[8]) {
    (void)root;
    CHECK(nodes==7 && pivot && pivot[0]==1 && pivot[1]==2 && pivot[2]==3);
    if(slot==20 || slot==21 || slot==25) return 1;
    CHECK((slot==30 || slot==31) && xax==737 && frames[0]==12);
    if(slot==30) { CHECK(!published); published=1; }
    else { CHECK(!opponent); opponent=1; }
    return 1;
}
void dotr_szmodel_retire_practice_actor(int slot) {
    if(slot==20 || slot==21 || slot==25) return;
    if(slot==30) { CHECK(published); published=0; }
    else { CHECK(slot==31 && opponent); opponent=0; }
}
int dotr_practice_actor_slot_close(dotr_practice_actor_slot_t *s) {
    if(s==pinned) return -EAGAIN;
    CHECK(s && ((void *)s!=storage[0] || (!held && !published)));
    return 0;
}

static unsigned field_set, drain_wait;
int dotr_map_present_drain(uint32_t medium) {
    CHECK(medium==8);
    return drain_wait ? -EAGAIN : 0;
}
bool dotr_campaign_map_cloud(dotr_campaign_cloud_t *out) { (void)out; return false; }
int dotr_campaign_cloud_append(const dotr_campaign_cloud_t *c,dotr_field_packet_buffer_t *f) {
    (void)c; (void)f; return -EIO;
}
int dotr_scene_capture_late_stones(dotr_scene_model_frame_t *f,const dotr_scene_models_t *m) {
    CHECK(f && m->work==&work && held && !field_set);
    return 0;
}
int dotr_campaign_fields_begin(dotr_battle_fields_t *o,unsigned set,unsigned bank,uint32_t medium,dotr_model_verify_t hash) {
    CHECK(!o->state && bank==2 && medium==8 && hash==verify);
    field_set=set;
    if(!reserve) o->state=(void *)o;
    return reserve;
}
int dotr_map_fields_begin(dotr_battle_fields_t *o,unsigned bank,uint32_t medium,dotr_model_verify_t hash) {
    return dotr_campaign_fields_begin(o,2,bank,medium,hash);
}
int dotr_battle_fields_poll(dotr_battle_fields_t *o,uint32_t medium) {
    CHECK(o->state && medium==8 && published);
    return 0;
}
int dotr_battle_fields_publish(dotr_battle_fields_t *o,uint32_t medium) {
    CHECK(o->state && medium==8 && published);
    return 0;
}
int dotr_map_fields_acquire(dotr_battle_fields_t *o,uint32_t medium,uint32_t *lease,
                            dotr_scene_models_t *scene) {
    CHECK(o->state && medium==8 && !held && published);
    *scene=(dotr_scene_models_t){0};
    held=*lease=++o->serial;
    return 0;
}
int dotr_battle_fields_activate(const dotr_battle_fields_t *o,uint32_t lease) {
    CHECK(o->state && lease==held);
    ++palette_calls;
    return 0;
}
int dotr_battle_fields_release(dotr_battle_fields_t *o,uint32_t lease) {
    CHECK(o->state && lease==held);
    held=0;
    return 0;
}
int dotr_battle_fields_close(dotr_battle_fields_t *o) {
    if(held) return -EAGAIN;
    o->state=NULL;
    return 0;
}
int dotr_scene_capture_map_view(dotr_scene_model_frame_t *f,const dotr_scene_models_t *m,
                                dotr_practice_draw_view_t *view) {
    CHECK(m->work==&work && held);
    camera=view;
    ++ticks;
    if(mixed) {
        f->has_fog=true;
        f->fog_rgba[0]=255;
        strip(&f->opaque,250,4,false);
        strip(&f->opaque,100,4,false);
        strip(&f->ordered,100,4,false);
        return 0;
    }
    f->ordered.bytes=32;
    return 0;
}
int dotr_practice_actor_frame_capture(dotr_practice_actor_frame_t *f,
    dotr_practice_actor_slot_t *const slots[DOTR_PRACTICE_ACTOR_COUNT],uint32_t medium,
    const dotr_practice_draw_view_t *view,dotr_practice_model_work_t *w,const uint8_t fog[4],
    dotr_field_packet_buffer_t *op,dotr_field_packet_buffer_t *pt,dotr_field_packet_buffer_t *tr,
    const dotr_field_packet_buffer_t coverage[2]) {
    CHECK(w==&work && view==camera && medium==8 && ticks==draws+1);
    CHECK(fog && op && pt && tr && coverage && f->map_leader && slots[0]);
    for(unsigned i=1;i<DOTR_PRACTICE_ACTOR_COUNT;++i) CHECK(!slots[i]);
    ++draws;
    f->captured=true;
    if(mixed) {
        f->mixed_fade=mixed;
        strip(op,100,17,false);
        strip(pt,100,4,false);
        strip(&f->ordered,-300,4,true);
        strip(&f->ordered,100,4,false);
        strip(&f->ordered,-300,4,true);
        strip(tr,100,4,false);
        return 0;
    }
    f->count=1;
    return draw_error;
}
int dotr_campaign_tint_prepare_leader(dotr_practice_tint_t *t,const dotr_practice_actor_layer_t *layer,
                                     void *p,size_t bytes) {
    CHECK(t && layer && p && bytes);
    return 1;
}
int dotr_practice_tint_render(dotr_practice_tint_t *t,const pvr_render_ticket_t *previous) {
    CHECK(t && !previous);
    submitted=1;
    return completed ? 0 : -EAGAIN;
}
int dotr_practice_tint_append(const dotr_practice_tint_t *t,dotr_field_packet_buffer_t *b) {
    CHECK(t && completed && b->bytes==32);
    b->bytes+=64;
    return 0;
}
int dotr_practice_tint_retire(dotr_practice_tint_t *t,bool close) {
    CHECK(t && close);
    if(submitted && !completed) return -EAGAIN;
    submitted=0;
    return 0;
}
int dotr_practice_actor_frame_retire(dotr_practice_actor_frame_t *f) {
    CHECK(!submitted && held && f->captured==(field_set==2));
    return 0;
}

static void crop_checks(dotr_campaign_map_frame_t *f) {
    const pvr_render_ticket_t previous={.id=17};
    dotr_field_packet_buffer_t coverage[2]={0};
    for(mixed=4;mixed<128;mixed+=4) {
        unsigned count=renders;
        completed=palette_calls=0;
        f->scene.opaque=(dotr_field_packet_buffer_t){packets[0],sizeof packets[0],0};
        f->scene.cutout=(dotr_field_packet_buffer_t){packets[1],sizeof packets[1],0};
        f->scene.ordered=(dotr_field_packet_buffer_t){packets[2],sizeof packets[2],0};
        f->sorted=(dotr_field_packet_buffer_t){packets[3],sizeof packets[3],0};
        CHECK(!dotr_campaign_map_capture(f,8,&work,coverage,NULL,0,&ui));
        CHECK(f->crop.x==100 && f->crop.y==66 && allocations==1);
        CHECK(dotr_campaign_map_finish(f,&previous)==-EAGAIN);
        CHECK(dotr_campaign_map_retire(f)==-EAGAIN && held && allocations==1);
        CHECK(dotr_campaign_map_finish(f,&previous)==-EAGAIN && renders==count+1);
        completed=1;
        CHECK(!dotr_campaign_map_finish(f,&previous) && !dotr_campaign_map_finish(f,NULL));
        CHECK(renders==count+1 && palette_calls==1 && f->scene.opaque.bytes==320 &&
              !f->scene.cutout.bytes && f->scene.ordered.bytes==320 && !f->sorted.bytes);
        CHECK(f->effects.bytes==32 && *(uint32_t *)f->effects.packets==0x5a5a5a5a);
        const pvr_vertex_t *quad=packets[2]+6;
        CHECK(quad[0].x==100 && quad[0].y==66 && quad[3].x==112 && quad[3].y==76 &&
              quad[3].u==12/16.f && quad[3].v==10/16.f && quad[3].flags==PVR_CMD_VERTEX_EOL);
        CHECK(quad[0].argb==(((mixed*255+64)>>7)<<24 | 0xffffffu));
        CHECK(packets[0][1].x==250 && packets[0][6].x==100 && packets[2][1].x==100);
        CHECK(!dotr_campaign_map_retire(f) && !allocations && !held);
    }
    mixed=0;
}

static void rival_checks(void) {
    rival=true;
    dotr_campaign_map_frame_t f={0};
    dotr_field_packet_buffer_t *s[]={&f.scene.opaque,&f.scene.cutout,&f.scene.ordered,&f.sorted};
    _Alignas(32) pvr_vertex_t sprite[5];
    dotr_field_packet_buffer_t panel={sprite,128,0};
    dotr_map_opponent_t o={.x=-5,.y=32,.width=12,.height=10,.crop_left=128,.crop_width=384,.alpha=64};
    for(unsigned i=0;i<4;++i) {
        *s[i]=(dotr_field_packet_buffer_t){packets[i],sizeof packets[i],0};
        strip(s[i],146,4,false);
        for(unsigned j=0;j<4;++j) {
            packets[i][j+1].x=128+(j&1 ? 352 : 0);
            packets[i][j+1].y=16+(j&2 ? 403.2f : 0);
        }
    }
    completed=0;
    CHECK(dotr_map_rival_prepare(&f,&o,&panel)==-ENOSPC && !allocations && !panel.bytes);
    panel.capacity=sizeof sprite;
    CHECK(!dotr_map_rival_prepare(&f,&o,&panel) && panel.bytes==160 && allocations==1);
    CHECK(sprite[1].x==-5 && sprite[4].x==7 && sprite[1].y==48 && sprite[4].y==58);
    CHECK(sprite[4].argb==0x80ffffffu && sprite[4].u==.75f && sprite[4].v==.625f);
    unsigned before=renders;
    CHECK(dotr_map_rival_finish(&f,NULL)==-EAGAIN);
    CHECK(dotr_campaign_crop_retire(&f)==-EAGAIN && allocations==1);
    CHECK(dotr_map_rival_finish(&f,NULL)==-EAGAIN && renders==before+1);
    completed=1;
    CHECK(!dotr_map_rival_finish(&f,NULL) && renders==before+1);
    CHECK(!dotr_campaign_crop_retire(&f) && !allocations);
    rival=false;
}

static void crop_refusals(void) {
    /* Isolate the ambiguous ticket case: these dummy resources must never
     * be handed back to the allocator even after a later completion. */
    dotr_campaign_map_frame_t f={.lease=1};
    f.leader.mixed_fade=64;
    dotr_field_packet_buffer_t *s[]={&f.scene.opaque,&f.scene.cutout,&f.scene.ordered,&f.sorted};
    const size_t prefix[]={0,0,0,0};
    for(unsigned i=0;i<4;++i) {
        *s[i]=(dotr_field_packet_buffer_t){packets[i],sizeof packets[i],0};
        strip(s[i],650,4,false);
    }
    CHECK(!dotr_campaign_crop_prepare(&f,prefix) && !allocations && !f.scene.opaque.bytes);
    for(unsigned i=0;i<4;++i) strip(s[i],100,4,false);
    f.scene.ordered.bytes=0;
    f.scene.ordered.capacity=128;
    CHECK(dotr_campaign_crop_prepare(&f,prefix)==-ENOSPC && !allocations);
    f.scene.ordered.capacity=sizeof packets[2];
    strip(&f.scene.ordered,100,4,false);
    CHECK(!dotr_campaign_crop_prepare(&f,prefix) && allocations==1);
    dotr_battle_fields_t owner={.state=(void *)&f};
    held=wrong_ticket=1;
    unsigned before=renders;
    CHECK(dotr_campaign_crop_finish(&f,&owner,NULL)==-EIO && f.crop.uncertain);
    CHECK(dotr_campaign_crop_finish(&f,&owner,NULL)==-EIO && renders==before+1);
    CHECK(dotr_campaign_crop_retire(&f)==-EIO && allocations==1);
}

__attribute__((noinline)) void map_world_result(void) { __asm__ volatile("nop"); }
int main(void) {
    dotr_campaign_map_frame_t f={0};
    dotr_field_packet_buffer_t coverage[2]={0};
    char color[32];
    CHECK(!dotr_campaign_map_request() && !dotr_campaign_map_poll());
    CHECK(!dotr_campaign_map_arm(2,8,verify));
    CHECK(dotr_campaign_map_request() && dotr_campaign_map_poll()==-ENODATA);
    CHECK(!dotr_campaign_map_close());
    CHECK(!dotr_campaign_map_arm(2,8,verify));
    CHECK(dotr_campaign_map_arm(2,8,verify)==-EBUSY);
    CHECK(dotr_campaign_leader_active() && !dotr_practice_actor_game_palette());
    CHECK(dotr_practice_actor_game_claim(31,4,737,671)==-ENOENT);
    CHECK(dotr_practice_actor_game_claim(20,4,737,671)==-ENOENT);
    CHECK(!dotr_practice_actor_game_claim(30,5,737,671));
    reserve=-EAGAIN;
    CHECK(dotr_campaign_map_request() && dotr_campaign_map_poll()==-EAGAIN);
    reserve=0;
    CHECK(dotr_campaign_map_poll()==-EAGAIN && !published);
    actor_ready=1;
    CHECK(!dotr_campaign_map_poll() && published);
    CHECK(dotr_campaign_map_vmu_header() && uploads==1);
    CHECK(dotr_practice_actor_game_claim(30,5,737,671)==DOTR_ACTOR_SLOT_WARM);
    CHECK(dotr_campaign_map_capture(&f,9,&work,coverage,color,32,&ui)==-ESTALE && !ticks);
    draw_error=-EIO;
    CHECK(dotr_campaign_map_capture(&f,8,&work,coverage,color,32,&ui)==-EIO);
    CHECK(dotr_campaign_map_finish(&f,NULL)==-EIO && held);
    CHECK(!dotr_campaign_map_retire(&f) && !held);
    draw_error=0;
    CHECK(!dotr_campaign_map_capture(&f,8,&work,coverage,color,32,&ui));
    CHECK(dotr_campaign_map_capture(&f,8,&work,coverage,color,32,&ui)==-EBUSY);
    CHECK(dotr_campaign_map_activate(&f)==-EAGAIN);
    CHECK(dotr_campaign_map_finish(&f,NULL)==-EAGAIN);
    CHECK(dotr_campaign_map_finish(&f,NULL)==-EAGAIN && ticks==2 && draws==2);
    completed=1;
    CHECK(!dotr_campaign_map_finish(&f,NULL) && !dotr_campaign_map_finish(&f,NULL));
    CHECK(f.scene.ordered.bytes==96 && !dotr_campaign_map_activate(&f));
    CHECK(after==1 && captures==1);
    CHECK(!dotr_campaign_map_retire(&f) && !held);
    crop_checks(&f);
    drain_wait=1;
    CHECK(!dotr_campaign_map_select(0) && dotr_campaign_map_step()==-EAGAIN && field_set==2);
    drain_wait=0;
    CHECK(!dotr_campaign_map_step() && field_set==0 && published);
    CHECK(!dotr_campaign_map_capture(&f,8,&work,coverage,color,32,&ui) && f.stones);
    CHECK(!dotr_campaign_map_finish(&f,NULL) && f.complete);
    CHECK(!dotr_campaign_map_select(2) && dotr_campaign_map_step()==-EAGAIN && held);
    CHECK(!dotr_campaign_map_retire(&f));
    CHECK(!dotr_campaign_map_step() && field_set==2 && published && uploads==1);
    CHECK(!dotr_practice_actor_game_claim(31,5,737,671));
    actor_ready=0;
    CHECK(!dotr_campaign_map_capture(&f,8,&work,coverage,color,32,&ui) && !opponent);
    CHECK(!dotr_campaign_map_retire(&f));
    actor_ready=1;
    CHECK(!dotr_practice_actor_game_service(8) && opponent);
    pinned=dotr_practice_actor_game_draw_slot(31);
    CHECK(pinned && !dotr_practice_actor_game_release(31) && !opponent);
    CHECK(!dotr_practice_actor_game_claim(31,5,737,671));
    const unsigned before=prepares;
    CHECK(dotr_practice_actor_game_service(8)==-EAGAIN && prepares==before && busy==7);
    pinned=NULL;
    CHECK(!dotr_practice_actor_game_service(8) && opponent && prepares==before+1);
    CHECK(!dotr_campaign_map_capture(&f,8,&work,coverage,color,32,&ui));
    CHECK(dotr_campaign_map_close()==-EAGAIN && held && published && busy);
    CHECK(vmu_live && uploads==1);
    CHECK(!dotr_campaign_map_retire(&f) && !held);
    CHECK(!dotr_campaign_map_close() && !published && !opponent && !busy && !dotr_campaign_leader_active());
    CHECK(!dotr_campaign_map_vmu_header() && !vmu_live);
    pvr_poly_cxt_t base={0};
    CHECK(!dotr_practice_actor_game_begin(8,verify,&base));
    CHECK(!dotr_practice_actor_game_claim(30,5,737,671));
    CHECK(dotr_practice_actor_game_poll(8)==-EAGAIN && !published);
    CHECK(!dotr_practice_actor_game_close() && !busy);
    /* A held frame pins only the outgoing generation of slot 20. */
    CHECK(!dotr_practice_actor_game_begin(8,verify,&base));
    CHECK(!dotr_practice_actor_game_claim(20,4,156,156));
    CHECK(!dotr_practice_actor_game_service(8));
    pinned=dotr_practice_actor_game_draw_slot(20);
    CHECK(pinned && !dotr_practice_actor_game_release(20));
    CHECK(!dotr_practice_actor_game_claim(20,4,156,156));
    CHECK(!dotr_practice_actor_game_claim(21,4,21,21));
    CHECK(dotr_practice_actor_game_service(8)==-EAGAIN);
    CHECK(!dotr_practice_actor_game_draw_slot(20) && dotr_practice_actor_game_draw_slot(21));
    pinned=NULL;
    CHECK(!dotr_practice_actor_game_service(8) && dotr_practice_actor_game_draw_slot(20));
    CHECK(!dotr_practice_actor_game_close() && !busy);
    /* Populate the board palette via the normal leader poll. Free those
     * fixture owners so the three-entry allocator can test replacement. */
    CHECK(!dotr_practice_actor_game_begin(8,verify,&base));
    CHECK(!dotr_practice_actor_game_claim(30,5,737,671));
    CHECK(!dotr_practice_actor_game_claim(31,5,737,671));
    CHECK(!dotr_practice_actor_game_poll(8));
    CHECK(!dotr_practice_actor_game_release(30) && !dotr_practice_actor_game_release(31));
    const unsigned start = prepares;
    dotr_practice_actor_hint(0,40,156);
    dotr_practice_actor_hint(1,3,21);
    dotr_practice_actor_warm();
    CHECK(prepares==start+1 && !dotr_practice_actor_game_owns(20));
    CHECK(!dotr_practice_actor_game_owns(25) && !dotr_practice_actor_game_draw_slot(20));
    CHECK(!dotr_practice_actor_game_claim(20,4,40,156));
    CHECK(!dotr_practice_actor_game_claim(25,4,3,21));
    CHECK(dotr_practice_actor_game_loading(20) && dotr_practice_actor_game_loading(25));
    CHECK(!dotr_practice_actor_game_service(8) && prepares==start+2);
    CHECK(dotr_practice_actor_game_draw_slot(20) && dotr_practice_actor_game_draw_slot(25));
    CHECK(!dotr_practice_actor_game_close() && !busy);
    /* An intervening booking must not publish the wrong actor. Leave
     * the other side unclaimed through close. */
    CHECK(!dotr_practice_actor_game_begin(8,verify,&base));
    CHECK(!dotr_practice_actor_game_claim(30,5,737,671));
    CHECK(!dotr_practice_actor_game_claim(31,5,737,671));
    CHECK(!dotr_practice_actor_game_poll(8));
    CHECK(!dotr_practice_actor_game_release(30) && !dotr_practice_actor_game_release(31));
    dotr_practice_actor_hint(0,40,156);
    dotr_practice_actor_hint(1,3,21);
    dotr_practice_actor_warm();
    const unsigned warmed = prepares;
    CHECK(!dotr_practice_actor_game_claim(20,4,3,21));
    CHECK(!dotr_practice_actor_game_service(8) && prepares==warmed+1);
    CHECK(dotr_practice_actor_game_draw_slot(20) && !dotr_practice_actor_game_owns(25));
    CHECK(!dotr_practice_actor_game_close() && !busy);
    rival_checks();
    crop_refusals();
    map_world_result();
    return failures!=0;
}
