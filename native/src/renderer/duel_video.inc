/* Native card/HUD drawing using pinned retail layouts and shared textures.
 * The lesson owns its rules; this file only reads the committed view state. */
static pvr_mem_reservation_t duel_ui_reservation;
static pvr_mem_reservation_t duel_portrait_reservation;
static pvr_txr_surface_t duel_portraits[2];
static pvr_poly_hdr_t duel_portrait_headers[2];
static pvr_txr_surface_t duel_ui_surfaces[DUEL_UI_ASSET_COUNT];
static pvr_poly_hdr_t duel_ui_headers[DUEL_UI_ASSET_COUNT],duel_back_header,duel_back_fade_header,duel_invert_header;
static pvr_poly_hdr_t duel_spell_board_header,duel_spell_fade_header,duel_additive_header,duel_leader_header,duel_leader_ghost_header;
static bool duel_campaign_portraits_init(void) {
    texture_read_t jobs[2];
    if(pvr_mem_reservation_alloc(&duel_portrait_reservation,2*MAP_LEADER_BYTES)<0)return false;
    for(unsigned side=0;side<2;++side) {
        unsigned card=practice_state()->leader[side];
        pvr_txr_surface_t *surface=&duel_portraits[side];
        if(card>=sizeof(map_leader_crc)/sizeof(*map_leader_crc)||
           pvr_txr_surface_init(surface,32,32,PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false)<0||
           pvr_txr_surface_bind_reservation(surface,&duel_portrait_reservation,side*MAP_LEADER_BYTES)<0)return false;
        texture_header(&duel_portrait_headers[side],PVR_LIST_TR_POLY,surface->vram,pvr_txr_surface_pvr_format(surface),32,32);
        jobs[side]=(texture_read_t){.path="/cd/ASSETS/MAPLEAD.PVR",.bytes=MAP_LEADER_BYTES,
            .crc=map_leader_crc[card],.destination=surface->vram,
            .source_offset=(size_t)card*MAP_LEADER_BYTES,.source_bytes=MAP_LEADER_FILE_BYTES};
    }
    return load_direct_batch(jobs,2);
}
static bool duel_ui_renderer_init(void) {
    size_t offsets[DUEL_UI_ASSET_COUNT],bytes;texture_read_t jobs[DUEL_UI_ASSET_COUNT];
    unsigned count=tutorial_state()->live||practice_state()->lesson==3?DUEL_UI_ASSET_COUNT:9;
    for(unsigned i=0;i<count;++i) {
        const duel_ui_asset_t *a=&duel_ui_assets[i];
        if(i==0&&pvr_set_pal_entries(3*256,duel_ui_palette,256)<0)return false;
        unsigned scale=a->vq_palette?2:1;
        if(pvr_txr_surface_init(&duel_ui_surfaces[i],a->width*scale,a->height*scale,i==0?PVR_TXR_SURFACE_PAL8BPP:PVR_TXR_SURFACE_ARGB1555,a->vq_palette?PVR_TXR_SURFACE_VQ:PVR_TXR_SURFACE_TWIDDLED,false)<0)return false;
    }
    if(pvr_txr_surface_plan_reservation(duel_ui_surfaces,count,32,offsets,&bytes)<0||pvr_mem_reservation_alloc(&duel_ui_reservation,bytes)<0)return false;
    for(unsigned i=0;i<count;++i) {
        const duel_ui_asset_t *a=&duel_ui_assets[i];pvr_txr_surface_t *s=&duel_ui_surfaces[i];
        if(s->byte_size!=a->bytes||pvr_txr_surface_bind_reservation(s,&duel_ui_reservation,offsets[i])<0)return false;
        jobs[i]=(texture_read_t){.path=a->path,.bytes=a->bytes,.crc=a->crc,.destination=s->vram};
        texture_header(&duel_ui_headers[i],PVR_LIST_TR_POLY,s->vram,pvr_txr_surface_pvr_format(s)|(i==0?PVR_TXRFMT_8BPP_PAL(3):0),s->width,s->height);
    }
    if(!load_direct_batch(jobs,count)||(tutorial_state()->live&&!duel_campaign_portraits_init()))return false;
    texture_header(&duel_back_header,PVR_LIST_PT_POLY,duel_ui_surfaces[8].vram,pvr_txr_surface_pvr_format(&duel_ui_surfaces[8]),duel_ui_surfaces[8].width,duel_ui_surfaces[8].height);
    texture_header(&duel_back_fade_header,PVR_LIST_TR_POLY,duel_ui_surfaces[8].vram,pvr_txr_surface_pvr_format(&duel_ui_surfaces[8]),duel_ui_surfaces[8].width,duel_ui_surfaces[8].height);
    texture_header(&duel_spell_board_header,PVR_LIST_PT_POLY,duel_ui_surfaces[6].vram,pvr_txr_surface_pvr_format(&duel_ui_surfaces[6]),128,256);
    texture_header(&duel_spell_fade_header,PVR_LIST_TR_POLY,duel_ui_surfaces[6].vram,pvr_txr_surface_pvr_format(&duel_ui_surfaces[6]),128,256);
    texture_header(&duel_leader_header,PVR_LIST_PT_POLY,duel_ui_surfaces[7].vram,pvr_txr_surface_pvr_format(&duel_ui_surfaces[7]),duel_ui_surfaces[7].width,duel_ui_surfaces[7].height);
    texture_header(&duel_leader_ghost_header,PVR_LIST_TR_POLY,duel_ui_surfaces[7].vram,pvr_txr_surface_pvr_format(&duel_ui_surfaces[7]),duel_ui_surfaces[7].width,duel_ui_surfaces[7].height);
    pvr_poly_cxt_t inverse;
    pvr_poly_cxt_col(&inverse,PVR_LIST_TR_POLY);inverse.gen.culling=PVR_CULLING_NONE;
    inverse.depth.write=PVR_DEPTHWRITE_DISABLE;
    inverse.blend.src=PVR_BLEND_INVDESTCOLOR;inverse.blend.dst=PVR_BLEND_ZERO;
    pvr_poly_compile(&duel_invert_header,&inverse);
    inverse.blend.src=PVR_BLEND_SRCALPHA;inverse.blend.dst=PVR_BLEND_ONE;
    pvr_poly_compile(&duel_additive_header,&inverse);
    printf("DOTR DUEL UI READY bytes=%lu free_vram=%lu\n",(unsigned long)bytes,(unsigned long)pvr_mem_available());
    return true;
}
static void duel_ui_renderer_release(void) {
    release_surfaces("duel-ui",duel_ui_surfaces,DUEL_UI_ASSET_COUNT,&duel_ui_reservation);
    if(duel_portrait_reservation.capacity)release_surfaces("duel-portraits",duel_portraits,2,&duel_portrait_reservation);
}
static void duel_sprite(unsigned tex,float u,float v,float uw,float vh,float x,float y,float w,float h,uint32_t color) {
    const duel_ui_asset_t *a=&duel_ui_assets[tex];
    quad(&duel_ui_headers[tex],x,y,w,h,u/a->width,v/a->height,(u+uw)/a->width,(v+vh)/a->height,color);
}
static void duel_slice(const duel_ui_slice_t *s,float x,float y,float w,float h,uint32_t color) {
    assert(s->texture==6||s->texture==7);
    duel_sprite(s->texture==6?2:3,s->u0,s->v0,s->u1-s->u0,s->v1-s->v0,x,y,w,h,color);
}
static void duel_icon(unsigned id,float x,float y,uint32_t color) {
    assert(id<sizeof(duel_ui_icons)/sizeof(duel_ui_icons[0]));const duel_ui_slice_t *s=&duel_ui_icons[id];
    duel_slice(s,x,y,s->u1-s->u0,s->v1-s->v0,color);
}
/* Both callers use physical screen coordinates; slice dimensions and margins
 * originate in the game's 640x448 UI space. Keep all vertical scaling here. */
static void duel_nine_slice(unsigned first,float x,float y,float w,float h,uint32_t color) {
    const duel_ui_slice_t *s=&duel_ui_icons[first];const float sy=480.0f/448;
    float left=s[0].u1-s[0].u0,right=s[2].u1-s[2].u0;
    float top=(s[0].v1-s[0].v0)*sy,bottom=(s[6].v1-s[6].v0)*sy;
    float widths[3]={left,w-left-right,right},heights[3]={top,h-top-bottom,bottom};
    float yy=y;
    for(unsigned row=0;row<3;++row) {float xx=x;
        for(unsigned col=0;col<3;++col) {
            unsigned i=row*3+col;
            if(i!=4&&widths[col]>0&&heights[row]>0)duel_slice(&s[i],xx,yy,widths[col],heights[row],color);
            xx+=widths[col];
        }
        yy+=heights[row];
    }
}
/* ExGetAlphaVal(2) is GS ALPHA 0x42: (0-Cs)*As + Cd.
 * PVR has additive blend factors but no subtract equation. Invert the
 * destination, add Cs*As, then invert back: max(Cd-Cs*As,0). This needs
 * no RTT or texture copy; all three TR layers share exactly one footprint. */
static void duel_gradient(float x0,float y0,float x1,float y1,uint32_t top,uint32_t bottom,bool subtractive) {
    if(!subtractive) {ui_gradient(x0,y0,x1,y1,top,bottom);return;}
    const float sy=480.0f/448;
    quad(&duel_invert_header,x0,y0*sy,x1-x0,(y1-y0)*sy,0,0,0,0,0xffffffff);
    float z=layer++;
    pvr_vertex_t v[4] __attribute__((aligned(32)))={
        {.flags=PVR_CMD_VERTEX,.x=x0,.y=y0*sy,.z=z,.argb=top},
        {.flags=PVR_CMD_VERTEX,.x=x1,.y=y0*sy,.z=z,.argb=top},
        {.flags=PVR_CMD_VERTEX,.x=x0,.y=y1*sy,.z=z,.argb=bottom},
        {.flags=PVR_CMD_VERTEX_EOL,.x=x1,.y=y1*sy,.z=z,.argb=bottom}};
    assert(pvr_prim(&duel_additive_header,sizeof(duel_additive_header))==0);
    assert(pvr_prim(v,sizeof(v))==0);
    quad(&duel_invert_header,x0,y0*sy,x1-x0,(y1-y0)*sy,0,0,0,0,0xffffffff);
}
static void duel_frame(unsigned style,float x,float y,float w,float h,unsigned color) {
    assert(style<14&&color<=16);const float sy=480.0f/448;
    const uint8_t *m=duel_ui_margins[style];
    if(color<16) {
        float y0=y/sy+m[2],y1=(y+h)/sy-m[3],mid=(y0+y1)*.5f;
        /* Two disjoint Gouraud strips match the source gradient without the
         * old sixteen overlapping alpha bands. Both use the TR list. */
        duel_gradient(x+m[0],y0,x+w-m[1],mid,duel_ui_colors[color][0],duel_ui_colors[color][1],color==12||color==13);
        duel_gradient(x+m[0],mid,x+w-m[1],y1,duel_ui_colors[color][1],duel_ui_colors[color][0],color==12||color==13);
    }
    duel_nine_slice(0x3b+9*style,x,y,w,h,0xffffffff);
}
static void duel_board(unsigned side,float x,float y,unsigned cols,unsigned rows) {
    const duel_ui_slice_t *s=&duel_ui_icons[0x8c];
    float w=s[0].u1-s[0].u0+s[2].u1-s[2].u0+cols*(s[1].u1-s[1].u0);
    float h=s[0].v1-s[0].v0+s[6].v1-s[6].v0+rows*(s[3].v1-s[3].v0);
    /* Texture modulation uses PS2's 128=unity; untextured gradients do not. */
    uint32_t source=duel_ui_colors[side][1],color=source&0xff000000;
    for(unsigned k=0;k<3;++k) {unsigned c=((source>>(8*k))&255)*255/128;color|=(c>255?255:c)<<(8*k);}
    duel_nine_slice(0x8c,x,y*(480.0f/448),w,h*(480.0f/448),color);
}
static void duel_message(unsigned id,float x,float y,float maximum) {
    const tutorial_message_t *m=tutorial_message(id);assert(m);
    tutorial_text_scaled(id,x,y*(480.0f/448),m->width>maximum?maximum/m->width:1,480.0f/448,0xffffffff);
}
static void duel_digits(unsigned value,float x,float y,unsigned count,float sx,float sy,uint32_t color,float stride) {
    const tutorial_message_t *m=tutorial_message(0x15);assert(m&&m->count>=10&&count<=4&&value<=9999);
    for(unsigned i=0;i<count;++i) {
        const tutorial_glyph_t *g=&tutorial_glyphs[m->start+value%10];
        float u=g->glyph%(TUTORIAL_FONT_WIDTH/24)*24,v=g->glyph/(TUTORIAL_FONT_WIDTH/24)*24;
        quad(&tutorial_font_header,x+(count-i-1)*stride*sx,y,22*sx,22*sy,u/TUTORIAL_FONT_WIDTH,v/TUTORIAL_FONT_HEIGHT,(u+22)/TUTORIAL_FONT_WIDTH,(v+22)/TUTORIAL_FONT_HEIGHT,color);
        value/=10;if(!value)break;
    }
}
static void duel_picture(unsigned card,float x,float y,float w,float h,uint32_t color) {
    for(unsigned j=0;j<TUTORIAL_PICTURE_COUNT;++j)if(tutorial_pictures[j].card==card) {
        quad(practice_picture_header(j),x,y,w,h,0,0,1,1,color);return;
    }
    assert(!"unadmitted card picture");
}
/* Retail field-card tint is RGB/alpha128 with GS mode3 (Cs-Cd)*As:
 * max(128-Cd,0). Saturating add127 then invert implements that with PVR
 * factors, without another texture. Masks omit transparent corners. */
static void duel_invert_card(unsigned mask,float x,float y,float w,float h) {
    assert(mask<6);float sx=w/(mask>=4?256:120),sy=h/(mask>=4?368:180);
    for(unsigned i=0;i<duel_card_mask_ranges[mask][1];++i) {
        const uint16_t *r=duel_card_masks[duel_card_mask_ranges[mask][0]+i];
        quad(&duel_additive_header,x+r[0]*sx,y+r[1]*sy,r[2]*sx,r[3]*sy,0,0,0,0,0xff7f7f7f);
        quad(&duel_invert_header,x+r[0]*sx,y+r[1]*sy,r[2]*sx,r[3]*sy,0,0,0,0,0xffffffff);
    }
}
static void duel_card_with_bonus(unsigned card,unsigned owner,bool back,bool large,unsigned bind,float x,float y,float w,float h,uint32_t color,int bonus) {
    if(back) {duel_sprite(8,0,0,256,368,x,y,w,h,color);if(bind)duel_invert_card(2+owner,x,y,w,h);return;}
    const CardConstInfo *c=SzDuel_GetCardConstInfo(card);assert(c);
    unsigned kind=c->kind>>5;
    /* D_0028FF30 selects separate skins for magic/equip, traps and rituals. */
    if(kind>0) {
        assert(kind<=5);
        unsigned texture=large?(kind<=2?5:kind<=4?10:11):(kind<=2?6:9);
        duel_sprite(texture,!large&&kind==5?128:0,0,large?256:120,large?368:180,x,y,w,h,color);
        const uint16_t *l=duel_card_layout[large?1:0];float sx=w/(large?256:120),sy=h/(large?368:180);
        duel_picture(card,x+l[6]*sx,y+l[7]*sy,(large?192:96)*sx,(large?192:96)*sy,color);
        if(large) {const unsigned attr=kind<=2?6:kind<=4?7:8;
            duel_slice(&duel_ui_attrs[attr],x+l[2]*sx,y+l[3]*sy,24*sx,24*sy,color);
            const tutorial_message_t *n=tutorial_message(card+0x140);assert(n);
            tutorial_text_scaled(card+0x140,x+l[0]*sx,y+l[1]*sy,sx*(n->width>192?192.0f/n->width:1),sy,0xbf000000);
        }
        return;
    }
    assert((c->kind>>5)==0);
    unsigned effect=c->effectId!=0xffff;const uint16_t *layout=duel_card_layout[large?1:0];
    float sx=w/(large?256:120),sy=h/(large?368:180);
    if(large)duel_sprite(0,effect?0:256,0,256,368,x,y,w,h,color);
    else duel_sprite(1,effect?128:0,0,120,180,x,y,w,h,color);
    unsigned starw=large?16:8,pic=large?192:96;
    for(unsigned i=0;i<(unsigned)(c->lvAttr>>4);++i) {
        unsigned n=11-i;duel_slice(&duel_ui_icons[large?31:32],x+(layout[4]+starw*n+(large?n:0))*sx,y+layout[5]*sy,starw*sx,starw*sy,color);
    }
    duel_picture(card,x+layout[6]*sx,y+layout[7]*sy,pic*sx,pic*sy,color);
    const uint32_t ink=((color>>24)*191/255)<<24;
    if(large) {
        unsigned attr=c->lvAttr&15;assert(attr<9);
        duel_slice(&duel_ui_attrs[attr],x+layout[2]*sx,y+layout[3]*sy,24*sx,24*sy,color);
        const tutorial_message_t *name=tutorial_message(card+0x140);assert(name);
        float compress=name->width>192?192.0f/name->width:1;
        tutorial_text_scaled(card+0x140,x+layout[0]*sx,y+layout[1]*sy,sx*compress,sy,ink);
    }
    for(unsigned i=0;i<2;++i) {
        const tutorial_message_t *m=tutorial_message(0xa1+i);assert(m);
        float compress=m->width>22?22.0f/m->width:1;
        tutorial_text_scaled(0xa1+i,x+layout[8+4*i]*sx,y+layout[9+4*i]*sy,sx*compress,sy,ink);
        int value=((i?c->dpWithFlags:c->apWithFlags)&8191)+bonus;
        value=value<0?0:value>9999?9999:value;
        duel_digits(value,x+(layout[10+4*i]+(large?22:20))*sx,y+layout[11+4*i]*sy,4,sx,sy,ink,large?22:20);
    }
    if(bind)duel_invert_card((large?4:0)+effect,x,y,w,h);
}
static void duel_card_tinted(unsigned card,unsigned owner,bool back,bool large,unsigned bind,float x,float y,float w,float h,uint32_t color) {
    duel_card_with_bonus(card,owner,back,large,bind,x,y,w,h,color,0);
}
static const pvr_poly_hdr_t *practice_card_header(unsigned card,bool face,bool fading) {
    if(!face)return fading?&duel_back_fade_header:&duel_back_header;
    if(card==683)return fading?&duel_spell_fade_header:&duel_spell_board_header;
    unsigned i=0;
    while(i<FIELD_CARD_COUNT&&field_cards[i].card!=card)++i;
    assert(i<FIELD_CARD_COUNT&&practice_field_card_live[i]);
    size_t slot=practice_field_card_handles[i].slot;
    return fading?&practice_field_card_ghost_headers[slot]:&practice_field_card_headers[slot];
}
static void practice_card_quad(const pvr_vertex_t v[4],const matrix_t *matrix,const pvr_frustum_t *frustum,
                              pvr_frustum_classification_t classification,float depth) {
    if(classification==PVR_FRUSTUM_INSIDE) {
        pvr_vertex_t projected[4] __attribute__((aligned(32)));
        pvr_geometry_stream_t stream={.vertices=v,.vertex_count=4,.stride=sizeof(*v)};
        assert(pvr_geometry_project(projected,4,&stream,matrix,NULL)==0);
        if(depth!=1)for(unsigned i=0;i<4;++i)projected[i].z=shz_fminf(.1f,projected[i].z*depth);
        assert(pvr_prim(projected,sizeof(projected))==0);
        practice_draw_vertices+=4;++practice_draw_strips;
        return;
    }
    pvr_vertex_t clipped[PVR_FRUSTUM_CLIP_MAX_VERTICES] __attribute__((aligned(32)));
    for(unsigned i=0;i<2;++i) {
        pvr_vertex_t triangle[3] __attribute__((aligned(32)))={v[i?2:0],v[1],v[i?3:2]};
        triangle[0].flags=triangle[1].flags=PVR_CMD_VERTEX;triangle[2].flags=PVR_CMD_VERTEX_EOL;
        pvr_frustum_clip_result_t result;
        assert(pvr_frustum_clip_triangle(clipped,PVR_FRUSTUM_CLIP_MAX_VERTICES,triangle,frustum,PVR_FRUSTUM_CLIP_UV|PVR_FRUSTUM_CLIP_ARGB,&result)==0);
        if(depth!=1)for(unsigned j=0;j<result.output_vertices;++j)clipped[j].z=shz_fminf(.1f,clipped[j].z*depth);
        if(result.output_vertices)assert(pvr_prim(clipped,result.output_vertices*sizeof(*clipped))==0);
        practice_draw_vertices+=result.output_vertices;practice_draw_strips+=result.output_vertices/3;
    }
}
static void practice_card_detail_quad(const pvr_vertex_t card[4],const matrix_t *matrix,const pvr_frustum_t *frustum,
                                     pvr_frustum_classification_t classification,const float rect[4],
                                     const float texture[4],uint32_t color,float depth) {
    pvr_vertex_t v[4] __attribute__((aligned(32)));
    for(unsigned i=0;i<4;++i) {
        unsigned col=i&1,row=i>>1;
        float x=rect[col]/120.0f,y=rect[row+2]/180.0f;
        v[i]=(pvr_vertex_t){.flags=i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
            .x=shz_fmaf(y,card[2].x-card[0].x,shz_fmaf(x,card[1].x-card[0].x,card[0].x)),
            .y=shz_fmaf(y,card[2].y-card[0].y,shz_fmaf(x,card[1].y-card[0].y,card[0].y)),
            .z=shz_fmaf(y,card[2].z-card[0].z,shz_fmaf(x,card[1].z-card[0].z,card[0].z)),
            .u=texture[col],.v=texture[row+2],.argb=color};
    }
    practice_card_quad(v,matrix,frustum,classification,depth);
}
static void practice_card_live_stats(const tutorial_unit_t *u,int adjustment,const pvr_vertex_t card[4],
                                     const matrix_t *matrix,const pvr_frustum_t *frustum,
                                     pvr_frustum_classification_t classification) {
    const CardConstInfo *info=SzDuel_GetCardConstInfo(u->card);
    unsigned values[2]={duel_field_stat(info->apWithFlags&8191,adjustment),duel_field_stat(info->dpWithFlags&8191,adjustment)};
    float offset=info->effectId!=0xffff?128:0,w=duel_ui_assets[1].width,h=duel_ui_assets[1].height;
    const float strip[4]={32,114,123,165};
    const float blank[4]={(offset+32)/w,(offset+114)/w,123/h,165/h};
    assert(pvr_prim(&duel_ui_headers[1],sizeof(duel_ui_headers[1]))==0);
    practice_card_detail_quad(card,matrix,frustum,classification,strip,blank,card[0].argb,1.00004f);
    const tutorial_message_t *digits=tutorial_message(0x15);assert(digits&&digits->count>=10);
    assert(pvr_prim(&tutorial_font_header,sizeof(tutorial_font_header))==0);
    for(unsigned row=0;row<2;++row) {
        unsigned value=values[row];
        for(unsigned i=0;i<4;++i) {
            unsigned glyph=tutorial_glyphs[digits->start+value%10].glyph;
            float u=glyph%(TUTORIAL_FONT_WIDTH/24)*24,v=glyph/(TUTORIAL_FONT_WIDTH/24)*24;
            float x=92-20*i,y=123+20*row;
            const float rect[4]={x,x+22,y,y+22};
            const float uv[4]={u/TUTORIAL_FONT_WIDTH,(u+22)/TUTORIAL_FONT_WIDTH,v/TUTORIAL_FONT_HEIGHT,(v+22)/TUTORIAL_FONT_HEIGHT};
            practice_card_detail_quad(card,matrix,frustum,classification,rect,uv,0xbf000000,1.00008f);
            value/=10;if(!value)break;
        }
    }
}
static void practice_draw_board_card(const tutorial_unit_t *u,unsigned side,unsigned slot,bool ghost) {
    const tutorial_state_t *t=tutorial_state();
    bool leader=slot==0;
    /* Ta_Eff_114 marks the drawing leader busy. The other cards follow
     * mapAlpha, while the busy leader's rose keeps its original color. */
    unsigned brightness=t->control==TUTORIAL_DESTINY&&(!leader||side!=(unsigned)SzDuel_GetTurnOwner())
        ?t->blackout:128;
    if(!brightness)return;
    bool portrait=leader&&t->live&&!tutorial_has_model(u->card);
    if(portrait)leader=false;
    reaction_unit_pose_t pose={((int)u->x-3)*50.0f+u->move_x,0,((int)u->z-3)*50.0f+u->move_z,255};
    if(!ghost&&t->control==TUTORIAL_REACTION)pose=tutorial_reaction_pose(t,side,slot);
    pose.y+=tutorial_unit_elevation(t,u);
    shz_sincos_t flip=shz_sincosu16((uint16_t)((255-u->open_rate)*32768/255));
    shz_sincos_t turn=shz_sincosu16((uint16_t)(u->defense_rate*16384/255));
    shz_sincos_t yaw=shz_sincosf(t->camera.current.polar[1]),pitch=shz_sincosf(t->camera.current.polar[2]);
    float facing=side?-1:1,dist=t->camera.current.polar[0];
    float eye_x=t->camera.current.target[0]+dist*yaw.cos*pitch.cos-pose.x;
    float eye_y=t->camera.current.target[1]+dist*pitch.sin-5.01f-pose.y;
    float eye_z=t->camera.current.target[2]+dist*yaw.sin*pitch.cos-pose.z;
    /* Choose the physical side using the camera-to-card vector, including
     * oblique close-ups. Reversing U keeps the printed back unmirrored. */
    bool face=portrait||(!leader&&(-turn.cos*flip.sin*facing*eye_x+flip.cos*eye_y+turn.sin*flip.sin*facing*eye_z>=0));
    float left=0,right=1,top=0,bottom=368.0f/512;
    if(face) {left=top=0;right=120.0f/128;bottom=180.0f/256;}
    pvr_vertex_t v[4] __attribute__((aligned(32)))={
        {.flags=PVR_CMD_VERTEX,.x=-12.8f,.y=5.01f,.z=-18.4f,.u=left,.v=top,.argb=0xffffffff},
        {.flags=PVR_CMD_VERTEX,.x=12.8f,.y=5.01f,.z=-18.4f,.u=right,.v=top,.argb=0xffffffff},
        {.flags=PVR_CMD_VERTEX,.x=-12.8f,.y=5.01f,.z=18.4f,.u=left,.v=bottom,.argb=0xffffffff},
        {.flags=PVR_CMD_VERTEX_EOL,.x=12.8f,.y=5.01f,.z=18.4f,.u=right,.v=bottom,.argb=0xffffffff}};
    if(leader)for(unsigned i=0;i<4;++i) {
        v[i].x=(i&1)?16.666666f:-16.666666f;v[i].z=(i&2)?16.666666f:-16.666666f;
        v[i].u=(side+(i&1))/2.0f;v[i].v=(i&2)?1:0;
    }
    if(!leader&&!portrait)for(unsigned i=0;i<4;++i) {
        float x=v[i].x*flip.cos,z=v[i].z;
        v[i].y+=v[i].x*flip.sin;
        v[i].x=x*turn.cos+z*turn.sin;v[i].z=z*turn.cos-x*turn.sin;
        if(!face)v[i].u=(i&1)?left:right;
    }
    if(ghost)for(unsigned i=0;i<4;++i) {v[i].y+=1;v[i].argb=0x80ffffff;}
    unsigned alpha=ghost?128:tutorial_field_card_alpha(t,side,slot);
    bool fading=alpha<255;
    bool ritual_result=!ghost&&t->control==TUTORIAL_REACTION&&t->reaction.kind==TUTORIAL_ULTIMATE_RITUAL&&
        t->reaction.phase==REACTION_RITUAL&&t->reaction.caster_side==side&&slot&&slot==t->reaction.result_slot;
    if(fading||ritual_result)for(unsigned i=0;i<4;++i)
        v[i].argb=(alpha<<24)|(ritual_result?0:0xffffff);
    if(brightness<128)for(unsigned i=0;i<4;++i)
        v[i].argb=dotrdc_effect_color(v[i].argb,brightness*255/128);
    matrix_t matrix __attribute__((aligned(32)));
    practice_matrix(&matrix,pose.x,pose.y,pose.z,1,side?-1:1);
    pvr_frustum_t frustum;pvr_frustum_classification_t classification;
    point_t lo={.x=v[0].x,.y=v[0].y,.z=v[0].z},hi=lo;
    for(unsigned i=1;i<4;++i) {
        lo.x=shz_fminf(lo.x,v[i].x);lo.y=shz_fminf(lo.y,v[i].y);lo.z=shz_fminf(lo.z,v[i].z);
        hi.x=shz_fmaxf(hi.x,v[i].x);hi.y=shz_fmaxf(hi.y,v[i].y);hi.z=shz_fmaxf(hi.z,v[i].z);
    }
    assert(pvr_frustum_init(&frustum,&matrix,0,0,640,480,10,1600)==0);
    assert(pvr_frustum_classify_aabb(&frustum,&lo,&hi,&classification)==0);
    if(classification==PVR_FRUSTUM_OUTSIDE)return;
    if(!fading&&practice_pass==PRACTICE_BLEND) {
        if(face)practice_card_live_stats(u,tutorial_unit_stat_bonus(t,u),v,&matrix,&frustum,classification);
    } else {
        const pvr_poly_hdr_t *header=leader?(fading?&duel_leader_ghost_header:&duel_leader_header):practice_card_header(u->card,face,fading);
        assert(pvr_prim(header,sizeof(*header))==0);
        practice_card_quad(v,&matrix,&frustum,classification,1);
    }
    practice_material_current=~0u;
}
static void duel_window_text(const char *text,float x,float y,unsigned font,uint32_t color) {
    assert(font<3);const unsigned widths[]={16,9,22};float scale=480.0f/448;
    for(;*text;++text,x+=widths[font]) {
        int c=(unsigned char)*text;int glyph=c>='A'&&c<='Z'?c-'A':c>='a'&&c<='z'?c-'a':c>='0'&&c<='9'?26+c-'0':c=='?'?36:-1;
        if(glyph<0)continue;
        const duel_ui_slice_t *s=&duel_ui_fonts[font*37+glyph];float w=s->u1-s->u0,h=s->v1-s->v0;
        duel_slice(s,x+(widths[font]-w)*.5f,y*scale,w,h*scale,color);
    }
}
/* Original window font flags3: proportional and centred, including spaces. */
static float duel_window_centered(const char *text,float x,float y,unsigned font,uint32_t color,bool draw) {
    const unsigned advances[]={16,9,22};float width=0;assert(font<3);
    for(const char *p=text;*p;++p) {
        int c=(unsigned char)*p,g=c>='A'&&c<='Z'?c-'A':c>='a'&&c<='z'?c-'a':c>='0'&&c<='9'?26+c-'0':c=='?'?36:-1;
        const duel_ui_slice_t *s=g<0?NULL:&duel_ui_fonts[font*37+g];width+=s?s->u1-s->u0:advances[font]/2;
    }
    if(!draw)return width;
    x-=(unsigned)width/2;
    for(const char *p=text;*p;++p) {
        int c=(unsigned char)*p,g=c>='A'&&c<='Z'?c-'A':c>='a'&&c<='z'?c-'a':c>='0'&&c<='9'?26+c-'0':c=='?'?36:-1;
        if(g<0){x+=advances[font]/2;continue;}
        const duel_ui_slice_t *s=&duel_ui_fonts[font*37+g];float w=s->u1-s->u0,h=s->v1-s->v0;
        duel_slice(s,x,y*(480.0f/448),w,h*(480.0f/448),color);x+=w;
    }
    return width;
}
static void duel_turn_counter(unsigned turn,float offset) {
    /* SzDuel_DrawWindow_Pipe: font2, flags0x22, exactly two zero-padded
     * cells centred at320. The source digit routine keeps the low2 digits. */
    unsigned remaining=turn<100?100-turn:0;
    const char digits[]={(char)('0'+remaining/10%10),(char)('0'+remaining%10),0};
    duel_frame(4,292,(16-offset)*(480.0f/448),56,32*(480.0f/448),5);
    duel_window_text(digits,320-22,22-offset,2,0xffffffff);
}
static void duel_hand_cost_panels(const duel_ui_state_t *v) {
    const tutorial_state_t *t=tutorial_state();const float sy=480.0f/448;
    if(!v->in_hand||(t->card_deploy&&t->card_ticks>=8))return;
    if(t->control!=TUTORIAL_PLACE&&!t->hand_arrival.rise)return;
    unsigned rise=t->control!=TUTORIAL_PLACE?t->hand_arrival.rise:
                  t->card_deploy?0:t->card_ticks<8?128-t->card_ticks*16:0;
    /* lSzDuel_DrawWindow_Level/SummonCost_Pipe: style6,8x3 tiles;
     * original icon descriptors33/236 and two right-aligned message digits.
     * Reuse the resident UI atlas; no added texture or rendering pass. */
    for(unsigned panel=0;panel<2;++panel) {
        float x=panel?332:220,y=54.0f-v->hud_offset+(float)rise-128;
        duel_frame(6,x,y*sy,88,36*sy,v->side);
        const duel_ui_slice_t *icon=&duel_ui_icons[panel?236:33];
        duel_slice(icon,x+7,(y+6)*sy,icon->u1-icon->u0,(icon->v1-icon->v0)*sy,0xffffffff);
        duel_board(v->side,x+33,y+4,3,1);
        duel_digits(panel?v->summon_cost:v->level,x+36,(y+6)*sy,2,1,sy,0xffffffff,20);
    }
}
static void duel_surrender_prompt(unsigned side,unsigned choice,unsigned slide) {
    const float sy=480.0f/448;
    assert(slide<=64);float y=512-slide*8;
    float title_width=duel_window_centered(duel_surrender_labels[0],0,0,2,0,false)+24;
    const tutorial_message_t *body=tutorial_message(0x7b);assert(body);
    /* Dialog type8: source 346x130 frame at(143,159), heading at179,
     * choices centred at234/406,253. Use original atlas text, not BIOS. */
    duel_frame(1,143,(159+y)*sy,346,130*sy,13);
    duel_frame(11,320-title_width*.5f,(171+y)*sy,title_width,36*sy,side);
    duel_window_centered(duel_surrender_labels[0],320,179+y,2,0xffffffff,true);
    tutorial_text_scaled(0x7b,320-body->width*.5f,(219+y)*sy,1,sy,0xffffffff);
    duel_window_centered(duel_surrender_labels[1],234,253+y,2,choice?0xffffffff:duel_surrender_dim,true);
    duel_window_centered(duel_surrender_labels[2],406,253+y,2,choice?duel_surrender_dim:0xffffffff,true);
}
static void duel_options_prompt(const tutorial_state_t *t,unsigned side) {
    const float sy=480.0f/448,y=t->option_slide;
    float width=duel_window_centered(DUEL_OPTIONS_TITLE,0,0,2,0,false)+24;
    duel_frame(1,38,(148+y)*sy,564,152*sy,13);
    duel_frame(11,320-width*.5f,(171+y)*sy,width,36*sy,side);
    duel_window_centered(DUEL_OPTIONS_TITLE,320,179+y,2,0xffffffff,true);
    static const unsigned labels[2][3]={{0x73,0x77,0x78},{0x74,0x7a,0x79}};
    for(unsigned row=0;row<2;++row) {
        float top=217+y+row*40;
        bool left=t->option_bits&(2u<<row);
        tutorial_text_scaled(labels[row][0],62,top*sy,1,sy,0xffffffff);
        tutorial_text_scaled(labels[row][1],282,top*sy,1,sy,left?0xffffffff:duel_surrender_dim);
        tutorial_text_scaled(labels[row][2],442,top*sy,1,sy,left?duel_surrender_dim:0xffffffff);
    }
    duel_frame(7,62,(217+y+40*t->option_row)*sy,516,22*sy,16);
}
static void duel_draw_hint(void) {
    const tutorial_state_t *t=tutorial_state();if(!t->hint_open)return;
    const float sy=480.0f/448;
    uint16_t angle=(uint16_t)t->hint_rotation;shz_sincos_t rot=shz_sincosu16(angle);
    const duel_ui_slice_t *first=&duel_ui_icons[194];
    float halfw=abs((int)first->u1-(int)first->u0)/2;
    float halfh=abs((int)first->v1-(int)first->v0)/2;
    float du=(angle>>14)>=2?-.5f:.5f;
    float dv=(angle>>14)==1||(angle>>14)==2?-.5f:.5f;
    for(unsigned part=0;part<2;++part) {
        const duel_ui_slice_t *s=&duel_ui_icons[194+part];
        assert(s->texture==6||s->texture==7);unsigned tex=s->texture==6?2:3;
        const duel_ui_asset_t *asset=&duel_ui_assets[tex];
        float w=part?abs((int)s->u1-(int)s->u0):2*halfw;
        float h=part?abs((int)s->v1-(int)s->v0):2*halfh,z=layer++;
        pvr_vertex_t v[4] __attribute__((aligned(32)));
        for(unsigned i=0;i<4;++i) {
            float x=(i&1?w:0)-halfw,y=(i&2?h:0)-halfh;
            v[i]=(pvr_vertex_t){.flags=i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
                .x=320+t->hint_x+x*rot.cos-y*rot.sin,
                .y=(224+t->hint_y+x*rot.sin+y*rot.cos)*sy,.z=z,
                .u=(i&1?s->u1-du:s->u0+du)/asset->width,
                .v=(i&2?s->v1-dv:s->v0+dv)/asset->height,.argb=0xffffffff};
        }
        assert(pvr_prim(&duel_ui_headers[tex],sizeof(pvr_poly_hdr_t))==0);
        assert(pvr_prim(v,sizeof(v))==0);
    }
}
static void duel_maple_glyph(unsigned glyph,float x,float y,uint32_t color) {
    float u=glyph%(TUTORIAL_FONT_WIDTH/24)*24,v=glyph/(TUTORIAL_FONT_WIDTH/24)*24;
    quad(&maple_header,x,y*(480.0f/448),22,22*(480.0f/448),
        u/TUTORIAL_FONT_WIDTH,v/TUTORIAL_FONT_HEIGHT,
        (u+22)/TUTORIAL_FONT_WIDTH,(v+22)/TUTORIAL_FONT_HEIGHT,color);
}
static void duel_popup(unsigned message,unsigned kind,int x,int y) {
    const tutorial_message_t *m=tutorial_message(message);assert(m);
    const float sy=480.0f/448,center=320+x,top=224+y;
    const char *title=TUTORIAL_POPUP_TITLE;float title_width=0;
    if(kind)for(const char *c=title;*c;++c) {
        const duel_ui_slice_t *g=&duel_ui_fonts[74+*c-'A'];title_width+=g->u1-g->u0;
    }
    float text_width=kind?title_width+24:0;
    float text_height=kind?TUTORIAL_POPUP_TITLE_HEIGHT+12:0;
    float width=(m->width>text_width?m->width:text_width)+24;
    float height=m->height+(kind?text_height+24:12)+12;
    /* Negative source frame dimensions fix the background extent; style 1
     * adds its four-pixel border around that extent. */
    duel_frame(1,center-width*.5f-4,top*sy,width+8,(height+8)*sy,13);
    if(kind) {
        duel_frame(11,center-text_width*.5f,(top+12)*sy,text_width,text_height*sy,2);
        float x=center-title_width*.5f;
        for(const char *c=title;*c;++c) {
            const duel_ui_slice_t *g=&duel_ui_fonts[74+*c-'A'];float w=g->u1-g->u0;
            duel_slice(g,x,(top+20)*sy,w,(g->v1-g->v0)*sy,0xffffffff);x+=w;
        }
    }
    tutorial_text_scaled(message,center-m->width*.5f,
        (top+(kind?text_height+24:16))*sy,1,sy,0xffffffff);
    if(kind&&tutorial_popup_waits_for_input())
        duel_maple_glyph(MAPLE_GLYPH_A,center+width*.5f-26,top+height-18,
                         maple_confirm_pulse(tutorial_state()->frame));
}
static void duel_tutorial_popup(void) {
    const tutorial_state_t *t=tutorial_state();
    duel_popup(t->message,t->message_kind,t->message_x,t->message_y);
}
static void duel_campaign_name(unsigned side,float x,float y) {
    const practice_state_t *p=practice_state();
    if(!side)dialogue_profile_label(x,y,128,15);
    else if(p->origin==CUSTOM_MATCH)duel_window_text(custom_duel_master_name(p->master),x,y,1,0xffffffff);
    else dialogue_name_label(p->stage,x,y,132,15);
}
static void duel_player_hud(const duel_ui_state_t *v,unsigned side) {
    const duel_ui_player_t *p=&v->players[side];const float sy=480.0f/448;
    /* lSzDuel_DrawWindow_PlayerInfo_Pipe, logical PS2 640x448 coordinates. */
    float x=side?440:18,y=20.0f-v->hud_offset,portrait=x+3+(side?1:127),row=x+3+side*48;
    duel_frame(0,x-13,(y-15)*sy,208,100*sy,side);
    uint32_t tint=side==v->side?0xffffffff:0xff606060;
    if(tutorial_state()->live) {
        quad(&duel_portrait_headers[side],portrait,(y+4)*sy,48,48*sy,0,0,1,1,tint);
        duel_campaign_name(side,row-1,y-7);
    } else duel_sprite(4,side*64,0,40,32,portrait,(y+4)*sy,48,48*sy,tint);
    duel_frame(4,portrait,(y+4)*sy,48,48*sy,16);
    duel_board(side,row+4,y+9,12,1);
    unsigned icon=185+side*2+(!p->human);
    const duel_ui_slice_t *badge=&duel_ui_icons[icon];
    duel_slice(badge,portrait,(y+51)*sy,badge->u1-badge->u0,(badge->v1-badge->v0)*sy,0xffffffff);
    const unsigned icons[]={246,215,205,225,226};
    const float xx[]={row+8,row+8,row+64,row+8,row+64},yy[]={y+15,y+39,y+39,y+55,y+55};
    for(unsigned i=0;i<5;++i) {const duel_ui_slice_t *r=&duel_ui_icons[icons[i]];duel_slice(r,xx[i],yy[i]*sy,r->u1-r->u0,(r->v1-r->v0)*sy,0xffffffff);}
    duel_digits(p->lp,row+38,(y+11)*sy,4,1,sy,0xffffffff,20);
    char text[8];
    snprintf(text,sizeof(text),"%2u",p->power);duel_window_text(p->hide_counts?"??":text,row+26,y+40,0,0xffffffff);
    snprintf(text,sizeof(text),"%2u",p->deck);duel_window_text(text,row+82,y+40,0,0xffffffff);
    snprintf(text,sizeof(text),"%2u",p->monsters);duel_window_text(p->hide_counts?"??":text,row+26,y+56,0,0xffffffff);
    snprintf(text,sizeof(text),"%2u",p->spells);duel_window_text(p->hide_counts?"??":text,row+82,y+56,0,0xffffffff);
}
#include "abbreviated_live_video.inc"
#include "hand_card_video.inc"
#include "fusion_video.inc"
static void duel_card_info(const duel_ui_banner_t *v,float top,unsigned style) {
    const float sy=480.0f/448,x=107,y=top+4;
    duel_frame(style,104,top*sy,432,64*sy,v->side);
    if(v->card==CARD_NONE&&!v->hidden)return;
    const CardConstInfo *c=v->hidden?NULL:SzDuel_GetCardConstInfo(v->card);
    unsigned kind=c?c->kind>>5:0,type=c?c->kind&31:0;
    duel_board(v->side,x+2,y,27,1);
    duel_message(v->hidden?0x1c:v->card+0x140,x+7,y+2,228);
    duel_board(v->side,x+29,y+29,11,1);
    duel_message(v->hidden?0x1d:kind?kind+0x1e:type+0x25,x+34,y+31,100);
    if(!v->hidden) {
        unsigned icon=kind?kind+0x14:type,attr=SzDuel_Kind2Attr(kind,c->lvAttr&15);
        assert(attr<9);
        const duel_ui_slice_t *r=&duel_ui_icons[icon];
        duel_slice(r,x+3,(y+31)*sy,r->u1-r->u0,(r->v1-r->v0)*sy,0xffffffff);
        duel_slice(&duel_ui_attrs[attr],x+144,(y+31)*sy,24,24*sy,0xffffffff);
        if(v->leader) {
            duel_board(v->side,x+268,y,9,1);
            duel_message(0x52+v->rank,x+271,y+2,88);
            if(v->rank) {
                const duel_ui_slice_t *em=&duel_ui_icons[198+(v->rank-1)/3],*star=&duel_ui_icons[202];
                duel_slice(em,x+241,(y+2)*sy,24,24*sy,0xffffffff);
                unsigned stars=(v->rank-1)%3+1;
                if(stars&1)duel_slice(star,x+253,(y+2)*sy,12,12*sy,0xffffffff);
                if(stars&2) {duel_slice(star,x+241,(y+2)*sy,12,12*sy,0xffffffff);duel_slice(star,x+253,(y+14)*sy,12,12*sy,0xffffffff);}
            }
            if(v->summon_ready) {
                unsigned phase=tutorial_state()->frame%32;
                unsigned shine=phase<=16?phase:32-phase;
                duel_icon(236,x+366,(y+2)*sy,0xffffffff);
                if(v->destiny_ready)duel_icon(236,x+366,(y+2)*sy,(shine*15<<24)|0xffff90);
            }
            float badge_x=x+241;
            for(unsigned ability=4;ability<=16;++ability)if(v->leader_abilities&(1u<<ability)) {
                duel_icon(ability+30,badge_x,(y+31)*sy,0xffffffff);
                badge_x+=25;
            }
        } else if(kind==0) {
            if(v->monster_effect)duel_icon(241,x+173,(y+28)*sy,0xffffffff);
            for(unsigned i=0;i<2;++i) {
                const duel_ui_slice_t *r=&duel_ui_icons[234+i];
                duel_slice(r,x+242,(y+2+i*29)*sy,r->u1-r->u0,(r->v1-r->v0)*sy,0xffffffff);
                duel_board(v->side,x+268,y+i*29,9,1);
                duel_digits(i?v->defense:v->attack,x+274,(y+2+i*29)*sy,4,1,sy,0xffffffff,20);
            }
            if(v->terrain_grade)duel_icon(237+v->terrain_grade,x+366,(y+2)*sy,0xffffffff);
        }
        if(v->move_range>1)duel_icon(240,x+395,(y+2)*sy,0xffffffff);
    } else {
        /* The source requests framed black icon boxes with image disabled. */
        for(unsigned box=0;box<2;++box) {
            float bx=x+(box?144:3);
            rect(bx,(y+31)*sy,24,24*sy,0xff000000);
            duel_icon(242,bx,(y+31)*sy,0xffffffff);
        }
    }
    if(v->bind) {
        duel_board(v->side,x+392,y+29,1,1);
        const duel_ui_slice_t *r=&duel_ui_icons[237];
        duel_slice(r,x+366,(y+31)*sy,r->u1-r->u0,(r->v1-r->v0)*sy,0xffffffff);
        if(v->bind==255) {
            const tutorial_message_t *m=tutorial_message(0x15);const tutorial_glyph_t *g=&tutorial_glyphs[m->start+12];
            float u=g->glyph%(TUTORIAL_FONT_WIDTH/24)*24,vv=g->glyph/(TUTORIAL_FONT_WIDTH/24)*24;
            quad(&tutorial_font_header,x+396,(y+31)*sy,22,22*sy,u/TUTORIAL_FONT_WIDTH,vv/TUTORIAL_FONT_HEIGHT,(u+22)/TUTORIAL_FONT_WIDTH,(vv+22)/TUTORIAL_FONT_HEIGHT,0xffffffff);
        } else duel_digits(v->bind,x+396,(y+31)*sy,1,1,sy,0xffffffff,20);
    }
}
/* SzDuel_DrawDialog_Pipe case 14: five entries, independent scroll/cursor
 * for each graveyard, original title, type icons and 24-pixel row pitch. */
static void duel_graveyard(const duel_ui_state_t *v) {
    const practice_state_t *p=practice_state();const float sy=480.0f/448;
    const char *title=GRAVEYARD_POPUP_TITLE;float tw=0;
    for(const char *c=title;*c;++c)tw+=duel_ui_fonts[74+*c-'A'].u1-duel_ui_fonts[74+*c-'A'].u0;
    duel_frame(1,143,104*sy,354,248*sy,13);
    duel_frame(11,320-(tw+24)*.5f,116*sy,tw+24,(TUTORIAL_POPUP_TITLE_HEIGHT+12)*sy,2);
    float tx=320-tw*.5f;
    for(const char *c=title;*c;++c) {
        const duel_ui_slice_t *g=&duel_ui_fonts[74+*c-'A'];float w=g->u1-g->u0;
        duel_slice(g,tx,124*sy,w,(g->v1-g->v0)*sy,0xffffffff);tx+=w;
    }
    for(unsigned side=0;side<2;++side)
        duel_icon(185+side*2+(v->players[side].human?0:1),248+side*96,158*sy,side==p->grave_side?0xffffffff:0xff808080);
    /* The two arrows between the source player tabs remain D-pad actions. */
    duel_icon(269,305,163*sy,0xffffffff);duel_icon(268,324,163*sy,0xffffffff);
    /* Direction arrows from the existing window atlas. */
    duel_icon(196,423,162*sy,0xffffffff);duel_maple_glyph(MAPLE_GLYPH_PREVIOUS,459,167,0xffffffff);
    duel_icon(197,423,316*sy,0xffffffff);duel_maple_glyph(MAPLE_GLYPH_NEXT,459,316,0xffffffff);
    uint32_t source=duel_ui_colors[14+p->grave_side][1],color=source&0xff000000;
    for(unsigned k=0;k<3;++k) {unsigned c=((source>>(8*k))&255)*255/128;color|=(c>255?255:c)<<(8*k);}
    duel_nine_slice(0x8c,180,184*sy,280,126*sy,color);
    for(unsigned i=0;i<5;++i) {
        unsigned card=practice_grave_card(p->grave_side,p->grave_start[p->grave_side]+i);
        if(card==CARD_NONE)break;
        const CardConstInfo *c=SzDuel_GetCardConstInfo(card);unsigned kind=c->kind>>5;
        duel_icon(kind?kind+20:c->kind&31,183,(187+i*24)*sy,0xffffffff);
        duel_message(card+0x140,207,187+i*24,250);
    }
    if(SzDuel_GetGraveCount(p->grave_side))duel_frame(7,183,(187+p->grave_cursor[p->grave_side]*24)*sy,274,24*sy,16);
}
/* Retail call at ELF 0x1b1870: x = side ? 538 : 6, y = 336.
 * Font and Maple glyphs use the existing presorted UI TR pass/atlas. */
static void duel_command_guide(const duel_ui_state_t *v) {
    const float sy=480.0f/448,x=v->side?538:6,y=336.0f+v->hud_offset;
    duel_frame(3,x,y*sy,96,96*sy,v->side);
    if(v->command_guide<0)return;
    assert(v->command_guide<21);
    for(unsigned i=0;i<4;++i) {
        const maple_guide_entry_t *e=&maple_guide[v->command_guide][i];
        float row=y+4+i*22;
        if(e->glyph>=0)duel_maple_glyph(e->glyph,x+14+e->x,row+e->y,0xffffffff);
        if(e->text==0x8000&&tutorial_state()->live)duel_window_text("END",x+40,row,1,0xffffffff);
        else if(e->text!=65535)duel_message(e->text,x+40,row,44);
    }
}
/* Detail-window geometry is prepared in the original 640x448 coordinate
 * space. Negative retail frame dimensions specify the inside, while board
 * dimensions specify the outside; keep that distinction at this boundary. */
static void duel_detail_frame(unsigned style,float x,float y,float w,float h,unsigned color) {
    const uint8_t *m=duel_ui_margins[style];
    duel_frame(style,x,y*(480.0f/448),w+m[0]+m[1],(h+m[2]+m[3])*(480.0f/448),color);
}
static void duel_detail_board(unsigned color,float x,float y,float w,float h,bool fill) {
    const float sy=480.0f/448;
    uint32_t source=duel_ui_colors[color][1],tint=source&0xff000000;
    if(fill)rect(x,y*sy,w,h*sy,source);
    for(unsigned k=0;k<3;++k) {unsigned c=((source>>(8*k))&255)*255/128;tint|=(c>255?255:c)<<(8*k);}
    duel_nine_slice(0x8c,x,y*sy,w,h*sy,tint);
}
static void duel_detail_icon(unsigned id,float x,float y) {
    const duel_ui_slice_t *s=&duel_ui_icons[id];
    duel_slice(s,x,y*(480.0f/448),s->u1-s->u0,(s->v1-s->v0)*(480.0f/448),0xffffffff);
}
static void duel_detail_basic(unsigned card,unsigned side,unsigned color) {
    const float sy=480.0f/448;const CardConstInfo *c=SzDuel_GetCardConstInfo(card);
    unsigned kind=c->kind>>5,subtype=c->kind&31;char text[24];
    duel_picture(card,317,87*sy,128,128*sy,0xffffffff);
    duel_detail_frame(11,312,82,138,138,16);
    snprintf(text,sizeof(text),"NUMBER %03u",card);
    duel_window_text(text,381-strlen(text)*4.5f,222,1,0xffffffff);
    duel_message(0x9a,189,53,48);duel_detail_board(color,238,48,212,32,false);
    duel_detail_icon(kind?kind+20:subtype,242,52);
    duel_message(kind?kind+0x1e:subtype+0x25,275,52,172);
    if(!kind) {
        duel_message(0x9b,189,86,48);duel_detail_board(color,238,81,72,32,false);
        const duel_ui_slice_t *attr=&duel_ui_attrs[c->lvAttr&15];
        duel_slice(attr,262,85*sy,attr->u1-attr->u0,(attr->v1-attr->v0)*sy,0xffffffff);
        for(unsigned i=0;i<2;++i) {
            duel_message(0x9c+i,189,119+i*33,48);duel_detail_board(color,238,114+i*33,72,32,false);
            duel_digits((i?c->dpWithFlags:c->apWithFlags)&8191,239,(119+i*33)*sy,4,1,sy,0xffffffff,16);
        }
        duel_message(0x9e,189,179,116);duel_detail_board(color,186,201,124,38,false);
        unsigned level=c->lvAttr>>4;
        for(unsigned i=0;i<level;++i)duel_detail_icon(31,189+(i%6)*16,204+(i/6)*16);
        snprintf(text,sizeof(text),"%2u",level);duel_window_text(text,295-strlen(text)*4.5f,214,1,0xffffffff);
        unsigned rank=SzData_GetRank(side,card);
        duel_message(0xa0,189,244,116);duel_detail_board(color,340,239,110,32,false);
        if(rank) {
            duel_detail_icon(198+(rank-1)/3,307,239);
            unsigned stars=(rank-1)%3+1;
            if(stars&1)duel_detail_icon(202,323,239);
            if(stars&2) {duel_detail_icon(202,307,239);duel_detail_icon(202,323,255);}
        }
        duel_message(0x52+rank,351,245,99);
    }
    duel_message(0x9f,189,277,116);duel_detail_board(color,340,272,110,32,false);
    duel_detail_icon(216,347,280);duel_digits(c->deckCost,378,278*sy,3,1,sy,0xffffffff,16);
}
static void duel_details(unsigned card,unsigned side,unsigned page) {
    assert(card!=CARD_NONE&&page<4);const float sy=480.0f/448;
    const CardConstInfo *c=SzDuel_GetCardConstInfo(card);unsigned type=SzDuel_Kind2Type(c->kind>>5);
    if(!type&&c->effectId!=65535)type=4;
    unsigned color=type+7;
    duel_detail_frame(0,167,31,278,260,color);
    duel_detail_frame(4,199,16,240,30,color);
    const tutorial_message_t *name=tutorial_message(card+0x140);assert(name);
    float scale=name->width>230?230.0f/name->width:1,x=320-(name->width/2)*scale;
    tutorial_text_scaled(card+0x140,x+1,21*sy,scale,sy,0xffffffff);
    tutorial_text_scaled(card+0x140,x,20*sy,scale,sy,0xff404040);
    tutorial_text_scaled(card+0x140,x-1,19*sy,scale,sy,0xffa0a0a0);
    duel_detail_board(color,239,318,160,114,true);
    duel_detail_frame(6,247,320+page*26,142,28,16);
    for(unsigned i=0;i<4;++i)duel_message(0xa3+i,253,325+i*26,134);
    if(page==0)duel_detail_basic(card,side,color);
    else if(page==1) {
        const tutorial_message_t *m=tutorial_message(card+0x496);assert(m);
        tutorial_text_scaled(card+0x496,188,48*sy,m->width>262?262.0f/m->width:1,(m->height>256?256.0f/m->height:1)*sy,0xffffffff);
    } else if(page==2&&card<683) {
        u16 cards[12];unsigned count=duel_card_enchants(card,cards);
        for(unsigned i=0;i<count;++i) {
            duel_detail_board(color,188,48+26*i,262,26,false);
            duel_message(cards[i]+0x140,193,50+26*i,254);
        }
    } else if(page==3&&card<683) {
        unsigned row=0;
        for(unsigned ability=4;ability<=16;++ability)if(duel_card_leader_ability(card,side,ability)) {
            duel_detail_icon(ability+30,188,49+26*row);
            duel_detail_board(color,214,48+26*row,236,26,false);
            duel_message(0x65+ability-4,219,50+26*row,226);++row;
        }
    }
}
static void duel_campaign_result(const tutorial_state_t *t) {
    bool rewards=t->result_acknowledged&&t->reward_count!=0;
    bool ranks=t->result_acknowledged&&t->rank_cursor<t->rank_count;
    bool spinning=rewards&&t->reward_stopped<3;
    duel_frame(3,38,82,564,318,0);
    const char *title=t->result==DUEL_PLAYER_WON?"VICTORY":t->result==DUEL_OPPONENT_WON?"DEFEAT":"DRAW";
    if(ranks)title=(t->rank_changes[t->rank_cursor]&0x4000)?"RANK DOWN":"RANK UP";
    else if(rewards)title=spinning?"GRAVEYARD SLOTS":"CARDS WON";
    duel_window_centered(title,320,95,2,0xffffffff,true);
    if(ranks) {
        unsigned card=t->rank_changes[t->rank_cursor]&0x3fff;
        duel_picture(card,265,134,110,110,0xffffffff);
        duel_message(card+0x140,97,243,446);
        char rank[24];snprintf(rank,sizeof(rank),"RANK %d",(int)SzData_GetRank(0,card));
        duel_window_centered(rank,320,275,1,0xffffffff,true);
    } else if(spinning) {
        for(unsigned i=0;i<3;++i)for(int row=-1;row<=1;++row) {
            float x=65+i*174,y=137+(1-row)*68;
            rect(x,y,166,64,row==0?0xff574531:0xff1d2e42);
            unsigned card=tutorial_reel_card(i,row);
            if(card!=820) {
                if(practice_reward_pictures)duel_picture(card,x+53,y+2,60,60,0xffffffff);
                else duel_message(card+0x140,x+5,y+14,156);
            }
        }
    } else if(rewards) {
        if(!t->reward_awarded)duel_window_centered("NO CARDS WON",320,210,1,0xffffffff,true);
        for(unsigned i=0;i<t->reward_awarded;++i)
            duel_message(t->reward[i]+0x140,63+(i/4)*263,162+(i%4)*32,247);
    }
    float y=341;
    if(t->result_ticks>20) {
        duel_maple_glyph(MAPLE_GLYPH_A,242,y,0xffffffff);
        duel_window_text(spinning&&!ranks?"STOP REEL":"CONTINUE",270,y+3,1,0xffffffff);
    }
}
static void duel_draw_hud(void) {
    const tutorial_state_t *t=tutorial_state();duel_ui_state_t v=duel_ui_state();
    if(t->live&&t->result!=DUEL_UNDECIDED&&t->result_ticks) {duel_campaign_result(t);return;}
    if(!DUEL_STATE->f67.windowsBusy&&t->hud.slide<128) {
        duel_ui_state_t hud=duel_ui_presented_state();
        duel_player_hud(&hud,0);duel_player_hud(&hud,1);
        if(hud.in_hand) {
            if(t->control==TUTORIAL_PLACE&&t->combo.preview)fusion_hand_reveal_draw(&t->combo,t->card_ticks);
            else duel_hand_cards(&hud);
            duel_hand_cost_panels(&hud);
        }
        float banner_top=368.0f+hud.hud_offset;
        if(hud.comparison_slide)
            duel_card_info(&hud.comparison,banner_top-hud.comparison_slide/2,hud.in_hand?6:3);
        duel_card_info(&hud.banner,banner_top,3);
        if(!t->live||!hud.side)duel_command_guide(&hud);
        /* Remaining turns and field label are independent of card identity. */
        const float sy=480.0f/448;
        duel_turn_counter(hud.turn,hud.hud_offset);
        float fx=hud.side?6:538,off=hud.hud_offset;
        rect(fx+2,(338+off)*sy,92,62*sy,duel_ui_colors[hud.side][1]|0xff000000);
        practice_field_preview(hud.field,fx,336+off);
        duel_frame(3,fx,(336+off)*sy,96,96*sy,16);
        duel_frame(3,fx,(400+off)*sy,96,32*sy,5);
        const tutorial_message_t *field=tutorial_message(hud.field+0x47);assert(field);
        float fw=field->width>84?84:field->width;
        duel_message(hud.field+0x47,fx+48-fw*.5f,403+off,84);
    }
    if(t->control==TUTORIAL_BATTLE) {
        abbreviated_live_draw();
    }
    if(t->control==TUTORIAL_PLACE&&!t->card_deploy&&(!t->live||!v.side)) {
        int raw=SzDuel_InqHand(v.side,t->hand_slot);
        bool monster=raw>=0&&(raw&4095)<683;
        unsigned count=monster?v.players[v.side].monsters:v.players[v.side].spells;
        if(count>=5)duel_popup(monster?0x116:0x117,0,0,-200);
    }
    if(t->control==TUTORIAL_SURRENDER)duel_surrender_prompt(v.side,t->surrender_choice,t->surrender_slide);
    if(t->control==TUTORIAL_OPTIONS)duel_options_prompt(t,v.side);
    if(t->control==TUTORIAL_COMBINE)duel_combo_cards(&t->combo);
    if(t->control==TUTORIAL_INFO)duel_details(t->info_card,t->info_side,t->info_page);
    if(practice_state()->grave)duel_graveyard(&v);
    if(practice_state()->inspect) {
        if(v.hidden) {
            rect(0,0,640,480,0xc0000000);duel_sprite(1,v.card_side*128,256,120,180,192,48,256,368,0xffffffff);
        } else duel_details(v.card,v.card_side,practice_state()->inspect_page);
    }
    if(t->hidden_card!=CARD_NONE) {
        rect(0,0,640,480,0xa0000000);
        duel_window_centered("HIDDEN CARD FOUND",320,34,2,0xffffffff,true);
        duel_card_tinted(t->hidden_card,0,false,true,0,244,94,152,218,0xffffffff);
        duel_maple_glyph(MAPLE_GLYPH_A,246,367,0xffffffff);
        duel_window_text("CONTINUE",277,370,1,0xffffffff);
    }
}
