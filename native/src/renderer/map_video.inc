/* Map textures are admitted only after the previous render ticket retires. */
static pvr_mem_reservation_t map_reservation;
static pvr_txr_surface_t map_surfaces[MAP_TEXTURE_COUNT];
static pvr_poly_hdr_t map_headers[2][MAP_TEXTURE_COUNT];
static pvr_poly_hdr_t map_water_depth_header;
static stone_vertex_t *map_vertices;
static pvr_mem_reservation_t map_hud_reservation;
static pvr_txr_surface_t map_hud_surface;
static pvr_poly_hdr_t map_hud_header;
static pvr_mem_reservation_t map_panel_reservation;
static pvr_txr_surface_t map_panel_surfaces[3];
static pvr_poly_hdr_t map_opponent_header;
static unsigned map_opponent_loaded;
static pvr_mem_reservation_t map_leader_reservation;
static pvr_txr_surface_t map_leader_surface;
static pvr_poly_hdr_t map_leader_header;
static int map_leader_card=CARD_NONE;
#define MAP_BREST_ASSET_COUNT (MAP_BREST_TEXTURE_COUNT+2)
static pvr_mem_reservation_t map_brest_reservation;
static pvr_txr_surface_t map_brest_surfaces[MAP_BREST_ASSET_COUNT];
static pvr_poly_hdr_t map_brest_headers[MAP_BREST_ASSET_COUNT];
static bool map_brest_attempted;
static pvr_mem_reservation_t map_story_reservation;
static pvr_txr_surface_t map_story_surfaces[MAP_STORY_MAX_TILES];
static pvr_poly_hdr_t map_story_headers[MAP_STORY_MAX_TILES];
static unsigned map_story_scene,map_story_start,map_story_count;
static bool map_story_prepare(unsigned scene) {
    if(map_story_scene==scene)return true;
    if(map_story_count) {
        if(last_render.id!=PVR_RENDER_ID_INVALID&&
           pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000)<0)return false;
        release_surfaces("map story",map_story_surfaces,map_story_count,&map_story_reservation);
        map_story_count=0;
    }
    map_story_scene=scene;
    for(unsigned row=0;row<sizeof(map_story_pictures)/sizeof(*map_story_pictures);++row) {
        if(map_story_pictures[row][0]!=scene)continue;
        unsigned count=map_story_pictures[row][2];
        map_story_start=map_story_pictures[row][1];
        size_t offsets[MAP_STORY_MAX_TILES],bytes;
        texture_read_t jobs[MAP_STORY_MAX_TILES];
        for(unsigned i=0;i<count;++i) {
            const map_asset_t *a=&map_story_tiles[map_story_start+i].asset;
            if(pvr_txr_surface_init(&map_story_surfaces[i],a->width,a->height,PVR_TXR_SURFACE_ARGB1555,
                                   PVR_TXR_SURFACE_TWIDDLED,false)<0||map_story_surfaces[i].byte_size!=a->bytes)
                goto failed;
        }
        if(pvr_txr_surface_plan_reservation(map_story_surfaces,count,32,offsets,&bytes)<0||
           pvr_mem_reservation_alloc(&map_story_reservation,bytes)<0)goto failed;
        for(unsigned i=0;i<count;++i) {
            const map_asset_t *a=&map_story_tiles[map_story_start+i].asset;
            pvr_txr_surface_t *s=&map_story_surfaces[i];
            if(pvr_txr_surface_bind_reservation(s,&map_story_reservation,offsets[i])<0)goto failed;
            jobs[i]=(texture_read_t){.path=a->path,.bytes=a->bytes,.crc=a->crc,.destination=s->vram};
            texture_header(&map_story_headers[i],PVR_LIST_TR_POLY,s->vram,pvr_txr_surface_pvr_format(s),a->width,a->height);
        }
        if(!load_direct_batch(jobs,count))goto failed;
        map_story_count=count;
        return true;
failed:
        release_surfaces("map story",map_story_surfaces,count,&map_story_reservation);
        platform_event("CAMPAIGN_STORY_PICTURE_ERROR",scene);
        return true;
    }
    return true;
}
static bool map_brest_load(void) {
    size_t offsets[MAP_BREST_ASSET_COUNT],bytes;
    texture_read_t jobs[MAP_BREST_ASSET_COUNT];
    for(unsigned i=0;i<MAP_BREST_ASSET_COUNT;++i) {
        bool picture=i<MAP_BREST_TEXTURE_COUNT;
        unsigned face=i-MAP_BREST_TEXTURE_COUNT;
        unsigned width=picture?map_brest_assets[i].width:dialogue_brest_faces[face].width;
        unsigned height=picture?map_brest_assets[i].height:dialogue_brest_faces[face].height;
        jobs[i]=(texture_read_t){
            .path=picture?map_brest_assets[i].path:dialogue_brest_faces[face].path,
            .bytes=picture?map_brest_assets[i].bytes:dialogue_brest_faces[face].bytes,
            .crc=picture?map_brest_assets[i].crc:dialogue_brest_faces[face].crc
        };
        if(pvr_txr_surface_init(&map_brest_surfaces[i],width,height,PVR_TXR_SURFACE_ARGB1555,
                               PVR_TXR_SURFACE_TWIDDLED,false)<0||map_brest_surfaces[i].byte_size!=jobs[i].bytes)return false;
    }
    if(pvr_txr_surface_plan_reservation(map_brest_surfaces,MAP_BREST_ASSET_COUNT,32,offsets,&bytes)<0||
       pvr_mem_reservation_alloc(&map_brest_reservation,bytes)<0)return false;
    for(unsigned i=0;i<MAP_BREST_ASSET_COUNT;++i) {
        pvr_txr_surface_t *s=&map_brest_surfaces[i];
        if(pvr_txr_surface_bind_reservation(s,&map_brest_reservation,offsets[i])<0)return false;
        jobs[i].destination=s->vram;
        texture_header(&map_brest_headers[i],PVR_LIST_TR_POLY,s->vram,pvr_txr_surface_pvr_format(s),s->width,s->height);
    }
    if(!load_direct_batch(jobs,MAP_BREST_ASSET_COUNT))return false;
    map_brest_resident=true;return true;
}
static void map_camera_at(stone_camera_t *camera,const campaign_map_t *m) {
    float eye_y,fy,fz,eye_z=m->z+96;
    campaign_map_camera_axes(m->zoom,&eye_y,&fy,&fz);
    camera->matrix.col[0]=shz_vec4_init(1,0,0,0);
    camera->matrix.col[1]=shz_vec4_init(0,-fz,fy,0);
    camera->matrix.col[2]=shz_vec4_init(0,fy,fz,0);
    camera->matrix.col[3]=shz_vec4_init(-m->x,fz*eye_y-fy*eye_z,-fy*eye_y-fz*eye_z,1);
}
static void map_camera(stone_camera_t *camera) {map_camera_at(camera,campaign_map_state());}
static bool map_transform_points(const stone_vertex_t *vertices,unsigned count,unsigned stride,const campaign_map_t *m) {
    stone_camera_t camera;map_camera_at(&camera,m);
    shz_mat4x4_t saved,restored;shz_xmtrx_store_4x4(&saved);shz_xmtrx_load_4x4(&camera.matrix);
    bool ok=true;
    /* FTRV requires FPSCR.PR=0. Keep the scalar oracle single precision
     * too: mixed double arithmetic lets GCC hoist PR=1 across inline FTRV. */
    float ey=96+96*(float)(int)m->zoom/256.0f,ez=m->z+96,length=shz_sqrtf(ey*ey+96*96);
    for(unsigned i=0;i<count;i+=stride) {
        const stone_vertex_t *v=&vertices[i];
        float y=v->y-ey,z=v->z-ez,expected[]={v->x-m->x,(96*y-ey*z)/length,(-ey*y-96*z)/length};
        shz_vec4_t q=shz_xmtrx_transform_vec4(shz_vec4_init(v->x,v->y,v->z,1));float values[]={q.x,q.y,q.z};
        for(unsigned k=0;k<3;++k) {
            float error=shz_fabsf(values[k]-expected[k]);
            if(!isfinite(values[k])||error>0.002f)ok=false;
        }
    }
    shz_xmtrx_load_4x4(&saved);shz_xmtrx_store_4x4(&restored);ok=ok&&memcmp(&saved,&restored,sizeof(saved))==0;
    return ok;
}
static bool map_math_selftest(void) {
    /* Run before the title, so an FPU-mode regression cannot require replaying
     * the campaign to discover. These points span the admitted world bounds. */
    const stone_vertex_t points[]={{.x=-180,.z=-190},{.x=220,.z=260},{.x=-35,.y=16,.z=105},{.x=50,.y=8,.z=-160}};
    unsigned views=0;
    for(unsigned place=0;place<22;++place)for(unsigned zoom=0;zoom<=256;zoom+=128) {
        campaign_map_t m={.x=map_places[place].position[0],.z=map_places[place].position[2],.zoom=zoom};
        if(!map_transform_points(points,4,1,&m)) {puts("DOTR MAP CAMERA SELFTEST FAIL");return false;}
        ++views;
    }
    printf("DOTR MAP CAMERA SELFTEST PASS views=%u xmtrx_preserved=1\n",views);return true;
}
static bool map_restore_palettes(void) {
    const unsigned banks[]={0,1,3};
    for(unsigned i=0;i<3;++i)if(pvr_set_pal_entries(banks[i]*256,map_palettes[i],256)<0)return false;
    return true;
}
static bool map_panel_init(void) {
    size_t offsets[3],bytes;
    texture_read_t jobs[2];
    for(unsigned i=0;i<3;++i) {
        unsigned size=i==2?128:256;
        if(pvr_txr_surface_init(&map_panel_surfaces[i],size,size,i==2?PVR_TXR_SURFACE_ARGB1555:PVR_TXR_SURFACE_ARGB4444,
                                PVR_TXR_SURFACE_TWIDDLED,false)<0)return false;
    }
    if(pvr_txr_surface_plan_reservation(map_panel_surfaces,3,32,offsets,&bytes)<0||
       pvr_mem_reservation_alloc(&map_panel_reservation,bytes)<0)return false;
    for(unsigned i=0;i<3;++i) {
        pvr_txr_surface_t *surface=&map_panel_surfaces[i];
        if(pvr_txr_surface_bind_reservation(surface,&map_panel_reservation,offsets[i])<0)return false;
        if(i==2) {
            texture_header(&map_opponent_header,PVR_LIST_TR_POLY,surface->vram,pvr_txr_surface_pvr_format(surface),128,128);
            break;
        }
        const map_asset_t *asset=&map_panel_assets[i];
        if(asset->bytes!=surface->byte_size)return false;
        jobs[i]=(texture_read_t){.path=asset->path,.bytes=asset->bytes,.crc=asset->crc,.destination=surface->vram};
        texture_header(&map_panel_headers[i],PVR_LIST_TR_POLY,surface->vram,pvr_txr_surface_pvr_format(surface),256,256);
    }
    return load_direct_batch(jobs,2);
}
static bool map_prepare_opponent(unsigned stage) {
    if(!stage||stage==map_opponent_loaded)return true;
    const map_opponent_face_t *a=&map_opponent_faces[stage];
    pvr_txr_surface_t *surface=&map_panel_surfaces[2];
    if(!a->path||a->bytes!=surface->byte_size)return false;
    if(last_render.id!=PVR_RENDER_ID_INVALID&&
       pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000)<0)return false;
    if(!load_direct(a->path,a->bytes,a->crc,surface->vram))return false;
    map_opponent_loaded=stage;
    return true;
}
static bool map_renderer_init(void) {
    size_t offsets[MAP_TEXTURE_COUNT],bytes;
    for(unsigned i=0;i<MAP_TEXTURE_COUNT;++i) {
        const map_asset_t *a=DOTR_MAP_BLUE_WATER&&i==MAP_WATER_TEXTURE?&map_water_blue:&map_assets[i];
        if(pvr_txr_surface_init(&map_surfaces[i],a->width,a->height,a->format?PVR_TXR_SURFACE_ARGB1555:PVR_TXR_SURFACE_PAL8BPP,PVR_TXR_SURFACE_TWIDDLED,false)<0 || map_surfaces[i].byte_size!=a->bytes)return false;
    }
    if(pvr_txr_surface_plan_reservation(map_surfaces,MAP_TEXTURE_COUNT,32,offsets,&bytes)<0 || pvr_mem_reservation_alloc(&map_reservation,bytes)<0)return false;
    for(unsigned i=0;i<MAP_TEXTURE_COUNT;++i) {
        const map_asset_t *a=DOTR_MAP_BLUE_WATER&&i==MAP_WATER_TEXTURE?&map_water_blue:&map_assets[i];
        if(pvr_txr_surface_bind_reservation(&map_surfaces[i],&map_reservation,offsets[i])<0 || !load_direct(a->path,a->bytes,a->crc,map_surfaces[i].vram))return false;
        unsigned format=pvr_txr_surface_pvr_format(&map_surfaces[i]);
        if(!a->format)format|=PVR_TXRFMT_8BPP_PAL(a->bank);
        for(unsigned alpha=0;alpha<2;++alpha) {
            pvr_poly_cxt_t c;pvr_poly_cxt_txr(&c,alpha?PVR_LIST_TR_POLY:PVR_LIST_PT_POLY,format,a->width,a->height,map_surfaces[i].vram,PVR_FILTER_BILINEAR);
            if(alpha) {
                c.depth.write=PVR_DEPTHWRITE_DISABLE;
                if(i==MAP_WATER_TEXTURE)c.blend.dst=PVR_BLEND_ONE;
            }
            c.gen.culling=PVR_CULLING_NONE;pvr_poly_compile(&map_headers[alpha][i],&c);
        }
    }
    pvr_poly_cxt_t water;pvr_poly_cxt_col(&water,PVR_LIST_PT_POLY);
    water.gen.culling=PVR_CULLING_NONE;
    pvr_poly_compile(&map_water_depth_header,&water);
    if(!map_restore_palettes())return false;
    size_t size=MAP_VERTEX_COUNT*sizeof(*map_vertices);map_vertices=malloc(size);
    FILE *f=fopen("/cd/ASSETS/MAP.BIN","rb");if(!f||!map_vertices) {if(f)fclose(f);return false;}
    bool ok=renderer_read(f,map_vertices,size);fclose(f);
    if(!ok||crc32_ram(map_vertices,size)!=MAP_VERTEX_CRC||!map_transform_points(map_vertices,MAP_VERTEX_COUNT,211,campaign_map_state()))return false;
    printf("DOTR MAP SH4ZAM PASS source_vertices=%u xmtrx_preserved=1\n",(MAP_VERTEX_COUNT+210)/211);
    if(campaign_map_state()->campaign) {
        if(!map_panel_init())return false;
        const map_asset_t *hud=&map_hud_asset;
        if(pvr_txr_surface_init(&map_hud_surface,hud->width,hud->height,PVR_TXR_SURFACE_ARGB4444,
                               PVR_TXR_SURFACE_TWIDDLED,false)<0||map_hud_surface.byte_size!=hud->bytes||
           pvr_mem_reservation_alloc(&map_hud_reservation,hud->bytes)<0||
           pvr_txr_surface_bind_reservation(&map_hud_surface,&map_hud_reservation,0)<0||
           !load_direct(hud->path,hud->bytes,hud->crc,map_hud_surface.vram))return false;
        texture_header(&map_hud_header,PVR_LIST_TR_POLY,map_hud_surface.vram,
                       pvr_txr_surface_pvr_format(&map_hud_surface),hud->width,hud->height);
        if(pvr_txr_surface_init(&map_leader_surface,32,32,PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false)<0
           || map_leader_surface.byte_size!=MAP_LEADER_BYTES
           || pvr_mem_reservation_alloc(&map_leader_reservation,MAP_LEADER_BYTES)<0
           || pvr_txr_surface_bind_reservation(&map_leader_surface,&map_leader_reservation,0)<0)return false;
        texture_header(&map_leader_header,PVR_LIST_TR_POLY,map_leader_surface.vram,
                       pvr_txr_surface_pvr_format(&map_leader_surface),32,32);
    }
    map_resident=true;
    printf("DOTR MAP READY vertices=%u strips=%u geometry_bytes=%lu texture_bytes=%lu free_vram=%lu\n",MAP_VERTEX_COUNT,MAP_STRIP_COUNT,(unsigned long)size,(unsigned long)bytes,(unsigned long)pvr_mem_available());
    return true;
}
static bool map_prepare_leader(void) {
    int card=campaign_deck_leader();
    if(card==map_leader_card)return true;
    if(card!=CARD_NONE) {
        /* Frame submission alone does not retire texture fetches. Wait once
         * when changing the portrait, before writing into its shared surface. */
        if(last_render.id!=PVR_RENDER_ID_INVALID&&
           pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000)<0)return false;
        texture_read_t job={.path="/cd/ASSETS/MAPLEAD.PVR",.bytes=MAP_LEADER_BYTES,
            .crc=map_leader_crc[card],.destination=map_leader_surface.vram,
            .source_offset=(size_t)card*MAP_LEADER_BYTES,.source_bytes=MAP_LEADER_FILE_BYTES};
        if(!load_direct_batch(&job,1))return false;
        printf("DOTR MAP LEADER READY deck=%d card=%d bytes=%u\n",(int)SzData_GetCurrentDeck(0),card,MAP_LEADER_BYTES);
    }
    map_leader_card=card;
    return true;
}
static void map_brest_release(void) {
    release_surfaces("brest",map_brest_surfaces,MAP_BREST_ASSET_COUNT,&map_brest_reservation);
    map_brest_resident=false;
}
static void map_brest_prepare(bool wanted) {
    if(map_brest_attempted==wanted)return;
    if(last_render.id!=PVR_RENDER_ID_INVALID&&
       pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000)<0)return;
    map_brest_attempted=wanted;
    if(!wanted) {
        if(map_brest_resident)map_brest_release();
    } else if(!map_brest_load()) {
        /* Travel and dialogue can still progress if an optional backdrop's
         * reservation or disc read fails. The batch has retired all DMA. */
        perror("DOTR Brest backdrop");
        map_brest_release();
        platform_event("CAMPAIGN_BREST_BACKDROP_ERROR",11020);
    }
}
static void map_renderer_release(void) {
    release_surfaces("map-hud",&map_hud_surface,1,&map_hud_reservation);
    release_surfaces("map opponent",map_panel_surfaces,3,&map_panel_reservation);
    map_opponent_loaded=0;
    if(map_leader_reservation.capacity) {
        release_surfaces("map-leader",&map_leader_surface,1,&map_leader_reservation);
        memset(&map_leader_header,0,sizeof(map_leader_header));map_leader_card=CARD_NONE;
    }
    release_surfaces("map",map_surfaces,MAP_TEXTURE_COUNT,&map_reservation);
    memset(map_headers,0,sizeof(map_headers));free(map_vertices);map_vertices=NULL;map_resident=false;
}
static void map_model_draw(unsigned slot,float x,float y,float z,bool alpha,const pvr_frustum_t *frustum) {
    const map_model_t *model=NULL;
    for(unsigned i=0;i<MAP_MODEL_COUNT;++i)if(map_models[i].slot==slot) {model=&map_models[i];break;}
    assert(model);
    campaign_model_t bound={0};const float translation[]={x,y,z};
    for(unsigned k=0;k<3;++k) {bound.minimum[k]=model->minimum[k]+translation[k];bound.maximum[k]=model->maximum[k]+translation[k];}
    if(!stone_model_visible(frustum,&bound))return;
    int texture=-1;
    for(unsigned b=model->first;b<model->first+model->count;++b) {
        const map_strip_t *s=&map_strips[b];if(s->alpha!=alpha)continue;
        projected_vertex_t p[256];unsigned outside=31;bool clipped=false;
        assert(s->count<=256 && s->first+s->count<=MAP_VERTEX_COUNT);
        uint32_t color=s->texture==255?0xff000000:
            0xffffff|((uint32_t)(map_material_alpha[s->material]*255)<<24);
        for(unsigned i=0;i<s->count;++i) {
            const stone_vertex_t *v=&map_vertices[s->first+i];
            shz_vec4_t q=shz_xmtrx_transform_vec4(shz_vec4_init(v->x+x,v->y+y,v->z+z,1));
            p[i]=(projected_vertex_t){q.x,q.y,q.z,v->u,v->v,color};
            outside&=stone_outside(q.x,q.y,q.z);clipped|=q.z<1;
        }
        if(outside)continue;
        if(texture!=s->texture) {
            const pvr_poly_hdr_t *header=s->texture==255?&map_water_depth_header:&map_headers[alpha][s->texture];
            assert(pvr_prim(header,sizeof(*header))==0);texture=s->texture;
        }
        if(!clipped)stone_submit(p,s->count);
        else for(unsigned i=2;i<s->count;++i) {projected_vertex_t tri[]={p[i-2],p[i-1],p[i]};clipped_triangle(tri);}
    }
}
static void map_draw_world(bool alpha) {
    if(!map_resident)return;
    const campaign_map_t *m=campaign_map_state();
    const campaign_flow_t *f=&m->flow;
    if(map_brest_resident&&f->phase>=CAMPAIGN_FLOW_BREST_PAN&&f->phase<=CAMPAIGN_FLOW_BREST_EXIT)return;
    stone_camera_t camera;map_camera(&camera);pvr_frustum_t frustum;stone_frustum(&camera,&frustum);shz_mat4x4_t saved;shz_xmtrx_store_4x4(&saved);shz_xmtrx_load_4x4(&camera.matrix);
    float drift=map_water_z[m->frame%(sizeof(map_water_z)/sizeof(*map_water_z))];
    map_model_draw(41,0,0,drift,alpha,&frustum);
    if(alpha)map_model_draw(40,map_water_x[m->frame%(sizeof(map_water_x)/sizeof(*map_water_x))],0,0,true,&frustum);
    for(unsigned slot=34;slot<40;++slot)map_model_draw(slot,0,0,0,alpha,&frustum);
    for(unsigned i=0;i<22;++i) {
        if(i!=0&&i!=11&&(m->faction?i<12:i>11))continue;
        if(m->campaign&&i!=11&&!(f->reached&(1u<<i)))continue;
        float x=map_places[i].position[0],y=map_places[i].position[1];
        if(m->campaign && i!=11) {
            float height=i==16?18.0f:12.0f;
            unsigned rise=0;
            if(f->reached&(1u<<i)) {
                rise=i==f->to?m->destination_rise:256;
                if(!f->side&&i>=2)rise=m->place_rise[i];
            }
            y+=-height+height*(float)(int)rise/256.0f;
            if(rise&&rise<256)x+=0.4f*(float)(int)((rise>>2)%2);
        }
        for(unsigned j=0;j<2;++j)map_model_draw(map_places[i].model[j],x,y,map_places[i].position[2],alpha,&frustum);
    }
    if(f->side&&f->cinema_completed==f->cinema_request) {
        for(unsigned k=0;k<f->route;++k)if(f->open_routes&(1u<<k)) {
            const campaign_path_t *path=&f->branches[k].path;
            for(unsigned i=0;i<=path->count;++i)
                map_model_draw(63,path->point[i].x,map_places[0].position[1],path->point[i].z,alpha,&frustum);
        }
        if(f->route!=4&&f->route!=5) {
            bool done=(f->reached&(1u<<f->to))!=0;
            unsigned last=done?f->path.count:f->reveal_point;
            for(unsigned i=0;i<=last;++i) {
                float y=map_places[0].position[1];
                if(!done)y+=-10.0f+10.0f*(float)(int)f->rise[i]/256.0f;
                map_model_draw(63,f->path.point[i].x,y,f->path.point[i].z,alpha,&frustum);
            }
        }
    }
    if(!f->side&&(f->scene<10000||f->scene==CAMPAIGN_OPPONENT_CHALLENGE_BASE+f->to))
        for(unsigned k=0;k<CAMPAIGN_LANCASTER_ROUTES;++k)if(f->open_routes&(1u<<k)) {
        const campaign_branch_t *b=&f->branches[k];
        for(unsigned i=0;i<=b->point;++i)if(b->rise[i])
            map_model_draw(62,b->path.point[i].x,map_places[0].position[1]-10.0f+b->rise[i]*(10.0f/256.0f),b->path.point[i].z,alpha,&frustum);
    }
    bool ship_event=f->phase==CAMPAIGN_FLOW_EVENT&&
        (f->scene==CAMPAIGN_YORK_AT_SEA||f->scene==CAMPAIGN_YORK_LANDING);
    if(f->path.count&&(ship_event||f->phase==CAMPAIGN_FLOW_SHIP_PREPARE||
       f->phase==CAMPAIGN_FLOW_SHIP_TRAVEL||f->phase==CAMPAIGN_FLOW_ARRIVAL_REVEAL)) {
        unsigned point=f->ship.point<f->path.count?f->ship.point:f->path.count-1;
        campaign_point_t a=f->path.point[point],b=f->path.point[point+1];
        float dx=b.x-a.x,dz=b.z-a.z;
        if(point+2<=f->path.count) {
            campaign_point_t c=f->path.point[point+2];
            float fraction=f->ship.fraction/1024.0f;
            dx=shz_fmaf(c.x-b.x-dx,fraction,dx);
            dz=shz_fmaf(c.z-b.z-dz,fraction,dz);
        }
        shz_xmtrx_translate(f->ship.position.x,map_places[0].position[1],f->ship.position.z);
        shz_xmtrx_rotate_xyz(0,shz_atan2f(dx,dz),0);
        shz_xmtrx_store_4x4(&camera.matrix);stone_frustum(&camera,&frustum);
        map_model_draw(f->side?64:61,0,0,0,alpha,&frustum);
    }
    shz_xmtrx_load_4x4(&saved);
}
static void map_draw_leader(void) {
    if(map_leader_card==CARD_NONE||map_leader_model_resident)return;
    const campaign_map_t *m=campaign_map_state();
    stone_camera_t camera;map_camera(&camera);shz_mat4x4_t saved;
    shz_xmtrx_store_4x4(&saved);shz_xmtrx_load_4x4(&camera.matrix);
    shz_vec4_t p=shz_xmtrx_transform_vec4(shz_vec4_init(m->flow.leader.x,8.65f,m->flow.leader.z,1));
    shz_xmtrx_load_4x4(&saved);
    if(p.z<1 || !isfinite(p.z))return;
    float x=320+800*p.x/p.z,y=(224-752*p.y/p.z)*(480.0f/448);
    if(x<-48 || x>688 || y<-48 || y>528)return;
    /* Native map badge uses the selected leader's existing artwork until
     * its animated 3D model provider is admitted. */
    uint32_t alpha=(m->flow.leader_alpha*255/128)<<24;
    rect(x-22,y-37,44,36,alpha|0xd8b052);
    quad(&map_leader_header,x-20,y-35,40,32,0,0,1,1,alpha|0xffffff);
}
static void map_draw_help(unsigned step,unsigned pick) {
    static const char *const topics[]={
        "Duel Basics","Duel Victory Conditions","Duel Rules and Details",
        "Duel Technique","Duel-related Functions",
    };
    const float scale=480.0f/448;
    float y=(512-64*(int)step)*scale;
    rect(128,y+80*scale,384,256*scale,0xed101d2a);
    rect(128,y+80*scale,384,2,0xffd8b052);
    font_text("HELP",296,y+102*scale,0xffffffff);
    for(unsigned i=0;i<sizeof(topics)/sizeof(*topics);++i) {
        float row=y+(144+36*i)*scale;
        if(i==pick)rect(160,row,320,26*scale,0xcc805d31);
        font_text(topics[i],176,row+2*scale,i==pick?0xffffffff:0xff9da6b5);
    }
}
static void map_vmu_icon(float x,float y) {
    rect(x+2,y,12,2,0xffe8e9e1);
    rect(x,y+2,16,20,0xffe8e9e1);
    rect(x+2,y+22,12,2,0xffb8c6c6);
    rect(x+2,y+4,12,9,0xff385254);
    rect(x+3,y+5,10,7,0xff9dbeaa);
    rect(x+4,y+17,6,2,0xff52666a);
    rect(x+6,y+15,2,6,0xff52666a);
    rect(x+11,y+16,2,2,0xff53798c);
    rect(x+12,y+19,2,2,0xff53798c);
}
static void map_hud_sprite(unsigned tile,float x,float y,float grow) {
    const float scale=480.0f/448,u=tile*32;
    quad(&map_hud_header,x-grow,(y-grow)*scale,32+2*grow,(32+2*grow)*scale,
         (u+.5f)/256,.5f/32,(u+31.5f)/256,31.5f/32,0xffffffff);
}
static void map_player_sprite(const int16_t *item,float dx) {
    ui_sprite(item[4],item[0]+dx,item[1],item[2]-item[0],item[3]-item[1]);
}
static void map_draw_player(const campaign_map_t *m) {
    unsigned style=m->faction;
    for(unsigned i=0;i<3;++i) {
        const int16_t *box=map_player_windows[i];
        ui_window(box[4],box[0],box[1],box[2],box[3],style,112);
    }
    const int16_t *track=map_player_rose_track[0];
    ui_window(track[4],track[0],track[1],track[2],track[3],style,112);
    map_player_sprite(map_player_badges[style],0);
    for(unsigned i=0;i<4;++i)map_player_sprite(map_player_fields[i],0);
    int deck=SzData_GetCurrentDeck(0);
    if(deck<0||deck>=3)return;
    map_player_sprite(map_player_decks[deck],0);
    int leader=SzData_GetLeader(0,deck),rank=SzData_GetRank(0,leader);
    if(rank>=1&&rank<=12) {
        map_player_sprite(map_player_ranks[(rank-1)/3],0);
        unsigned stars=(rank-1)%3+1;
        for(unsigned i=0;i<stars;++i)map_player_sprite(map_player_rank_stars[stars==1?2:i],0);
    }
    dialogue_profile_label(54,348,180,22);
    if(leader>=0&&leader<CARD_COUNT&&leader!=CARD_REJECTED)
        font_text_scaled(campaign_card_names[leader],132,402*(480.0f/448),.83f,0xffffffff);
    unsigned roses=__builtin_popcount(m->flow.defeated&(m->faction?CAMPAIGN_YORK_DUELS&~8u:CAMPAIGN_LANCASTER_DUELS&~(1u<<3)));
    for(unsigned row=0;row<2;++row)
        for(unsigned i=0,count=row==style?roses:8;i<count&&i<8;++i)map_player_sprite(map_player_roses[row],i*16);
    const unsigned values[]={(unsigned)SzData_GetDeckCost(0,deck),m->wins,m->losses};
    for(unsigned i=0;i<3;++i) {
        char digits[8];snprintf(digits,sizeof(digits),"%4u",values[i]);
        dialogue_window_text(digits,157+i*96,384,1);
    }
    dialogue_window_text("WHITE",411,375,1);
    dialogue_window_text("RED",463,375,1);
}
static void map_draw_save(campaign_save_status_t status,unsigned style) {
    rect(0,0,640,480,0x80000000);
    ui_window(0,122,142,518,295,style,128);
    ui_window(2,150,128,302,162,style,128);
    dialogue_window_text("SAVE GAME",170,137,2);
    map_vmu_icon(151,190);
    if(status==CAMPAIGN_SAVE_CONFIRM)
        dialogue_window_text("SAVE PROGRESS TO VMU?",190,190,1);
    else dialogue_window_text(campaign_save_message(status),190,190,1);
    if(status==CAMPAIGN_SAVE_PENDING)return;
    dialogue_name_glyph(MAPLE_BUTTON_CODE_FIRST,182,250,0xffffffff);
    dialogue_window_text(status==CAMPAIGN_SAVE_CONFIRM?"SAVE":"CONTINUE",211,257,1);
    if(status==CAMPAIGN_SAVE_CONFIRM) {
        dialogue_name_glyph(MAPLE_BUTTON_CODE_FIRST+1,359,250,0xffffffff);
        dialogue_window_text("CANCEL",388,257,1);
    }
}
static void map_draw_hud(const campaign_map_t *m) {
    const float scale=480.0f/448;
    static const char *const labels[]={"Deck","Save","Options","Help"};
    static const unsigned tiles[]={0,0,1,2};
    rect(531,331*scale,89,100*scale,0xaa10101a);
    if(m->hover_icon!=MAP_NO_ICON)
        font_text(labels[m->hover_icon],535,331*scale,0xffffffff);
    for(unsigned i=0;i<4;++i) {
        float x=map_hud_positions[i][0],y=map_hud_positions[i][1];
        float grow=m->hover_icon==i?4:0;
        if(i==MAP_SAVE) {
            rect(x-grow,(y-grow)*scale,32+2*grow,(32+2*grow)*scale,0xffb89158);
            rect(x+1-grow,(y+1-grow)*scale,30+2*grow,(30+2*grow)*scale,0xff302945);
            map_vmu_icon(x+8,(y+5)*scale);
        } else map_hud_sprite(tiles[i],x,y,grow);
    }
    if(m->panel==MAP_NO_ICON) {
        float x,y;campaign_map_cursor_position(&x,&y);
        map_hud_sprite(m->hover_place>=0?4:3,x,y,0);
    }
}
static void map_draw_settings(const campaign_map_t *m) {
    const float y=(8-(int)m->panel_step)*64+155;
    rect(72,y,496,170,0xed101d2a);
    rect(72,y,496,2,0xffd8b052);
    font_text("OPTIONS",278,y+12,0xffffffff);
    static const char *const names[]={"Monster Battle","Sound"};
    static const char *const left[]={"Display","Stereo"},*const right[]={"Abbreviate","Mono"};
    for(unsigned i=0;i<2;++i) {
        float row=y+58+i*38;
        bool on=m->option_bits&(2u<<i);
        if(m->panel_pick==i)rect(88,row,464,28,0x66805d31);
        font_text(names[i],96,row+2,0xffffffff);
        font_text(left[i],310,row+2,on?0xffffffff:0xff8093a4);
        font_text(right[i],420,row+2,on?0xff8093a4:0xffffffff);
    }
}
static const char *map_deck_name(unsigned card) {
    return card<CARD_COUNT&&card!=CARD_REJECTED?campaign_card_names[card]:"None";
}
static void map_deck_label(const char *name,float x,float y,float width,uint32_t color) {
    float length=strlen(name)*BFONT_THIN_WIDTH;
    float scale=length*.85f>width?width/length:.85f;
    font_text_scaled(name,x,y,scale,color);
}
static void map_deck_frame(unsigned kind,float x,float y,float w,float h,unsigned style) {
    const float sy=480.0f/448;
    if(map_resident)ui_window(kind,x,y,x+w,y+h,style,116);
    else {
        rect(x,y*sy,w,h*sy,style?0xff15414c:0xff462034);
        rect(x,y*sy,w,2,0xffa18657);
    }
}
static void map_deck_card_row(unsigned card,float x,float y,bool selected,bool leader,bool trunk) {
    const float sy=480.0f/448;
    const CardConstInfo *data=card<CARD_COUNT&&card!=CARD_REJECTED?SzDuel_GetCardConstInfo(card):NULL;
    unsigned type=data?data->kind>>5:0;
    unsigned style=selected?5:type?0:1;
    map_deck_frame(0,x,y,304,54,style);
    if(!data)return;
    unsigned chars=0xffffff;
    if(trunk&&SzData_GetBagCount(0,card,3)<=0)chars=0xb1b1bc;
    char label[64];
    snprintf(label,sizeof(label),"%03u",card);
    map_deck_label(label,x+8,(y+4)*sy,38,0xff000000|chars);
    if(!type) {
        snprintf(label,sizeof(label),"Rank %d",(int)SzData_GetRank(0,card));
        map_deck_label(label,x+8,(y+23)*sy,63,0xffc8b889);
    }
    map_deck_frame(9,x+72,y+3,176,31,style);
    map_deck_label(map_deck_name(card),x+76,(y+7)*sy,168,0xff000000|chars);
    if(leader)map_deck_label("DECK LEADER",x+76,(y+33)*sy,168,0xffffd77a);
    else {
        if(!type) {
            snprintf(label,sizeof(label),"%4u",data->apWithFlags&8191);
            map_deck_label(label,x+258,(y+4)*sy,42,0xff000000|chars);
            snprintf(label,sizeof(label),"%4u",data->dpWithFlags&8191);
            map_deck_label(label,x+258,(y+19)*sy,42,0xff000000|chars);
        }
        snprintf(label,sizeof(label),"%s   LV %u   %d/%d",type==0?"MONSTER":type==1?"SPELL":"TRAP",
                 data->lvAttr>>4,(int)SzData_GetBagCount(0,card,3),(int)SzData_GetBagCount(0,card,-1));
        map_deck_label(label,x+76,(y+34)*sy,222,0xff000000|chars);
    }
}
static void map_draw_deck(unsigned step) {
    const campaign_deck_t *deck=campaign_deck_state();
    if(deck->view_card!=CARD_NONE) {
        char detail[96];
        map_deck_label(map_deck_name(deck->view_card),24,24,592,0xfff6dfa5);
        const CardConstInfo *info=SzDuel_GetCardConstInfo(deck->view_card);
        if(info&&(info->kind>>5)==0) {
            snprintf(detail,sizeof(detail),"ATK %u   DEF %u   Rank %d",info->apWithFlags&8191,
                     info->dpWithFlags&8191,(int)SzData_GetRank(0,deck->view_card));
            map_deck_label(detail,24,386,592,0xffffffff);
            if(!deck_model_resident)map_deck_label("Model unavailable",24,350,592,0xffb7ccd9);
        } else map_deck_label("Spell, Trap or Ritual card",24,386,592,0xffffffff);
        map_deck_label(deck_model_resident?"Left/Right Rotate   B Return":"B Return",24,440,592,0xffb7ccd9);
        return;
    }
    const float sy=480.0f/448,top=(8-(int)step)*56;
    int active=SzData_GetCurrentDeck(0),leader=SzData_GetLeader(0,deck->slot);
    char label[96];
    ui_gradient(0,top,640,top+448,0xff172836,0xff0b101b);
    map_deck_frame(2,224,top+16,192,32,1);
    /* lSzDuel_DrawBuildDeck_Title_Pipe reads BUILD DECK at 0x2bef82. */
    map_deck_label("BUILD DECK",242,(top+21)*sy,169,0xfff6dfa5);
    snprintf(label,sizeof(label),"Deck %u%s   %u/40   DC %d",deck->slot+1,
             deck->slot==(unsigned)active?" (SET)":"",deck->count[1],(int)SzData_GetDeckCost(0,deck->slot));
    map_deck_label(label,224,(top+51)*sy,370,0xffe7d4a0);
    for(unsigned column=0;column<2;++column) {
        float x=column?328:8;
        bool focused=deck->column==column;
        unsigned count=deck->count[column]+column, cursor=deck->cursor[column]+column;
        unsigned first=cursor/CAMPAIGN_DECK_ROWS*CAMPAIGN_DECK_ROWS;
        if(column&&deck->cursor[column]<CAMPAIGN_DECK_ROWS)first=0;
        if(column&&cursor>=first+CAMPAIGN_DECK_ROWS)first=cursor-CAMPAIGN_DECK_ROWS+1;
        map_deck_frame(2,x+8,top+69,192,34,focused?5:1);
        snprintf(label,sizeof(label),"%s   %u/%u",column?"DECK":"CHEST",
                 deck->count[column]?deck->cursor[column]+1:0,deck->count[column]);
        map_deck_label(label,x+19,(top+77)*sy,192,0xffffffff);
        for(unsigned row=0;row<CAMPAIGN_DECK_ROWS;++row) {
            unsigned index=first+row;
            bool leader_row=column&&index==0;
            int card=index>=count?CARD_NONE:leader_row?leader:column?
                SzData_GetCardNo(0,deck->slot,deck->deck_entries[index-1]):deck->trunk[index];
            map_deck_card_row(card,x,top+112+row*54,focused&&cursor==index,leader_row,!column);
        }
    }
    map_deck_frame(0,16,top+384,608,62,1);
    if(deck->notice)map_deck_label(deck->notice,24,(top+386)*sy,592,0xfff6dfa5);
    map_deck_label("Left/Right Chest or Deck    X/Y Deck Slot    B Return",24,(top+404)*sy,592,0xffb7ccd9);
    map_deck_label(deck->column?"A Remove   Start Use Deck   L View Card":"A Add   Start Assign Leader   L View Card   R Reincarnate",
                   24,(top+422)*sy,592,0xffffffff);
    if(!deck->notice&&!deck->column) {
        snprintf(label,sizeof(label),"Reincarnation %u/5",campaign_deck_reincarnation_count());
        map_deck_label(label,24,(top+386)*sy,592,0xfff6dfa5);
    }
    if(deck->reincarnate_confirm||deck->reincarnate_result) {
        rect(0,0,640,480,0x98000000);
        rect(84,132,472,213,0xff1d2e42);
        font_text("REINCARNATION",108,151,0xfff6dfa5);
        if(deck->reincarnate_result) {
            for(unsigned i=0;i<3;++i)map_deck_label(map_deck_name(deck->reincarnated[i]),110,191+i*29,412,0xffffffff);
            map_deck_label("A Continue",110,306,412,0xfff6dfa5);
        } else {
            map_deck_label(map_deck_name(deck->trunk[deck->cursor[0]]),110,198,412,0xffffffff);
            map_deck_label("Exchange this card for three others?",110,234,412,0xffffffff);
            map_deck_label("A Exchange   B Cancel",110,293,412,0xfff6dfa5);
        }
    }
}
static void map_draw_brest(unsigned pan) {
    assert(map_brest_resident);
    float x=-(float)pan;
    for(unsigned i=0;i<MAP_BREST_TEXTURE_COUNT;++i) {
        unsigned width=map_brest_assets[i].width;
        if(x<640&&x+width>0)quad(&map_brest_headers[i],x,0,width,480,0,0,1,448.0f/512.0f,0xffffffff);
        x+=width;
    }
}
static void map_brest_speakers(const dialogue_state_t *w) {
    const int16_t *name=dialogue_ui_windows[0],*portrait=dialogue_ui_windows[1];
    const float sy=480.0f/448;
    for(unsigned side=0;side<2;++side) {
        unsigned slide=w->duelistSlide[side];
        if(!slide)continue;
        float remain=1-slide/1024.0f;
        float name_x=side?144+640*remain:-640*remain;
        float name_y=side?304:0;
        float face_x=portrait[0]-(side?480:0);
        float face_y=portrait[1]+(side?320+256*remain:-256*remain);
        ui_decor(0,name_x,name_y);
        ui_window(name[4],name[0]+name_x,name[1]+name_y,name[2]+name_x,name[3]+name_y,0,128);
        unsigned first=brest_faces[side][0];
        for(unsigned part=0;part<brest_faces[side][1];++part) {
            const uint16_t *group=brest_face_parts[first+part];
            unsigned frame=0,age=w->frame%120;
            if(part==1&&group[1]>1&&age>=116)frame=1+(age-116)%((unsigned)group[1]-1);
            if(part>=2&&w->talkSpeaker==(int)(3-side)&&w->talkStep>=3&&w->talkStep<=4)
                frame=(w->frame/5)%group[1];
            const dialogue_face_frame_t *f=&brest_face_frames[group[0]+frame];
            quad(&map_brest_headers[MAP_BREST_TEXTURE_COUNT+side],face_x+f->x,(face_y+f->y)*sy,
                 f->right-f->left,(f->bottom-f->top)*sy,
                 f->left/256.0f,f->top/256.0f,f->right/256.0f,f->bottom/256.0f,0xffffffff);
        }
        ui_window(portrait[4],face_x,face_y,face_x+128,face_y+128,0,0);
        if(side) {
            ui_decor(1,-480,face_y-136);ui_decor(2,-480,face_y-136);ui_decor(3,-480,face_y-144);
            dialogue_message(DIALOGUE_SPEAKER_INDEX,name_x+53,325,false,324);
        } else {
            ui_decor(5,0,face_y);ui_decor(6,0,face_y);ui_decor(7,0,face_y);
            dialogue_name_label(19,name_x+53,21,324,22);
        }
    }
}
static void map_draw_story_picture(const campaign_map_t *m) {
    float sy=480.0f/448;
    unsigned scene=m->flow.scene,ticks=m->story_ticks;
    const dialogue_state_t *w=dialogue_state();
    rect(0,0,640,480,0xff000000);
    for(unsigned i=0;i<map_story_count;++i) {
        const map_story_tile_t *tile=&map_story_tiles[map_story_start+i];
        float x=tile->x,y=0;
        if(scene==11122||scene==11142) {
            unsigned advance=ticks*4;
            unsigned end=scene==11122?368:344;
            y=(float)(advance<end?advance:end)-(scene==11122?448:384)+tile->picture*384;
        } else if(scene==11144) {
            unsigned picture=w->scene==scene&&w->talkPage>=3?1:0;
            if(tile->picture!=picture)continue;
        } else if(scene==11182) {
            unsigned pan=ticks*2;
            if(pan>192)pan=192;
            if(w->scene==scene&&w->talkPage>=4)pan=384;
            x+=(tile->picture&1)*512; x-=pan;
            y=(tile->picture/2)*384-384+pan*.5f+64;
        }
        quad(&map_story_headers[i],x,y*sy,tile->asset.width,tile->height*sy,0,0,1,
             (float)tile->height/tile->asset.height,0xffffffff);
    }
}
static void map_draw_event(const campaign_map_t *m) {
    const dialogue_state_t *w=dialogue_state();
    if(!m->story_started||w->phase!=DIALOGUE_TALK||w->scene!=m->flow.scene)return;
    unsigned speaker=dialogue_map_speaker();
    const char *name=speaker==215?"Yugi":speaker>=197?campaign_duelist_name(speaker-196):NULL;
    float y=map_story_count?341:334;
    rect(56,y,528,119,0xe8182838);
    if(name)font_text_scaled(name,75,y+5,.8f,0xffffd060);
    dialogue_message(dialogue_message_index(),72,(y+27)*(448.0f/480),true,488);
    if(w->talkStep==4)dialogue_name_glyph(MAPLE_BUTTON_CODE_FIRST,554,410,maple_confirm_pulse(w->frame));
}
static bool map_challenge(const campaign_flow_t *f) {
    return f->phase==CAMPAIGN_FLOW_EVENT&&
        (f->scene==CAMPAIGN_OPPONENT_CHALLENGE_BASE+f->to||f->scene==CAMPAIGN_RICHARD_CHALLENGE||
         f->scene==CAMPAIGN_SETO_CHALLENGE||f->scene==CAMPAIGN_MANAWYDDAN_CHALLENGE||
         f->scene==CAMPAIGN_YORK_BOARDING||f->scene==CAMPAIGN_YORK_AT_SEA);
}
static unsigned map_opponent_stage(void) {
    const campaign_map_t *m=campaign_map_state();
    const campaign_flow_t *f=&m->flow;
    if(f->phase==CAMPAIGN_FLOW_EVENT&&
       (f->scene==CAMPAIGN_YORK_BOARDING||f->scene==CAMPAIGN_YORK_AT_SEA))
        return campaign_duelist_stage(1,CAMPAIGN_YORK_MAKO,f->defeated);
    unsigned arena;
    if(map_challenge(f)||f->phase==CAMPAIGN_FLOW_RESULT||f->phase==CAMPAIGN_FLOW_LEADER_TRAVEL)arena=f->to;
    else if(f->phase==CAMPAIGN_FLOW_ROUTE_READY&&(m->hover_place>=0||m->window))arena=m->focus;
    else return 0;
    return campaign_duelist_stage(f->side,arena,f->defeated);
}
static void map_draw_opponent(const campaign_map_t *m,unsigned stage) {
    if(!stage)return;
    const campaign_flow_t *f=&m->flow;
    bool challenge=map_challenge(f),result=f->phase==CAMPAIGN_FLOW_RESULT;
    unsigned window=m->window;
    if(challenge)window=m->story_ticks>=13?256:m->story_ticks*20;
    if(!window)return;
    float y=(int)window-256;
    unsigned style=f->side?0:1;
    ui_decor(style?4:0,0,y);
    for(unsigned i=0;i<4;++i) {
        if(i==1)continue;
        const int16_t *box=map_opponent_windows[i];
        ui_window(box[4],box[0],box[1]+y,box[2],box[3]+y,style,i==3?0:104);
    }
    if(stage==map_opponent_loaded) {
        const int16_t *box=map_opponent_windows[3];
        quad(&map_opponent_header,box[0],y*(480.0f/448),128,128*(480.0f/448),0,0,1,1,0xffffffff);
    }
    dialogue_name_label(stage,53,y+21,324,22);
    ui_sprite(map_cost_item[4],map_cost_item[0],y+map_cost_item[1],
              map_cost_item[2]-map_cost_item[0],map_cost_item[3]-map_cost_item[1]);
    char cost[8];snprintf(cost,sizeof(cost),"%4u",map_opponent_faces[stage].cost);
    dialogue_window_text(cost,410,y+26,1);
    const dialogue_state_t *w=dialogue_state();
    if(((challenge&&m->story_started)||(result&&m->result_started))&&w->phase==DIALOGUE_TALK) {
        ui_window(0,48,y+47,480,y+124,style,100);
        dialogue_message(dialogue_message_index(),58,y+51,true,412);
        if(w->talkStep==4)dialogue_name_glyph(MAPLE_BUTTON_CODE_FIRST,449,y+103,maple_confirm_pulse(w->frame));
    }
}
static void map_draw_overlay(void) {
    const campaign_map_t *m=campaign_map_state();char info[80];
    if(m->campaign) {
        const campaign_flow_t *f=&m->flow;
        if(f->phase==CAMPAIGN_FLOW_END_MOVIE) {lancaster_ending_draw();return;}
        bool result=f->phase==CAMPAIGN_FLOW_RESULT;
        if(map_brest_resident&&f->phase>=CAMPAIGN_FLOW_BREST_PAN&&f->phase<=CAMPAIGN_FLOW_BREST_EXIT)map_draw_brest(f->picture_pan);
        else if(f->phase==CAMPAIGN_FLOW_EVENT&&map_story_count)map_draw_story_picture(m);
        else if(f->leader_alpha)map_draw_leader();
        if(m->flow.phase==CAMPAIGN_FLOW_ENCOUNTER_READY) {
            if(m->duel_unavailable) {
                rect(88,148,464,184,0xef102030);rect(88,148,464,3,0xffd8b052);
                font_text("DUEL PREPARATION",120,174,0xffffd060);
                font_text_scaled("ACTIVE DECK NEEDS 40 CARDS AND A LEADER",112,226,.78f,0xffffffff);
                font_text("B RETURN TO MAP",120,286,0xffffffff);
            }
        }
        float bar=(float)(int)(m->cinema[0]+m->cinema[1]+m->cinema[2])*(480.0f/448);
        if(bar>240)bar=240;
        if(bar) {rect(0,0,640,bar,0xff000000);rect(0,480-bar,640,bar,0xff000000);}
        const dialogue_state_t *w=dialogue_state();
        map_draw_opponent(m,map_opponent_stage());
        if(f->side&&m->focus==CAMPAIGN_YORK_DOCK&&m->window&&
           (f->phase==CAMPAIGN_FLOW_ROUTE_READY||f->phase==CAMPAIGN_FLOW_LEADER_TRAVEL)) {
            float y=(int)m->window-256;
            ui_window(0,48,y+20,480,y+60,0,104);
            dialogue_message(DIALOGUE_YORK_DOCK_INDEX,58,y+28,false,382);
            dialogue_name_glyph(MAPLE_BUTTON_CODE_FIRST,449,y+30,0xffffffff);
        }
        if(result&&m->result_rose_ticks) {
            unsigned width=dialogue_messages[DIALOGUE_ROSE_RESULT_INDEX].width;
            float x=320-width*.5f;
            rect(x-8,240,width+16,36,0xe8182838);
            dialogue_message(DIALOGUE_ROSE_RESULT_INDEX,x,228,false,464);
        }
        if(f->phase==CAMPAIGN_FLOW_BREST_WAIT)
            dialogue_name_glyph(MAPLE_BUTTON_CODE_FIRST,600,408,maple_confirm_pulse(m->frame));
        if(!f->side&&w->phase==DIALOGUE_TALK&&(w->scene==100||w->scene==11020)) {
            bool upper=w->talkSpeaker==3;
            if(w->talkStep>=3&&w->talkStep<=11)
                dialogue_message(dialogue_message_index(),upper?24:160,upper?48:352,true,464);
            if(w->scene==11020&&map_brest_resident)map_brest_speakers(w);
            if(w->scene==11020&&w->talkStep==4)
                dialogue_name_glyph(MAPLE_BUTTON_CODE_FIRST,upper?460:600,upper?104:408,maple_confirm_pulse(w->frame));
        }
        if(f->phase==CAMPAIGN_FLOW_EVENT&&!map_challenge(f))map_draw_event(m);
        if(f->phase==CAMPAIGN_FLOW_END_SAVE) {
            rect(82,152,476,164,0xf0182838);
            font_text("SAVE YOUR CAMPAIGN?",105,175,0xffffd060);
            if(m->final_save_accepted)font_text(campaign_save_message(m->save_status),105,214,0xffffffff);
            font_text(m->save_status==CAMPAIGN_SAVE_OK?"A CONTINUE":"A SAVE",105,270,0xffffffff);
            font_text("B SKIP",400,270,0xffffffff);
        }
        if(m->cover)rect(0,0,640,480,(m->cover*255u/128)<<24);
        else if(m->flow.phase==CAMPAIGN_FLOW_ROUTE_READY) {
            map_draw_player(m);
            map_draw_hud(m);
            if(m->panel==MAP_HELP)map_draw_help(m->panel_step,m->panel_pick);
            else if(m->panel==MAP_DECK)map_draw_deck(m->panel_step);
            else if(m->panel!=MAP_NO_ICON)map_draw_settings(m);
            if(m->save_status!=CAMPAIGN_SAVE_IDLE)map_draw_save(m->save_status,f->side);
        }
        return;
    }
    rect(0,0,640,56,0xc0000000);rect(0,412,640,68,0xd8000000);
    snprintf(info,sizeof(info),"%s MAP EXPLORATION",m->faction?"YORK":"LANCASTER");font_text(info,16,12,0xffffffff);
    snprintf(info,sizeof(info),"FOCUS %02u  ZOOM %u",m->focus,m->zoom);font_text(info,16,420,0xffffd060);
    font_text("D-PAD PAN  X/Y ZOOM  A FOCUS  B RETURN",16,450,0xffffffff);
    rect(315,239,10,2,0xffffd060);rect(319,235,2,10,0xffffd060);
    if(m->cover)rect(0,0,640,480,(m->cover*255u/128)<<24);
}
