#include "dreamcast/rain_draw.h"

/* Clamped Morton views from category 4, slots 15, 9, 2 and 6. The two glows
 * share view 1. Retain published destinations through world retirement. */
static const dotr_model_extent_t rain_ranges[]={
    {0,4096,4096,{
        0xb8,0x40,0x10,0x7a,0xbc,0xdc,0xc1,0xf9,0xa0,0x1d,0xc0,0x20,0x5b,0xcf,0x58,0xe6,
        0x44,0xe0,0x65,0x0e,0x70,0xc7,0x0b,0x0e,0x99,0xae,0x8e,0xed,0x2f,0x31,0x8c,0x01}},
    {4096,4096,4096,{
        0xb8,0x60,0x6e,0x94,0x19,0x9b,0x54,0xa1,0x29,0xc6,0x4c,0xd8,0xe5,0xfe,0xc8,0x4a,
        0x18,0x1c,0xc2,0x98,0x13,0x1e,0x12,0x69,0xcb,0x0c,0x93,0xdc,0x1f,0xec,0xce,0x29}},
    {8192,16384,16384,{
        0x85,0x83,0x79,0x2e,0xb5,0xca,0x98,0x56,0x6a,0xf6,0xc5,0x8f,0xe2,0x57,0x76,0x28,
        0x8f,0x76,0x16,0x01,0x77,0x2b,0x91,0xd2,0x06,0xa4,0x76,0xd8,0x66,0x17,0x77,0xe1}},
    {24576,16384,16384,{
        0xea,0xa3,0xb4,0x3b,0x7a,0x6f,0xed,0xcb,0x4c,0xcb,0xa9,0x13,0xa0,0x8f,0x67,0x3d,
        0xcd,0x80,0x12,0xed,0x04,0x56,0xb8,0x11,0xf2,0x56,0x9b,0xb2,0xe9,0x94,0x39,0xb9}},
    {40960,16384,16384,{
        0xbb,0x4b,0xa1,0xdc,0x5c,0x00,0xd2,0x5e,0xae,0x25,0x91,0x45,0xf0,0x7a,0x71,0x07,
        0x71,0x68,0xf3,0x96,0x2f,0xf4,0x1a,0x56,0xfe,0x3d,0x10,0x05,0x88,0xd9,0x17,0x7a}},
    {57344,16384,16384,{
        0xa8,0x7d,0xae,0xde,0x45,0x2d,0x6f,0x61,0x61,0xb3,0x96,0xba,0x8b,0x79,0xbe,0xd1,
        0xa9,0x4a,0x3e,0xa0,0x51,0xca,0xf7,0xba,0xaa,0xfd,0x15,0x33,0x25,0xe5,0x27,0xb7}},
    {73728,4096,4096,{
        0xe3,0x8c,0xe6,0x88,0x54,0x04,0x01,0xa4,0xc2,0x70,0xdd,0x1d,0x33,0x20,0xd6,0x94,
        0x44,0x4e,0x2e,0xac,0xae,0xc1,0xf9,0xa3,0xf7,0x02,0xfe,0xc5,0x9a,0x53,0x4a,0x9d}},
    {77824,16384,16384,{
        0xc0,0x5e,0x69,0x07,0xb7,0x1f,0x94,0x68,0x52,0x18,0xc2,0xaa,0xd7,0xa5,0x7f,0x94,
        0x9b,0x65,0xde,0xc4,0x59,0xcb,0xfb,0x97,0x85,0x56,0x19,0xdb,0x5e,0x84,0x1a,0x50}},
    {94208,16384,16384,{
        0x5c,0xc4,0x37,0xc0,0x2c,0xe9,0x52,0x29,0x3d,0x96,0x5d,0xa8,0x6c,0x9a,0xd5,0xfd,
        0x31,0x77,0xc4,0xa5,0x8d,0x6e,0x48,0x97,0x51,0x98,0x45,0xbb,0xfb,0xa1,0xc5,0x41}}
};
static struct {
    dotr_vram_read_t read;
    pvr_txr_surface_t surface[9];
    pvr_poly_hdr_t header[9], band_nearest;
    unsigned ready,pending;
} rain;

static unsigned rain_cells(unsigned card) {
    switch(card) {
        case 6: return (1u<<6)|(1u<<7);
        case 15: return 1u<<8;
        case 22: return 1u;
        case 26: return 6u;
        case 27: return 10u;
        case 30: return 4u;
        case 31: return 32u;
        case 51: return 17u;
        default: return 0;
    }
}

static bool rain_ready(unsigned card) {
    unsigned cells=rain_cells(card);
    return cells && (rain.ready&cells)==cells;
}

static int prepare_rain(uint32_t medium,unsigned card) {
    static const unsigned widths[]={32,64,128,64,128,128,16,128,128};
    if(!medium || (pool.medium && medium!=pool.medium)) return -ESTALE;
    if(pool.out || (rain.pending && rain.pending!=card)) return -EBUSY;
    pool.medium=medium;
    rain.pending=card;
    for(unsigned i=0;i<9;++i) {
        if(!(rain_cells(card)&~rain.ready&(1u<<i))) continue;
        pvr_txr_surface_t *s=&rain.surface[i];
        int w=widths[i], h=rain_ranges[i].logical_bytes/(2*w);
        if(!s->vram && pvr_txr_surface_alloc(s,w,h,PVR_TXR_SURFACE_ARGB1555,
                                              PVR_TXR_SURFACE_TWIDDLED,false)<0)
            return errno ? -errno : -ENOMEM;
        int rc=dotr_ready_texture_step(&rain.read,"/cd/UI/CRAIN.PVR",110592,&rain_ranges[i],s,0);
        if(rc) return rc;
        uint32_t fmt=pvr_txr_surface_pvr_format(s);
        if(fmt==UINT32_MAX) return -EBADMSG;
        rc=compile_material_filtered(&rain.header[i],s,fmt,w,h,i!=8,true,
                                     i==4 ? PVR_FILTER_NONE : PVR_FILTER_BILINEAR);
        /* C051 requests the same band as C022 with point sampling. */
        if(!rc && !i)
            rc=compile_material_filtered(&rain.band_nearest,s,fmt,w,h,true,true,PVR_FILTER_NONE);
        if(rc) return rc;
        rain.ready|=1u<<i;
    }
    rain.pending=0;
    return 0;
}

static int close_rain(void) {
    int rc=dotr_ready_texture_drain(&rain.read);
    if(rc) return rc;
    for(unsigned i=0;i<9;++i)
        if(rain.surface[i].vram) pvr_txr_surface_release(&rain.surface[i]);
    memset(&rain,0,sizeof rain);
    return 0;
}

static uint32_t rain_color(const uint8_t c[4],bool textured) {
    return (uint32_t)gain(c[3])<<24 | (textured ? gain(c[0]) : c[0])<<16 |
        (textured ? gain(c[1]) : c[1])<<8 | (textured ? gain(c[2]) : c[2]);
}

/* C006's screen rectangle already has a centre and an ordering key;
 * all other draws pass object points for one projection. */
static void rain_emit(unsigned card,const ripple_point_t p[4],float depth,
                      const dotr_rain_tint_t *t,unsigned view,unsigned layers,
                      float u,float v,float width,float height,bool turn) {
    uint32_t top=rain_color(t->top,view!=4),bottom=rain_color(t->bottom,view!=4);
    unsigned first=pool.count;
    fountain_quad(p,depth,view,top,0);
    if(first==pool.count) return;
    pvr_vertex_t *dst=(pvr_vertex_t *)pool.packets+first*4;
    for(unsigned i=0;i<4;++i) {
        if(i>=2) dst[i].argb=bottom;
        if(card==26) dst[i].z=1.f;
        dst[i].u=u+(turn ? i>>1 : i&1)*width;
        dst[i].v=v+(turn ? !(i&1) : i>>1)*height;
    }
    weather_layers(dst,layers);
}

static bool rain_project(void *quad,const float *matrix,float *depth,ripple_point_t p[4]) {
    _Alignas(16) float v[4][4];
    float *points=quad;
    for(unsigned i=0;i<4;++i) points[4*i+3]=1.f;
    dotr_geom_transform_points(v,matrix,quad,4);
    float sum=0;
    for(unsigned i=0;i<4;++i) {
        p[i]=ripple_project(v[i]);
        if(!p[i].q) return false;
        sum+=v[i][3];
    }
    *depth=sum*.25f;
    return true;
}

static void rain_draw(unsigned card,void *quad,const float *matrix,const dotr_rain_tint_t *t,
                      float *depth,unsigned view,unsigned layers) {
    /* Frame-zero right/bottom edges, in the cropped texture. View 4 is
     * C022's untextured fan (the first triangle is deliberately flat). */
    static const float edge[][2]={
        {31.f/32,1.f},{59.f/64,31.f/32},{127.f/128,63.f/64},{43.f/64,127.f/128},{0,0},
        {127.f/128,63.f/64},{63.f/128,63.f/64},{63.f/128,63.f/64},{31.f/32,1.f}
    };
    ripple_point_t p[4];
    if(!weather_ready(card) || !rain_project(quad,matrix,depth,p)) return;
    rain_emit(card,p,*depth,t,view,layers,view==7 ? .5f : 0.f,card==31 ? 1.f/64 : 0.f,
              edge[view][0],edge[view][1],card==30);
}

void dotr_practice_c006_box(const float *pos,const dotr_rain_tint_t *t,float depth) {
    if(!weather_ready(6)) return;
    ripple_point_t p[4];
    int x=2048+(int)pos[0], y=2048+(int)pos[1];
    for(unsigned i=0;i<4;++i) {
        p[i]=(ripple_point_t){(uint16_t)((x+((i&1) ? 300 : -300))*16),
                              (uint16_t)((y+((i&2) ? 360 : -360))*16),1.f};
    }
    rain_emit(6,p,depth,t,9,1,1.f/16,32.f/128,14.f/16,15.f/128,true);
}

void dotr_practice_c006_mote(void *q,const float *m,const dotr_rain_tint_t *t,
                             float *depth,int strip,int frame) {
    if(!weather_ready(6)) return;
    if((unsigned)frame>=8) { pool.error=-EINVAL; return; }
    ripple_point_t p[4];
    if(!rain_project(q,m,depth,p)) return;
    if(strip)
        rain_emit(6,p,*depth,t,9,1,1.f/16,frame/8.f,14.f/16,15.f/128,false);
    else
        rain_emit(6,p,*depth,t,10,1,(frame&3)/4.f,(1+32*(frame>>2))/64.f,31.f/128,31.f/64,false);
}

void dotr_practice_c015_icon(void *q,const float *m,const dotr_rain_tint_t *t,float *depth,int frame) {
    if(!weather_ready(15)) return;
    if((unsigned)frame>=4) { pool.error=-EINVAL; return; }
    ripple_point_t p[4];
    if(!rain_project(q,m,depth,p)) return;
    rain_emit(15,p,*depth,t,11,2,(33+32*(frame>>1))/128.f,(frame&1)*33.f/64,31.f/128,31.f/64,false);
}

void dotr_practice_c015_halo(void *q,const dotr_rain_tint_t *t,float *depth) {
    rain_draw(15,q,rain_view,t,depth,4,1);
}

void dotr_practice_c022_band(void *q,const dotr_rain_tint_t *t,float *depth,int fan) {
    rain_draw(22,q,rain_view,t,depth,fan ? 4 : 0,1);
}

void dotr_practice_c026_ring(void *q,const float *m,const dotr_rain_tint_t *t,float *depth,int ring) {
    rain_draw(26,q,m,t,depth,ring ? 2 : 1,1);
}

void dotr_practice_c027_glow(void *q,const float *m,const dotr_rain_tint_t *t,float *depth,int trail) {
    rain_draw(27,q,m,t,depth,trail ? 3 : 1,trail ? 1 : 3);
}

void dotr_practice_c030_column(void *q,const float *m,const dotr_rain_tint_t *t,float *depth) {
    rain_draw(30,q,m,t,depth,2,1);
}

void dotr_practice_c031_flash(void *q,const float *m,const dotr_rain_tint_t *t,float *depth,int right) {
    rain_draw(31,q,m,t,depth,right ? 7 : 6,3);
}

void dotr_practice_c051_sheet(void *q,const float *m,const dotr_rain_tint_t *t,float *depth,int band) {
    rain_draw(51,q,m,t,depth,band ? 8 : 5,1);
}

static int finish_rain(dotr_field_packet_buffer_t *out) {
    const pvr_poly_hdr_t *headers[]={&rain.header[0],&rain.header[1],&rain.header[2],
                                     &rain.header[3],&arc.headers[12],&rain.header[4],
                                     &rain.header[5],&rain.header[5],&rain.band_nearest,
                                     &rain.header[6],&rain.header[7],&rain.header[8]};
    return effect_quad_finish(out,pool.packets,pool.count,headers);
}
