/* Real arena bank, light masks, receiver and KOS packet compiler/clipper.
 * The scene below controls game slots, transforms, device and Sea timing. */
#include "battle_world.h"
#include <errno.h>
#include <string.h>

static volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x)) { ++failures; if(!first) first=__LINE__; } } while(0)
static unsigned stage, captures, loans, masks, pending, allocations, ticks, starts, finishes;
static int paused, fault;
static int map_alpha=-1;
static dotr_practice_model_draw_t models[3];
static int trail_test;
static unsigned trail_passes, trail_poses;
int dotr_szmodel_take_trails(int slot,dotr_model_trail_pass_t *pass,
                             dotr_model_trail_t *poses,size_t capacity) {
    CHECK(!pass->captured && capacity==31);
    if(!trail_test || slot!=(trail_test==2 ? -1 : 21)) return 0;
    ++trail_passes;
    for(unsigned i=0;i<3;++i)
        poses[i]=(dotr_model_trail_t){.model=21,.rgba={128,128,128,128-i*43}};
    *pass=(dotr_model_trail_pass_t){poses,3,slot,true};
    return 0;
}
int dotr_szmodel_capture_trail_inputs(const dotr_model_trail_t *pose,
    const dotr_retained_draw_source_t *source,dotr_retained_draw_inputs_t *input,
    dotr_duel_unit_filter_t *filter) {
    CHECK(trail_test && pose->model==21 && source==&models[2].source);
    ++trail_poses;
    *input=(dotr_retained_draw_inputs_t){0};
    *filter=(dotr_duel_unit_filter_t){0};
    memcpy(filter->composite_rgba,pose->rgba,4);
    if(trail_test==2) {
        filter->composite_mode=trail_poses%3+1;
        filter->composite_rgba[0]=32;
    }
    return 1;
}
static const pvr_chunk_cached_strip_t strip = {.vertex_count=3};
static const uint16_t indices[]={0,1,2};
static const pvr_chunk_model_cache_t cache={.strips=&strip,.strip_count=1,.source_indices=indices};
static const dotr_practice_model_asset_t assets[]={{.slot=7},{.slot=20},{.slot=21}};
static dotr_practice_model_work_t work;
static dotr_battle_world_t bank;
static dotr_battle_room_t room={.active=true,.medium=12,.first_bank=2};
static dotr_duel_window_media_t windows;
static dotr_practice_frame_sources_t src={.windows=&windows,.medium=12,.model_scratch=&work};
static dotr_practice_frame_buffers_t buffers;
static _Alignas(32) unsigned char spans[8][8192];
static _Alignas(32) struct {
    unsigned char preview[128*1024], mask[3][270944];
} scratch;
#define mask_space scratch.mask
static _Alignas(32) unsigned char main_lists[(768+112+80+32)*1024];

int hardware_sys_mode(int *region) { return 0; }
pvr_ptr_t pvr_mem_malloc(size_t n) {
    CHECK(n==131072 && !allocations);
    ++allocations;
    return (pvr_ptr_t)0xa4100000u;
}
void pvr_mem_free(pvr_ptr_t v) {
    CHECK(v==(pvr_ptr_t)0xa4100000u && allocations==1);
    --allocations;
}
int pvr_render_ticket_get_stage(const pvr_render_ticket_t *t,pvr_render_stage_t *s) {
    *s=t->id==pending?PVR_RENDER_STAGE_RENDERING:PVR_RENDER_STAGE_COMPLETE;
    return 0;
}
int pvr_check_ready(void) { return 0; }
int pvr_wait_ready(void) { return 0; }
static int shadow_pass;
int __wrap_pvr_txr_surface_begin_render(const pvr_txr_surface_t *s,uint32_t w,uint32_t h) {
    shadow_pass=0;
    CHECK(s->width==512 && s->height==128 && w==512 && h==128);
    masks=0;
    return 0;
}
int pvr_scene_set_background_plane(const pvr_background_plane_t *bg) {
    for(unsigned i=0; i<3; ++i) CHECK(bg->vertices[i].color == 0x00ffffff);
    return 0;
}
int pvr_list_begin(pvr_list_t list) { CHECK(list==PVR_LIST_OP_POLY); return 0; }
int pvr_prim(const void *data,size_t n) {
    CHECK(n>=128 && n%32==0 && masks<3);
    const pvr_vertex_t *v=data;
    for(unsigned i=1;i<n/32;++i) {
        CHECK(v[i].argb==0xff000000 && v[i].z>0);
        CHECK(v[i].x>=8+168*masks && v[i].x<=168+168*masks && v[i].y>=8 && v[i].y<=120);
    }
    ++masks;
    return 0;
}
int pvr_list_finish(void) { CHECK(!shadow_pass && masks); shadow_pass=1; return 0; }
int dotr_pvr_enter_ordered_pass(void) {
    CHECK(shadow_pass==1);
    shadow_pass=4;
    return 0;
}
int pvr_scene_finish_tracked(pvr_render_ticket_t *t) {
    CHECK(shadow_pass==4);
    *t=(pvr_render_ticket_t){.id=20,.target=(pvr_ptr_t)0xa4100000u,.to_texture=true,
        .width=512,.height=128,.stride=512};
    pending=20;
    return 0;
}
int dotr_battle_field_palettes(unsigned id) {
    const int banks[]={2,0,0,2,0,2,0,1,0,2};
    return banks[id];
}
int dotr_battle_frame_acquire(dotr_battle_room_t *r,uint32_t m,dotr_battle_frame_t *f) {
    CHECK(m==12 && r==&room && !loans);
    ++loans;
    *f=(dotr_battle_frame_t){.fields=&r->fields,.lease=42,.actors={models+1,models+2}};
    return 0;
}
int dotr_battle_frame_release(dotr_battle_frame_t *f) {
    CHECK(loans==1 && f->lease==42);
    --loans;
    *f=(dotr_battle_frame_t){0};
    return 0;
}
int dotr_battle_fields_scene(const dotr_battle_fields_t *f,uint32_t l,dotr_scene_models_t *s) {
    CHECK(f==&room.fields && l==42);
    s->slots[7]=models;
    return 0;
}
int dotr_battle_fields_activate(const dotr_battle_fields_t *f,uint32_t l) {
    CHECK(f==&room.fields && l==42);
    return 0;
}
int dotr_battle_fields_capture(const dotr_battle_fields_t *f,uint32_t l,dotr_scene_model_frame_t *d,
        dotr_practice_model_work_t *w,dotr_scene_special_t special,void *ctx) {
    ++captures;
    CHECK(f==&room.fields && l==42 && w==&work);
    if(fault) return fault;
    if(stage!=3 && stage!=7) return 0;
    dotr_practice_draw_view_t v={.view={.width=640,.height=448,.near_depth=1,.far_depth=3000,
        .world_to_view={{1},{0,0,1},{0,1},{0,0,900,1}},
        .view_to_screen={{800},{0,800},{320,224,0,1},{0,0,1}}}};
    for(int i=0;i<3;++i) {
        dotr_stage_draw_t request={.kind=DOTR_STAGE_SHADOW,.slot=assets[i].slot,
            .plane=stage==3?-25:-13.5f,.distance=stage==3?800:400};
        int rc=special(ctx,&request,&v,d);
        if(rc) return rc;
    }
    return 0;
}
int SzModel_GetPauseFlag(int slot) { CHECK(slot==8 || slot==20 || slot==21 || slot==30); return paused; }
int SzModel_IsModelDisp(int slot) { return 1; }
int8_t SzModel_GetModelType(int slot) { return 2; }
int SzModel_GetAlpha(int slot) { return 128; }
int SzModel_GetPos(int slot,void *out) { memset(out,0,16); return 1; }
int SzView_InqStraightLight(int v,int s) { CHECK(!v && s==2); return 0; }
int SzView_GetStraightLightVector(int v,int set,int i,void *out) {
    CHECK(!v && !i && set==9);
    memcpy(out,(float[]){0,.8f,.6f,0},16);
    return 1;
}
void dotr_camera_pair(float *out,float *pose,float *eye,float *dir,int roll) {
    CHECK(dir[1]==-.8f && eye[1]==(stage==3?640:320));
    memcpy(out,(float[]){1,0,0,0,0,0,1,0,0,1,0,0,0,0,0,1},64);
    memcpy(pose,out,64);
}
void RhGeom_MulMatrixVector(void *dst,void *matrix,void *vec) {
    float *m=matrix,*v=vec,*p=dst;
    for(int i=0;i<4;++i) p[i]=v[0]*m[i]+v[1]*m[4+i]+v[2]*m[8+i]+v[3]*m[12+i];
}
int dotr_szmodel_capture_retained_shot(int slot,dotr_retained_draw_inputs_t *in,
                                      const dotr_retained_draw_source_t *s) { return 1; }
/* The controlled projector below has no live game skeleton. Never let a
 * reflection, shadow or map pass publish game-owned effect anchors. */
size_t dotr_szmodel_actor_coordinate_nodes(int slot, size_t nodes) {
    CHECK(0);
    return nodes;
}
int dotr_szmodel_actor_coordinates(int slot, const dotr_model_pose_t *pose,
        size_t nodes, const float root_view[4], const float inverse[16]) {
    CHECK(0);
    return -EINVAL;
}
int dotr_practice_model_prepare(dotr_practice_model_state_t *s,const dotr_practice_model_draw_t *m,
    const dotr_practice_draw_view_t *v,dotr_practice_model_work_t *w,const dotr_retained_draw_inputs_t *in) {
    s->model=m;
    return 0;
}
int dotr_practice_model_project(const dotr_practice_model_state_t *s,const dotr_practice_draw_view_t *v,
        const float *p,const int *r,dotr_practice_model_work_t *w) {
    static bool ok[]={true,true,true};
    static dotr_model_vertex_t points[]={{{20,40,2}},{{180,40,2}},{{80,140,2}}};
    CHECK(trail_test || map_alpha>=0 || (v->view.width==160 && v->view.height==112 && s->homogeneous));
    if(trail_test) CHECK(!p && !r && s->model==models+2);
    points[0].screen[0]=s->model==models?-20:20;
    w->project.vertices=points;
    w->project.accepted=ok;
    return 1;
}

int dotr_duel_windows_acquire(dotr_duel_window_assets_t *a,uint32_t medium,dotr_duel_window_view_t *v) {
    CHECK(a==&windows.assets && medium==12);
    v->generation=5;
    return 0;
}
int dotr_duel_windows_activate(dotr_duel_window_assets_t *a,uint32_t g) {
    CHECK(g==5);
    a->active=true;
    return 0;
}
int dotr_duel_windows_release(dotr_duel_window_assets_t *a,uint32_t g) { CHECK(g==5); return 0; }
int dotr_sea_record(dotr_sea_pass_t *p,const dotr_battle_fields_t *f,uint32_t l,
        const dotr_practice_model_draw_t *const actors[2],dotr_practice_model_work_t *w,
        const dotr_scene_model_frame_t *d,const dotr_scene_model_frame_t *s,dotr_sea_style_t style,float sec) {
    CHECK(l==42 && actors[0]==models+1 && actors[1]==models+2 && windows.assets.active);
    if(starts>=2) {
        CHECK(s->opaque.packets==scratch.preview && dotr_scene_spans_valid(s));
        if(starts==2) {
            CHECK(s->opaque.capacity>=2*415520 && s->ordered.capacity==128*1024);
            CHECK(bank.borrowed==128*1024+186560 && d->opaque.capacity>=417504);
            CHECK(s->cutout.capacity>=186560 && d->cutout.capacity>=186560);
            CHECK((uint8_t *)d->opaque.packets+d->opaque.capacity==s->ordered.packets);
            CHECK((uint8_t *)s->ordered.packets+s->ordered.capacity==s->cutout.packets);
            CHECK((uint8_t *)s->cutout.packets+s->cutout.capacity==bank.sorted.packets);
        } else {
            CHECK(s->cutout.capacity>=186560+2*50112 && d->cutout.capacity>=186560+2*50112);
            CHECK(!bank.borrowed);
        }
        ++starts;
        return 0;
    }
    CHECK(sec==ticks/30.f && style==DOTR_SEA_WAVES && s->opaque.packets==mask_space[0]);
    CHECK(dotr_scene_spans_valid(s) && s->cutout.capacity==32*1024);
    CHECK(s->opaque.capacity+s->cutout.capacity+s->ordered.capacity==sizeof(mask_space));
    if(!starts) {
        CHECK(s->opaque.capacity>=2*270944 && s->ordered.capacity>=128*1024);
    } else {
        CHECK(s->opaque.capacity>=2*76352 && s->ordered.capacity==128*1024+2*150176);
    }
    ++starts;
    return 0;
}
int dotr_sea_resolve(dotr_sea_pass_t *p,const pvr_render_ticket_t *t,dotr_scene_model_frame_t *out) {
    return ++finishes%2?-EAGAIN:0;
}
int dotr_sea_retire(dotr_sea_pass_t *p,const pvr_render_ticket_t *t,bool close) {
    CHECK(t && t->id==31 && close);
    return 0;
}
static int prepare(void) {
    pvr_render_ticket_t last={.id=10};
    return dotr_battle_world_prepare(&bank,&room,&src,&buffers,&last,&ticks);
}

static dotr_practice_actor_slot_t held[2];
static dotr_practice_model_draw_t animated[2];
static int samples, draws;
static size_t filtered_bytes;
static bool hidden_board;
int dotr_duel_capture_units(dotr_duel_unit_draw_t draw,void *ctx) {
    if(!hidden_board && map_alpha>=0) return draw(ctx,30,NULL,NULL,0x80fffff6);
    int rc=draw(ctx,21,NULL,NULL,0x80fffff6);
    return rc ? rc : draw(ctx,20,NULL,NULL,0x80fffff6);
}
int dotr_practice_actor_slot_acquire(dotr_practice_actor_slot_t *s,uint32_t m,
        const dotr_practice_actor_view_t **v,uint32_t *l) {
    static const dotr_practice_actor_plan_t plan={0};
    static const dotr_practice_actor_view_t leader={.slot=30,.plan=&plan};
    CHECK(map_alpha>=0 && m==12 && s==held);
    *v=&leader;
    *l=80;
    return 0;
}
int dotr_practice_actor_slot_release(dotr_practice_actor_slot_t *s,uint32_t l) {
    CHECK(map_alpha>=0 && s==held && l==80);
    return 0;
}
const dotr_practice_actor_mesh_t *dotr_practice_actor_slot_mesh(const dotr_practice_actor_slot_t *s,
                                                               uint32_t l) {
    CHECK(l>=80 && l<=81 && s==held+(l-80));
    return (const void *)s;
}
const dotr_practice_model_draw_t *dotr_practice_actor_mesh_draw(const dotr_practice_actor_mesh_t *m) {
    return models+1+((const dotr_practice_actor_slot_t *)m-held);
}
const dotr_practice_model_draw_t *dotr_practice_actor_mesh_animated_draw(const dotr_practice_actor_mesh_t *m) {
    return animated+((const dotr_practice_actor_slot_t *)m-held);
}
int8_t SzModel_GetAnim(int slot) { return slot-18; }
const dotr_practice_model_draw_t *dotr_practice_actor_mesh_phase(const dotr_practice_actor_mesh_t *m,
                                                               unsigned phase) {
    CHECK(phase==2);
    return dotr_practice_actor_mesh_animated_draw(m);
}
int dotr_szmodel_capture_retained_draw(int slot,dotr_retained_draw_inputs_t *out,
        const dotr_retained_draw_source_t *source) {
    CHECK((slot==20 || slot==21) && source==&models[slot-19].source);
    *out=(dotr_retained_draw_inputs_t){.motion={.kind=DOTR_MODEL_FLOAT,.frame={17.5f}}};
    return 1;
}
int dotr_practice_actor_slot_texture_preview(const dotr_practice_actor_slot_t *o,
        uint32_t l,unsigned clip,uint32_t frame,bool stopped) {
    CHECK(frame==17 && clip==l-78 && stopped==(o==held+1));
    return stopped ? 0 : 2;
}
int SzModel_GetStoneFlag(int slot) { return slot==21; }
int dotr_f2u_sat(float x) { return (int)x; }
bool dotr_szmodel_capture_unit_filter(int slot,dotr_duel_unit_filter_t *filter) {
    *filter=(dotr_duel_unit_filter_t){.composite_rgba={128,128,128,128}};
    if(map_alpha>=0) filter->composite_rgba[3]=map_alpha;
    if(filtered_bytes)
        filter->overlay_mode=filter->overlay_raw_alpha=1;
    return true;
}
int dotr_practice_model_capture(dotr_practice_model_state_t *s,const dotr_practice_model_draw_t *m,
        const dotr_practice_draw_view_t *v,dotr_practice_model_work_t *w) {
    *s=(dotr_practice_model_state_t){.model=m,.motion={.kind=DOTR_MODEL_FLOAT,.time={17.5f}}};
    return 0;
}
int dotr_practice_actor_slot_texture_draw(dotr_practice_actor_slot_t *o,uint32_t l,
        unsigned clip,uint32_t frame,bool stopped,bool *a,uint8_t views[2]) {
    CHECK(frame==17 && clip==l-78 && stopped==(o==held+1));
    ++samples;
    *a=!stopped;
    views[0]=stopped ? 0 : 2;
    return 0;
}
int dotr_practice_opaque_append_split(const dotr_practice_model_state_t *s,
        const dotr_practice_draw_view_t *v,const float *pos,const int *rot,
        dotr_practice_model_work_t *w,float y,dotr_field_packet_buffer_t *op,
        dotr_field_packet_buffer_t *pt) {
    CHECK(y==16 && s->model==(draws ? animated : models+2));
    ++draws;
    if(filtered_bytes) {
        CHECK(!pt && !op->bytes);
        if(filtered_bytes>op->capacity) return -ENOSPC;
        memset(op->packets,draws,filtered_bytes);
        op->bytes=filtered_bytes;
        return 0;
    }
    op->bytes+=32;
    return 0;
}
static void check_units(void) {
    const dotr_actor_cycle_t cycle={.phases=4,.second=3};
    const dotr_actor_texture_plan_t track={.cycle=&cycle};
    const dotr_practice_actor_plan_t plan={.animation=&track};
    const dotr_practice_actor_view_t views[]={{.plan=&plan,.slot=20},{.plan=&plan,.slot=21}};
    dotr_battle_frame_t b={.owners={held,held+1},.actor_leases={80,81},.views={views,views+1},
                           .actors={models+1,models+2}};
    const dotr_practice_model_draw_t *out[2];
    for(unsigned i=0;i<2;++i)
        CHECK(!dotr_practice_actor_reflections(&b,out) && out[0]==animated && out[1]==models+2 && !samples);
    dotr_practice_actor_frame_t frame={.battle=&b};
    dotr_practice_actor_slot_t *now[DOTR_PRACTICE_ACTOR_COUNT]={0};
    dotr_field_packet_buffer_t ranges[5];
    for(unsigned i=0;i<5;++i) ranges[i]=(dotr_field_packet_buffer_t){spans[i],8192};
    dotr_practice_draw_view_t v={0};
    uint8_t fog[4]={0};
    /* A cached terrain prefix can consume the entire cutout reservation.
     * The two opaque actors still have space, but no cutout byte is free. */
    dotr_field_packet_buffer_t empty = {spans[1], 0, 32};
    CHECK(dotr_practice_actor_frame_capture(&frame,now,12,&v,&work,fog,ranges,&empty,
          ranges+2,ranges+3)==-EINVAL && !frame.captured);
    empty.bytes=0;
    CHECK(dotr_practice_actor_frame_capture(&frame,now,12,&v,&work,fog,&empty,&empty,
          ranges+2,ranges+3)==-EINVAL && !frame.captured);
    empty.packets=spans[1]+1;
    CHECK(dotr_practice_actor_frame_capture(&frame,now,12,&v,&work,fog,ranges,&empty,
          ranges+2,ranges+3)==-EINVAL && !frame.captured);
    empty.packets=spans[1];
    spans[1][0]=0x52;
    CHECK(!dotr_practice_actor_frame_capture(&frame,now,12,&v,&work,fog,ranges,&empty,
          ranges+2,ranges+3));
    CHECK(samples==2 && draws==2 && ranges[0].bytes==64 && !empty.bytes && spans[1][0]==0x52);
    CHECK(!dotr_practice_actor_frame_retire(&frame));
    samples=draws=0;
    ranges[0].bytes=0;
    frame.battle=&b;
    for(unsigned i=0;i<2;++i)
        CHECK(dotr_practice_actor_frame_capture(&frame,now,12,&v,&work,fog,ranges,ranges+1,
              ranges+2,ranges+3)==(i?-EBUSY:0));
    CHECK(samples==2 && draws==2 && ranges[0].bytes==64);
    CHECK(!dotr_practice_actor_frame_retire(&frame) && !frame.battle);
    {
        const dotr_practice_actor_plan_t fixed={.physical_id=102};
        const dotr_practice_actor_view_t actor={.plan=&fixed,.slot=21};
        const dotr_practice_model_draw_t saved=models[2];
        pvr_vertex_t verts[3]={0};
        pvr_chunk_model_cache_t geometry=cache;
        geometry.vertices=verts;
        geometry.vertex_count=3;
        pvr_poly_hdr_t h={0};
        const pvr_poly_hdr_t *materials[]={&h};
        models[2].mesh.cache=&geometry;
        models[2].materials=materials;
        _Alignas(32) pvr_vertex_t ordered[13];
        b.views[1]=&actor;
        trail_test=1;
        for(unsigned short_by=0;short_by<=32;short_by+=32) {
            draws=0;
            frame.battle=&b;
            frame.ordered=(dotr_field_packet_buffer_t){ordered,sizeof(ordered)-short_by,32};
            CHECK(dotr_practice_actor_frame_capture(&frame,now,12,&v,&work,fog,ranges,ranges+1,
                  ranges+2,ranges+3)==(short_by?-ENOSPC:0));
            CHECK(dotr_practice_actor_frame_capture(&frame,now,12,&v,&work,fog,ranges,ranges+1,
                  ranges+2,ranges+3)==-EBUSY);
            CHECK(trail_passes==1+short_by/32 && trail_poses==3*trail_passes);
            CHECK(draws==(short_by?0:2));
            if(!short_by) {
                CHECK(frame.ordered.bytes==sizeof(ordered));
                CHECK(ordered[2].argb>>24==255 && ordered[6].argb>>24==169 && ordered[10].argb>>24==84);
                pvr_poly_hdr_t first_header;
                memcpy(&first_header,ordered+1,32);
                CHECK(first_header.m0.list_type==PVR_LIST_TR_POLY && first_header.m1.depth_write_dis);
                CHECK(h.m0.list_type==PVR_LIST_OP_POLY && !h.m1.depth_write_dis);
            }
            CHECK(!dotr_practice_actor_frame_retire(&frame));
        }
        /* Room for exactly three trails after borrowing one 32-byte
         * packet from opaque. Keep the initial ordered and sorted bytes. */
        _Alignas(32) uint8_t contiguous[256+64+384]={0};
        dotr_field_packet_buffer_t op={contiguous,256,32};
        dotr_field_packet_buffer_t tr={contiguous+256,64,32};
        frame.ordered=(dotr_field_packet_buffer_t){contiguous+320,384,32};
        contiguous[256]=0x33;
        contiguous[320]=0x77;
        draws=0;
        frame.battle=&b;
        CHECK(!dotr_practice_actor_frame_capture(&frame,now,12,&v,&work,fog,&op,ranges+1,
                                                 &tr,ranges+3));
        CHECK(op.capacity==224 && tr.packets==contiguous+224 && contiguous[224]==0x33);
        CHECK(frame.ordered.packets==contiguous+288 && contiguous[288]==0x77);
        CHECK(frame.ordered.bytes==416 && frame.ordered.capacity==416);
        CHECK(trail_passes==3 && trail_poses==9 && draws==2);
        CHECK(!dotr_practice_actor_frame_retire(&frame));
        draws=0;
        trail_test=2;
        frame.battle=&b;
        frame.ordered=(dotr_field_packet_buffer_t){ordered,sizeof(ordered),32};
        CHECK(!dotr_practice_actor_frame_capture(&frame,now,12,&v,&work,fog,ranges,ranges+1,
              ranges+2,ranges+3));
        CHECK(trail_passes==4 && trail_poses==12 && frame.ordered.bytes==sizeof(ordered));
        for(unsigned i=0;i<3;++i) {
            pvr_poly_hdr_t header;
            memcpy(&header,ordered+1+i*4,32);
            CHECK(header.m2.blend_dst==(i==0 ? PVR_BLEND_INVDESTCOLOR :
                                        i==1 ? PVR_BLEND_ZERO : PVR_BLEND_ONE));
            CHECK(((ordered[2+i*4].argb>>16)&255)<=64);
        }
        CHECK(!dotr_practice_actor_frame_retire(&frame));
        trail_test=0;
        models[2]=saved;
        b.views[1]=views+1;
        samples=draws=2;
        ranges[0].bytes=64;
    }
    b.actor_leases[1]=0;
    CHECK(dotr_practice_actor_reflections(&b,out)==-ESTALE);
    frame.battle=&b;
    CHECK(dotr_practice_actor_frame_capture(&frame,now,12,&v,&work,fog,ranges,ranges+1,
          ranges+2,ranges+3)==-ESTALE);
    CHECK(!dotr_practice_actor_frame_retire(&frame) && samples==2);
    b.actor_leases[1]=81;
    filtered_bytes=415520;
    for(unsigned short_by=0;short_by<=32;short_by+=32) {
        draws=0;
        frame.battle=&b;
        const size_t split=32*1024+270944;
        ranges[3]=(dotr_field_packet_buffer_t){main_lists,split,0};
        ranges[4]=(dotr_field_packet_buffer_t){main_lists+split,2*filtered_bytes-split-short_by,0};
        main_lists[2*filtered_bytes-short_by]=0xa5;
        CHECK(dotr_practice_actor_frame_capture(&frame,now,12,&v,&work,fog,ranges,ranges+1,
              ranges+2,ranges+3)==(short_by ? -ENOSPC : 0));
        CHECK(draws==2 && frame.count==2 && ranges[0].bytes==64);
        CHECK(frame.layer[0].coverage.capacity==filtered_bytes && main_lists[filtered_bytes-1]==1);
        CHECK(frame.layer[1].coverage.packets==main_lists+filtered_bytes);
        if(!short_by) CHECK(main_lists[2*filtered_bytes-1]==2);
        CHECK(main_lists[2*filtered_bytes-short_by]==0xa5);
        CHECK(!dotr_practice_actor_frame_retire(&frame));
    }
    filtered_bytes=0;
}
static void check_map_actor(void) {
    const dotr_practice_model_draw_t saved=models[1];
    pvr_vertex_t verts[3]={0};
    pvr_chunk_model_cache_t geometry=cache;
    geometry.vertices=verts;
    geometry.vertex_count=3;
    models[1].mesh.cache=&geometry;
    pvr_poly_hdr_t h={0};
    const pvr_poly_hdr_t *material[]={&h};
    models[1].materials=material;
    dotr_practice_actor_slot_t *slots[DOTR_PRACTICE_ACTOR_COUNT]={held};
    dotr_practice_draw_view_t v={0};
    uint8_t fog[4]={0};
    /* Two invisible board draws must not require a live mesh or lease.
     * The map's alpha-zero frame below still runs its normal fade path. */
    hidden_board=true;
    map_alpha=0;
    dotr_practice_actor_frame_t hidden={0};
    dotr_field_packet_buffer_t buffers[5];
    for(unsigned i=0;i<5;++i) buffers[i]=(dotr_field_packet_buffer_t){spans[i],8192};
    CHECK(!dotr_practice_actor_frame_capture(&hidden,slots,12,&v,&work,fog,buffers,
                                             buffers+1,buffers+2,buffers+3));
    CHECK(hidden.visited && !hidden.count && !buffers[0].bytes && !buffers[1].bytes && !buffers[2].bytes);
    CHECK(!dotr_practice_actor_frame_retire(&hidden));
    hidden_board=false;
    for(unsigned blend=0;blend<2;++blend) {
        models[1].has_cutout=!blend;
        models[1].blend_packets=blend ? 4 : 0;
        h.m0.list_type=blend ? PVR_LIST_TR_POLY : PVR_LIST_PT_POLY;
        for(map_alpha=0;map_alpha<=132;map_alpha+=4) {
            dotr_practice_actor_frame_t f={.map_leader=true};
            dotr_field_packet_buffer_t r[5];
            for(unsigned i=0;i<5;++i) r[i]=(dotr_field_packet_buffer_t){spans[i],8192};
            int rc=dotr_practice_actor_frame_capture(&f,slots,12,&v,&work,fog,r,r+1,r+2,r+3);
            CHECK(rc==(map_alpha>128 ? -ENOTSUP : 0));
            CHECK(f.mixed_fade==(map_alpha<128 ? map_alpha : 0) && !f.count);
            CHECK(!r[0].bytes && !r[2-blend].bytes &&
                  r[1+blend].bytes==((map_alpha && map_alpha<=128) ? 128 : 0));
            CHECK(!dotr_practice_actor_frame_retire(&f));
        }
    }
    models[1]=saved;
    map_alpha=-1;
}
static void check_arena_edges(void) {
    const uint16_t order[]={0,1,2,3,4,5,6,7,8,9};
    pvr_vertex_t corner[10]={0};
    const pvr_chunk_cached_strip_t record={.vertex_count=10};
    const pvr_chunk_model_cache_t geometry={.strips=&record,.strip_count=1,
        .vertices=corner,.source_indices=order,.vertex_count=10};
    const dotr_retained_field_mesh_t mesh={&geometry,10,NULL};
    const dotr_field_mixed_t policy={.trim_display=true};
    dotr_model_vertex_t v[10]={0};
    bool show[10];
    pvr_poly_hdr_t h={0};
    const pvr_poly_hdr_t *headers[]={&h};
    _Alignas(32) pvr_vertex_t output[12];
    dotr_field_packet_buffer_t op={output,sizeof output,0};
    dotr_field_packet_buffer_t pt={spans[1],0,0},tr={spans[2],0,0};
    /* Two clipped ends, a visibility gap, and a second strip run
     * straddling the screen with every vertex outside. */
    float x[]={-3,-2,-1,320,641,642,643,0,-1,641};
    for(int i=0;i<10;++i) {
        corner[i].u=i;
        v[i].screen[0]=x[i];
        show[i]=true;
    }
    show[7]=false;
    CHECK(!dotr_retained_field_emit_mixed(&mesh,v,show,headers,16,&policy,&op,&pt,&tr));
    CHECK(op.bytes==7*32 && output[1].u==1 && output[2].u==1 && output[6].u==5);
    CHECK(output[6].flags==PVR_CMD_VERTEX_EOL);
    show[6]=false;
    show[7]=true;
    v[7].screen[0]=-3;
    op.bytes=0;
    CHECK(!dotr_retained_field_emit_mixed(&mesh,v,show,headers,16,&policy,&op,&pt,&tr));
    CHECK(op.bytes==11*32 && output[6].flags==PVR_CMD_VERTEX_EOL && output[7].u==7 &&
          output[8].u==7 && output[9].u==8 && output[10].u==9 && output[10].flags==PVR_CMD_VERTEX_EOL);
    op.bytes=0;
    op.capacity=10*32;
    CHECK(dotr_retained_field_emit_mixed(&mesh,v,show,headers,16,&policy,&op,&pt,&tr)==-ENOSPC);
    CHECK(!op.bytes);
    op.capacity=sizeof output;
    for(int edge=0;edge<4;++edge) {
        const float limit[]={0,640,-16,464};
        for(int delta=0;delta<=1;++delta) {
            for(int i=0;i<10;++i) {
                v[i].screen[0]=320;
                v[i].screen[1]=200;
                v[i].screen[edge/2]=limit[edge]+((edge&1) ? delta : -delta);
                show[i]=true;
            }
            op.bytes=0;
            CHECK(!dotr_retained_field_emit_mixed(&mesh,v,show,headers,16,&policy,&op,&pt,&tr));
            CHECK(op.bytes==(delta ? 0 : 11*32));
        }
    }
}
__attribute__((noinline)) void world_result(void) { __asm__ volatile("nop"); }
int main(void) {
    check_arena_edges();
    for(unsigned i=0;i<3;++i) {
        models[i].asset=assets+i;
        models[i].mesh.cache=&cache;
        models[i].mesh.projected_count=3;
    }
    check_units();
    check_map_actor();
    room.first_bank=1;
    CHECK(prepare()==-ENOSPC && !loans && !captures);
    room.first_bank=2;
    for(unsigned i=0;i<5;++i) buffers.lists[i]=(dotr_practice_frame_buffer_t){spans[i],8192};
    buffers.actor_coverage[0]=(dotr_practice_frame_buffer_t){mask_space[0],sizeof(mask_space[0])};
    buffers.actor_coverage[1]=(dotr_practice_frame_buffer_t){mask_space[1],sizeof(mask_space[1])};
    buffers.tint=(dotr_practice_frame_buffer_t){mask_space[2],sizeof(mask_space[2])};
    for(stage=0;stage<10;++stage) {
        room.stage=stage;
        unsigned before=captures;
        pending=10;
        windows.assets.active=false;
        if(stage==4) {
            CHECK(prepare()==-EAGAIN && !loans);
            pending=0;
            CHECK(prepare()==-EAGAIN && ticks==1 && starts==1);
        } else if(stage==3 || stage==7) {
            CHECK(prepare()==-EAGAIN && loans==1 && allocations==1);
            pending=0;
            CHECK(prepare()==-EAGAIN && masks==3 && pending==20);
            CHECK(prepare()==-EAGAIN && captures==before+1);
            CHECK(bank.display.ordered.bytes==3*(32+7*6*32));
        }
        pending=0;
        CHECK(!prepare() && !prepare() && bank.ready);
        CHECK(captures==before+(stage!=4) && loans==1);
        dotr_practice_hud_frame_t hud={.windows=&windows,.visible=true};
        if(bank.colors) CHECK(dotr_battle_world_activate(&bank,&hud)==-ENOSPC);
        hud.visible=false;
        CHECK(!dotr_battle_world_activate(&bank,&hud));
        pvr_render_ticket_t t={.id=30};
        CHECK(!dotr_battle_world_submitted(&bank,0,&t));
        t.id=31;
        CHECK(!dotr_battle_world_submitted(&bank,0,&t));
        pending=31;
        CHECK(dotr_battle_world_retire(&bank)==-EAGAIN && loans);
        pending=0;
        CHECK(!dotr_battle_world_retire(&bank) && !loans && !allocations);
    }
    stage=room.stage=4;
    paused=1;
    models[1].blend_packets=models[2].blend_packets=150176/32;
    CHECK(prepare()==-EAGAIN && !prepare() && ticks==1 && starts==2);
    models[1].blend_packets=models[2].blend_packets=0;
    CHECK(!dotr_battle_world_submitted(&bank,0,&(pvr_render_ticket_t){.id=31}));
    CHECK(!dotr_battle_world_retire(&bank));
    const dotr_practice_frame_buffers_t saved=buffers;
    buffers.preview_opaque=(dotr_practice_frame_buffer_t){scratch.preview,96*1024};
    buffers.preview_cutout=(dotr_practice_frame_buffer_t){scratch.preview+96*1024,32*1024};
    buffers.lists[DOTR_WORLD_OPAQUE]=(dotr_practice_frame_buffer_t){main_lists,768*1024};
    buffers.lists[DOTR_WORLD_SORTED_WORLD]=(dotr_practice_frame_buffer_t){main_lists+768*1024,112*1024};
    buffers.lists[DOTR_WORLD_ORDERED_FIELD]=(dotr_practice_frame_buffer_t){main_lists+880*1024,80*1024};
    buffers.lists[DOTR_WORLD_CUTOUT]=(dotr_practice_frame_buffer_t){main_lists+960*1024,32*1024};
    models[0].cutout_packets=186560/32;
    for(unsigned pair=0; pair<2; ++pair) {
        models[1].opaque_packets=models[2].opaque_packets=(pair ? 137152 : 415520)/32;
        models[1].cutout_packets=models[2].cutout_packets=pair ? 50112/32 : 0;
        CHECK(prepare()==-EAGAIN && !prepare() && bank.ready && !bank.borrowed);
        CHECK(bank.display.opaque.capacity>=417504);
        CHECK(bank.display.cutout.capacity>=186560+2*32*models[1].cutout_packets);
        CHECK((uint8_t *)bank.display.opaque.packets+bank.display.opaque.capacity==bank.sorted.packets);
        CHECK(bank.display.opaque.capacity+bank.sorted.capacity+bank.display.cutout.capacity+
              bank.display.ordered.capacity==sizeof(main_lists));
        CHECK(!dotr_battle_world_submitted(&bank,0,&(pvr_render_ticket_t){.id=31}));
        CHECK(!dotr_battle_world_retire(&bank));
    }
    models[1].opaque_packets=models[2].opaque_packets=0;
    models[1].cutout_packets=models[2].cutout_packets=0;
    stage=room.stage=5;
    models[0].blend_packets=102464/32;
    CHECK(!prepare() && bank.ready);
    CHECK(bank.display.ordered.capacity>=102464 && bank.display.cutout.capacity>=186560);
    CHECK(dotr_scene_spans_valid(&bank.display));
    CHECK(!dotr_battle_world_submitted(&bank,0,&(pvr_render_ticket_t){.id=31}));
    CHECK(!dotr_battle_world_retire(&bank));
    models[0].blend_packets=models[0].cutout_packets=0;
    buffers=saved;
    stage=room.stage=7;
    fault=-EAGAIN;
    unsigned before=captures;
    CHECK(prepare()==-EBUSY && prepare()==-EBUSY && captures==before+1);
    CHECK(!dotr_battle_world_retire(&bank) && !loans);
    fault=0;
    buffers.tint=buffers.actor_coverage[0];
    CHECK(prepare()==-EINVAL && !dotr_battle_world_retire(&bank));
    buffers.tint=(dotr_practice_frame_buffer_t){spans[7],8192};
    CHECK(prepare()==-EAGAIN);
    pending=0;
    CHECK(!prepare());
    CHECK(dotr_battle_world_submitted(&bank,-EIO,NULL)==-EIO);
    CHECK(dotr_battle_world_retire(&bank)==-EIO && loans && allocations);
    world_result();
    return failures!=0;
}
