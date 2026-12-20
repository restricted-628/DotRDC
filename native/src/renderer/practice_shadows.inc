/* Disjoint prepared footprint rectangles become flat modifier regions.
 * Each clipped triangle is an INCLUDE volume: union coverage, never repeated
 * alpha darkening. Only opaque terrain headers receive cheap shadows.
 * These are planar contact shadows, not general closed/self-shadow volumes. */
static size_t practice_shadow_bytes;
static unsigned practice_shadow_triangles,practice_shadow_omitted;
static size_t practice_shadow_pending;
static bool practice_shadow_failed;
#define PRACTICE_SHADOW_BUDGET (128u*1024u)
static void practice_shadow_triangle(const pvr_vertex_t *v) {
    if(practice_shadow_pending+96>practice_batch_capacity*sizeof(pvr_vertex_t)||
       practice_shadow_bytes+practice_shadow_pending+96>PRACTICE_SHADOW_BUDGET) {
        practice_shadow_failed=true;return;
    }
    pvr_modifier_vol_t triangle __attribute__((aligned(32)))={
        .flags=PVR_CMD_VERTEX_EOL,.ax=v[0].x,.ay=v[0].y,.az=v[0].z,
        .bx=v[1].x,.by=v[1].y,.bz=v[1].z,.cx=v[2].x,.cy=v[2].y,.cz=v[2].z};
    uint8_t *packet=(uint8_t *)practice_batch_packets+practice_shadow_pending;
    memcpy(packet,&practice_shadow_header,32);memcpy(packet+32,&triangle,64);
    practice_shadow_pending+=96;
}
static void practice_shadow_rect(const practice_shadow_t *s,const uint8_t *r,
                                 const pvr_frustum_t *frustum,bool caster_inside) {
    float x0=s->x+r[0]*s->dx,z0=s->z+r[1]*s->dz;
    float x1=x0+r[2]*s->dx,z1=z0+r[3]*s->dz;
    pvr_vertex_t v[4] __attribute__((aligned(32)))={
        {.flags=PVR_CMD_VERTEX,.x=x0,.z=z0},{.flags=PVR_CMD_VERTEX,.x=x1,.z=z0},
        {.flags=PVR_CMD_VERTEX,.x=x0,.z=z1},{.flags=PVR_CMD_VERTEX_EOL,.x=x1,.z=z1}};
    pvr_frustum_classification_t visible=PVR_FRUSTUM_INSIDE;
    if(!caster_inside) {
        point_t lo={x0,0,z0,1},hi={x1,0,z1,1};
        assert(pvr_frustum_classify_aabb(frustum,&lo,&hi,&visible)==0);
    }
    if(visible==PVR_FRUSTUM_OUTSIDE)return;
    if(visible==PVR_FRUSTUM_INSIDE) {
        for(unsigned i=0;i<4;++i) {
            shz_vec4_t p=shz_xmtrx_transform_vec4(shz_vec4_init(v[i].x,0,v[i].z,1));
            float reciprocal=shz_invf(p.w);
            v[i].x=p.x*reciprocal;v[i].y=p.y*reciprocal;v[i].z=reciprocal;
        }
        pvr_vertex_t tri[3]={v[0],v[1],v[2]};practice_shadow_triangle(tri);
        tri[0]=v[2];tri[2]=v[3];practice_shadow_triangle(tri);
    } else for(unsigned t=0;t<2;++t) {
        pvr_vertex_t tri[3] __attribute__((aligned(32)))={v[t?2:0],v[1],v[t?3:2]};
        tri[0].flags=tri[1].flags=PVR_CMD_VERTEX;tri[2].flags=PVR_CMD_VERTEX_EOL;
        pvr_vertex_t clipped[PVR_FRUSTUM_CLIP_MAX_VERTICES] __attribute__((aligned(32)));
        pvr_frustum_clip_result_t result;
        assert(pvr_frustum_clip_triangle(clipped,PVR_FRUSTUM_CLIP_MAX_VERTICES,tri,frustum,0,&result)==0);
        for(size_t i=0;i<result.output_vertices;i+=3)practice_shadow_triangle(clipped+i);
    }
}
static void practice_draw_shadows(void) {
    practice_shadow_bytes=0;practice_shadow_triangles=practice_shadow_omitted=0;
    const tutorial_state_t *battle=tutorial_state();matrix_t view __attribute__((aligned(32)));
    if(battle->control==TUTORIAL_DESTINY&&!battle->blackout)return;
    practice_camera_matrix(&view,&battle->camera.current);
    shz_mat4x4_t saved;shz_xmtrx_store_4x4(&saved);
    for(unsigned side=0;side<2;++side)for(unsigned i=0;i<6;++i) {
        const tutorial_unit_t *u=&battle->units[side][i];
        float reveal=i?tutorial_model_reveal(u,i):tutorial_entry_leader_alpha(battle);
        if(!u->active||!u->visible||!reveal||!tutorial_has_model(u->card)||
           (battle->live&&!practice_campaign_unit_mesh[side][i]))continue;
        if(tutorial_combo_owns_unit(battle,side,i))continue;
        if(battle->control==TUTORIAL_CRUSH&&!tutorial_field_card_alpha(battle,side,i))continue;
        float effect_scale=tutorial_reaction_model_scale(battle,side,i)*tutorial_combo_preview_model_scale(battle,side,i);
        if(!effect_scale||(battle->control==TUTORIAL_REACTION&&tutorial_reaction_pose(battle,side,i).y>0))continue;
        if(battle->control==TUTORIAL_BATTLE&&!battle->battle_resolved) {
            const abbreviated_player_t *p=tutorial_battle_presentation();
            bool participant=(side==battle->battle_side&&i==battle->battle_attacker)||
                (!battle->battle.leader&&side!=battle->battle_side&&i==battle->battle_defender);
            unsigned mask=side==battle->battle_side?2u:1u;
            if(participant&&p->sequence.phase>=3&&(p->impact_live||p->return_live||p->return_visible||(p->sequence.config.destroy_mask&mask)))continue;
        }
        unsigned id=practice_model_id(u->card);const practice_shadow_t *s=&practice_meshes[id].shadow;
        if(!s->frames)continue;
        matrix_t matrix __attribute__((aligned(32)));
        practice_placement_t placement=practice_model_placement(id,side,u->x,u->z);
        placement.x+=u->move_x;placement.z+=u->move_z;
        float height=5.015f+tutorial_unit_elevation(battle,u);
        practice_shadow_matrix(&matrix,&view,placement.x,height,placement.z,placement.scale*effect_scale*(.45f+.55f*reveal),side);
        pvr_frustum_t frustum;assert(pvr_frustum_init(&frustum,&matrix,0,0,640,480,10,1600)==0);
        point_t lo={s->x,0,s->z,1};
        point_t hi={s->x+s->grid*s->dx,0,s->z+s->grid*s->dz,1};
        pvr_frustum_classification_t visible;
        assert(pvr_frustum_classify_aabb(&frustum,&lo,&hi,&visible)==0);
        if(visible==PVR_FRUSTUM_OUTSIDE)continue;
        unsigned frame=u->motion_frame%s->frames;
        practice_shadow_pending=0;practice_shadow_failed=false;
        for(unsigned r=s->offsets[frame];r<s->offsets[frame+1]&&!practice_shadow_failed;++r)
            practice_shadow_rect(s,s->rects+4*r,&frustum,visible==PVR_FRUSTUM_INSIDE);
        /* Publish a whole caster or none; never leave a partial silhouette.
         * Reuse the fenced ordinary-RAM mesh packet buffer, not OCRAM. */
        if(practice_shadow_failed){++practice_shadow_omitted;continue;}
        if(practice_shadow_pending)assert(pvr_prim(practice_batch_packets,practice_shadow_pending)==0);
        practice_shadow_bytes+=practice_shadow_pending;practice_shadow_triangles+=practice_shadow_pending/96;
    }
    shz_xmtrx_load_4x4(&saved);
}
