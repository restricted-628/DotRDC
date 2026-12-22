/* Battle planes, sample clouds and graded ring segments share one ordered
 * span. A model slot is local to its controller, not a disc ordinal. */
#include "dreamcast/battle_orbit.h"

static const dotr_model_extent_t orbit_ranges[] = {
    {0,32768,32768,{
        0xa6,0xcd,0xeb,0xf1,0x6e,0x61,0xcd,0x46,0x79,0x0d,0xe0,0x8a,0x05,0xfa,0xcf,0x0d,
        0x97,0x33,0x90,0xad,0x9e,0xe9,0xe7,0x11,0x51,0x09,0xaa,0xdf,0x68,0xea,0xe1,0x76}},
    {32768,16384,16384,{
        0x38,0x26,0x7b,0xa4,0xc7,0x92,0xd6,0x2f,0xad,0x3c,0x25,0xf8,0x71,0xa8,0x13,0x57,
        0xdd,0x12,0xf5,0xe7,0x7e,0xe7,0xc9,0x8f,0x39,0x06,0x27,0xa6,0x4c,0xe4,0x31,0xbd}},
    {49152,16384,16384,{
        0xab,0xd9,0xa2,0x0e,0x93,0xf7,0xb1,0xb2,0x3a,0xd9,0xc4,0xe8,0xf9,0xec,0x4a,0x32,
        0x58,0xe6,0xa4,0x6e,0x5b,0x0e,0x84,0x59,0xa7,0x6b,0x7b,0xd7,0x0c,0x91,0x7c,0xb7}},
    {65536,16384,16384,{
        0xb0,0x34,0xe8,0xde,0x00,0x04,0x4d,0xe5,0x98,0x65,0xe9,0x0f,0x33,0xe4,0xdc,0x05,
        0x97,0xf5,0xf6,0x77,0x55,0xf2,0x99,0xbe,0xa6,0xad,0x12,0xab,0x81,0x84,0xa0,0xd7}},
    {81920,16384,16384,{
        0xf8,0x9c,0x6b,0x97,0xbc,0x5b,0xe8,0xbf,0xdb,0x89,0x88,0x77,0x16,0x28,0x7c,0x23,
        0xb1,0x82,0x3e,0xe6,0x06,0x3d,0x22,0x03,0x49,0x0f,0x2c,0xd9,0x8e,0xd3,0x0c,0x4a}},
    {98304,16384,16384,{
        0x97,0xe4,0x8b,0xeb,0x49,0xc6,0x85,0x4e,0x5e,0x04,0x26,0x5f,0xbd,0xb8,0x7f,0xb0,
        0x0b,0x19,0x4f,0x6a,0x29,0x65,0x50,0x9a,0x4f,0x8b,0x7a,0xe3,0xfd,0x55,0x7c,0xd9}},
    {114688,16384,16384,{
        0x88,0x23,0x1b,0x4d,0x7a,0xb6,0xc1,0x2d,0xef,0xeb,0xaf,0xf3,0xd9,0x30,0xe5,0x3f,
        0xb9,0xe1,0x9b,0x10,0x9b,0x9f,0x19,0x20,0xab,0x6e,0x3c,0xc1,0x89,0x0e,0x30,0x1a}},
};

static const dotr_model_extent_t radial_ranges[] = {
    {0,16384,16384,{
        0x20,0xae,0x0c,0x15,0x52,0x65,0xe0,0x47,0x12,0xad,0x98,0x83,0x44,0xf5,0x1d,0x4a,
        0x41,0x9d,0x14,0xeb,0x72,0xfe,0xc0,0xb8,0xa1,0x07,0x47,0x03,0x18,0x15,0x02,0x8b}},
    {16384,8192,8192,{
        0x83,0xe9,0x34,0xd1,0x92,0x75,0x8e,0x6f,0x52,0xa3,0xd9,0x9e,0x68,0xfd,0x15,0x1c,
        0x4c,0x31,0x7a,0x17,0xd7,0xc2,0xee,0x4f,0x22,0x54,0x50,0x68,0xa1,0x5f,0x86,0xea}},
    {24576,16384,16384,{
        0x1e,0x0e,0x6a,0xce,0x55,0x4c,0x13,0x39,0x58,0x9e,0xd5,0x36,0x87,0x83,0xcf,0x18,
        0xd7,0xb2,0x4b,0x6e,0x8c,0x24,0x9d,0x15,0x2a,0x89,0x30,0x1b,0x1e,0xb6,0x21,0x7a}},
    {40960,16384,16384,{
        0xff,0x76,0x07,0xa4,0x21,0x5b,0x66,0x1c,0xf0,0x5f,0x60,0x4c,0x3b,0x34,0xb8,0xd3,
        0x4f,0x64,0x48,0x9c,0x09,0x55,0x84,0xd2,0xa0,0x89,0x35,0x6d,0x3c,0xb9,0x69,0x4a}},
    {57344,8192,8192,{
        0xf3,0x9a,0x97,0xb8,0x7c,0x97,0x69,0x11,0x96,0xe0,0x8f,0xca,0x17,0x33,0x66,0x48,
        0x07,0x38,0xfd,0x3f,0xef,0x90,0x65,0xd7,0xad,0x0f,0x38,0xb7,0x91,0x3a,0x9a,0x61}},
};

enum { ORBIT_615_BASE=5, RADIAL_SMOKE=7, RADIAL_MODEL, RADIAL_PANEL, RADIAL_FLAKE, RADIAL_SPARK,
       ORBIT_SHARED, ORBIT_DARK, ORBIT_BLOOM, ORBIT_RING, ORBIT_NONE };
static unsigned orbit_width(unsigned image) {
    return image==RADIAL_MODEL ? 32 : image==RADIAL_PANEL ? 64 : 128;
}
static unsigned orbit_height(unsigned image) {
    if(image==RADIAL_SPARK) return 32;
    return image==0 || image==RADIAL_MODEL || image==RADIAL_PANEL ? 128 : 64;
}
static const uint8_t *orbit_slots(unsigned mask) {
    static const uint8_t sets[][4]={
        {ORBIT_NONE,0,ORBIT_DARK,ORBIT_NONE},
        {1,2,ORBIT_NONE,ORBIT_RING},
        {1,ORBIT_NONE,ORBIT_SHARED,ORBIT_RING},
        {ORBIT_NONE,3,ORBIT_SHARED,ORBIT_NONE},
        {4,ORBIT_BLOOM,6,ORBIT_RING},
        {ORBIT_615_BASE,ORBIT_NONE,6,ORBIT_RING},
        {RADIAL_SMOKE,ORBIT_NONE,RADIAL_PANEL,ORBIT_RING},
        {ORBIT_SHARED,RADIAL_SMOKE,RADIAL_MODEL,ORBIT_NONE},
        {RADIAL_FLAKE,2,ORBIT_SHARED,ORBIT_NONE},
        {ORBIT_SHARED,RADIAL_SMOKE,ORBIT_NONE,ORBIT_RING},
        {0,RADIAL_SPARK,ORBIT_NONE,ORBIT_NONE},
    };
    switch(mask) {
        case DOTR_POOL_RECIPE(425): return sets[0];
        case DOTR_POOL_RECIPE(428): return sets[1];
        case DOTR_POOL_RECIPE(520): return sets[2];
        case DOTR_POOL_RECIPE(760): return sets[3];
        case DOTR_POOL_RECIPE(547): return sets[4];
        case DOTR_POOL_RECIPE(615): return sets[5];
        case DOTR_POOL_RECIPE(236): return sets[6];
        case DOTR_POOL_RECIPE(396): return sets[7];
        case DOTR_POOL_RECIPE(549): return sets[8];
        case DOTR_POOL_RECIPE(606): return sets[9];
        case DOTR_POOL_RECIPE(631): return sets[10];
        default: return NULL;
    }
}

static struct {
    dotr_vram_read_t read;
    pvr_txr_surface_t surfaces[ORBIT_SHARED];
    pvr_poly_hdr_t headers[ORBIT_SHARED][2], ring, dark_additive;
    unsigned pending;
    bool ready[ORBIT_RING+1];
} orbits;

static int prepare_orbit(uint32_t medium,const uint8_t *slots) {
    if(!medium || (pool.medium && pool.medium!=medium)) return -ESTALE;
    pool.medium=medium;
    for(unsigned j=0;j<4;++j) {
        unsigned i=slots[j];
        if(i==ORBIT_NONE || orbits.ready[i]) continue;
        if(orbits.pending && orbits.pending!=i+1) return -EBUSY;
        if(i==ORBIT_SHARED) {
            int rc=prepare_cells(medium);
            if(rc) return rc;
        } else if(i==ORBIT_DARK) {
            int rc=prepare_dark();
            if(rc) return rc;
            rc=compile_material(&orbits.dark_additive,&pool.dark,
                                pvr_txr_surface_pvr_format(&pool.dark),128,64,true);
            if(rc) return rc;
        } else if(i==ORBIT_BLOOM) {
            int rc=prepare_billboard_sheet(medium,1);
            if(rc) return rc;
        } else if(i==ORBIT_RING) {
            pvr_poly_cxt_t c;
            pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);
            c.gen.shading=PVR_SHADE_GOURAUD;
            c.gen.culling=PVR_CULLING_NONE;
            c.gen.fog_type=PVR_FOG_DISABLE;
            c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
            c.depth.write=PVR_DEPTHWRITE_DISABLE;
            c.blend.src=PVR_BLEND_SRCALPHA;
            c.blend.dst=PVR_BLEND_ONE;
            pvr_poly_compile(&orbits.ring,&c);
            uint32_t words[8];
            memcpy(words,&orbits.ring,sizeof(words));
            if(!sh4der_poly_hdr_ok(words)) return -EBADMSG;
        } else {
            unsigned width=orbit_width(i), height=orbit_height(i);
            pvr_txr_surface_t *s=&orbits.surfaces[i];
            if(!s->vram && pvr_txr_surface_alloc(s,width,height,
                    i==1 || (i>=5 && i!=RADIAL_SPARK) ? PVR_TXR_SURFACE_ARGB1555 : PVR_TXR_SURFACE_ARGB4444,
                    PVR_TXR_SURFACE_TWIDDLED,false)<0)
                return errno ? -errno : -ENOMEM;
            orbits.pending=i+1;
            int rc=i<RADIAL_SMOKE
                ? dotr_ready_texture_step(&orbits.read,"/cd/UI/BATORBIT.PVR",131072,
                                            &orbit_ranges[i],s,0)
                : dotr_ready_texture_step(&orbits.read,"/cd/UI/BATRAD.PVR",65536,
                                            &radial_ranges[i-RADIAL_SMOKE],s,0);
            if(rc) return rc;
            orbits.pending=0;
            uint32_t fmt=pvr_txr_surface_pvr_format(s);
            if(fmt==UINT32_MAX) return -EBADMSG;
            for(unsigned blend=0;blend<2;++blend) {
                rc=compile_material(&orbits.headers[i][blend],s,fmt,width,height,blend!=0);
                if(rc) return rc;
            }
        }
        orbits.ready[i]=true;
    }
    return 0;
}

static int close_orbit(void) {
    int rc=dotr_ready_texture_drain(&orbits.read);
    if(rc) return rc;
    for(unsigned i=0;i<ORBIT_SHARED;++i)
        if(orbits.surfaces[i].vram) pvr_txr_surface_release(&orbits.surfaces[i]);
    memset(&orbits,0,sizeof(orbits));
    return 0;
}

int dotr_battle_orbit_begin(dotr_field_packet_buffer_t *out,float x,float y,unsigned selector) {
    const uint8_t *slots=orbit_slots(dotr_battle_orbit_mask(selector));
    if(!slots) return -EINVAL;
    for(unsigned i=0;i<4;++i)
        if(slots[i]!=ORBIT_NONE && !orbits.ready[slots[i]]) return -ESTALE;
    int rc=begin_span(out,x,y,false);
    if(!rc) pool.orbit=slots;
    return rc;
}

static unsigned orbit_color(const uint8_t *rgba) {
    return (gain(rgba[3])<<24)|(gain(rgba[0])<<16)|(gain(rgba[1])<<8)|gain(rgba[2]);
}

void dotr_battle_orbit_quad(const void *rows,const void *matrix,const dotr_orbit_style_t *s) {
    static const uint8_t corners[8][4]={
        {0,1,2,3},{3,2,1,0},{1,0,3,2},{2,3,0,1},
        {2,0,3,1},{1,3,0,2},{3,1,2,0},{0,2,1,3},
    };
    if(!pool.out || pool.error) return;
    if(!pool.orbit || !rows || !matrix || !s || s->sheet>DOTR_ORBIT_GRADIENT ||
       s->turn>=8 || s->order>2 || s->additive>1 ||
       pool.orbit[s->sheet]==ORBIT_NONE ||
       ((s->sheet==DOTR_ORBIT_GRADIENT || pool.orbit[s->sheet]==ORBIT_BLOOM) && !s->additive)) {
        pool.error=-EINVAL;
        return;
    }
    if(!s->rgba[0][3] && !s->rgba[1][3]) return;
    _Alignas(16) float p[4][4];
    dotr_geom_transform_points(p,matrix,rows,4);
    const unsigned image=pool.orbit[s->sheet];
    const float du=image==RADIAL_MODEL ? 1.f/32 : image==RADIAL_PANEL ? 1.f/64 : 1.f/128;
    const float dv=image==RADIAL_SPARK ? 1.f/32 : orbit_height(image)==128 ? 1.f/128 : 1.f/64;
    const unsigned colors[2]={orbit_color(s->rgba[0]),orbit_color(s->rgba[1])};
    pvr_vertex_t v[4];
    float sum=0;
    for(unsigned i=0;i<4;++i) {
        ripple_point_t pos=ripple_project(p[i]);
        if(!pos.q) return;
        unsigned corner=corners[s->turn][i];
        v[i]=(pvr_vertex_t){
            .flags=i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x=pos.x/16.f-pool.x, .y=pos.y/16.f-pool.y, .z=s->order==1 ? 1.f : pos.q,
            .u=(s->rect[0]+((corner&1) ? s->rect[2] : 0))*du,
            .v=(s->rect[1]+((corner&2) ? s->rect[3] : 0))*dv,
            .argb=colors[i>>1],
        };
        sum+=p[i][3];
    }
    if(!sh4der_tri_area_px_ok(v[0].x,v[0].y,v[1].x,v[1].y,v[2].x,v[2].y,1.f/256) &&
       !sh4der_tri_area_px_ok(v[1].x,v[1].y,v[2].x,v[2].y,v[3].x,v[3].y,1.f/256)) return;
    if(pool.count>=(pool.out->capacity-pool.out->bytes)/sizeof(v)) {
        pool.error=-ENOSPC;
        return;
    }
    float key=s->order==1 ? 0 : s->order==2 ? DOTR_EFFECT_LAST_OT_KEY : sum*0.25f;
    /* Offset colour is disabled. Borrow it until the span is published. */
    v[0].oargb=key>=DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : (unsigned)key;
    v[1].oargb=2*s->sheet+s->additive;
    memcpy((uint8_t *)pool.packets+pool.count*sizeof(v),v,sizeof(v));
    ++pool.count;
}

void dotr_battle_orbit_cloud(const dotr_orbit_cloud_t *d) {
    if(!pool.out || pool.error) return;
    if(!pool.orbit || !d || !d->origin || !d->samples || (!d->sine && !d->rotation) ||
       (d->axis!=0 && d->axis!=2) || d->base<0 || d->count<0 ||
       d->base+d->count>256-180 || (d->turns && d->count>12)) {
        pool.error=-EINVAL;
        return;
    }
    if(!d->count || !d->half || !d->style.rgba[0][3]) return;
    int32_t look[4]={0}, spin[4]={0};
    int table=(int)(uintptr_t)d->sine;
    spin[d->axis==2 ? 2 : 1]=d->spin;
    Ex3d_GetLookVector(look);
    look[0]=-(look[0]/180);
    look[1]=-(look[1]/180);
    look[2]=d->tilt;
    float pos[4]={0}, scale[4]={0.1f,0.1f,0.1f,1}, matrix[16], plane[4][4];
    memcpy(pos,d->origin,12);
    if(d->scale) memcpy(scale,d->scale,12);
    S_I_P_IN(matrix,scale,(void *)d->rotation,pos);
    dotr_orbit_plane(plane,d->half,d->half);
    /* The camera-facing plane is identical across the entire sample row. */
    for(int axis=d->rotation ? -1 : d->tilt ? 2 : 1;axis>=0;--axis)
        MATRIX_XYZ_ININ_4((uint8_t *)plane,look,axis,table);
    dotr_orbit_style_t style=d->style;
    for(int i=0;i<d->count && !pool.error;++i) {
        const int8_t *t=d->samples+d->base+i;
        float factor=d->spread+(i>>1), z=t[180]/20.f*factor;
        float offset[4]={t[0]/20.f*factor,t[100]/20.f*factor,d->rotate_before_z ? 0 : z,0};
        if(!d->rotation) MATRIX_XYZ_ININ33(offset,spin,d->axis,table);
        if(d->rotate_before_z) offset[2]=z;
        float points[4][4];
        for(unsigned k=0;k<4;++k)
            for(unsigned j=0;j<3;++j) points[k][j]=plane[k][j]+offset[j];
        if(d->rotation) {
            /* Anchor the top edge, displace only the outer edge. */
            points[0][0]=d->half;
            points[1][0]=-d->half;
            points[0][1]=points[0][2]=points[1][1]=points[1][2]=0;
        }
        if(d->turns) style.turn=d->turns[i];
        dotr_battle_orbit_quad(points,matrix,&style);
    }
}

#include "effect_quad_order.h"

static int finish_radix_quads(dotr_field_packet_buffer_t *out,
                              const pvr_poly_hdr_t *const *materials);

static int finish_orbit(dotr_field_packet_buffer_t *out) {
    if(!pool.count) return 0;
    const pvr_poly_hdr_t *materials[8]={0};
    for(unsigned j=0;j<3;++j) {
        unsigned i=pool.orbit[j];
        if(i==ORBIT_NONE) continue;
        if(i==ORBIT_DARK) {
            materials[2*j]=&pool.materials[3];
            materials[2*j+1]=&orbits.dark_additive;
            continue;
        }
        if(i==ORBIT_BLOOM) {
            materials[2*j+1]=&billboards.headers[1];
            continue;
        }
        const pvr_poly_hdr_t *pair=i==ORBIT_SHARED ? pool.materials : orbits.headers[i];
        materials[2*j]=pair;
        materials[2*j+1]=pair+1;
    }
    materials[7]=&orbits.ring;
    return finish_radix_quads(out,materials);
}

static int finish_radix_quads(dotr_field_packet_buffer_t *out,
                              const pvr_poly_hdr_t *const *materials) {
    return effect_quad_finish(out,pool.packets,pool.count,materials);
}
