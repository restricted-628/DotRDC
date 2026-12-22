/* B197/B227/B514: rising sheets and sparks. The twiddled sub-images
 * are aligned texture views, so bilinear filtering clamps at each cell. */
#include "dreamcast/battle_emitter.h"
extern float SzView_GetScreenDistance(int view);

enum { RISE=0, RING=1, SPARK=5, SPARK_ALPHA=13, EMITTER_HEADERS=21 };
static struct {
    dotr_vram_read_t read;
    pvr_txr_surface_t surface;
    bool ready;
} sheets[2];
static pvr_poly_hdr_t emitter_headers[EMITTER_HEADERS];
static const dotr_model_extent_t emitter_ranges[] = {
    {0,8192,8192,{
        0xa4,0x62,0xba,0x60,0xc0,0x29,0xcc,0xe9,0xd0,0xca,0x7b,0x78,0x7c,0x65,0xa0,0x96,
        0x89,0xdc,0x17,0x84,0xbb,0x58,0x40,0xaa,0xcd,0xa8,0x66,0x8c,0xc4,0x5e,0xa8,0xfa}},
    {0,32768,32768,{
        0x65,0x40,0xee,0x1a,0x30,0x27,0x3b,0x30,0x9b,0x3d,0xe7,0x6c,0xc7,0x9a,0xd5,0x07,
        0xc3,0x7f,0x5c,0x7f,0x8c,0xfa,0x3c,0x53,0xac,0x8c,0x24,0xaf,0x12,0xd0,0x97,0xa5}},
};

static int prepare_emitters(uint32_t medium, unsigned needed) {
    const unsigned ring=needed!=DOTR_POOL_RISE;
    if(!medium || (pool.medium && pool.medium!=medium)) return -ESTALE;
    pool.medium=medium;
    if(sheets[ring].ready) return 0;
    if(ring) {
        int rc=prepare_cells(medium);
        if(rc) return rc;
    }
    pvr_txr_surface_t *s=&sheets[ring].surface;
    if(!s->vram && pvr_txr_surface_alloc(s,ring?256:64,64,PVR_TXR_SURFACE_ARGB1555,
            PVR_TXR_SURFACE_TWIDDLED,false)<0) return errno ? -errno : -ENOMEM;
    int rc=dotr_ready_texture_step(&sheets[ring].read,ring?"/cd/UI/BATRING.PVR":"/cd/UI/BATRISE.PVR",
                                 ring?32768:8192,&emitter_ranges[ring],s,0);
    if(rc) return rc;
    for(unsigned i=ring; i<(ring?EMITTER_HEADERS:1); ++i) {
        const bool spark=i>=SPARK;
        unsigned frame=spark ? (i-SPARK)%8 : i-ring;
        /* 32x32 quadrants are Y-first within each 64x64 Morton block. */
        unsigned block=spark ? (frame%4)*2+frame/4 : frame;
        unsigned side=spark ? 32 : 64;
        const pvr_txr_surface_t *atlas=spark ? &pool.surface : s;
        uint32_t fmt=pvr_txr_surface_pvr_format(atlas);
        if(fmt==UINT32_MAX) return -EBADMSG;
        pvr_txr_surface_t cell=*atlas;
        cell.vram=(uint8_t *)atlas->vram+block*side*side*2;
        rc=compile_material(&emitter_headers[i],&cell,fmt,side,side,i<SPARK_ALPHA);
        if(rc) return rc;
    }
    sheets[ring].ready=true;
    return 0;
}

static int close_emitters(void) {
    for(unsigned i=0;i<2;++i) {
        int rc=dotr_ready_texture_drain(&sheets[i].read);
        if(rc) return rc;
    }
    for(unsigned i=0;i<2;++i)
        if(sheets[i].surface.vram) pvr_txr_surface_release(&sheets[i].surface);
    memset(sheets,0,sizeof(sheets));
    return 0;
}

int dotr_battle_emitter_begin(dotr_field_packet_buffer_t *out,float x,float y,unsigned selector) {
    unsigned mask=dotr_battle_emitter_mask(selector);
    if(!mask || !sheets[mask!=DOTR_POOL_RISE].ready) return -ESTALE;
    int rc=begin_span(out,x,y,false);
    if(!rc) pool.emitter=selector;
    return rc;
}

static int finish_emitters(dotr_field_packet_buffer_t *out) {
    const pvr_poly_hdr_t *headers[EMITTER_HEADERS];
    for(unsigned i=0;i<EMITTER_HEADERS;++i) headers[i]=&emitter_headers[i];
    return dotr_effect_finish_quads(out,pool.keys,pool.kinds,pool.count,headers,pool.order,pool.sorted);
}

typedef struct {
    float x,y,z;
    uint8_t alpha,frame;
    int16_t age;
} emitter_point_t;

static void emitter_quad(const float view[16],const emitter_point_t *p,unsigned material,
                         float half,float lens,uint32_t color,unsigned kind) {
    const bool front=kind==DOTR_EMITTER_SPARK;
    const bool flat=front || kind==DOTR_EMITTER_HALO;
    _Alignas(16) float xyzw[4][4];
    ripple_point_t screen[4];
    float depth;
    if(flat) {
        xyzw[0][0]=p->x; xyzw[0][1]=p->y; xyzw[0][2]=p->z;
        dotr_geom_transform_points(xyzw,view,xyzw,1);
        ripple_point_t c=ripple_project(xyzw[0]);
        if(!c.q || c.x<22528 || c.x>43008 || c.y<25600 || c.y>39936) return;
        depth=xyzw[0][3];
        float size=material==RISE ? 2.f : 20.f;
        half+=20.f*((size/(depth/256.f))*lens);
        if(!(half>0 && half<65536)) return;
        for(unsigned i=0;i<4;++i) {
            screen[i].x=(uint16_t)(int)(c.x+(i&1 ? half : -half));
            screen[i].y=(uint16_t)(int)(c.y+(i&2 ? half : -half));
            screen[i].q=front ? 1.f : c.q;
        }
    } else {
        /* The selected ring rotations are all identity, including the
         * separate zero-filled per-particle array. The plane is XZ. */
        for(unsigned i=0;i<4;++i) {
            xyzw[i][0]=p->x+(i&1 ? half : -half);
            xyzw[i][1]=p->y;
            xyzw[i][2]=p->z+(i&2 ? half : -half);
        }
        dotr_geom_transform_points(xyzw,view,xyzw,4);
        depth=0;
        for(unsigned i=0;i<4;++i) {
            screen[i]=ripple_project(xyzw[i]);
            if(!screen[i].q) return;
            depth+=xyzw[i][3];
        }
        depth*=0.25f;
    }
    if(!sh4der_tri_area_px_ok(screen[0].x,screen[0].y,screen[1].x,screen[1].y,screen[2].x,screen[2].y,1.f) &&
       !sh4der_tri_area_px_ok(screen[1].x,screen[1].y,screen[2].x,screen[2].y,screen[3].x,screen[3].y,1.f)) return;
    if(pool.count>=LIMIT || (pool.count+1)*DOTR_EFFECT_QUAD_BYTES>pool.out->capacity-pool.out->bytes) {
        pool.error=-ENOSPC;
        return;
    }
    pvr_vertex_t *v=(pvr_vertex_t *)pool.packets+pool.count*4;
    for(unsigned i=0;i<4;++i) {
        v[i]=(pvr_vertex_t){.flags=i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
            .x=screen[i].x/16.f-pool.x,.y=screen[i].y/16.f-pool.y,.z=screen[i].q,
            .u=i&1,.v=i>>1,.argb=color};
    }
    pool.kinds[pool.count]=material;
    pool.keys[pool.count++]=front ? 0 : depth>=DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : (unsigned)depth;
}

/* B197 has different member names but the same 96-byte population and
 * 16-byte point layout. Keep the original frame clock even when culled. */
void dotr_battle_emitter(void *population,const void *view,unsigned kind) {
    static const struct {
        uint32_t flags;
        uint8_t count,frames,columns,side;
    } layout[]={
        {0xf8000003,48,1,1,64},{0x78000003,18,1,1,64},
        {0x48080003,32,8,4,32},{0xf8000003,128,4,4,64}
    };
    if(!pool.out || pool.error) return;
    if(!pool.emitter || !population || !view || kind>DOTR_EMITTER_RING ||
       ((kind<=DOTR_EMITTER_HALO)!=((pool.emitter&0xffff)==197))) {
        pool.error=-EINVAL;
        return;
    }
    uint8_t *e=population, *points;
    uint32_t flags;
    int16_t clock[3];
    float size,grow;
    memcpy(&flags,e+4,4);
    memcpy(&size,e+12,4);
    memcpy(&points,e+64,sizeof(points));
    memcpy(&grow,e+80,4);
    memcpy(clock,e+90,sizeof(clock));
    const bool spark=kind==DOTR_EMITTER_SPARK;
    const bool normal=spark && (pool.emitter&0xffff)==514 && (flags&0x1000);
    if(!points || flags!=(layout[kind].flags|(normal?0x1000:0)) ||
       clock[0]!=layout[kind].count || clock[1]!=layout[kind].frames ||
       (spark ? clock[2]!=16 : (clock[2]!=0 && clock[2]!=1))) {
        pool.error=-EINVAL;
        return;
    }
    if(!clock[2]) {
        clock[2]=1;
        memcpy(e+94,&clock[2],2);
    }
    const bool flat=spark || kind==DOTR_EMITTER_HALO;
    const float lens=flat ? SzView_GetScreenDistance(0)/800.f : 0;
    const unsigned base=spark ? (normal?SPARK_ALPHA:SPARK) : kind==DOTR_EMITTER_RING ? RING : RISE;
    const uint32_t rgb=(gain(e[10])<<16)|(gain(e[9])<<8)|gain(e[8]);
    for(int i=0;i<clock[0];++i,points+=16) {
        emitter_point_t p;
        memcpy(&p,points,sizeof(p));
        if(p.frame>=clock[1]) { pool.error=-EINVAL; return; }
        if(i==clock[0]-1) {
            int16_t uv[2]={p.frame%layout[kind].columns*layout[kind].side,
                           p.frame/layout[kind].columns*layout[kind].side};
            memcpy(e+48,uv,sizeof(uv));
        }
        unsigned a=p.alpha<e[11] ? p.alpha : e[11];
        if(a && p.age>=0 && !pool.error) {
            float growth=size*grow*p.age;
            emitter_quad(view,&p,base+p.frame,flat?growth:size+growth,lens,rgb|(gain(a)<<24),kind);
        }
        ++p.age;
        if(!(p.age & (clock[2]-1)) && ++p.frame==clock[1]) p.frame=0;
        memcpy(points+13,&p.frame,1);
        memcpy(points+14,&p.age,2);
    }
}
