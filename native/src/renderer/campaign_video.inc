/* Included by the native PVR presenter to share checked direct texture I/O. */
typedef struct { float x,y,z,nx,ny,nz,u,v; } stone_vertex_t;
typedef struct { float x,y,z,u,v; uint32_t color; } projected_vertex_t;
#include "stone_projection.h"
static stone_vertex_t *stone_vertices;
static const uint16_t *stone_indices;
static stone_projection_t *stone_projected;
static const stone_vertex_t *stone_vertex_at(unsigned corner) {return stone_vertices+stone_indices[corner];}
static bool campaign_transform_selftest(void);
static bool campaign_renderer_selftest(void);
static pvr_mem_reservation_t campaign_reservation;
static pvr_txr_surface_t campaign_surfaces[CAMPAIGN_TEXTURE_COUNT];
static pvr_poly_hdr_t campaign_headers[CAMPAIGN_TEXTURE_COUNT];
static bool campaign_renderer_init(void) {
    size_t offsets[CAMPAIGN_TEXTURE_COUNT],bytes;
    for(unsigned i=0;i<CAMPAIGN_TEXTURE_COUNT;++i) {
        const campaign_asset_t *a=&campaign_assets[i];
        if(pvr_txr_surface_init(&campaign_surfaces[i],a->width,a->height,PVR_TXR_SURFACE_PAL8BPP,PVR_TXR_SURFACE_TWIDDLED,false)<0
           || campaign_surfaces[i].byte_size!=a->bytes)return false;
    }
    if(pvr_txr_surface_plan_reservation(campaign_surfaces,CAMPAIGN_TEXTURE_COUNT,32,offsets,&bytes)<0
       || pvr_mem_reservation_alloc(&campaign_reservation,bytes)<0)return false;
    for(unsigned i=0;i<CAMPAIGN_TEXTURE_COUNT;++i) {
        const campaign_asset_t *a=&campaign_assets[i];
        if(pvr_txr_surface_bind_reservation(&campaign_surfaces[i],&campaign_reservation,offsets[i])<0
           || !load_direct(a->path,a->bytes,a->crc,campaign_surfaces[i].vram))return false;
        pvr_poly_cxt_t context;
        pvr_poly_cxt_txr(&context,i==C400_TEXTURE_INDEX?PVR_LIST_TR_POLY:PVR_LIST_PT_POLY,
                        pvr_txr_surface_pvr_format(&campaign_surfaces[i])|(i==C400_TEXTURE_INDEX?PVR_TXRFMT_8BPP_PAL(3):0),
                        a->width,a->height,campaign_surfaces[i].vram,PVR_FILTER_BILINEAR);
        context.gen.culling=PVR_CULLING_NONE;
        if(i==C400_TEXTURE_INDEX)context.depth.write=PVR_DEPTHWRITE_DISABLE;
        pvr_poly_compile(&campaign_headers[i],&context);
    }
    /* Title has retired and released bank 0 before campaign admission. */
    if(pvr_set_pal_entries(0,campaign_palette,256)<0 || pvr_set_pal_entries(768,c400_palette,256)<0)return false;
    size_t size=CAMPAIGN_GEOMETRY_BYTES;
    stone_vertices=malloc(size);
    FILE *f=fopen("/cd/ASSETS/STONE.BIN","rb");
    if(!stone_vertices || !f) {if(f)fclose(f);return false;}
    bool ok=renderer_read(f,stone_vertices,size);
    fclose(f);
    if(!ok || crc32_ram(stone_vertices,size)!=CAMPAIGN_VERTEX_CRC)return false;
    stone_indices=(const void *)(stone_vertices+CAMPAIGN_UNIQUE_VERTEX_COUNT);
    for(unsigned i=0;i<CAMPAIGN_VERTEX_COUNT;++i)if(stone_indices[i]>=CAMPAIGN_UNIQUE_VERTEX_COUNT)return false;
    stone_projected=calloc(CAMPAIGN_UNIQUE_VERTEX_COUNT,sizeof(*stone_projected));
    if(!stone_projected)return false;
    printf("DOTR STONE INDEXED corners=%u unique=%u geometry_bytes=%u projection_bytes=%lu\n",
        CAMPAIGN_VERTEX_COUNT,CAMPAIGN_UNIQUE_VERTEX_COUNT,CAMPAIGN_GEOMETRY_BYTES,
        (unsigned long)(CAMPAIGN_UNIQUE_VERTEX_COUNT*sizeof(*stone_projected)));
    if(!campaign_transform_selftest() || !campaign_renderer_selftest())return false;
    campaign_resident=true;
    printf("DOTR CAMPAIGN READY vertices=%u strips=%u geometry_bytes=%lu texture_bytes=%lu free_vram=%lu\n",
           CAMPAIGN_VERTEX_COUNT,CAMPAIGN_STRIP_COUNT,(unsigned long)size,(unsigned long)bytes,(unsigned long)pvr_mem_available());
    return true;
}
static void campaign_renderer_release(void) {
    release_surfaces("campaign",campaign_surfaces,CAMPAIGN_TEXTURE_COUNT,&campaign_reservation);
    memset(campaign_headers,0,sizeof(campaign_headers));
    free(stone_vertices);stone_vertices=NULL;stone_indices=NULL;
    free(stone_projected);stone_projected=NULL;campaign_resident=false;
}
/* Reuse the original 8 KiB submission scratch across adjacent short strips.
 * EOL still terminates each strip; material changes flush before the header.
 * pvr_prim consumes this storage synchronously through the KOS SQ path. */
static pvr_vertex_t stone_packets[256] __attribute__((aligned(32)));
static unsigned stone_packet_count,stone_packet_submissions;
static bool stone_batch_active;
static void stone_flush(void) {
    if(!stone_packet_count)return;
    assert(pvr_prim(stone_packets,stone_packet_count*sizeof(*stone_packets))==0);
    stone_packet_count=0;++stone_packet_submissions;
}
static void stone_submit(const projected_vertex_t *p,unsigned count) {
    assert(count<=256);
    if(count>256-stone_packet_count)stone_flush();
    for(unsigned i=0;i<count;++i) {
        pvr_vertex_t *v=&stone_packets[stone_packet_count+i];
        float q=1.0f/p[i].z;
        v->flags=i+1==count?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX;
        v->x=320+800*p[i].x*q;v->y=(224-800*0.94f*p[i].y*q)*(480.0f/448);
        v->z=q;v->u=p[i].u;v->v=p[i].v;v->argb=p[i].color;v->oargb=0;
    }
    stone_packet_count+=count;
    /* Map and C401 also use this projection helper. Their header/list
     * transitions retain the previous immediate-submission contract. */
    if(!stone_batch_active)stone_flush();
}
/* Camera projection is shared by exact full vertices. Near-plane crossings
 * still use camera-space clipping below; shared map/C401 callers stay immediate. */
static void stone_submit_indexed(unsigned first,unsigned count,const projected_vertex_t *shade) {
    assert(stone_batch_active&&count<=256);
    if(count>256-stone_packet_count)stone_flush();
    for(unsigned i=0;i<count;++i) {
        unsigned id=stone_indices[first+i];
        const stone_projection_t *p=stone_projected+id;
        const stone_vertex_t *source=stone_vertices+id;
        pvr_vertex_t *v=&stone_packets[stone_packet_count+i];
        *v=(pvr_vertex_t){.flags=i+1==count?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
            .x=p->x,.y=p->y,.z=p->q,.u=source->u,.v=source->v,
            .argb=shade?shade[i].color:0xffffffff,.oargb=0};
    }
    stone_packet_count+=count;
}
static uint32_t stone_color_lerp(uint32_t a,uint32_t b,float t) {
    uint32_t color=0;
    for(unsigned shift=0;shift<32;shift+=8) {
        float x=(a>>shift)&255,y=(b>>shift)&255;
        color|=(uint32_t)(x+t*(y-x)+0.5f)<<shift;
    }
    return color;
}
static void clipped_triangle(projected_vertex_t p[3]) {
    projected_vertex_t out[4];unsigned n=0;
    for(unsigned i=0;i<3;++i) {
        projected_vertex_t a=p[i],b=p[(i+1)%3];bool ia=a.z>=1,ib=b.z>=1;
        if(ia)out[n++]=a;
        if(ia!=ib) {
            float t=(1-a.z)/(b.z-a.z);
            out[n++]=(projected_vertex_t){a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),1,a.u+t*(b.u-a.u),a.v+t*(b.v-a.v),stone_color_lerp(a.color,b.color,t)};
        }
    }
    if(n==3)stone_submit(out,3);
    else if(n==4) {
        projected_vertex_t q[3]={out[0],out[1],out[2]};stone_submit(q,3);
        q[1]=out[2];q[2]=out[3];stone_submit(q,3);
    }
}
typedef struct {
    float eye_y,eye_z,fy,fz,c,sn;
    shz_mat4x4_t matrix;
} stone_camera_t;
static void stone_camera_prepare(stone_camera_t *camera,int mode,int zoom,unsigned spin) {
    float eye_y=mode==1?20+1700*zoom/4096.0f:0;
    float eye_z=mode==1?1:512;
    float target_y=mode==1?0:20.2f+(mode==3?512:768)*zoom/4096.0f;
    float fy=target_y-eye_y,fz=-eye_z,len=shz_sqrtf(fy*fy+fz*fz);
    fy/=len;fz/=len;
    shz_sincos_t rotation=shz_sincosu16(mode==1?(uint16_t)spin:0);
    float c=rotation.cos,sn=rotation.sin;
    camera->eye_y=eye_y;camera->eye_z=eye_z;camera->fy=fy;camera->fz=fz;camera->c=c;camera->sn=sn;
    camera->matrix.col[0]=shz_vec4_init(c,-fy*sn,-fz*sn,0);
    camera->matrix.col[1]=shz_vec4_init(0,-fz,fy,0);
    camera->matrix.col[2]=shz_vec4_init(sn,fy*c,fz*c,0);
    camera->matrix.col[3]=shz_vec4_init(0,fz*eye_y-fy*eye_z,-fy*eye_y-fz*eye_z,1);
}
/* The retail speaker pan moves the camera target horizontally, not the mesh.
 * Keep this separate from the fixed-camera transform parity tests. */
static void stone_camera_speaker(stone_camera_t *camera,int zoom,int mode,int picture_zoom) {
    float fx=-64*picture_zoom/100.0f;
    float fy=20.2f+(mode==3?512:768)*zoom/4096.0f,fz=-512;
    float length=shz_sqrtf(fx*fx+fy*fy+fz*fz);fx/=length;fy/=length;fz/=length;
    float right_len=shz_sqrtf(fx*fx+fz*fz),rx=-fz/right_len,rz=fx/right_len;
    float ux=-rz*fy,uy=rz*fx-rx*fz,uz=rx*fy;
    camera->matrix.col[0]=shz_vec4_init(rx,ux,fx,0);
    camera->matrix.col[1]=shz_vec4_init(0,uy,fy,0);
    camera->matrix.col[2]=shz_vec4_init(rz,uz,fz,0);
    camera->matrix.col[3]=shz_vec4_init(-512*rz,-512*uz,-512*fz,1);
}
static bool campaign_transform_selftest(void) {
    shz_mat4x4_t saved,restored;
    shz_xmtrx_store_4x4(&saved);
    bool ok=true;float max_error=0;
    const unsigned spins[]={0,0x1234,0xffff};
    const int zooms[]={4096,2048,64,0};
    for(int mode=1;mode<=2;++mode)for(unsigned z=0;z<4;++z)for(unsigned a=0;a<3;++a) {
        stone_camera_t camera;stone_camera_prepare(&camera,mode,zooms[z],spins[a]);
        shz_xmtrx_load_4x4(&camera.matrix);
        for(unsigned i=0;i<CAMPAIGN_VERTEX_COUNT;i+=997) {
            const stone_vertex_t *v=stone_vertex_at(i);
            float x=camera.c*v->x+camera.sn*v->z;
            float y=v->y-camera.eye_y,zr=-camera.sn*v->x+camera.c*v->z-camera.eye_z;
            float expected[3]={x,-camera.fz*y+camera.fy*zr,camera.fy*y+camera.fz*zr};
            shz_vec4_t actual=shz_xmtrx_transform_vec4(shz_vec4_init(v->x,v->y,v->z,1));
            float values[3]={actual.x,actual.y,actual.z};
            for(unsigned k=0;k<3;++k) {
                float error=shz_fabsf(values[k]-expected[k]);
                if(error>max_error)max_error=error;
                if(!isfinite(values[k]) || error>0.002f+shz_fabsf(expected[k])*0.000003f)ok=false;
            }
        }
    }
    for(int mode=2;mode<=3;++mode)for(int pan=-100;pan<=100;pan+=100)for(int zoom=0;zoom<=4096;zoom+=2048) {
        stone_camera_t camera;stone_camera_prepare(&camera,mode,zoom,0);
        stone_camera_speaker(&camera,zoom,mode,pan);shz_xmtrx_load_4x4(&camera.matrix);
        float tx=-64*pan/100.0f,ty=20.2f+(mode==3?512:768)*zoom/4096.0f;
        shz_vec4_t eye=shz_xmtrx_transform_vec4(shz_vec4_init(0,0,512,1));
        shz_vec4_t target=shz_xmtrx_transform_vec4(shz_vec4_init(tx,ty,0,1));
        float distance=shz_sqrtf(tx*tx+ty*ty+512*512);
        if(shz_fabsf(eye.x)>0.002f || shz_fabsf(eye.y)>0.002f || shz_fabsf(eye.z)>0.002f
           || shz_fabsf(target.x)>0.002f || shz_fabsf(target.y)>0.002f || shz_fabsf(target.z-distance)>0.003f)ok=false;
    }
    shz_xmtrx_load_4x4(&saved);shz_xmtrx_store_4x4(&restored);
    ok=ok&&memcmp(&saved,&restored,sizeof(saved))==0;
    printf("DOTR SH4ZAM TRANSFORM %s cameras=24 speaker_views=18 samples_per_camera=32 max_error=%f xmtrx_preserved=%d\n",
           ok?"PASS":"FAIL",(double)max_error,memcmp(&saved,&restored,sizeof(saved))==0);
    return ok;
}
static void stone_frustum(const stone_camera_t *camera,pvr_frustum_t *frustum) {
    matrix_t screen;
    for(unsigned i=0;i<4;++i) {
        shz_vec4_t c=camera->matrix.col[i];
        screen[i][0]=320*c.z+800*c.x;
        screen[i][1]=(224*c.z-752*c.y)*(480.0f/448);
        screen[i][2]=0;screen[i][3]=c.z;
    }
    /* A small outward guard prevents rounding at a plane from removing a
     * strip accepted by the old per-vertex tests. Far is beyond this admitted
     * scene's entire coordinate range; the presenter has no far clip. */
    assert(pvr_frustum_init(frustum,&screen,-0.01f,-0.01f,640.01f,480.01f,0.99f,1000000)==0);
}
static bool stone_model_visible(const pvr_frustum_t *frustum,const campaign_model_t *model) {
    point_t minimum={.x=model->minimum[0],.y=model->minimum[1],.z=model->minimum[2]},
            maximum={.x=model->maximum[0],.y=model->maximum[1],.z=model->maximum[2]};
    pvr_frustum_classification_t classification;
    assert(pvr_frustum_classify_aabb(frustum,&minimum,&maximum,&classification)==0);
    return classification!=PVR_FRUSTUM_OUTSIDE;
}
static unsigned stone_outside(float x,float y,float z) {
    float px=800*x,py=752*y;
    return (z<1?1:0)|(px < -320*z?2:0)|(px>320*z?4:0)|(py < -224*z?8:0)|(py>224*z?16:0);
}
static void stone_light_context(unsigned material,float c,float sn,pvr_light_t *light,pvr_lighting_context_t *context) {
    const campaign_material_t *m=&campaign_materials[material];
    /* SzView default set 9, light 0: XYZ angles (-14336,2048,0),
     * color (0.5,0.5,0.5). Rotate the direction into the unrotated model
     * frame instead of rotating every normal. Static rest scales are uniform.
     * This single-pass candidate clamps GS gains above unity on PVR. */
    shz_sincos_t x=shz_sincosu16((uint16_t)-14336),y=shz_sincosu16(2048);
    float lx=x.cos*y.sin,ly=-x.sin,lz=x.cos*y.cos;
    *light=(pvr_light_t){.kind=PVR_LIGHT_DIRECTIONAL,
        .source.direction={.x=c*lx-sn*lz,.y=ly,.z=sn*lx+c*lz},
        .color={.x=m->diffuse[0]/128,.y=m->diffuse[1]/128,.z=m->diffuse[2]/128},.intensity=0.5f};
    *context=(pvr_lighting_context_t){.ambient={m->ambient[0]/128,m->ambient[1]/128,m->ambient[2]/128},.lights=light,.light_count=1};
}
static pvr_lighting_sample_t stone_sample(const stone_vertex_t *v,unsigned material) {
    return (pvr_lighting_sample_t){.position={.x=v->x,.y=v->y,.z=v->z},
        .normal={.x=v->nx,.y=v->ny,.z=v->nz},.color={1,1,1,campaign_materials[material].alpha/128}};
}
static bool campaign_renderer_selftest(void) {
    const int zooms[]={4096,2048,64,0};const unsigned spins[]={0,0x1234,0xffff};
    unsigned rejected=0,checked=0,shaded=0;bool ok=true;
    shz_mat4x4_t saved,restored;shz_xmtrx_store_4x4(&saved);
    for(int mode=1;mode<=2;++mode)for(unsigned z=0;z<4;++z)for(unsigned a=0;a<3;++a) {
        stone_camera_t camera;stone_camera_prepare(&camera,mode,zooms[z],spins[a]);
        pvr_frustum_t frustum;stone_frustum(&camera,&frustum);
        for(unsigned m=0;m<CAMPAIGN_MODEL_COUNT;++m) {
            const campaign_model_t *model=&campaign_models[m];++checked;
            if(stone_model_visible(&frustum,model))continue;
            ++rejected;
            /* Independent scalar oracle: every skipped strip must also be
             * rejected by the previous renderer, including near crossings. */
            for(unsigned j=model->first;j<model->first+model->count;++j) {
                const campaign_strip_t *strip=&campaign_strips[j];unsigned outside=31;
                for(unsigned i=strip->first;i<strip->first+strip->count;++i) {
                    const stone_vertex_t *v=stone_vertex_at(i);
                    float x=camera.c*v->x+camera.sn*v->z;
                    float y=v->y-camera.eye_y,zr=-camera.sn*v->x+camera.c*v->z-camera.eye_z;
                    outside&=stone_outside(x,-camera.fz*y+camera.fy*zr,camera.fy*y+camera.fz*zr);
                }
                if(!outside)ok=false;
            }
        }
    }
    for(unsigned a=0;a<3;++a)for(unsigned m=0;m<CAMPAIGN_MATERIAL_COUNT;++m) {
        shz_sincos_t angle=shz_sincosu16(spins[a]);
        pvr_light_t light,storage;pvr_lighting_context_t context;pvr_lighting_prepared_t prepared;
        stone_light_context(m,angle.cos,angle.sin,&light,&context);
        if(pvr_lighting_prepare(&prepared,&storage,1,&context)<0) {ok=false;continue;}
        for(unsigned i=0;i<CAMPAIGN_VERTEX_COUNT;i+=997) {
            pvr_lighting_sample_t sample=stone_sample(stone_vertex_at(i),m);
            pvr_lighting_stream_t stream={&sample,1,sizeof(sample)};pvr_lighting_result_t result;
            uint32_t reference=0,actual=0;
            if(pvr_lighting_apply(&reference,1,&stream,&context,&result)<0 || result.shaded_samples!=1
               || pvr_lighting_apply_prepared(&actual,1,&stream,&prepared,&result)<0 || result.shaded_samples!=1
               || reference!=actual)ok=false;
            ++shaded;
        }
    }
    shz_xmtrx_store_4x4(&restored);
    bool preserved=memcmp(&saved,&restored,sizeof(saved))==0;
    shz_xmtrx_load_4x4(&saved);ok=ok&&preserved&&rejected>0;
    printf("DOTR RENDERER CHECK %s models=%u rejected=%u lighting_samples=%u xmtrx_preserved=%d lighting_enabled=%d\n",
        ok?"PASS":"FAIL",checked,rejected,shaded,preserved,DOTR_PREPARED_LIGHTING);
    return ok;
}
#if DOTR_PREPARED_LIGHTING
static pvr_lighting_prepared_t stone_lighting[CAMPAIGN_MATERIAL_COUNT];
static pvr_light_t stone_lights[CAMPAIGN_MATERIAL_COUNT];
static void stone_lighting_prepare(const stone_camera_t *camera) {
    static float last_c,last_sn;static bool valid;
    if(valid && last_c==camera->c && last_sn==camera->sn)return;
    for(unsigned m=0;m<CAMPAIGN_MATERIAL_COUNT;++m) {
        pvr_light_t light;pvr_lighting_context_t context;
        stone_light_context(m,camera->c,camera->sn,&light,&context);
        assert(pvr_lighting_prepare(&stone_lighting[m],&stone_lights[m],1,&context)==0);
    }
    last_c=camera->c;last_sn=camera->sn;valid=true;
}
static void stone_shade(projected_vertex_t *p,const campaign_strip_t *strip) {
    static pvr_lighting_sample_t samples[256];static uint32_t colors[256];
    for(unsigned i=0;i<strip->count;++i)samples[i]=stone_sample(stone_vertex_at(strip->first+i),strip->material);
    pvr_lighting_stream_t stream={samples,strip->count,sizeof(*samples)};pvr_lighting_result_t result;
    assert(pvr_lighting_apply_prepared(colors,256,&stream,&stone_lighting[strip->material],&result)==0);
    assert(result.shaded_samples==strip->count);
    for(unsigned i=0;i<strip->count;++i)p[i].color=colors[i];
}
#endif
static void campaign_draw_models(void) {
    const campaign_scene_t *s=campaign_scene();
    if(!opening_state()->complete)return;
    assert(!stone_packet_count&&!stone_batch_active);
    stone_packet_submissions=0;stone_batch_active=true;
    stone_camera_t camera;stone_camera_prepare(&camera,s->camera_mode,s->zoom,s->spin);
    if(s->camera_mode>=2)stone_camera_speaker(&camera,s->zoom,s->camera_mode,dialogue_state()->eventPictureZoom);
    pvr_frustum_t frustum;stone_frustum(&camera,&frustum);
#if DOTR_PREPARED_LIGHTING
    stone_lighting_prepare(&camera);
#endif
    /* Keep this camera in XMTRX across the whole batch. The immediate PVR SQ
     * submission path does not use XMTRX. Restore the caller's bank on exit. */
    shz_mat4x4_t saved;shz_xmtrx_store_4x4(&saved);shz_xmtrx_load_4x4(&camera.matrix);
    stone_projection_prepare(stone_projected,stone_vertices,CAMPAIGN_UNIQUE_VERTEX_COUNT,sizeof(*stone_vertices));
    int last_texture=-1;unsigned models_culled=0,transformed=CAMPAIGN_UNIQUE_VERTEX_COUNT,strips_submitted=0;
    for(unsigned model=0;model<CAMPAIGN_MODEL_COUNT;++model) {
      const campaign_model_t *bound=&campaign_models[model];
      if(!stone_model_visible(&frustum,bound)) {++models_culled;continue;}
      for(unsigned batch=bound->first;batch<bound->first+bound->count;++batch) {
        const campaign_strip_t *strip=&campaign_strips[batch];
        projected_vertex_t p[256];unsigned outside=31;bool clipped=false;
        assert(strip->count<=256 && strip->first+strip->count<=CAMPAIGN_VERTEX_COUNT);
        for(unsigned i=0;i<strip->count;++i) {
            const stone_projection_t *point=stone_projected+stone_indices[strip->first+i];
            outside&=point->tag&31;clipped|=(point->tag&1)!=0;
        }
        if(outside)continue;
#if DOTR_PREPARED_LIGHTING
        stone_shade(p,strip);
#endif
        ++strips_submitted;
        if((int)strip->texture!=last_texture) {
            stone_flush();
            assert(pvr_prim(&campaign_headers[strip->texture],sizeof(pvr_poly_hdr_t))==0);last_texture=strip->texture;
        }
        if(!clipped) {
#if DOTR_PREPARED_LIGHTING
            stone_submit_indexed(strip->first,strip->count,p);
#else
            stone_submit_indexed(strip->first,strip->count,NULL);
#endif
        }
        else {
            for(unsigned i=0;i<strip->count;++i) {
                const stone_vertex_t *v=stone_vertex_at(strip->first+i);
                shz_vec4_t q=shz_xmtrx_transform_vec4(shz_vec4_init(v->x,v->y,v->z,1));
#if DOTR_PREPARED_LIGHTING
                uint32_t color=p[i].color;
#else
                uint32_t color=0xffffffff;
#endif
                p[i]=(projected_vertex_t){q.x,q.y,q.z,v->u,v->v,color};
            }
            transformed+=strip->count;
            for(unsigned i=2;i<strip->count;++i) {projected_vertex_t tri[3]={p[i-2],p[i-1],p[i]};clipped_triangle(tri);}
        }
      }
    }
    stone_flush();
    stone_batch_active=false;
    shz_xmtrx_load_4x4(&saved);
    static unsigned frame;
    if(frame++%120==0)printf("DOTR CULL mode=%d zoom=%d models_rejected=%u transformed=%u/%u strips_submitted=%u packet_submissions=%u lighting=%d\n",
        s->camera_mode,s->zoom,models_culled,transformed,CAMPAIGN_VERTEX_COUNT,strips_submitted,stone_packet_submissions,DOTR_PREPARED_LIGHTING);
}
static void campaign_draw_effect(void) {
    c400_quad_t q;bool header=false;
    for(unsigned i=0;i<768;++i) {
        if(!c400_quad(i,&q))continue;
        if(!header) {assert(pvr_prim(&campaign_headers[C400_TEXTURE_INDEX],sizeof(pvr_poly_hdr_t))==0);header=true;}
        pvr_vertex_t v[4] __attribute__((aligned(32)));
        float z=layer++;
        for(unsigned k=0;k<4;++k)v[k]=(pvr_vertex_t){.flags=k==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
            .x=q.x[k],.y=q.y[k]*(480.0f/448),.z=z,.u=q.u[k],.v=q.v[k],.argb=q.color};
        assert(pvr_prim(v,sizeof(v))==0);
    }
}
