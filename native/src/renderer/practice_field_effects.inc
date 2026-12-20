/* Presentation state advances once per accepted tutorial revision, never
 * per list or repeated render. No allocations, textures or board-cache edits. */
static void practice_field_prepare(void) {
    const tutorial_state_t *t=tutorial_state();
    if(practice_field_state.valid&&practice_field_state.revision==t->revision)return;
    practice_field_state.valid=1;practice_field_state.revision=t->revision;
    unsigned phase=(++practice_field_state.ticks)%128;
    unsigned pulse=64+2*(phase<=64?phase:128-phase);
    unsigned side=SzDuel_GetTurnOwner();const DuelPlayer *p=DUEL_PLAYER(side);
    bool cursor=!t->entry_pending&&!t->entry_tick&&t->control!=TUTORIAL_BATTLE&&t->control!=TUTORIAL_SPELL&&
        t->control!=TUTORIAL_CRUSH&&t->control!=TUTORIAL_REVEAL&&t->control!=TUTORIAL_DESTINY&&t->control!=TUTORIAL_COMBINE&&t->control!=TUTORIAL_REACTION&&
        t->control!=TUTORIAL_OVERRUN&&t->control!=TUTORIAL_COMMIT_MOVE&&t->control!=TUTORIAL_HAND_DESTROY&&!t->complete;
    for(unsigned z=0;z<7;++z)for(unsigned x=0;x<7;++x) {
        uint8_t fill[4]={0},border[4]={0};int owner=-1;unsigned blend=0;
        if(t->control==TUTORIAL_SUMMON_SQUARE||t->control==TUTORIAL_MOVE) {
            fill[0]=fill[1]=fill[2]=128;fill[3]=32;blend=2;
        }
        for(unsigned s=0;s<2;++s)for(unsigned i=0;i<11;++i) {
            const tutorial_unit_t *u=&t->units[s][i];
            if(u->active&&u->visible&&u->x==x&&u->z==z) {
                owner=s;/* Source uses printed team for the red/white border. */
                border[2]=255;border[3]=128;
                border[0]=border[1]=s?255:0;
                if(u->flags&2) {
                    unsigned fast=(practice_field_state.ticks%32);
                    border[0]=border[1]=((128-8*(fast<=16?fast:32-fast))*255)>>7;
                }
            }
        }
        /* lSzDuel_DrawStage_Pipe states16/18: the cross uses the current
         * side at constant alpha64; only its centre uses the pulsing color.
         * Source local field names are RGB, but SetMapColor copies BGRA. */
        if(cursor&&!t->turn_camera&&t->control==TUTORIAL_BOARD&&(x==p->cursorX||z==p->cursorZ)) {
            fill[0]=fill[1]=side?96:0;fill[2]=side?96:128;fill[3]=64;blend=1;
        }
        if(t->control==TUTORIAL_SUMMON_SQUARE&&tutorial_summon_square(side,x,z)) {
            fill[0]=128;fill[1]=fill[2]=0;fill[3]=128;blend=1;
        }
        if(t->control==TUTORIAL_MOVE&&tutorial_move_square(x,z)) {
            fill[0]=0;fill[1]=fill[2]=128;fill[3]=208;blend=1;
        }
        if(cursor&&x==p->cursorX&&z==p->cursorZ) {
            blend=1;unsigned tint=owner>=0?(unsigned)owner:side;
            fill[0]=fill[1]=tint?96:0;fill[2]=tint?96:128;fill[3]=pulse;
            if(t->control==TUTORIAL_MOVE||t->control==TUTORIAL_SUMMON_SQUARE) {
                fill[0]=96;fill[1]=side?128:0;fill[2]=side?0:128;
            }
        }
        if(t->trap_preview) {
            unsigned center=t->trap_preview-1;
            if(abs((int)x-(int)(center%7))+abs((int)z-(int)(center/7))<=1) {
                blend=1;fill[0]=fill[2]=192;fill[1]=0;fill[3]=128;
            }
        }
        practice_field_step(&practice_field_state.cells[z*7+x],blend,fill,border);
    }
}
static void practice_field_quad(const matrix_t *matrix,const pvr_frustum_t *frustum,
                                float x0,float z0,float x1,float z1,float height,uint32_t color) {
    pvr_vertex_t vertices[4] __attribute__((aligned(32)))={
        {.flags=PVR_CMD_VERTEX,.x=x0,.y=height,.z=z0,.argb=color},
        {.flags=PVR_CMD_VERTEX,.x=x1,.y=height,.z=z0,.argb=color},
        {.flags=PVR_CMD_VERTEX,.x=x0,.y=height,.z=z1,.argb=color},
        {.flags=PVR_CMD_VERTEX_EOL,.x=x1,.y=height,.z=z1,.argb=color}};
    point_t lo={.x=x0,.y=height,.z=z0},hi={.x=x1,.y=height,.z=z1};
    pvr_frustum_classification_t classification;
    assert(pvr_frustum_classify_aabb(frustum,&lo,&hi,&classification)==0);
    if(classification==PVR_FRUSTUM_OUTSIDE)return;
    if(classification==PVR_FRUSTUM_INSIDE) {
        pvr_vertex_t projected[4] __attribute__((aligned(32)));
        pvr_geometry_stream_t stream={.vertices=vertices,.vertex_count=4,.stride=sizeof(vertices[0])};
        assert(pvr_geometry_project(projected,4,&stream,matrix,NULL)==0);
        assert(pvr_prim(projected,sizeof(projected))==0);
        practice_draw_vertices+=4;++practice_draw_strips;
    } else {
        for(unsigned i=0;i<2;++i) {
            pvr_vertex_t triangle[3] __attribute__((aligned(32)))={vertices[i?2:0],vertices[1],vertices[i?3:2]};
            triangle[0].flags=triangle[1].flags=PVR_CMD_VERTEX;triangle[2].flags=PVR_CMD_VERTEX_EOL;
            pvr_vertex_t clipped[PVR_FRUSTUM_CLIP_MAX_VERTICES] __attribute__((aligned(32)));
            pvr_frustum_clip_result_t result;
            assert(pvr_frustum_clip_triangle(clipped,PVR_FRUSTUM_CLIP_MAX_VERTICES,triangle,frustum,PVR_FRUSTUM_CLIP_ARGB,&result)==0);
            if(result.output_vertices)assert(pvr_prim(clipped,result.output_vertices*sizeof(*clipped))==0);
            practice_draw_vertices+=result.output_vertices;practice_draw_strips+=result.output_vertices/3;
        }
    }
}
/* Compose after OP/PT, before world translucency. Retained world depth keeps
 * monsters above their cards; the small bias avoids coplanar card z fighting.
 * No new surfaces, copies, or changes to the immutable terrain packets. */
static void practice_field_bound_cards(void) {
    const tutorial_state_t *t=tutorial_state();
    for(unsigned side=0;side<2;++side)for(unsigned slot=1;slot<11;++slot) {
        const tutorial_unit_t *u=&t->units[side][slot];
        if(!u->active||!u->visible||!tutorial_unit_bind(u))continue;
        /* These cards are absent from OP/PT while their separate battle or
         * overrun presentation owns them. Do not invert exposed terrain. */
        if(tutorial_field_card_alpha(t,side,slot)<255)continue;
        if(t->control==TUTORIAL_BATTLE&&!t->battle_resolved) {
            const abbreviated_player_t *p=tutorial_battle_presentation();
            bool participant=(side==t->battle_side&&slot==t->battle_attacker)||(side!=t->battle_side&&slot==t->battle_defender);
            unsigned mask=side==t->battle_side?2u:1u;
            if(participant&&p->sequence.phase>=3&&(p->impact_live||p->return_live||p->return_visible||(p->sequence.config.destroy_mask&mask)))continue;
        }
        unsigned mask=2+side;
        if(u->flags&4) {
            /* The admitted spell face has no bind silhouette yet. */
            if(u->card>=683)continue;
            const CardConstInfo *c=SzDuel_GetCardConstInfo(u->card);assert(c);
            mask=c->effectId!=0xffff;
        }
        matrix_t matrix __attribute__((aligned(32)));pvr_frustum_t frustum;
        practice_matrix(&matrix,((int)u->x-3)*50.0f+u->move_x,tutorial_unit_elevation(t,u),((int)u->z-3)*50.0f+u->move_z,1,side?-1:1);
        assert(pvr_frustum_init(&frustum,&matrix,0,0,640,480,10,1600)==0);
        for(unsigned i=0;i<duel_card_mask_ranges[mask][1];++i) {
            const uint16_t *r=duel_card_masks[duel_card_mask_ranges[mask][0]+i];
            float x0=-12.8f+r[0]*(25.6f/120),x1=-12.8f+(r[0]+r[2])*(25.6f/120);
            float z0=-18.4f+r[1]*(36.8f/180),z1=-18.4f+(r[1]+r[3])*(36.8f/180);
            if(u->flags&8) {float a=x0,b=x1;x0=z0;x1=z1;z0=-b;z1=-a;}
            assert(pvr_prim(&practice_range_header,sizeof(practice_range_header))==0);
            practice_field_quad(&matrix,&frustum,x0,z0,x1,z1,5.011f,0xff7f7f7f);
            assert(pvr_prim(&practice_field_inverse_header,sizeof(practice_field_inverse_header))==0);
            practice_field_quad(&matrix,&frustum,x0,z0,x1,z1,5.011f,0xffffffff);
        }
    }
}
static void practice_field_draw(void) {
    practice_field_prepare();const tutorial_state_t *t=tutorial_state();
    if(t->control==TUTORIAL_DESTINY&&!t->blackout)return;
    assert(pvr_prim(&practice_range_header,sizeof(practice_range_header))==0);
    for(unsigned z=0;z<7;++z)for(unsigned x=0;x<7;++x) {
        const practice_field_cell_t *cell=&practice_field_state.cells[z*7+x];
        uint32_t fill=practice_field_additive(cell->fill,t->blackout);
        uint32_t border=practice_field_additive(cell->border,t->blackout);
        if(!((fill|border)&0xffffff))continue;
        matrix_t matrix __attribute__((aligned(32)));pvr_frustum_t frustum;
        practice_matrix(&matrix,((int)x-3)*50.0f,tutorial_card_elevation(t->terrain[z*7+x]),((int)z-3)*50.0f,1,1);
        assert(pvr_frustum_init(&frustum,&matrix,0,0,640,480,10,1600)==0);
        /* Range and cursor effects sit over the card and terrain, with the
         * established world depth still rejecting fragments behind monsters. */
        const float fill_height=5.10f,border_height=5.12f;
        if(fill&0xffffff) {
            /* GS mode2: max(destination - source*alpha,0). Keep these
             * identical footprints in submission order, with depth writes
             * off so cards/opaque monsters still occlude all three draws. */
            if(cell->blend==2) {
                assert(pvr_prim(&practice_field_inverse_header,sizeof(practice_field_inverse_header))==0);
                practice_field_quad(&matrix,&frustum,-24,-24,24,24,fill_height,0xffffffff);
                assert(pvr_prim(&practice_range_header,sizeof(practice_range_header))==0);
            }
            practice_field_quad(&matrix,&frustum,-24,-24,24,24,fill_height,fill);
            if(cell->blend==2) {
                assert(pvr_prim(&practice_field_inverse_header,sizeof(practice_field_inverse_header))==0);
                practice_field_quad(&matrix,&frustum,-24,-24,24,24,fill_height,0xffffffff);
                assert(pvr_prim(&practice_range_header,sizeof(practice_range_header))==0);
            }
        }
        if(border&0xffffff) {
            /* PVR has no line primitive. Four non-overlapping strips replace
             * the source's three concentric outlines at24,23.8,23.6. */
            practice_field_quad(&matrix,&frustum,-24,-24,24,-23.4f,border_height,border);
            practice_field_quad(&matrix,&frustum,-24,23.4f,24,24,border_height,border);
            practice_field_quad(&matrix,&frustum,-24,-23.4f,-23.4f,23.4f,border_height,border);
            practice_field_quad(&matrix,&frustum,23.4f,-23.4f,24,23.4f,border_height,border);
        }
    }
    practice_field_bound_cards();
    practice_material_current=~0u;
}
