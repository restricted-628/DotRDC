/* One tile-major scene/ticket: opaque+cutout, ordered field composition,
 * sorted world translucency, then ordered UI. World passes retain depth and
 * color; only the UI clears depth. No RTT, framebuffer copy or extra frame. */
static bool renderer_passes_init(void) {
    pvr_init_params_t params=pvr_default_params;
    params.vertex_buf_size=1536*1024;
    const pvr_pass_config_t passes[4]={
        {.opb_sizes={PVR_BINSIZE_16,PVR_BINSIZE_16,0,0,PVR_BINSIZE_16},.autosort_disabled=0},
        {.opb_sizes={0,0,PVR_BINSIZE_16,0,0},.autosort_disabled=1},
        {.opb_sizes={0,0,PVR_BINSIZE_16,0,0},.autosort_disabled=0},
        {.opb_sizes={0,0,PVR_BINSIZE_16,0,0},.autosort_disabled=1}
    };
    const pvr_pass_depth_t depth[4]={PVR_PASS_DEPTH_CLEAR,PVR_PASS_DEPTH_PRESERVE,
        PVR_PASS_DEPTH_PRESERVE,PVR_PASS_DEPTH_CLEAR};
    return pvr_init_multipass_depth(&params,passes,depth,4)==0;
}
static void renderer_translucent_pass_begin(void) {
    assert(pvr_list_finish()==0);
    assert(pvr_scene_next_pass()==0);
    assert(pvr_list_begin(PVR_LIST_TR_POLY)==0);
}
static void renderer_overlay_begin(void) {
    renderer_translucent_pass_begin();layer=1;
}
