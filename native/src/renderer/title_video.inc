/* Native title presentation; authored menu cuts remain in 640x448 space. */
static void title_menu_quad(void *unused,title_quad_t q) {
    (void)unused;
    quad(&menu_header,q.x,q.y*(480.0f/448),q.w,q.h*(480.0f/448),
         q.u/256,q.v/256,(q.u+q.uw)/256,(q.v+q.vh)/256,q.color);
}
static void title_draw_ornaments(unsigned selected,unsigned alpha) {
    shz_sincos_t turn=shz_sincosu16(title_ornament_angles[title_animation_frame%200]);
    const unsigned ends[]={2,5,13};
    for(unsigned side=0;side<2;++side) {
        pvr_vertex_t vertices[14] __attribute__((aligned(32)));
        for(unsigned i=0;i<14;++i) {
            const title_ornament_vertex_t *v=&title_ornament_vertices[side][i];
            float x=turn.cos*v->x+turn.sin*v->z;
            float z=-turn.sin*v->x+turn.cos*v->z;
            float reciprocal=shz_invf(50+z);
            float screen_x,screen_y;
            title_ornament_position(side,selected,x,v->y,reciprocal,&screen_x,&screen_y);
            vertices[i]=(pvr_vertex_t){.flags=PVR_CMD_VERTEX,
                .x=screen_x,.y=screen_y,
                .z=1,.u=v->u,.v=v->v,.argb=((alpha*126/128)<<24)|0xffffff};
        }
        for(unsigned i=0;i<3;++i)vertices[ends[i]].flags=PVR_CMD_VERTEX_EOL;
        assert(!pvr_prim(&title_ornament_headers[side],sizeof(title_ornament_headers[side])));
        assert(!pvr_prim(vertices,sizeof(vertices)));
    }
}
static void title_draw_menu(dotr_status_t status) {
    ++title_animation_frame;
    if(status.menu_alpha<128) {
        unsigned a=title_prompt_alpha(status.prompt_alpha,status.menu_alpha)*255/128;
        /* GS modulation can exceed 1.0 for R/G. A second additive draw keeps
         * that brightness pulse without clipping the PVR vertex multiplier. */
        quad(&menu_header,228,356*(480.0f/448),184,16*(480.0f/448),
             .5f/256,192.5f/256,184.5f/256,208.5f/256,(a<<24)|0xffffff);
        unsigned shade=gameState.field_227;
        if(shade>128) {
            unsigned gain=(shade-128)*255/128;
            quad(&menu_add_header,228,356*(480.0f/448),184,16*(480.0f/448),
                 .5f/256,192.5f/256,184.5f/256,208.5f/256,
                 (a<<24)|(gain<<16)|(gain<<8));
        }
        if(status.prompt)return;
    }
    title_menu_quads(status.selected,status.menu_alpha,title_menu_quad,NULL);
    title_draw_ornaments(status.selected,status.menu_alpha);
}
