#include "campaign_map_effects.h"
#include "ready_texture_read.h"
#include "effect_quad_order.h"
#include "dreamcast/campaign_effect_draw.h"
#include "dreamcast/geom_transform.h"
#include "dreamcast/map_effect_draw.h"
#include "campaign_map_fx.inc"
#include <sh4der/sh4der_guard.h>

static struct {
    dotr_vram_read_t read;
    pvr_txr_surface_t atlas;
    _Alignas(32) pvr_poly_hdr_t headers[3];
    bool ready;
} media;

int dotr_map_fx_poll(void) {
    if(media.ready) return 0;
    if(!media.atlas.vram && pvr_txr_surface_alloc(&media.atlas,128,128,
            PVR_TXR_SURFACE_PAL8BPP,PVR_TXR_SURFACE_TWIDDLED,false)<0)
        return errno ? -errno : -ENOMEM;
    int rc=dotr_ready_texture_step(&media.read,"/cd/UI/MAPFX.PVR",16384,
                                   &map_fx_range,&media.atlas,0);
    if(rc) return rc;
    /* Two independently twiddled halves, with only the used indices
     * occupying PAL4 banks 41..47 within PAL8 bank 2. */
    for(unsigned i=0;i<3;++i) {
        pvr_poly_cxt_t c;
        pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,
            PVR_TXRFMT_PAL8BPP|PVR_TXRFMT_8BPP_PAL(2),128,64,
            (uint8_t *)media.atlas.vram+(i==1 ? 0 : 8192),PVR_FILTER_BILINEAR);
        c.gen.culling=PVR_CULLING_NONE;
        c.gen.alpha=PVR_ALPHA_ENABLE;
        c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
        c.depth.write=PVR_DEPTHWRITE_DISABLE;
        c.txr.env=PVR_TXRENV_MODULATEALPHA;
        if(i) c.txr.uv_clamp=PVR_UVCLAMP_UV;
        c.blend.src=PVR_BLEND_SRCALPHA;
        c.blend.dst=i==1 ? PVR_BLEND_ONE : PVR_BLEND_INVSRCALPHA;
        pvr_poly_compile(media.headers+i,&c);
    }
    media.ready=true;
    return 0;
}

int dotr_map_fx_activate(void) {
    if(!media.ready) return -ESTALE;
    pvr_set_pal_format(PVR_PAL_ARGB8888);
    return pvr_set_pal_entries(41*16,map_fx_palette,sizeof map_fx_palette/sizeof *map_fx_palette)<0
        ? (errno ? -errno : -EIO) : 0;
}

int dotr_map_fx_close(void) {
    int rc=dotr_ready_texture_drain(&media.read);
    if(rc) return rc;
    if(media.atlas.vram) pvr_txr_surface_release(&media.atlas);
    media=(typeof(media)){0};
    return 0;
}

typedef struct {
    orbit_quad_t *quads;
    size_t capacity;
    float x,y;
    unsigned slot,card,count;
    int error;
} capture_t;

static capture_t *active;

static int before(void *user,unsigned slot,unsigned card) {
    capture_t *c=user;
    if(active || card<402 || card>404) return -ENOTSUP;
    c->slot=slot;
    c->card=card;
    active=c;
    return 0;
}

static int after(void *user,unsigned slot,unsigned card,int status) {
    capture_t *c=user;
    bool matches=active==c && slot==c->slot && card==c->card;
    active=NULL;
    return !matches ? -ESTALE : status ? status : c->error;
}

static int admit(unsigned card,unsigned alpha,unsigned cell) {
    if(!active || active->error) return 0;
    if(active->card!=card || alpha>128 || cell>=8) active->error=-EBADMSG;
    return alpha && !active->error;
}

static uint32_t opacity(unsigned a) { return ((a*255u+64u)>>7)<<24; }

static void emit(pvr_vertex_t v[4],uint32_t argb,unsigned key) {
    unsigned outside=15;
    for(unsigned i=0;i<4;++i) {
        v[i].argb=argb;
        v[i].flags=i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
        outside&=(v[i].x<0)|((v[i].x>640)<<1)|((v[i].y<0)<<2)|((v[i].y>480)<<3);
    }
    if(outside || (!sh4der_tri_area_px_ok(v[0].x,v[0].y,v[1].x,v[1].y,v[2].x,v[2].y,1.f/256) &&
                   !sh4der_tri_area_px_ok(v[1].x,v[1].y,v[2].x,v[2].y,v[3].x,v[3].y,1.f/256))) return;
    if(active->count>=active->capacity) {
        active->error=-ENOSPC;
        return;
    }
    v[0].oargb=dotr_effect_ot_key(key);
    v[1].oargb=active->card-402;
    memcpy(active->quads+active->count++,v,sizeof(orbit_quad_t));
}

static void uv(pvr_vertex_t v[4],unsigned cell) {
    for(unsigned i=0;i<4;++i) {
        v[i].u=((cell&3)+(i&1))*.25f;
        v[i].v=((cell>>2)+(i>>1))*.5f;
    }
}

void dotr_map_c402_mote(const float matrix[4][4],float cx,float cy,int radius,
                        unsigned cell,unsigned gray,unsigned alpha) {
    if(!admit(402,alpha,cell)) return;
    float p[4][4];
    for(unsigned i=0;i<4;++i) {
        p[i][0]=cx+(i&1 ? radius : -radius);
        p[i][1]=cy+(i&2 ? radius : -radius);
        p[i][2]=0;
    }
    dotr_geom_transform_points(p,matrix,p,4);
    pvr_vertex_t v[4]={0};
    for(unsigned i=0;i<4;++i) {
        v[i].x=(int)p[i][0]+320.f;
        v[i].y=(int)p[i][1]+240.f;
        v[i].z=0xfffff7*0x1p-24f;
    }
    uv(v,cell);
    emit(v,opacity(alpha)|gray*0x010101u,0);
}

static bool project(pvr_vertex_t *v,const float p[4]) {
    if(!(p[3]>0)) return false;
    float q=1.f/p[3],x=p[0]*q,y=p[1]*q,z=p[2]*q;
    if(!(x>=0 && x<=4095 && y>=0 && y<=4095 && z>=1 && z<=16777215)) return false;
    v->x=(int)(x*16)*.0625f-active->x;
    v->y=(int)(y*16)*.0625f-active->y;
    v->z=q;
    return true;
}

void dotr_map_c404_glow(const float matrix[4][4],const void *corners,unsigned cell,unsigned alpha) {
    if(!admit(404,alpha,cell)) return;
    float p[2][4];
    dotr_geom_transform_points(p,matrix,corners,2);
    pvr_vertex_t v[4]={0};
    if(!project(v,p[0]) || !project(v+3,p[1])) return;
    v[1]=v[2]=v[3];
    v[1].y=v[0].y;
    v[2].x=v[0].x;
    uv(v,cell);
    emit(v,opacity(alpha)|0xffffa0u,0);
}

void dotr_map_c403_wake(const float matrix[4][4],const void *ring,const float s[17],unsigned alpha) {
    if(!admit(403,alpha,0)) return;
    /* Transform each shared edge just once. Preserve the four-corner
     * sum order for depth ties and keep UVs unweighted for the PVR. */
    float p[34][4];
    dotr_geom_transform_batch(p,matrix,ring,34);
    pvr_vertex_t edge[2][2]={0};
    bool valid[2]={false,false};
    for(unsigned i=0;i<=16;++i) {
        unsigned j=i&1,k=j^1;
        valid[j]=project(&edge[j][0],p[2*i]) && project(&edge[j][1],p[2*i+1]);
        if(!valid[j]) continue;
        edge[j][0].u=edge[j][1].u=s[i];
        edge[j][0].v=.5f;
        edge[j][1].v=1;
        if(!valid[k]) continue;
        pvr_vertex_t v[4]={edge[k][0],edge[j][0],edge[k][1],edge[j][1]};
        float z=(p[2*i-2][3]+p[2*i][3]+p[2*i-1][3]+p[2*i+1][3])*.25f;
        emit(v,opacity(alpha)|0xffffffu,z>=DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : (unsigned)z);
        if(active->error) return;
    }
}

int dotr_map_fx_capture(dotr_field_packet_buffer_t *out,float x,float y) {
    if(!media.ready || active) return -EBUSY;
    if(!out || !out->packets || out->bytes || ((uintptr_t)out->packets&31)) return -EINVAL;
    capture_t c={.quads=out->packets,.capacity=out->capacity/sizeof(orbit_quad_t),.x=x,.y=y};
    const dotr_campaign_effect_capture_t hooks={before,after,&c};
    int rc=dotr_map_effects_draw(&hooks);
    if(active) { active=NULL; return -ESTALE; }
    if(rc) return rc;
    const pvr_poly_hdr_t *headers[]={media.headers,media.headers+1,media.headers+2};
    return effect_quad_finish(out,c.quads,c.count,headers);
}
