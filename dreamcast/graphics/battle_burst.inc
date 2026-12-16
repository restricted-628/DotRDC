/* Two-corner battle sprites. One set of immutable model sheets for all
 * retained frames. Only allocate the slots used by the active controller. */
#include "dreamcast/battle_burst.h"

static const dotr_model_extent_t burst_ranges[] = {
    {0,16384,16384,{
        0xa8,0x4d,0x5a,0xe1,0x42,0x68,0x46,0x93,0x41,0x8c,0xd6,0xb6,0x7d,0x6e,0x2a,0x3a,
        0x3d,0xaf,0x64,0x9c,0xe5,0x2a,0xed,0xe8,0xc0,0xe6,0x12,0x47,0x00,0xbf,0x3c,0x46}},
    {16384,16384,16384,{
        0x95,0x22,0x4a,0x60,0x26,0x1a,0xaf,0x21,0x41,0x4b,0x5d,0xcd,0x24,0x59,0xdf,0x84,
        0x6c,0x7a,0x10,0x39,0x7f,0x4f,0x93,0x02,0x9a,0x31,0xe0,0x1f,0x1a,0x49,0x68,0xe2}},
    {32768,32768,32768,{
        0x92,0x42,0x0e,0xb6,0xdb,0x20,0x79,0xcc,0xfe,0xff,0xed,0xce,0xea,0x0c,0xc5,0x46,
        0xb2,0xf4,0x21,0x3d,0x8a,0x69,0x1f,0x80,0x30,0x58,0xbc,0xe7,0x7f,0xa1,0xe3,0xb0}},
    {65536,32768,32768,{
        0xee,0xc9,0x54,0x43,0x74,0x0f,0xfc,0x56,0x79,0x9c,0xda,0xd2,0x3a,0xca,0x82,0x36,
        0x68,0x32,0x25,0x54,0xbb,0x66,0x02,0x8e,0x30,0x98,0x4f,0xcb,0xab,0x73,0xa5,0x31}},
    {98304,6144,6144,{
        0x04,0x05,0xb4,0xae,0x95,0xe6,0x3e,0x1b,0x8d,0x59,0xc3,0x9a,0xbd,0x06,0x5a,0xcf,
        0xec,0x49,0x1a,0xbd,0x63,0x12,0xa8,0x2b,0x00,0xb7,0xc9,0x8f,0xde,0x97,0x63,0x1f}},
    {104448,32768,32768,{
        0x0e,0x89,0xe0,0x91,0x48,0xd1,0x45,0xf3,0x2f,0x36,0x48,0xd7,0x27,0x45,0xf6,0x8c,
        0xc7,0x2e,0x70,0xf2,0xa9,0xfd,0x07,0x70,0xa0,0xb4,0x17,0x1e,0x8f,0x3f,0x51,0x8d}},
    {137216,32768,32768,{
        0x76,0xb2,0x06,0x1a,0xdf,0x47,0xf0,0xb8,0xd9,0x2c,0xca,0x76,0x3a,0xe7,0xb4,0x53,
        0x23,0xe2,0x06,0x5c,0xb8,0xa5,0xde,0x64,0x38,0x47,0x33,0x14,0xde,0xc9,0xd2,0x2b}},
};

typedef struct {
    pvr_txr_surface_t surface;
    pvr_sprite_hdr_t headers[2];
    bool ready;
} burst_sheet_t;

static struct {
    dotr_vram_read_t read;
    burst_sheet_t sheets[7];
    unsigned pending;
} burst;

static const uint8_t *burst_slots(unsigned mask) {
    static const uint8_t sets[][4]={{0,1,7,7},{0,1,2,7},{3,4,7,7},{3,5,6,7}};
    switch(mask) {
        case DOTR_POOL_BURST: return sets[0];
        case DOTR_POOL_BOLT: return sets[1];
        case DOTR_POOL_TWIN: return sets[2];
        case DOTR_POOL_SWIRL: return sets[3];
        default: return NULL;
    }
}

static int prepare_burst(uint32_t medium,const uint8_t *slots) {
    if(!medium || (pool.medium && pool.medium!=medium)) return -ESTALE;
    pool.medium=medium;
    for(;*slots<7;++slots) {
        unsigned i=*slots;
        burst_sheet_t *b=&burst.sheets[i];
        if(b->ready) continue;
        if(burst.pending && burst.pending!=i+1) return -EBUSY;
        unsigned height=i<2 ? 64 : 128;
        pvr_txr_surface_t *s=&b->surface;
        if(!s->vram && pvr_txr_surface_alloc(s,128,height,
                i==4 || i==5 ? PVR_TXR_SURFACE_ARGB1555 : PVR_TXR_SURFACE_ARGB4444,
                i==4 ? PVR_TXR_SURFACE_VQ : PVR_TXR_SURFACE_TWIDDLED,false)<0)
            return errno ? -errno : -ENOMEM;
        burst.pending=i+1;
        int rc=dotr_ready_texture_step(&burst.read,"/cd/UI/BATBURST.PVR",169984,&burst_ranges[i],s,0);
        if(rc) return rc;
        burst.pending=0;
        uint32_t fmt=pvr_txr_surface_pvr_format(s);
        if(fmt==UINT32_MAX) return -EBADMSG;
        pvr_sprite_cxt_t c;
        pvr_sprite_cxt_txr(&c,PVR_LIST_TR_POLY,fmt,128,height,s->vram,PVR_FILTER_BILINEAR);
        c.gen.culling=PVR_CULLING_NONE;
        c.gen.fog_type=PVR_FOG_DISABLE;
        c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
        c.depth.write=PVR_DEPTHWRITE_DISABLE;
        c.blend.src=PVR_BLEND_SRCALPHA;
        c.txr.env=PVR_TXRENV_MODULATEALPHA;
        c.txr.uv_clamp=PVR_UVCLAMP_UV;
        for(unsigned j=0;j<2;++j) {
            c.blend.dst=j ? PVR_BLEND_ONE : PVR_BLEND_INVSRCALPHA;
            pvr_sprite_compile(&b->headers[j],&c);
        }
        b->ready=true;
    }
    return 0;
}

static int close_burst(void) {
    int rc=dotr_ready_texture_drain(&burst.read);
    if(rc) return rc;
    for(unsigned i=0;i<7;++i)
        if(burst.sheets[i].surface.vram) pvr_txr_surface_release(&burst.sheets[i].surface);
    memset(&burst,0,sizeof(burst));
    return 0;
}

int dotr_battle_burst_begin(dotr_field_packet_buffer_t *out,float x,float y,unsigned selector) {
    const uint8_t *slots=burst_slots(dotr_battle_burst_mask(selector));
    if(!slots) return -EINVAL;
    for(unsigned i=0;slots[i]<7;++i)
        if(!burst.sheets[slots[i]].ready) return -ESTALE;
    int rc=begin_span(out,x,y,false);
    if(!rc) pool.burst=slots;
    return rc;
}

typedef struct {
    uint16_t x0,y0,x1,y1,u0,v0,u1,v1;
    float z;
    uint32_t color;
    uint16_t key;
    uint8_t image,additive;
} burst_record_t;
_Static_assert(2*sizeof(burst_record_t)<=sizeof(packet_t),"sort inside packet budget");

void dotr_battle_burst(const dotr_burst_t *s,const void *a,const void *b,const void *matrix,int front) {
    if(!pool.out || pool.error) return;
    if(!pool.burst || !a || !b || !s || !matrix || s->sheet>=3 ||
       pool.burst[s->sheet]>=7 || s->additive>1) {
        pool.error=-EINVAL;
        return;
    }
    if(!s->c.a) return;
    _Alignas(16) float p[2][4];
    memcpy(p[0],a,12);
    memcpy(p[1],b,12);
    dotr_geom_transform_points(p,matrix,p,2);
    ripple_point_t lo=ripple_project(p[0]),hi=ripple_project(p[1]);
    if(!lo.q || !hi.q || lo.x==hi.x || lo.y==hi.y) return;
    if(pool.count>=(pool.out->capacity-pool.out->bytes)/sizeof(packet_t)) {
        pool.error=-ENOSPC;
        return;
    }
    float depth=(p[0][3]+p[1][3])*0.5f;
    burst_record_t *records=(void *)pool.packets;
    records[pool.count++]=(burst_record_t){
        lo.x,lo.y,hi.x,hi.y,s->u0,s->v0,s->u1,s->v1,front ? 1.f : hi.q,
        (gain(s->c.a)<<24)|(gain(s->c.r)<<16)|(gain(s->c.g)<<8)|gain(s->c.b),
        front ? 0 : depth>=DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : (unsigned)depth,
        pool.burst[s->sheet],s->additive};
}

/* Stable descending radix passes over the 12-bit order key. Walk the
 * first input backwards to keep newest first within each equal key. */
static void burst_pass(burst_record_t *dst,const burst_record_t *src,unsigned n,unsigned shift) {
    unsigned bins[64]={0};
    for(unsigned i=0;i<n;++i) ++bins[(src[i].key>>shift)&63];
    for(unsigned i=64,start=0;i;) {
        unsigned size=bins[--i];
        bins[i]=start;
        start+=size;
    }
    for(unsigned i=0;i<n;++i) {
        const burst_record_t *r=&src[shift ? i : n-1-i];
        dst[bins[(r->key>>shift)&63]++]=*r;
    }
}

static int finish_burst(dotr_field_packet_buffer_t *out) {
    if(out->bytes>out->capacity || pool.count>(out->capacity-out->bytes)/sizeof(packet_t))
        return -ENOSPC;
    burst_record_t *r=(void *)pool.packets;
    burst_pass(r+pool.count,r,pool.count,0);
    burst_pass(r,r+pool.count,pool.count,6);
    for(unsigned i=pool.count;i;) {
        const burst_record_t t=r[--i];
        packet_t *p=&pool.packets[i];
        p->header=burst.sheets[t.image].headers[t.additive];
        p->header.argb=t.color;
        float x=t.x0/16.f-pool.x,y=t.y0/16.f-pool.y;
        float x1=t.x1/16.f-pool.x,y1=t.y1/16.f-pool.y;
        float u=t.u0/2048.f,u1=t.u1/2048.f;
        float scale=t.image<2 ? 1.f/1024 : 1.f/2048;
        float v=t.v0*scale,v1=t.v1*scale;
        p->sprite=(pvr_sprite_txr_t){
            .flags=PVR_CMD_VERTEX_EOL,.ax=x,.ay=y1,.az=t.z,.bx=x,.by=y,.bz=t.z,
            .cx=x1,.cy=y,.cz=t.z,.dx=x1,.dy=y1,.auv=PVR_PACK_16BIT_UV(u,v1),
            .buv=PVR_PACK_16BIT_UV(u,v),.cuv=PVR_PACK_16BIT_UV(u1,v)};
    }
    out->bytes+=pool.count*sizeof(packet_t);
    return 0;
}
