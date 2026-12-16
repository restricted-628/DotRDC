/* B272 and B636 use distinct model-owned sheets; only their confirmed ranges
 * enter the battle VRAM lease. No staging copy or live palette bank. */
#include "battle_sprite.h"

static struct {
    dotr_vram_read_t read;
    pvr_txr_surface_t surfaces[2];
    pvr_poly_hdr_t headers[2];
    dotr_battle_sprite_capture_t capture;
    unsigned prepared, pending;
} billboards;

static struct {
    dotr_vram_read_t read;
    pvr_txr_surface_t surfaces[3];
    pvr_poly_hdr_t headers[3];
    unsigned prepared;
} sway;

static int load_sheet(dotr_vram_read_t *read,const char *path,size_t bytes,
                      const dotr_model_extent_t *range,pvr_txr_surface_t *s,pvr_poly_hdr_t *header) {
    const unsigned height=range->logical_bytes/(128*2);
    if(!s->vram && pvr_txr_surface_alloc(s,128,height,PVR_TXR_SURFACE_ARGB1555,
            PVR_TXR_SURFACE_TWIDDLED,false)<0) return errno ? -errno : -ENOMEM;
    int rc=dotr_ready_texture_step(read,path,bytes,range,s,0);
    if(rc) return rc;
    uint32_t fmt=pvr_txr_surface_pvr_format(s);
    if(fmt==UINT32_MAX) return -EBADMSG;
    return compile_material(header,s,fmt,128,height,true);
}

static int prepare_sway(uint32_t medium) {
    static const dotr_model_extent_t ranges[]={
        {0,16384,16384,{
            0x51,0x52,0x43,0xe9,0x6e,0x5c,0xe8,0x17,0x56,0xd2,0x02,0x0c,0xc3,0xea,0x0f,0x5a,
            0xba,0xe2,0xbe,0x2f,0x65,0xa5,0x86,0x58,0xb1,0xd6,0xd6,0x94,0xf5,0xd6,0x45,0x30}},
        {16384,16384,16384,{
            0x29,0x96,0xbc,0x64,0xc1,0xb4,0x48,0xd8,0x2a,0x36,0x14,0xd4,0x5b,0xdb,0x17,0x74,
            0x34,0x8e,0x17,0x9a,0xff,0x45,0x2d,0xa9,0xb8,0x09,0x52,0x9d,0xd5,0x45,0x59,0x25}},
        {32768,16384,16384,{
            0x8f,0x13,0x65,0xe2,0x06,0xd8,0xf1,0x59,0xbd,0xc0,0x9a,0x05,0x98,0x62,0xb9,0x0e,
            0xe7,0x2c,0x5d,0x59,0x08,0x19,0x60,0xd6,0x7a,0x67,0x94,0xca,0xe4,0xf6,0xc7,0x78}},
    };
    if(!medium || (pool.medium && pool.medium!=medium)) return -ESTALE;
    pool.medium=medium;
    while(sway.prepared<3) {
        const unsigned i=sway.prepared;
        int rc=load_sheet(&sway.read,"/cd/UI/BATSWAY.PVR",49152,&ranges[i],&sway.surfaces[i],&sway.headers[i]);
        if(rc) return rc;
        ++sway.prepared;
    }
    return 0;
}

int dotr_battle_sway_begin(dotr_field_packet_buffer_t *out,float x,float y) {
    if(sway.prepared!=3) return -ESTALE;
    int rc=begin_span(out,x,y,false);
    if(!rc) pool.jitter=pool.sway=true;
    return rc;
}

static int prepare_billboard_sheet(uint32_t medium,unsigned i) {
    static const char *const files[]={"/cd/UI/BATBLM0.PVR","/cd/UI/BATBLM1.PVR"};
    static const dotr_model_extent_t ranges[]={
        {0,32768,32768,{
            0xaa,0xbf,0x0d,0x57,0x08,0x88,0xe3,0xf5,0xf1,0x0d,0xfa,0x26,0x87,0x2a,0x93,0x7f,
            0x22,0xd8,0x92,0xda,0x13,0xfa,0xb1,0x58,0x6a,0xa8,0x00,0x9a,0x28,0xc6,0xe6,0x6d}},
        {0,16384,16384,{
            0x44,0xd5,0x4a,0x85,0xd0,0xdb,0xb3,0x88,0xbf,0xdc,0x00,0xb9,0x74,0xea,0xb0,0xa7,
            0x01,0x6f,0x82,0xfe,0xaa,0x0e,0x27,0x2e,0xde,0xcc,0x92,0x9d,0x4c,0x16,0xe1,0x4d}},
    };
    if(!medium || (pool.medium && pool.medium!=medium)) return -ESTALE;
    pool.medium=medium;
    if(billboards.prepared & (1u<<i)) return 0;
    if(billboards.pending && billboards.pending!=i+1) return -EBUSY;
    billboards.pending=i+1;
    int rc=load_sheet(&billboards.read,files[i],ranges[i].stored_bytes,&ranges[i],
                      &billboards.surfaces[i],&billboards.headers[i]);
    if(rc) return rc;
    billboards.pending=0;
    billboards.prepared|=1u<<i;
    return 0;
}

static int prepare_billboards(uint32_t medium) {
    int rc=prepare_billboard_sheet(medium,0);
    return rc ? rc : prepare_billboard_sheet(medium,1);
}

static int close_billboards(void) {
    int rc=dotr_ready_texture_drain(&billboards.read);
    if(rc) return rc;
    rc=dotr_ready_texture_drain(&sway.read);
    if(rc) return rc;
    for(unsigned i=0;i<3;++i)
        if(sway.surfaces[i].vram) pvr_txr_surface_release(&sway.surfaces[i]);
    memset(&sway,0,sizeof(sway));
    for(unsigned i=0;i<2;++i)
        if(billboards.surfaces[i].vram) pvr_txr_surface_release(&billboards.surfaces[i]);
    memset(&billboards,0,sizeof(billboards));
    return 0;
}

int dotr_battle_billboard_begin(dotr_field_packet_buffer_t *out,float x,float y) {
    if(billboards.prepared!=3) return -ESTALE;
    int rc=begin_span(out,x,y,false);
    if(rc) return rc;
    size_t capacity=(out->capacity-out->bytes)/DOTR_EFFECT_QUAD_BYTES;
    rc=dotr_battle_sprite_begin(&billboards.capture,(void *)pool.packets,capacity<150?capacity:150);
    if(rc) pool.out=NULL;
    else pool.billboard=true;
    return rc;
}

/* Expand backwards in the unpublished span. Copy each source first:
 * its destination may overlap it, but never touches an earlier source. */
static int finish_billboards(dotr_field_packet_buffer_t *out,int invocation) {
    _Static_assert(sizeof(dotr_battle_sprite_quad_t)<=DOTR_EFFECT_QUAD_BYTES,"compact billboard");
    _Static_assert(LIMIT>=150,"B272 slots");
    size_t count;
    int rc=dotr_battle_sprite_finish(&billboards.capture,invocation,&count);
    if(invocation || pool.error || rc) return invocation ? invocation : pool.error ? pool.error : rc;
    if((uint8_t *)out->packets+out->bytes!=(uint8_t *)pool.packets) return -ESTALE;
    if(out->bytes>out->capacity || count>(out->capacity-out->bytes)/DOTR_EFFECT_QUAD_BYTES)
        return -ENOSPC;
    for(unsigned n=count;n;) {
        const unsigned i=--n;
        const dotr_battle_sprite_quad_t q=billboards.capture.quads[i];
        if(q.model_texture>1) return -EINVAL;
        pool.kinds[i]=q.model_texture;
        pool.keys[i]=dotr_effect_ot_key(q.order);
        uint32_t color=(gain(q.rgba[3])<<24)|(gain(q.rgba[0])<<16)|(gain(q.rgba[1])<<8)|gain(q.rgba[2]);
        pvr_vertex_t *v=(pvr_vertex_t *)pool.packets+i*4;
        for(unsigned j=0;j<4;++j) {
            const dotr_battle_sprite_vertex_t *p=&q.vertex[j];
            v[j]=(pvr_vertex_t){.flags=j==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
                .x=p->x*0.0625f-pool.x,.y=p->y*0.0625f-pool.y,.z=p->reciprocal_w,
                .u=p->u*(1.0f/2048),.v=p->v*(q.model_texture?1.0f/1024:1.0f/2048),.argb=color};
        }
    }
    const pvr_poly_hdr_t *headers[]={&billboards.headers[0],&billboards.headers[1]};
    return dotr_effect_finish_quads(out,pool.keys,pool.kinds,count,headers,pool.order,pool.sorted);
}
