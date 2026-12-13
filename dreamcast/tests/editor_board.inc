/* Exercise the installed callbacks and real replay storage and preview quad.
 * Record the game clock, Compact passes and GPU wait at controlled edges. */
static unsigned generations, loans, bases, crosses, turns, marks, displays;
static unsigned wait_preview, wait_hud, wait_close, reservations;
static unsigned char preview_texture[3];

int dotr_practice_assets_begin(dotr_practice_assets_t *a,uint32_t m,dotr_model_verify_t v) {
    CHECK(a && m==medium() && v && !reservations);
    return 0;
}
int dotr_szmodel_prepare_editor_groups(void) { ++reservations; return 0; }
void dotr_szmodel_retire_practice_groups(void) { CHECK(reservations==1 && !loans); --reservations; }
int dotr_practice_scene_poll(dotr_practice_scene_owner_t *s,uint32_t m) {
    CHECK(s && m==medium() && reservations==1);
    return 0;
}
int dotr_practice_scene_acquire(dotr_practice_scene_owner_t *s,uint32_t m,dotr_practice_scene_frame_t *f) {
    CHECK(s && m==medium() && loans<3);
    ++loans;
    f->generation=++generations;
    return 0;
}
int dotr_practice_scene_release(dotr_practice_scene_owner_t *s,uint32_t id) {
    CHECK(s && id && id<=generations && loans);
    --loans;
    return 0;
}
int dotr_practice_scene_close(dotr_practice_scene_owner_t *s) {
    CHECK(s && !loans);
    return 0;
}
int dotr_practice_draw_capture_view(dotr_practice_draw_view_t *v) {
    memset(v,0,sizeof(*v));
    return 0;
}
int dotr_practice_stage_frame_capture_base(dotr_practice_stage_frame_t *f,
        const dotr_practice_scene_frame_t *s,const dotr_practice_draw_view_t *v,
        dotr_practice_model_work_t *w,const dotr_field_packet_buffer_t lists[DOTR_PRACTICE_STAGE_SPANS],
        void *p,size_t n) {
    CHECK(v && w && w->samples && !p && !n && !f->generation && bases==marks);
    CHECK(w->sample_capacity==2048 && w->project.vertex_capacity==2048 &&
          w->material_capacity==8 && w->project.pose_capacity==4);
    f->generation=s->generation;
    ++bases;
    memcpy(f->spans,lists,sizeof(f->spans));
    for(unsigned i=0;i<DOTR_PRACTICE_STAGE_SPANS;++i) {
        CHECK(!(31u & (uintptr_t)lists[i].packets) && lists[i].capacity>=32);
        memset(lists[i].packets,bases+i,32);
        f->spans[i].bytes=32;
    }
    return 0;
}
int dotr_gallery_bank_capture(dotr_gallery_bank_t *b,unsigned mode,dotr_duel_window_media_t *w,
                              uint32_t m,unsigned ink) {
    if(mode==8 || mode==15) {
        CHECK(ink==48 && m==w->medium);
        b->mode=mode;
        b->owner=w;
        ++ticks;
        return 0;
    }
    if(mode==9) {
        CHECK(ink==48 && m==w->medium);
        b->mode=mode;
        b->owner=w;
        b->media.materials=&w->panel_materials;
        for(int i=0;i<2;++i) {
            dotr_setup_player_t *p=&b->view.custom.players[i];
            p->portraits[0]=2; p->portraits[1]=3; p->portraits[2]=698;
        }
        ++ticks;
        return 0;
    }
    CHECK(mode==13 && ink==48 && m==w->medium && bases==crosses+1);
    if(wait_hud) { --wait_hud; return -EAGAIN; }
    b->owner=w;
    b->mode=13;
    b->view.editor.selected=desired;
    ++crosses;
    return 0;
}
int __wrap_dotr_practice_preview_capture(dotr_practice_preview_t *p,
        const dotr_practice_scene_frame_t *s,const dotr_duel_player_panels_t *panel,
        dotr_practice_model_work_t *w,void *op,size_t no,void *pt,size_t np,
        dotr_practice_preview_capture_t *out) {
    CHECK(w && op && no && pt && np && panel->field_kind==desired && !panel->side && !panel->slide);
    CHECK(crosses==turns+1 && p->state==PREVIEW_IDLE);
    ++turns;
    p->stage_generation=s->generation;
    p->state=PREVIEW_CAPTURED;
    p->surface.vram=&preview_texture[turns%3];
    *out=(dotr_practice_preview_capture_t){.stage_generation=s->generation,.packets=op,.bytes=32};
    return 0;
}
int dotr_practice_stage_frame_capture_after(dotr_practice_stage_frame_t *f,
        const dotr_practice_scene_frame_t *s,const dotr_practice_draw_view_t *v,dotr_practice_model_work_t *w) {
    CHECK(v && w && s->generation==f->generation && turns==marks+1);
    ++marks;
    f->after_stage=true;
    return 0;
}
int dotr_practice_stage_frame_finish(dotr_practice_stage_frame_t *f,const pvr_render_ticket_t *prior,
                                     dotr_world_span_t spans[DOTR_PRACTICE_STAGE_SPANS]) {
    CHECK(!prior && f->after_stage);
    for(unsigned i=0;i<DOTR_PRACTICE_STAGE_SPANS;++i)
        spans[i]=(dotr_world_span_t){f->spans[i].packets,32};
    f->ready=true;
    return 0;
}
int __wrap_dotr_practice_preview_render(dotr_practice_preview_t *p,const dotr_practice_preview_capture_t *v,
                                        const pvr_render_ticket_t *prior) {
    CHECK(!prior && p->stage_generation==v->stage_generation && v->left && marks==turns);
    if(wait_preview) { --wait_preview; return -EAGAIN; }
    p->state=PREVIEW_COMPLETE;
    return 0;
}
int dotr_gallery_bank_map(const dotr_gallery_bank_t *b,dotr_field_packet_buffer_t *ui) {
    CHECK(b->mode==13 && ui->bytes==160 && ui->capacity>=192);
    const pvr_vertex_t *v=(const void *)((const unsigned char *)ui->packets+32);
    CHECK(v[0].x==8.5f && v[0].y==354.5f && v[3].x==98.5f && v[3].y==415.5f);
    memset((unsigned char *)ui->packets+160,b->view.editor.selected,32);
    ui->bytes+=32;
    return 0;
}
int dotr_practice_stage_frame_retire(dotr_practice_stage_frame_t *f,bool close) {
    if(wait_close && f->generation && !close) { --wait_close; return -EAGAIN; }
    memset(f,0,sizeof(*f));
    return 0;
}
void pvr_fog_vertex_color(float r,float g,float b) { CHECK(!r && !g && !b); }
int dotr_native_world_submit_base(const dotr_world_base_t *base,
        const dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT],const dotr_fade_color_t *f,
        size_t count,unsigned blur,pvr_render_ticket_t *t) {
    CHECK(base && !f && !count && !blur && !t);
    for(unsigned i=0;i<DOTR_PRACTICE_STAGE_SPANS;++i)
        CHECK(spans[i].bytes==32 && *(const unsigned char *)spans[i].packets==1+i);
    CHECK(spans[DOTR_WORLD_ORDERED_UI].bytes==192 &&
          ((const unsigned char *)spans[DOTR_WORLD_ORDERED_UI].packets)[160]==9);
    ++displays;
    return 0;
}
static void editor_checks(void) {
    const void *frames[3]={0};
    used=0;
    CHECK(!dotr_editor_enter() && !driver->accepts(13));
    CHECK(!dotr_deck_poll() && driver->accepts(13) && !driver->accepts(6));
    desired=9;
    wait_hud=wait_preview=1;
    CHECK(driver->prepare(13)==-EAGAIN && bases==1 && !crosses);
    CHECK(driver->prepare(13)==-EAGAIN && turns==1);
    CHECK(driver->capture(13,&frames[0])<0 && !frames[0]);
    for(unsigned i=0;i<3;++i) {
        desired=i;
        CHECK(!driver->prepare(13) && !driver->capture(13,&frames[i]));
        CHECK(lookup(frames[i])->bytes==320 && loans==1+i);
    }
    CHECK(driver->prepare(13)==-EBUSY);
    CHECK(!driver->submit(frames[0],NULL,0,NULL) && !driver->submit(frames[0],NULL,0,NULL));
    CHECK(displays==2 && turns==3 && crosses==3 && bases==3 && marks==3);
    for(unsigned i=0;i<3;++i) driver->release(frames[i]);
    CHECK(!loans && driver->submit(frames[0],NULL,0,NULL)==-ESTALE);
    wait_preview=wait_close=1;
    CHECK(driver->prepare(13)==-EAGAIN && loans==1);
    CHECK(dotr_deck_leave()==-EAGAIN && loans==1 && scene->pending->bank.owner);
    CHECK(!dotr_deck_leave() && !driver && !loans && !reservations);
}
