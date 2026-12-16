/* Exercise the retained pass against the actual stage lease and SH4DER
 * library. The mock render device controls producer and reader completion. */
static unsigned subjects_seen, submissions, lists, camera_count;
static pvr_ptr_t target;
static int refuse;
static const unsigned expected_slots[] = {21,20,7,16};

void RhGeom_CreateCameraMatrix2(float *out,float *eye,float *dir,int roll) {
    CHECK(eye[1]==-10 && dir[2]==1 && roll==123);
    memset(out,0,64);
    out[0]=out[5]=out[10]=out[15]=1;
    ++camera_count;
}
void RhGeom_InvertMatrix(void *out,void *in) { memcpy(out,in,64); }

int dotr_szmodel_capture_reflection(int slot,dotr_retained_draw_inputs_t *out,
        const dotr_retained_draw_source_t *source,unsigned alpha,const float light[3]) {
    CHECK(slot==expected_slots[subjects_seen%4] && alpha==(slot==21?45:128));
    CHECK(slot==16 ? light && light[1]==.6f && light[2]==1 : !light);
    ++subjects_seen;
    return 1;
}
int dotr_scene_append_prepared(dotr_scene_model_frame_t *f,dotr_practice_model_state_t *s,
        const dotr_practice_draw_view_t *v,dotr_practice_model_work_t *w,
        const float *pos,const int *rot,float inset) {
    CHECK(!pos && !rot && inset==0 && v->view.width==320 && v->view.height==224);
    CHECK(v->view.view_to_screen[0][0]==200 && v->view.view_to_screen[2][1]==112);
    unsigned slot=s->model->asset->slot;
    CHECK(slot==expected_slots[(subjects_seen-1)%4]);
    if(slot==7) f->cutout.bytes+=32;
    else if(slot==16) f->ordered.bytes+=32;
    else f->opaque.bytes+=32;
    return 0;
}

int pvr_check_ready(void) { return 0; }
int pvr_wait_ready(void) { return 0; }
int __wrap_pvr_txr_surface_begin_render(const pvr_txr_surface_t *s,uint32_t w,uint32_t h) {
    CHECK(s->width==512 && s->height==256 && w==320 && h==224);
    target=s->vram;
    lists=0;
    return 0;
}
void pvr_fog_vertex_color(float r,float g,float b) { CHECK(0); }
int pvr_scene_set_background_plane(const pvr_background_plane_t *bg) {
    for(unsigned i=0; i<3; ++i) CHECK(bg->vertices[i].color == 0x00397baa);
    return 0;
}
int dotr_pvr_enter_ordered_pass(void) { CHECK(lists==2); return 0; }
int pvr_list_begin(pvr_list_t list) {
    CHECK(list==(lists==0?PVR_LIST_OP_POLY:lists==1?PVR_LIST_PT_POLY:PVR_LIST_TR_POLY));
    ++lists;
    return 0;
}
int pvr_prim(const void *data,size_t bytes) {
    CHECK(bytes==(lists==1?64:32));
    if(refuse==1) { errno=ENOSPC; return -1; }
    return 0;
}
int pvr_list_finish(void) { return 0; }
int pvr_scene_finish_tracked(pvr_render_ticket_t *t) {
    ++submissions;
    *t=(pvr_render_ticket_t){.id=100+submissions, .target=target, .to_texture=true,
        .width=320, .height=224, .stride=512};
    return 0;
}

static unsigned displays;
int dotr_native_world_submit_base(const dotr_world_base_t *base,
    const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT], const dotr_fade_color_t *fades,
    size_t count, unsigned blur, pvr_render_ticket_t *ticket) {
    CHECK(!base->opaque.bytes && !base->cutout.bytes && blur==2 && !count);
    CHECK(spans[DOTR_WORLD_ORDERED_FIELD].packets==packets);
    CHECK(spans[DOTR_WORLD_ORDERED_FIELD].bytes==sea_waves+64);
    CHECK(spans[DOTR_WORLD_SORTED_WORLD].bytes==32);
    *ticket=(pvr_render_ticket_t){.id=110+displays++};
    return 0;
}

static void check_sea_pass(dotr_battle_fields_t *owner) {
    static dotr_sea_pass_t pass;
    static _Alignas(32) unsigned char bank[5][64];
    const dotr_practice_model_asset_t a={.slot=20},b={.slot=21};
    const dotr_practice_model_draw_t left={.asset=&a},right={.asset=&b};
    const dotr_practice_model_draw_t *pair[]={&left,&right};
    dotr_practice_model_work_t work={0};
    dotr_scene_model_frame_t display={.opaque={bank[0],64},.cutout={bank[1],64},
                                    .ordered={packets,sizeof packets,32}};
    dotr_scene_model_frame_t scratch={.opaque={bank[2],64},.cutout={bank[3],64},
                                    .ordered={bank[4],64}};
    pvr_render_ticket_t previous={.id=90}, reader={.id=110};
    testing_pass=true;
    sea_hidden=false;
    unsigned initial=allocated;
    CHECK(dotr_sea_record(&pass,owner,view.lease,pair,&work,&display,&display,DOTR_SEA_WAVES,1)==-EINVAL);
    CHECK(dotr_sea_record(&pass,owner,view.lease,NULL,&work,&display,&scratch,DOTR_SEA_WAVES,1)==-ESTALE);
    CHECK(!dotr_sea_record(&pass,owner,view.lease,pair,&work,&display,&scratch,DOTR_SEA_WAVES,1));
    CHECK(subjects_seen==4 && camera_count==2);
    pending_id=90;
    CHECK(dotr_sea_resolve(&pass,&previous,&display)==-EAGAIN && !submissions);
    pending_id=101;
    CHECK(dotr_sea_resolve(&pass,&previous,&display)==-EAGAIN && submissions==1 && lists==3);
    CHECK(dotr_sea_retire(&pass,NULL,true)==-EAGAIN && allocated==initial+1);
    CHECK(display.ordered.bytes==32 && camera_count==2 && subjects_seen==4);
    pending_id=0;
    CHECK(!dotr_sea_resolve(&pass,&previous,&display) && submissions==1);
    CHECK(display.ordered.bytes==sea_waves+64);
    CHECK(dotr_sea_retire(&pass,&previous,false)==-ESTALE);
    dotr_world_span_t layers[DOTR_WORLD_LIST_COUNT] = {
        [DOTR_WORLD_SORTED_WORLD]={bank[0],32}, [DOTR_WORLD_ORDERED_FIELD]={bank[1],32},
    };
    CHECK(dotr_sea_submit(&pass,layers,NULL,0,2,&reader)==-EBUSY && !displays);
    layers[DOTR_WORLD_ORDERED_FIELD].bytes=0;
    CHECK(!dotr_sea_submit(&pass,layers,NULL,0,2,&reader) && reader.id==110);
    previous=reader;
    CHECK(!dotr_sea_submit(&pass,layers,NULL,0,2,&reader) && reader.id==111);
    CHECK(submissions==1 && subjects_seen==4 && camera_count==2);
    pending_id=111;
    CHECK(dotr_sea_retire(&pass,&previous,true)==-ESTALE);
    CHECK(dotr_sea_retire(&pass,NULL,true)==-EAGAIN && allocated==initial+1);
    pending_id=0;
    CHECK(!dotr_sea_retire(&pass,&reader,false) && allocated==initial+1);
    display.ordered.bytes=32;
    CHECK(!dotr_sea_record(&pass,owner,view.lease,pair,&work,&display,&scratch,DOTR_SEA_WAVES,2));
    refuse=1;
    pending_id=102;
    CHECK(dotr_sea_resolve(&pass,NULL,&display)==-ENOSPC && submissions==2 && !pass.history.id.render);
    CHECK(dotr_sea_retire(&pass,NULL,true)==-EAGAIN && allocated==initial+1);
    pending_id=0;
    CHECK(!dotr_sea_retire(&pass,NULL,true) && allocated==initial && display.ordered.bytes==32);
    refuse=0;
    testing_pass=false;
}
