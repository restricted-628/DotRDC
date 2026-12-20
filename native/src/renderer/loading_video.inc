/* Original SzGame_ModeDrawLast cells and proportional font, packed offline
 * from TEXSYS record 6. One permanent 32 KiB atlas, no palette bank or RTT.
 * This is also the root-thread presentation pump for bounded asset work. */
static bool loading_renderer_init(void) {
    if(pvr_txr_surface_alloc(&loading_surface,256,64,PVR_TXR_SURFACE_ARGB1555,
                            PVR_TXR_SURFACE_TWIDDLED,false)<0)return false;
    if(!load_direct("/cd/ASSETS/LOADING.PVR",LOADING_BYTES,LOADING_CRC,loading_surface.vram))return false;
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,pvr_txr_surface_pvr_format(&loading_surface),
                    256,64,loading_surface.vram,PVR_FILTER_NONE);
    c.gen.culling=PVR_CULLING_NONE;c.depth.comparison=PVR_DEPTHCMP_ALWAYS;
    c.depth.write=PVR_DEPTHWRITE_DISABLE;pvr_poly_compile(&loading_header,&c);
    pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);
    c.gen.culling=PVR_CULLING_NONE;c.depth.comparison=PVR_DEPTHCMP_ALWAYS;
    c.depth.write=PVR_DEPTHWRITE_DISABLE;pvr_poly_compile(&screen_cover_header,&c);
    loading_ready=true;return true;
}
static void loading_quad(float x,float y,float w,float h,float u,float v,float uw,float vh,uint32_t color) {
    /* Deliberately bypass card_projection_quad and all scene model state. */
    const pvr_vertex_t vertices[4] __attribute__((aligned(32)))={
        {.flags=PVR_CMD_VERTEX,.x=x,.y=y,.z=1,.u=u,.v=v,.argb=color},
        {.flags=PVR_CMD_VERTEX,.x=x+w,.y=y,.z=1,.u=u+uw,.v=v,.argb=color},
        {.flags=PVR_CMD_VERTEX,.x=x,.y=y+h,.z=1,.u=u,.v=v+vh,.argb=color},
        {.flags=PVR_CMD_VERTEX_EOL,.x=x+w,.y=y+h,.z=1,.u=u+uw,.v=v+vh,.argb=color}
    };
    assert(pvr_prim(vertices,sizeof(vertices))==0);
}
static void loading_background(unsigned alpha) {
    assert(pvr_prim(&screen_cover_header,sizeof(screen_cover_header))==0);
    loading_quad(0,0,640,480,0,0,0,0,(alpha*255u/128u)<<24);
}
void dotrdc_renderer_loading(unsigned counter,unsigned alpha,unsigned text_alpha) {
    if(!loading_ready)return;
    loading_background(alpha);
    assert(pvr_prim(&loading_header,sizeof(loading_header))==0);
    uint32_t color=((alpha*255u/128u)<<24)|0xffffffu;
    for(unsigned i=0;i<loading_cell_count(counter);++i) {
        loading_cell_t c=loading_cell(counter,i);
        loading_quad(c.x,c.y*(480.0f/448),18,24*(480.0f/448),
                     c.page*18.0f/256,0,18.0f/256,24.0f/64,color);
    }
    color=((text_alpha*255u/128u)<<24)|0xffffffu;
    loading_quad(320-LOADING_TEXT_WIDTH*.5f,212*(480.0f/448),
                 LOADING_TEXT_WIDTH,24*(480.0f/448),0,32.0f/64,
                 LOADING_TEXT_WIDTH/256.0f,24.0f/64,color);
}
static void loading_scene_begin(void) {
    pvr_set_bg_color(0,0,0);
    pvr_scene_begin();
    assert(pvr_list_begin(PVR_LIST_OP_POLY)==0);
    assert(pvr_list_finish()==0);
    assert(pvr_list_begin(PVR_LIST_OP_MOD)==0);
    assert(pvr_list_finish()==0);
    assert(pvr_list_begin(PVR_LIST_PT_POLY)==0);
    renderer_translucent_pass_begin();
    renderer_translucent_pass_begin();
    renderer_overlay_begin();
    loading_background(128);
}
static void renderer_loading_checkpoint(void) {
    if(!loading_ready||!loading_allowed||!loading_work||!dotr_loading_active())return;
    uint64_t now=timer_us_gettime64();
    if(now-loading_last_present<33333)return;
    assert(pvr_wait_ready()==0);
    loading_scene_begin();
    dotr_loading_pump();
    assert(pvr_list_finish()==0);
    assert(pvr_scene_finish_tracked(&last_render)==0);
    loading_last_present=timer_us_gettime64();
}
static void renderer_loading_begin(void) {
    if(!loading_ready||!loading_allowed)return;
    if(!loading_work) {
        loading_work=true;
        /* Only SzGame_SetMode owns the loading screen. In-scene reads must
         * never replace the scene with an invented loading transition. */
        loading_last_present=dotr_loading_active()?0:timer_us_gettime64();
    }
    renderer_loading_checkpoint();
}
void dotrdc_renderer_prepare(dotr_status_t status) {
    uint64_t began=timer_us_gettime64();
    assert(pvr_wait_ready()==0);
    renderer_prepared_at=began;renderer_prepared_wait=timer_us_gettime64()-began;
    loading_allowed=true;loading_work=false;
    if(!renderer_assets_prepare(status.mode)) {perror("DOTR scene residency");abort();}
    const campaign_flow_t *flow=&campaign_map_state()->flow;
    if(!map_story_prepare(status.mode==DOTR_CAMPAIGN&&flow->phase==CAMPAIGN_FLOW_EVENT?flow->scene:0))abort();
    lancaster_ending_prepare(status.mode==DOTR_CAMPAIGN&&campaign_map_state()->flow.phase==CAMPAIGN_FLOW_END_MOVIE);
    if(map_resident&&!map_leader_model_resident&&!map_prepare_leader()) {perror("DOTR map leader texture");abort();}
    if(map_resident&&!map_prepare_opponent(map_opponent_stage())) {perror("DOTR map opponent texture");abort();}
    if(practice_resident&&!practice_textures_prepare()) {perror("DOTR practice textures");abort();}
    loading_allowed=false;
    if(loading_work) {
        uint64_t elapsed=timer_us_gettime64()-began;
        loading_elapsed_us+=elapsed;
        renderer_prepared_at=timer_us_gettime64();renderer_prepared_wait=0;
        printf("DOTR LOAD PREPARED us=%llu mode=%d\n",(unsigned long long)elapsed,status.mode);
    }
}
uint64_t dotrdc_renderer_take_loading_us(void) {
    uint64_t elapsed=loading_elapsed_us;loading_elapsed_us=0;return elapsed;
}
