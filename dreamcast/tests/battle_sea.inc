/* Controlled projection, real stage-4 mask geometry and SH4DER history. */
#include "battle_sea_pass.h"
#include "retained_surface.h"

static volatile unsigned sea_reference, sea_waves;
static unsigned sea_calls;
static bool sea_hidden, testing_pass, sea_low;
static unsigned pending_id;
static _Alignas(32) pvr_vertex_t packets[4096];
static dotr_model_vertex_t projected[256];
static bool accepted[256];
static _Alignas(32) pvr_vertex_t low_op[4096], low_pt[4096];

int dotr_szmodel_capture_retained_draw(int slot, dotr_retained_draw_inputs_t *input,
                                      const dotr_retained_draw_source_t *source) {
    CHECK(sea_low && (slot==8 || slot==10 || slot==15) && source==&view.slots[slot-7]->source);
    return 1;
}

int pvr_render_ticket_get_stage(const pvr_render_ticket_t *ticket, pvr_render_stage_t *result) {
    *result = ticket->id == pending_id ? PVR_RENDER_STAGE_RENDERING : PVR_RENDER_STAGE_COMPLETE;
    return 0;
}

int dotr_szmodel_capture_retained_shot(int slot, dotr_retained_draw_inputs_t *input,
                                      const dotr_retained_draw_source_t *source) {
    CHECK(slot == 15 && source == &view.slots[8]->source);
    return 1;
}

int __wrap_dotr_practice_model_prepare(dotr_practice_model_state_t *state,
    const dotr_practice_model_draw_t *model, const dotr_practice_draw_view_t *camera,
    dotr_practice_model_work_t *work, const dotr_retained_draw_inputs_t *input) {
    CHECK(testing_pass || sea_low || (model == view.slots[8] && model->mesh.projected_count == 177));
    memset(state,0,sizeof *state);
    state->model = model;
    return 0;
}

int __wrap_dotr_practice_model_project(const dotr_practice_model_state_t *state,
    const dotr_practice_draw_view_t *camera, const float *p, const int *r,
    dotr_practice_model_work_t *work) {
    const pvr_chunk_model_cache_t *cache = state->model->mesh.cache;
    CHECK(!p && !r && state->homogeneous && (sea_low || cache->strip_count == 32));
    work->project.vertices = projected;
    work->project.accepted = accepted;
    work->project.vertex_capacity = sizeof(accepted) / sizeof(*accepted);
    for(unsigned j=0; j<cache->vertex_count; ++j) {
        unsigned k = cache->source_indices[j];
        CHECK(k < 256);
        if(k >= 256) return -ERANGE;
        const pvr_vertex_t *v = cache->vertices+j;
        projected[k] = (dotr_model_vertex_t){.screen={2560+2*v->x,1792+v->z*(8.0f/6),8}};
        if(sea_low) {
            float w=170-v->z;
            projected[k]=(dotr_model_vertex_t){.screen={320*w+410*v->x,160*w+410*(35-v->y),w}};
        }
        accepted[k] = true;
    }
    return !sea_hidden;
}

static int sea_stage(dotr_scene_model_frame_t *frame, const dotr_scene_models_t *models) {
    ++sea_calls;
    dotr_battle_mirror_t plan = {.count=4, .slots={15,20,7,16}, .actor_alpha={83},
        .layer={{3,1,16},{2,1,16},{1,0,16},{0,0,16},{0,0,48}}};
    dotr_stage_draw_t request = {.kind=DOTR_STAGE_MIRROR, .slot=15, .mirror=&plan};
    dotr_practice_draw_view_t camera = {.view={.world_to_view={{1},{0,0,1},{0,1}},
        .width=640,.height=448,.near_depth=1,.far_depth=3000,.view_to_screen={{400},{0,400},{320,224}}}};
    CHECK(models->surface_slots==((1u<<8)|(1u<<10)|(1u<<15)));
    if(sea_low) {
        for(unsigned i=8;i<=15;i+=(i==8?2:5)) {
            dotr_stage_draw_t part={.kind=DOTR_STAGE_MODEL,.slot=i};
            int rc=models->special(models->context,&part,&camera,frame);
            if(rc) return rc;
        }
    }
    if(testing_pass) {
        plan = (dotr_battle_mirror_t){.count=5,.slots={15,21,20,7,16},.actor_alpha={45,128},
            .eye={2,-10,30},.direction={0,0,1},.roll=123,.light={0,.6f,1},
            .layer={{3,1,16},{2,1,16},{1,0,16},{0,0,16},{0,0,48}}};
    }
    int rc = models->special(models->context, &request, &camera, frame);
    if(rc) return rc;
    /* An unrelated later packet must not be overwritten by delayed binding. */
    if(frame->ordered.bytes + 32 > frame->ordered.capacity) return -ENOSPC;
    packets[frame->ordered.bytes/32].flags = 0x1234;
    frame->ordered.bytes += 32;
    return 0;
}

#include "battle_sea_pass.inc"
/* Like the opening ground, two corners project inside and the third is
 * behind the near plane. A strip sliced by accepted vertices yields zero. */
static void check_opening_surface(void) {
    static dotr_model_vertex_t points[257];
    static bool valid[257];
    static pvr_vertex_t base[3];
    static uint16_t indices[] = {0, 1, 256};
    pvr_chunk_cached_strip_t strip = {.vertex_count=3};
    pvr_chunk_model_cache_t cache = {.strip_count=1, .strips=&strip, .vertices=base,
                                     .source_indices=indices, .vertex_count=3};
    pvr_poly_hdr_t header = {0};
    const pvr_poly_hdr_t *materials[] = {&header};
    dotr_practice_model_draw_t model = {.mesh={&cache,257,NULL}, .materials=materials};
    retained_model_work_t work = {.vertices=points,.accepted=valid,.vertex_capacity=257};
    dotr_model_view_t v = {.width=640, .height=448, .near_depth=1, .far_depth=100};
    dotr_scene_model_frame_t frame = {.opaque={packets,sizeof(packets),0},
        .cutout={low_pt,sizeof(low_pt),0}, .ordered={low_op,sizeof(low_op),0}};
    points[0]=(dotr_model_vertex_t){.screen={200,600,2}};
    points[1]=(dotr_model_vertex_t){.screen={1000,600,2}};
    points[256]=(dotr_model_vertex_t){.screen={160,50,.5f}};
    base[2].v=1;
    memset(valid,1,sizeof(valid));
    CHECK(!dotr_surface_packets(&v,&model,&work,&frame,true,0,NULL,0,NULL));
    CHECK(frame.opaque.bytes==7*32 && !frame.cutout.bytes && !frame.ordered.bytes);
    unsigned edges=0;
    for(unsigned n=1;n<7;++n) {
        CHECK(packets[n].z>=.5f && packets[n].z<1 && packets[n].y<=316);
        if(packets[n].z>.5f) {
            CHECK(packets[n].v>0 && packets[n].v<1);
            ++edges;
        }
    }
    CHECK(edges>=2);
    memset(valid,1,sizeof(valid));
    frame.opaque.capacity=6*32;
    frame.opaque.bytes=0;
    CHECK(dotr_surface_packets(&v,&model,&work,&frame,true,0,NULL,0,NULL)==-ENOSPC);
    CHECK(!frame.opaque.bytes);
    points[256]=(dotr_model_vertex_t){.screen={-20,100,2}};
    memset(valid,1,sizeof(valid));
    CHECK(!dotr_surface_packets(&v,&model,&work,&frame,true,0,NULL,0,NULL));
    CHECK(frame.opaque.bytes==4*32 && packets[3].x==-10 && packets[3].z==.5f);
    CHECK(points[256].screen[0]==-20 && points[256].screen[2]==2 && points[256].q==.5f);
    frame.opaque.bytes=0;
    frame.opaque.capacity=sizeof(packets);
    points[256].screen[0]=-5000;
    memset(valid,1,sizeof(valid));
    CHECK(!dotr_surface_packets(&v,&model,&work,&frame,true,0,NULL,0,NULL));
    CHECK(frame.opaque.bytes==7*32);
    /* Fully contained Compact strip: identical screen inset, untouched
     * homogeneous coordinates and a single end-of-strip, even at exact fit. */
    for(size_t i=0; i<257; ++i) points[i].screen[2]=2;
    points[256].screen[0]=500;
    frame.opaque.bytes=0;
    frame.opaque.capacity=4*32;
    memset(valid,1,sizeof(valid));
    CHECK(!dotr_surface_packets(&v,&model,&work,&frame,true,0,NULL,0,NULL));
    CHECK(frame.opaque.bytes==4*32 && packets[1].x==100 && packets[1].y==316);
    CHECK(packets[3].x==250 && packets[3].y==66 && packets[3].z==.5f && packets[3].v==1);
    CHECK(packets[2].flags==PVR_CMD_VERTEX && packets[3].flags==PVR_CMD_VERTEX_EOL);
    frame.opaque.bytes=0;
    for(size_t i=0; i<257; ++i) points[i].screen[0]=-10;
    memset(valid,1,sizeof(valid));
    CHECK(!dotr_surface_packets(&v,&model,&work,&frame,true,0,NULL,0,NULL));
    CHECK(!frame.opaque.bytes && !frame.cutout.bytes && !frame.ordered.bytes);
}

static void check_sea(dotr_battle_fields_t *owner) {
    check_opening_surface();
    static _Alignas(32) sh4der_kos_image_t image;
    pvr_txr_surface_t surface;
    sh4der_kos_trail_history_t history;
    pvr_ptr_t address = (pvr_ptr_t)0xa4300000;
    CHECK(!pvr_txr_surface_bind(&surface,address,512*256*2,512,256,
                                PVR_TXR_SURFACE_RGB565,PVR_TXR_SURFACE_LINEAR,false));
    CHECK(!sh4der_kos_image_bind(&image,&surface,320,224,PVR_FILTER_NEAREST,false,true));
    CHECK(!sh4der_kos_trail_bind(&history,&image,320,224,9));
    pvr_render_ticket_t ticket = {.id=23,.to_texture=true,.target=address,.width=320,.height=224,.stride=512};
    CHECK(!sh4der_kos_trail_publish(&history,&ticket,9));
    dotr_battle_sea_t sea = {0};
    dotr_practice_model_work_t work = {0};
    dotr_scene_model_frame_t frame = {.ordered={packets,sizeof packets,32}};
    packets[0].flags = 0xabcd;
    CHECK(dotr_battle_sea_begin(&sea,owner,0,&work,&frame,DOTR_SEA_WAVES,0) == -EINVAL);
    frame.ordered.capacity = 96;
    CHECK(dotr_battle_sea_begin(&sea,owner,view.lease,&work,&frame,DOTR_SEA_WAVES,0) == -ENOSPC);
    CHECK(!sea.ready && frame.ordered.bytes == 32);
    frame.ordered.capacity = sizeof packets;
    float sample = 0;
    for(unsigned pass=0; pass<4; ++pass) {
        frame.ordered.bytes = 32;
        unsigned before = sea_calls;
        sea_hidden = pass == 3;
        dotr_sea_style_t style = pass ? DOTR_SEA_WAVES : DOTR_SEA_FIVE_LAYERS;
        CHECK(dotr_battle_sea_begin(&sea,owner,view.lease,&work,&frame,style,pass) == !sea_hidden);
        CHECK(dotr_battle_sea_begin(&sea,owner,view.lease,&work,&frame,style,pass) == -EBUSY);
        CHECK(sea.mirror.actor_alpha[0] == 83 && sea.mirror.slots[1] == 20);
        if(sea_hidden) {
            CHECK(!dotr_battle_sea_finish(&sea,&frame,NULL,(sh4der_kos_frame_id_t){0},NULL));
            CHECK(frame.ordered.bytes == 64);
            break;
        }
        sh4der_kos_frame_id_t stale = history.id;
        --stale.render;
        CHECK(dotr_battle_sea_finish(&sea,&frame,&history,stale,NULL) == -ESTALE);
        CHECK(dotr_battle_sea_finish(&sea,&frame,&history,history.id,address) == -EINVAL);
        CHECK(frame.ordered.bytes == 32 && sea.ready);
        CHECK(!dotr_battle_sea_finish(&sea,&frame,&history,history.id,NULL));
        CHECK(sea_calls == before+1 && !sea.ready);
        CHECK(packets[0].flags == 0xabcd && packets[frame.ordered.bytes/32-1].flags == 0x1234);
        CHECK(sea.corners == view.slots[8]->mesh.cache->vertex_count);
        CHECK(frame.ordered.bytes == 32*(3+sea.layers*sea.corners));
        if(!pass) sea_reference = frame.ordered.bytes-64;
        else sea_waves = frame.ordered.bytes-64;
        unsigned ends = 0;
        for(unsigned j=0; j<sea.layers*sea.corners; ++j) {
            const pvr_vertex_t *v = &packets[2+j];
            ends += v->flags == PVR_CMD_VERTEX_EOL;
            CHECK(v->u > 0 && v->u < 0.625f && v->v > 0 && v->v < 0.875f && v->z == 0.125f);
            if(!pass) {
                int i = j/sea.corners;
                float x = i<3 ? 3-i : 0;
                float u = 0.625f*(646+x-v->x)/652;
                float y = 0.875f*(v->y-10)/(i<2 ? 461 : 460);
                CHECK(__builtin_fabsf(v->u-u)<1e-6f && __builtin_fabsf(v->v-y)<1e-6f);
                CHECK((v->argb>>24) == (i==4 ? 96 : 32));
            } else CHECK((v->argb>>24) == 162);
        }
        CHECK(ends == sea.layers*32);
        if(pass == 1) sample = packets[2].u;
        if(pass == 2) CHECK(sample != packets[2].u);
    }
    sea_low=true;
    sea_hidden=false;
    frame.opaque=(dotr_field_packet_buffer_t){low_op,sizeof low_op,0};
    frame.cutout=(dotr_field_packet_buffer_t){low_pt,sizeof low_pt,0};
    frame.ordered.bytes=32;
    CHECK(dotr_battle_sea_begin(&sea,owner,view.lease,&work,&frame,DOTR_SEA_WAVES,0)==1);
    CHECK(!dotr_battle_sea_finish(&sea,&frame,&history,history.id,NULL));
    CHECK(frame.opaque.bytes && sea.offset>32 && sea.corners);
    unsigned edges=0;
    for(size_t j=0;j<sea.corners;++j) {
        const pvr_vertex_t *v=&packets[sea.offset/32+1+j];
        CHECK(v->x>=-0.01f && v->x<=640.01f && v->y>=15.99f && v->y<=464.01f && v->z>0);
        if(v->y>463.99f) edges|=1;
        if(v->x<0.01f) edges|=2;
        if(v->x>639.99f) edges|=4;
    }
    CHECK(edges==7);
    sea_low=false;
    check_sea_pass(owner);
}
