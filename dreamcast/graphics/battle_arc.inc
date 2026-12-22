/* Radial battle effects. The actor slots are local to the selected
 * member. Shared texture 15 occupies two separately verified reads. */
#include "dreamcast/battle_arc.h"
#include <stdlib.h>
#include <limits.h>

static const struct {
    const char *path;
    uint32_t bytes;
    dotr_model_extent_t range;
} arc_media[]={
    {"/cd/UI/BATRAD.PVR",65536,{0,16384,16384,{
        0x20,0xae,0x0c,0x15,0x52,0x65,0xe0,0x47,0x12,0xad,0x98,0x83,0x44,0xf5,0x1d,0x4a,
        0x41,0x9d,0x14,0xeb,0x72,0xfe,0xc0,0xb8,0xa1,0x07,0x47,0x03,0x18,0x15,0x02,0x8b}}},
    {"/cd/UI/BATARC.PVR",163840,{0,16384,16384,{
        0x2d,0xce,0xe7,0x57,0x1c,0xb8,0x23,0x50,0x8f,0xb4,0xa2,0x70,0xa4,0x92,0xe7,0x93,
        0x2c,0x91,0x4e,0xfa,0x7e,0xd4,0x6a,0x1e,0xd0,0x32,0x7a,0xab,0x1c,0xd6,0xe7,0x0f}}},
    {"/cd/UI/BATBLM1.PVR",16384,{0,16384,16384,{
        0x44,0xd5,0x4a,0x85,0xd0,0xdb,0xb3,0x88,0xbf,0xdc,0x00,0xb9,0x74,0xea,0xb0,0xa7,
        0x01,0x6f,0x82,0xfe,0xaa,0x0e,0x27,0x2e,0xde,0xcc,0x92,0x9d,0x4c,0x16,0xe1,0x4d}}},
    {"/cd/UI/BATSHOW.PVR",131072,{32768,16384,16384,{
        0x2c,0xe8,0x33,0xc1,0x8e,0xd1,0xf6,0x11,0x34,0x33,0x2f,0x00,0x0b,0xb4,0x11,0xe6,
        0x22,0xe1,0xce,0xa3,0xb2,0xfe,0x49,0xde,0x2a,0x7e,0x10,0x7d,0x7d,0x96,0x14,0x53}}},
    {"/cd/UI/BATSHOW.PVR",131072,{0,16384,16384,{
        0xc2,0x0a,0x98,0x7a,0x9d,0xa1,0x0b,0x3f,0x1d,0x9a,0x7e,0xe0,0xaf,0xee,0x37,0xaa,
        0xdf,0x89,0x9f,0x9e,0x27,0x1e,0x78,0xcc,0xa0,0x42,0x9e,0x9c,0x84,0xdd,0x18,0x6c}}},
    {"/cd/UI/BATARC.PVR",163840,{16384,32768,32768,{
        0x41,0x5c,0xd8,0xe0,0x16,0xee,0x4a,0x1d,0xd2,0xf7,0x3a,0xf2,0xd0,0x8e,0xca,0x55,
        0x84,0xb4,0x47,0x81,0xd6,0xaf,0xe2,0x6c,0xd2,0xd1,0xfa,0x9c,0xa4,0x8b,0xba,0xfb}}},
    {"/cd/UI/BATLINE.PVR",32768,{16384,16384,16384,{
        0x1b,0x41,0xec,0x2a,0xac,0x78,0x03,0x1f,0x13,0xd7,0x35,0x5e,0xcf,0xba,0xac,0xeb,
        0x5f,0x86,0x3d,0x08,0x0d,0x09,0xa9,0x85,0x77,0x10,0x6f,0xf5,0xff,0xc5,0xb9,0xa4}}},
    {"/cd/UI/BATARC.PVR",163840,{49152,16384,16384,{
        0xa5,0x6d,0x80,0x66,0xf5,0xd3,0x07,0x69,0x10,0xb7,0x91,0xea,0x6e,0x73,0xd6,0x63,
        0xbb,0xc9,0x97,0x53,0xc3,0x69,0x66,0x7d,0x06,0xf7,0x99,0xc1,0x84,0xab,0xe3,0x23}}},
    {"/cd/UI/BATORBIT.PVR",131072,{32768,16384,16384,{
        0x38,0x26,0x7b,0xa4,0xc7,0x92,0xd6,0x2f,0xad,0x3c,0x25,0xf8,0x71,0xa8,0x13,0x57,
        0xdd,0x12,0xf5,0xe7,0x7e,0xe7,0xc9,0x8f,0x39,0x06,0x27,0xa6,0x4c,0xe4,0x31,0xbd}}},
    {"/cd/UI/BATBURST.PVR",169984,{65536,32768,32768,{
        0xee,0xc9,0x54,0x43,0x74,0x0f,0xfc,0x56,0x79,0x9c,0xda,0xd2,0x3a,0xca,0x82,0x36,
        0x68,0x32,0x25,0x54,0xbb,0x66,0x02,0x8e,0x30,0x98,0x4f,0xcb,0xab,0x73,0xa5,0x31}}},
    {"/cd/UI/BATARC.PVR",163840,{65536,16384,16384,{
        0x2c,0xe3,0x89,0xc7,0x6f,0xde,0xb8,0x51,0x4e,0x77,0x0b,0xbc,0x80,0x8e,0x1c,0x03,
        0x38,0xaf,0xa4,0xa3,0x73,0x3b,0xc9,0xa6,0x49,0x28,0x38,0xec,0xfa,0x66,0x27,0xc6}}},
    {"/cd/UI/BATARC.PVR",163840,{81920,16384,16384,{
        0xc0,0x5e,0x69,0x07,0xb7,0x1f,0x94,0x68,0x52,0x18,0xc2,0xaa,0xd7,0xa5,0x7f,0x94,
        0x9b,0x65,0xde,0xc4,0x59,0xcb,0xfb,0x97,0x85,0x56,0x19,0xdb,0x5e,0x84,0x1a,0x50}}},
    {"/cd/UI/BATARC.PVR",163840,{98304,32768,32768,{
        0xc8,0x23,0xb1,0x4d,0x4a,0x56,0x54,0x73,0xf4,0xac,0x96,0x06,0x05,0x9f,0xd1,0x37,
        0x84,0xaf,0x3b,0xa6,0x10,0xac,0x31,0x0a,0x46,0xf7,0x8f,0xf0,0x9b,0x11,0xbc,0x4d}}},
    {"/cd/UI/BATARC.PVR",163840,{131072,32768,32768,{
        0x0b,0x8c,0x71,0x67,0x7a,0x15,0xd0,0x49,0xf3,0xff,0x17,0xfb,0x57,0xd9,0xd0,0x51,
        0x4e,0x41,0x76,0x85,0x57,0x86,0x82,0xce,0x6d,0x43,0x4d,0x9d,0x5d,0x64,0x0e,0x2a}}},
    {"/cd/UI/BATRAD.PVR",65536,{16384,8192,8192,{
        0x83,0xe9,0x34,0xd1,0x92,0x75,0x8e,0x6f,0x52,0xa3,0xd9,0x9e,0x68,0xfd,0x15,0x1c,
        0x4c,0x31,0x7a,0x17,0xd7,0xc2,0xee,0x4f,0x22,0x54,0x50,0x68,0xa1,0x5f,0x86,0xea}}},
    {"/cd/UI/BATCOL.PVR",16384,{0,8192,8192,{
        0x88,0xcf,0x48,0x3d,0xff,0x20,0x63,0xf3,0x01,0x92,0x1c,0xa8,0xe2,0x28,0xe6,0x5d,
        0x7f,0xcb,0x0b,0x32,0x7e,0x42,0xc2,0xf1,0xc8,0xc7,0xe8,0x0e,0x57,0xa9,0x98,0xdb}}},
    {"/cd/UI/BATCOL.PVR",16384,{8192,8192,8192,{
        0xa5,0x3c,0x86,0x01,0xc1,0x56,0xf7,0xba,0xe3,0xd9,0xf6,0x52,0x63,0xf3,0xd9,0x29,
        0xf5,0x42,0xa9,0x7f,0x4e,0x7f,0xda,0x37,0x91,0xfb,0xd6,0x25,0x10,0xc0,0xda,0x90}}},
    {"/cd/UI/BATBOLT.PVR",65536,{0,16384,16384,{
        0x34,0x6a,0x52,0x72,0xd9,0x55,0xb6,0xf0,0xbb,0x98,0xaa,0x13,0x9e,0x08,0x8e,0x96,
        0x7f,0x69,0xb2,0x13,0xa0,0xfb,0xa4,0xd6,0x4d,0x83,0xd0,0xc6,0x30,0x98,0x5a,0xd2}}},
    {"/cd/UI/BATBOLT.PVR",65536,{16384,16384,16384,{
        0x65,0xd0,0x3c,0x5d,0xb5,0x3f,0x79,0x20,0x21,0x88,0xe3,0xff,0x9a,0x58,0x7d,0x54,
        0x1e,0x0a,0xf1,0x17,0x93,0xcf,0x31,0x09,0x4e,0x5a,0x35,0x26,0xb7,0x2c,0xfe,0x3b}}},
    {"/cd/UI/BATBOLT.PVR",65536,{32768,16384,16384,{
        0x01,0x09,0xe9,0x21,0x8d,0x4a,0x1d,0x03,0x47,0xd8,0xf3,0x26,0xa1,0x12,0x84,0xbb,
        0x9d,0xe0,0x75,0xba,0x0d,0xf9,0x1d,0xc0,0x98,0x7d,0x12,0xa3,0xc7,0x12,0x96,0x71}}},
    {"/cd/UI/BATBOLT.PVR",65536,{49152,16384,16384,{
        0x6a,0x99,0x0a,0x6e,0x27,0xad,0x09,0x9d,0x4f,0x24,0xc6,0xd9,0x41,0x76,0xa6,0x5a,
        0x29,0x25,0xbb,0x32,0xa6,0xad,0x36,0xb4,0xf2,0x59,0x90,0xa2,0xe2,0x80,0x6d,0x11}}},
};
static const struct {
    unsigned recipe;
    uint8_t count, sheets[4];
} arc_recipes[]={
    {DOTR_POOL_RECIPE(110u),2,{6,16}},
    {DOTR_POOL_RECIPE(459u),2,{7,17}},
    {DOTR_POOL_RECIPE(460u),2,{6,16}},
    {DOTR_POOL_RECIPE(469u),2,{4,18}},
    {DOTR_POOL_RECIPE(164u),2,{6,16}},
    {DOTR_POOL_RECIPE(586u),2,{7,17}},
    {DOTR_POOL_RECIPE(609u),2,{7,17}},
    {DOTR_POOL_RECIPE(210u),2,{6,16}},
    {DOTR_POOL_RECIPE(536u),2,{6,16}},
    {DOTR_POOL_RECIPE(559u),2,{8,19}},
    {DOTR_POOL_RECIPE(410u),2,{7,17}},
    {DOTR_POOL_RECIPE(497u),2,{4,18}},
    {DOTR_POOL_RECIPE(190u),2,{6,16}},
    {DOTR_POOL_RECIPE(75u),2,{1,4}},
    {DOTR_POOL_RECIPE(76u),1,{1}},
    {DOTR_POOL_RECIPE(171u),1,{2}},
    {DOTR_POOL_RECIPE(42u),1,{1}},
    {DOTR_POOL_RECIPE(155u),1,{1}},
    {DOTR_POOL_RECIPE(160u),1,{1}},
    {DOTR_POOL_RECIPE(473u),1,{1}},
    {DOTR_POOL_RECIPE(24u),1,{1}},
    {DOTR_POOL_RECIPE(50u),1,{1}},
    {DOTR_POOL_RECIPE(239u),1,{1}},
    {DOTR_POOL_RECIPE(251u),3,{2,5,13}},
    {DOTR_POOL_RECIPE(368u),3,{2,5,14}},
    {DOTR_POOL_RECIPE(480u),3,{1,15,2}},
    {DOTR_POOL_RECIPE(109u),3,{1,15,10}},
    {DOTR_POOL_RECIPE(240u),3,{1,13,4}},
    {DOTR_POOL_RECIPE(95u),3,{1,15,3}},
    {DOTR_POOL_RECIPE(213u),3,{5,15,2}},
    {DOTR_POOL_RECIPE(534u),3,{5,13,3}},
    {DOTR_POOL_RECIPE(35u),1,{0}},
    {DOTR_POOL_RECIPE(77u),3,{1,2,3}},
    {DOTR_POOL_RECIPE(90u),2,{1,2}},
    {DOTR_POOL_RECIPE(208u),3,{3,2,4}},
    {DOTR_POOL_RECIPE(230u),2,{5,2}},
    {DOTR_POOL_RECIPE(245u),3,{1,6,2}},
    {DOTR_POOL_RECIPE(254u),2,{7,5}},
    {DOTR_POOL_RECIPE(288u),2,{8,2}},
    {DOTR_POOL_RECIPE(478u),3,{1,8,2}},
    {DOTR_POOL_RECIPE(525u),3,{8,2,5}},
    {DOTR_POOL_RECIPE(772u),3,{6,2,9}},
    {DOTR_POOL_RECIPE(843u),4,{5,1,2,10}},
};
static struct {
    dotr_vram_read_t reader;
    pvr_txr_surface_t sheets[20];
    bool loaded[sizeof arc_media/sizeof *arc_media], colors_ready;
    unsigned pending, prepared;
    pvr_poly_hdr_t headers[15];
} arc;

static int arc_index(unsigned recipe) {
    for(unsigned i=0;i<sizeof arc_recipes/sizeof *arc_recipes;++i)
        if(recipe==arc_recipes[i].recipe) return i;
    return -1;
}

/* The verified rectangle sets for these members use shared 15 but
 * never shared 2. No smoke emitter can select it dynamically either. */
static bool arc_uses_shared2(unsigned index) {
    switch(arc_recipes[index].recipe) {
        case DOTR_POOL_RECIPE(35u): case DOTR_POOL_RECIPE(213u):
        case DOTR_POOL_RECIPE(254u): case DOTR_POOL_RECIPE(534u): return false;
        default: return true;
    }
}

static int arc_color_headers(void) {
    if(arc.colors_ready) return 0;
    for(unsigned i=12;i<=14;++i) {
        pvr_poly_cxt_t c;
        pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);
        c.gen.shading=PVR_SHADE_GOURAUD;
        c.gen.culling=PVR_CULLING_NONE;
        c.gen.fog_type=PVR_FOG_DISABLE;
        c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
        c.depth.write=PVR_DEPTHWRITE_DISABLE;
        c.blend.src=i==14 ? PVR_BLEND_INVDESTCOLOR : PVR_BLEND_SRCALPHA;
        c.blend.dst=i==14 ? PVR_BLEND_ZERO : i==13 ? PVR_BLEND_INVSRCALPHA : PVR_BLEND_ONE;
        pvr_poly_compile(&arc.headers[i],&c);
        uint32_t words[8];
        memcpy(words,&arc.headers[i],sizeof words);
        if(!sh4der_poly_hdr_ok(words)) return -EBADMSG;
    }
    arc.colors_ready=true;
    return 0;
}

static int prepare_arc(uint32_t medium,unsigned index) {
    if(!medium || (pool.medium && medium!=pool.medium)) return -ESTALE;
    if(pool.out || (arc.pending && arc.pending!=index+1)) return -EBUSY;
    if(arc.prepared==index+1) return 0;
    pool.medium=medium;
    arc.pending=index+1;
    for(unsigned slot=0;slot<6;++slot) {
        if(slot>=arc_recipes[index].count && slot<4) continue;
        if(slot==4 && !arc_uses_shared2(index)) continue;
        unsigned id=slot>=4 ? slot+7 : arc_recipes[index].sheets[slot];
        unsigned w=id>=13 && id<16 ? 32 : id==12 ? 256 : 128;
        unsigned h=id==5 || id==9 || (id>=12 && id<16) ? 128 : 64;
        pvr_txr_surface_t *s=&arc.sheets[id];
        if(!s->vram && pvr_txr_surface_alloc(s,w,h,
                id==1 || id==5 || id==9 ? PVR_TXR_SURFACE_ARGB4444 : PVR_TXR_SURFACE_ARGB1555,
                PVR_TXR_SURFACE_TWIDDLED,false)<0) return errno ? -errno : -ENOMEM;
        unsigned first=id+(id>12);
        for(unsigned part=first;part<=first+(id==12);++part) {
            if(arc.loaded[part]) continue;
            int rc=dotr_ready_texture_step(&arc.reader,arc_media[part].path,arc_media[part].bytes,
                                           &arc_media[part].range,s,(part-first)*32768);
            if(rc) return rc;
            arc.loaded[part]=true;
        }
        uint32_t fmt=pvr_txr_surface_pvr_format(s);
        if(fmt==UINT32_MAX) return -EBADMSG;
        for(unsigned i=0;i<2;++i) {
            int rc=compile_material(&arc.headers[slot+i*6],s,fmt,w,h,!i);
            if(rc) return rc;
        }
    }
    int rc=arc_color_headers();
    if(rc) return rc;
    arc.prepared=index+1;
    arc.pending=0;
    return 0;
}

static int close_arc(void) {
    int rc=dotr_ready_texture_drain(&arc.reader);
    if(rc) return rc;
    for(unsigned i=0;i<sizeof arc.sheets/sizeof *arc.sheets;++i)
        if(arc.sheets[i].vram) pvr_txr_surface_release(&arc.sheets[i]);
    memset(&arc,0,sizeof arc);
    return 0;
}

int dotr_battle_arc_begin(dotr_field_packet_buffer_t *out,float x,float y,unsigned selector) {
    int index=arc_index(dotr_battle_arc_mask(selector));
    if(index<0 || arc.pending || arc.prepared!=(unsigned)index+1) return -ESTALE;
    int rc=begin_span(out,x,y,false);
    if(!rc) pool.arc=true;
    return rc;
}

/* Packet storage belongs to the current ordered span. Expand subtractive
 * draws only after sorting, with inversion local to the same silhouette. */
static int finish_arc(dotr_field_packet_buffer_t *out) {
    if(!pool.count) return 0;
    orbit_quad_t *q=(void *)pool.packets;
    orbit_order(q,pool.count);
    /* Sort at a fixed stride, then compact the triangle fans forward.
     * Mark run boundaries before expanding headers and blend passes
     * backwards. No second packet arena or draw reordering. */
    unsigned prior=UINT_MAX;
    size_t bytes=0;
    pvr_vertex_t *base=(void *)q,*tail=base;
    for(unsigned i=0;i<pool.count;++i) {
        unsigned kind=q[i].v[1].oargb;
        unsigned n=q[i].v[2].flags==PVR_CMD_VERTEX_EOL ? 3 : 4;
        unsigned header=kind>=16 || prior!=kind;
        prior=kind;
        bytes+=(n*sizeof(*base)+header*sizeof(pvr_poly_hdr_t))*(kind>=16 ? 3 : 1);
        dotr_packet_move(tail,&q[i],n*sizeof(*tail));
        tail[0].oargb=header;
        tail[n-1].oargb=n;
        tail+=n;
    }
    if(bytes>out->capacity-out->bytes) return -ENOSPC;
    uint8_t *end=(uint8_t *)base+bytes;
    while(tail!=base) {
        unsigned n=tail[-1].oargb;
        tail-=n;
        unsigned kind=tail[1].oargb,header=tail[0].oargb;
        for(unsigned j=0;j<n;++j) tail[j].oargb=0;
        unsigned passes=kind>=16 ? 3 : 1;
        for(unsigned pass=0;pass<passes;++pass) {
            bool invert=pass!=passes/2;
            end-=n*sizeof(*tail);
            dotr_packet_move(end,tail,n*sizeof(*tail));
            if(invert) {
                pvr_vertex_t *v=(void *)end;
                for(unsigned j=0;j<n;++j) v[j].argb=UINT32_MAX;
            }
            if(header) {
                end-=sizeof(pvr_poly_hdr_t);
                memcpy(end,&arc.headers[invert ? 14 : (kind&15)],sizeof(pvr_poly_hdr_t));
            }
        }
    }
    out->bytes+=bytes;
    return 0;
}

extern int ShFx_isTimer(void *);
extern int ShFx_isPartsTimer(void *);
extern void ShFx_AdjustPoint(void *,void *);
extern void ShFx_Vec2Rot(const void *,void *);
extern float ShFx_GetDrawSize(float,float);
extern int SzEffect_GetFrom(void);
extern int SzEffect_GetRef2(int,int,void *);
extern void RhView_GetWorldScreenMatrix(void *);
extern void RhGeom_GetScaleRotXYZTransMatrix(void *,void *,void *,void *);
extern void RhGeom_MulMatrix(void *,void *);
extern float RhGeom_GetVectorScalor(const void *);

typedef struct {
    int category;
    uint8_t slot, blend;
    uint16_t reserved;
    int left,right,top,bottom;
} arc_rect_t;

static arc_rect_t arc_rect(const void *table,unsigned index) {
    arc_rect_t r;
    memcpy(&r,(const uint8_t *)table+index*sizeof r,sizeof r);
    return r;
}

static arc_rect_t arc_cell(unsigned slot,unsigned blend,unsigned frame) {
    int u=(frame&3)*32, v=(frame>>2)*32;
    return (arc_rect_t){5,slot,blend,0,u,u+32,v,v+32};
}

static uint32_t arc_color(unsigned r,unsigned g,unsigned b,unsigned a) {
    return (gain(a)<<24)|(gain(r)<<16)|(gain(g)<<8)|gain(b);
}

static void arc_emit(const ripple_point_t *p,float key,const arc_rect_t *r,
                     const uint32_t color[4],unsigned rotation) {
    if(pool.error || !(key>=0)) return;
    unsigned kind=12;
    float u[2]={0}, v[2]={0};
    if(r && r->category) {
        unsigned slot;
        if(r->category==4 && r->slot==15) slot=5;
        else if(r->category==4 && r->slot==2 && arc_uses_shared2(arc.prepared-1)) slot=4;
        else if(r->category==5 && r->slot<arc_recipes[arc.prepared-1].count) slot=r->slot;
        else { pool.error=-ENOENT; return; }
        unsigned id=slot>=4 ? slot+7 : arc_recipes[arc.prepared-1].sheets[slot];
        float width=id>=13 && id<16 ? 32 : id==12 ? 256 : 128;
        float height=id==5 || id==9 || (id>=12 && id<16) ? 128 : 64;
        if(r->left>=r->right || r->top>=r->bottom) return;
        u[0]=(r->left+0.5f)/width; u[1]=(r->right-0.5f)/width;
        v[0]=(r->top+0.5f)/height; v[1]=(r->bottom-0.5f)/height;
        kind=slot;
    }
    if(r && r->blend==1) kind+=kind==12 ? 1 : 6;
    if(r && r->blend==3) kind+=16;
    unsigned n=pool.count;
    fountain_quad(p,key,kind,color[0],0);
    if(n==pool.count) return;
    pvr_vertex_t *out=(pvr_vertex_t *)pool.packets+4*n;
    if(r && !r->category) out[2].flags=PVR_CMD_VERTEX_EOL;
    for(unsigned i=0;i<4;++i) {
        static const uint8_t uv[4][4]={{0,1,2,3},{1,3,0,2},{3,2,1,0},{2,0,3,1}};
        unsigned j=uv[rotation][i];
        out[i].argb=color[i];
        out[i].u=u[j&1];
        out[i].v=v[j>>1];
    }
}

static void arc_matrix(float m[16],void *pos,void *rot) {
    float local[16];
    RhView_GetWorldScreenMatrix(m);
    RhGeom_GetScaleRotXYZTransMatrix(local,NULL,rot,pos);
    RhGeom_MulMatrix(m,local);
}

static bool arc_project(float m[16],const void *xyz,ripple_point_t *p,float *depth) {
    float v[4];
    dotr_geom_transform_points(v,m,xyz,1);
    *depth=v[3];
    *p=ripple_project(v);
    return fountain_visible(*p);
}

static ripple_point_t arc_offset(ripple_point_t p,float x,float y) {
    p.x=(int)(p.x+x);
    p.y=(int)(p.y+y);
    return p;
}

static void arc_square(ripple_point_t c,float w,float key,const arc_rect_t *rect,
                       uint32_t color,unsigned rotation) {
    ripple_point_t corners[]={arc_offset(c,-w,-w),arc_offset(c,w,-w),
                              arc_offset(c,-w,w),arc_offset(c,w,w)};
    arc_emit(corners,key,rect,(uint32_t[]){color,color,color,color},rotation);
}

/* Work layouts are shared with the member controllers, never retained. */
typedef struct { float x,y,z,w; } arc_position_t;
typedef struct {
    float x, y, z;
} arc_xyz_t;
typedef struct {
    uint8_t life;
    uint8_t pad1;
    uint8_t max;
    uint8_t flags;
    arc_xyz_t pos;
    arc_xyz_t vel;
    arc_xyz_t acc;
} arc_particle_t;
typedef struct {
    uint8_t drawn;
    uint8_t pad1[3];
    uint8_t flags;
    uint8_t pad5[3];
    arc_particle_t *parts;
    int16_t idx[8];
    uint8_t pad1C;
    uint8_t count;
    uint8_t sub;
    uint8_t texid;
    uint8_t size;
    uint8_t shift;
    uint8_t b, g, r, a;
    float scale;
    float dscale;
    float grav;
    float floor;
} arc_emitter_t;
typedef struct arc_pool_t {
    uint8_t kind;
    uint8_t pad1[3];
    float x, y, z;
} arc_pool_t;
typedef struct arc_spline_t {
    int32_t n;
    float x[8];
    float y[8];
    float z[8];
    arc_position_t out[28];
} arc_spline_t;
typedef struct arc_blade_t {
    uint8_t kind;
    uint8_t pad1[3];
    uint8_t flags;
    uint8_t b5;
    uint8_t b6;
    uint8_t pad7;
    arc_pool_t *pool;
    int16_t idx[2][9];
    uint8_t slot;
    uint8_t count;
    uint8_t selA;
    uint8_t selB;
    uint8_t type;
    uint8_t pad35;
    int16_t vset;
    float t1;
    float t2;
    float width;
    uint8_t b1, g1, r1, a1;
    uint8_t b2, g2, r2, a2;
    uint8_t b3, g3, r3, a3;
    float dx;
    float dy;
    uint8_t pad58[8];
} arc_blade_t;
typedef struct arc_blade_table_t {
    arc_rect_t v[3];
} arc_blade_table_t;
typedef struct arc_dust_t {
    uint8_t age;
    uint8_t b1;
    uint8_t life;
    uint8_t b3;
    uint8_t flags;
    uint8_t follow;
    uint8_t b6[2];
    uint8_t tex;
    uint8_t frame;
    uint8_t anim;
    uint8_t bB;
    uint8_t r, g, b, a;
    float size;
    float grow;
    float grav;
    float floor;
    float pos[3];
    float vel[3];
    float acc[3];
} arc_dust_t;
typedef struct {
    float x, y, z, w;
} arc_vector_t;
typedef struct {
    uint8_t cur;
    uint8_t pad1;
    uint8_t max;
    uint8_t pad3;
    uint8_t flags;
    uint8_t pad5[2];
    uint8_t segs;
    uint8_t b, g, r;
    uint8_t padB;
    uint8_t ib, ig, ir;
    uint8_t alpha;
    float radius;
    float grow;
    float width;
    arc_vector_t pos;
    arc_vector_t vel;
    arc_vector_t org;
} arc_ring_t;
typedef struct {
    float x, y, z, w;
} arc_xyz2_t;
typedef struct {
    uint8_t step;
    uint8_t pad01;
    uint8_t total;
    uint8_t pad03;
    uint8_t flags;
    uint8_t pad05[3];
    uint8_t segments;
    uint8_t index;
    uint8_t texkind;
    uint8_t texpage;
    uint8_t texmode;
    uint8_t delay;
    uint8_t target;
    uint8_t pad0F;
    uint8_t *table;
    float size;
    float radius;
    float width;
    uint8_t b0, g0, r0, a0;
    uint8_t b1, g1, r1, a1;
    arc_xyz2_t pos;
    arc_xyz2_t vel;
    int32_t rot[4];
    int32_t spin[4];
} arc_ray_t;
typedef struct {
    uint8_t cur;
    uint8_t pad1;
    uint8_t max;
    uint8_t pad3;
    uint8_t flags;
} arc_fade_t;
typedef struct arc_ribbon_t {
    uint8_t age;
    uint8_t b1;
    uint8_t life;
    uint8_t b3;
    uint8_t flags;
    uint8_t b5[3];
    uint8_t count;
    uint8_t k;
    uint8_t idx;
    uint8_t frame;
    uint8_t b5c;
    uint8_t div;
    uint8_t padE[2];
    uint8_t *pts;
    float scale;
    float f18;
    float width;
    float grow;
    uint8_t r, g, b, a;
    float pos[3];
    uint8_t pad34[4];
    float vel[3];
    uint8_t pad44[4];
    float rot[4];
} arc_ribbon_t;
typedef struct {
    float x, y, z, w;
} arc_xyz3_t;
typedef struct {
    uint8_t life;
    uint8_t pad01;
    uint8_t total;
    uint8_t pad03;
    uint8_t flags;
    uint8_t pad05[3];
    uint8_t b, g, r;
    uint8_t pad0B;
    uint8_t b2, g2, r2, a;
    float len;
    float width;
    float angle;
    float spin;
    arc_xyz3_t pos;
    arc_xyz3_t vel;
    arc_xyz3_t point;
} arc_beam_t;
extern int ShFx_GetAnmID(unsigned,int);
extern int func_0019A5C8(void);

void dotr_arc_pool(void *work,int count) {
    if(!pool.arc || !pool.out) { pool.error=-ESTALE; return; }
    static const uint8_t grid[][4]={
        {32,32,4,2},{32,32,2,4},{32,32,4,4},{32,64,8,1},{64,64,2,1},
        {64,64,2,2},{32,128,1,1},{128,64,1,1},{128,128,1,1},{64,64,1,1}
    };
    float m[16];
    RhView_GetWorldScreenMatrix(m);
    arc_dust_t *p=work;
    for(int i=0;i<count;++i,++p) {
        if(!ShFx_isTimer(p)) continue;
        p->vel[0]+=p->acc[0];
        p->vel[1]+=p->acc[1]+p->grav;
        p->vel[2]+=p->acc[2];
        for(unsigned k=0;k<3;++k) p->pos[k]+=p->vel[k];
        p->size+=p->grow;
        if(p->pos[1]<p->floor) {
            p->pos[1]=p->floor;
            if(p->flags&2) p->vel[1]*=-0.7f;
        }
        if(p->follow) {
            float pos[4]={0};
            ShFx_AdjustPoint(p,pos);
            memcpy(p->pos,pos,sizeof p->pos);
        }
        unsigned frame=p->frame;
        if(p->flags&1) {
            frame=ShFx_GetAnmID(p->anim,p->life-p->age);
            if(p->flags&4) p->flags=(p->flags&0xcf)|(func_0019A5C8()&0x30);
        }
        float depth;
        ripple_point_t c;
        if(!arc_project(m,p->pos,&c,&depth)) continue;
        if(p->anim>=10) { pool.error=-EINVAL; continue; }
        const uint8_t *g=grid[p->anim];
        if(frame>=g[2]*g[3]) continue;
        int u=frame%g[2]*g[0],v=frame/g[2]*g[1];
        arc_rect_t r={5,p->tex,p->bB,0,u,u+g[0],v,v+g[1]};
        unsigned a=!(p->flags&64) && p->age<16 ? (p->a>>4)*p->age : p->a;
        if(p->flags&128) c.q=1;
        arc_square(c,ShFx_GetDrawSize(p->size,depth),p->flags&128 ? 0 : depth,&r,
                   arc_color(p->b,p->g,p->r,a),(p->flags>>4)&3);
    }
}

void dotr_arc_smoke(void *work,int count) {
    if(!pool.arc || !pool.out) { pool.error=-ESTALE; return; }
    float m[16];
    RhView_GetWorldScreenMatrix(m);
    arc_emitter_t *e=work;
    arc_particle_t *parts=e->parts;
    for(int i=0;i<count;++i,++e) {
        if(!ShFx_isTimer(e)) continue;
        e->scale+=e->dscale;
        if(e->count>8) { pool.error=-EINVAL; return; }
        for(unsigned j=0;j<e->count;++j) {
            if(e->idx[j]<0) continue;
            arc_particle_t *p=parts+e->idx[j];
            if(p->life<2) e->idx[j]=-1;
            else e->drawn=1;
            if(!ShFx_isPartsTimer(p)) continue;
            p->vel.x+=p->acc.x;
            p->vel.y+=p->acc.y+e->grav;
            p->vel.z+=p->acc.z;
            p->pos.x+=p->vel.x;
            p->pos.y+=p->vel.y;
            p->pos.z+=p->vel.z;
            if(p->pos.y<e->floor) p->pos.y=e->floor;
            float depth;
            ripple_point_t c;
            if(!arc_project(m,&p->pos,&c,&depth)) continue;
            unsigned frame=e->size;
            if(e->flags&8) {
                uint8_t age=p->max-p->life;
                frame=((age>>(e->shift&31))&3)+2;
                if(age<3) frame=age;
                if(p->life<7) frame=7-(p->life>>(e->shift&31));
            }
            if(frame>=8) continue;
            arc_rect_t r=arc_cell(e->texid,e->sub,frame);
            if(!(e->flags&4)) { r.category=4; r.slot=2; }
            unsigned a=p->life<16 ? (e->a>>4)*p->life : e->a;
            arc_square(c,ShFx_GetDrawSize(e->scale,depth),depth,&r,
                       arc_color(e->r,e->g,e->b,a),(p->flags>>4)&3);
        }
    }
}

static void arc_screen(int top,int bottom,unsigned a,unsigned b) {
    ripple_point_t p[]={{0x6c00,top,1},{0x9400,top,1},{0x6c00,bottom,1},{0x9400,bottom,1}};
    uint32_t hi=arc_color(255,255,255,a),lo=arc_color(255,255,255,b);
    arc_emit(p,0,NULL,(uint32_t[]){hi,hi,lo,lo},0);
}

int dotr_arc_fade(void *work) {
    arc_fade_t *o=work;
    if(!pool.arc || !pool.out) { pool.error=-ESTALE; return 0; }
    if(!ShFx_isTimer(o)) return 0;
    if(!o->max) { pool.error=-EINVAL; return 0; }
    unsigned a=128;
    if((o->flags&7)==1) a=128.f/o->max*o->cur;
    if((o->flags&7)==2) a=(o->max-o->cur)*128/o->max;
    if(o->cur==1 && (o->flags&128)) {
        o->cur=o->max;
        o->flags=o->flags&1 ? 2 : 1;
    }
    if(o->flags&8) a>>=1;
    if(o->flags&16) {
        unsigned h=o->max>>1,d=o->max-o->cur;
        if(!h) { pool.error=-EINVAL; return 0; }
        unsigned edge=d>h ? (128/h)*(d>>1) : 0;
        float width=7168.f/h*(d>h ? h : d);
        arc_screen(32768.f-width,32768,edge,128);
        arc_screen(32768,32768.f+width,128,edge);
    } else arc_screen(0x7200,0x8e00,o->flags&64 ? 0 : a,o->flags&32 ? 0 : a);
    return 1;
}

static void arc_move(float m[16],void *timer,void *pos,const void *vel) {
    float xyz[3],delta[3];
    memcpy(xyz,pos,sizeof xyz);
    memcpy(delta,vel,sizeof delta);
    for(unsigned i=0;i<3;++i) xyz[i]+=delta[i];
    memcpy(pos,xyz,sizeof xyz);
    ShFx_AdjustPoint(timer,pos);
    arc_matrix(m,pos,NULL);
}

void dotr_arc_ring(void *work,int count,const void *table) {
    if(!pool.arc || !pool.out) { pool.error=-ESTALE; return; }
    arc_ring_t *o=work;
    arc_rect_t rect=arc_rect(table,0);
    for(int k=0;k<count;++k,++o) {
        if(!ShFx_isTimer(o)) continue;
        float m[16],depth;
        o->radius+=o->grow;
        arc_move(m,o,&o->pos,&o->vel);
        unsigned n=o->segs>9 ? 9 : o->segs;
        ripple_point_t c;
        if(!n || !arc_project(m,&o->org,&c,&depth)) continue;
        float radius=ShFx_GetDrawSize(o->radius,depth),w=ShFx_GetDrawSize(o->width,depth);
        if(o->flags&128) { c.q=1; depth=0; }
        unsigned a=o->alpha,b=a>>1;
        uint8_t age=o->cur<8 ? o->cur : o->max-o->cur;
        if(!(o->flags&64) && age<8) { a=(a>>3)*age; b=(b>>3)*age; }
        if(o->cur&1) {
            if((o->flags&2) && a>16) a-=16;
            if(o->flags&4) a>>=1;
        }
        uint32_t center=arc_color(o->ir,o->ig,o->ib,a);
        uint32_t rim=arc_color(o->r,o->g,o->b,0),edge=arc_color(o->r,o->g,o->b,b);
        arc_rect_t disc={.blend=o->flags&8 ? 3 : 2};
        float x=radius,y=0;
        for(unsigned i=1;i<=n*4;++i) {
            float px=x,py=y,angle=3.1415927f*((90.f/n)*i)/180.f;
            x=radius*RhMath_Cos(angle);
            y=radius*RhMath_Sin(angle);
            ripple_point_t p=arc_offset(c,px,py),q=arc_offset(c,x,y);
            arc_emit((ripple_point_t[]){c,p,q,q},depth,&disc,
                     (uint32_t[]){center,rim,rim,rim},0);
            if(o->flags&1) continue;
            for(unsigned j=0;j<2;++j) {
                float dx=j ? w : 0,dy=j ? 0 : -w;
                ripple_point_t sides[]={arc_offset(c,px+dx,py+dy),arc_offset(c,x+dx,y+dy),
                                        arc_offset(c,px-dx,py-dy),arc_offset(c,x-dx,y-dy)};
                arc_emit(sides,depth,&rect,(uint32_t[]){edge,edge,edge,edge},0);
            }
        }
    }
}

void dotr_arc_core(void *work,int count,const void *table) {
    if(!pool.arc || !pool.out) { pool.error=-ESTALE; return; }
    arc_beam_t *o=work;
    arc_rect_t rect=arc_rect(table,0);
    for(int k=0;k<count;++k,++o) {
        if(!ShFx_isTimer(o)) continue;
        float m[16],depth;
        o->angle+=o->spin;
        arc_move(m,o,&o->pos,&o->vel);
        ripple_point_t c;
        if(!arc_project(m,&o->point,&c,&depth)) continue;
        float len=ShFx_GetDrawSize(o->len,depth),w=ShFx_GetDrawSize(o->width,depth);
        unsigned a=o->a;
        if(!(o->flags&64)) {
            unsigned d=o->total-o->life;
            if(o->life<8) { len*=0.125f*o->life; a=(a>>3)*o->life; }
            else if(!(o->flags&1) && d<8) len*=0.125f*d;
        }
        uint32_t side=arc_color(o->r,o->g,o->b,a),tip=arc_color(o->r2,o->g2,o->b2,a);
        if(o->flags&128) { c.q=1; depth=0; }
        for(int j=0;j<2;++j) {
            float angle=3.1415927f*(o->angle+180.f*j)/180.f;
            float x=len*RhMath_Cos(angle),y=len*RhMath_Sin(angle);
            bool wide=shz_fabsf(x)>shz_fabsf(y);
            for(int sign=-1;sign<=1;sign+=2) {
                float dx=wide ? 0 : sign*w, dy=wide ? sign*w : 0;
                /* Add width after screen translation, before quantizing.
                 * Regrouping these float additions moves thin beam edges. */
                ripple_point_t p[]={c,arc_offset(c,dx,dy),arc_offset(c,x,y),c};
                p[0].x=(int)((c.x+x)+dx);
                p[0].y=(int)((c.y+y)+dy);
                arc_emit(p,depth,&rect,(uint32_t[]){0,side,side,tip},0);
            }
        }
    }
}

static void arc_scatter(float v[3],const uint8_t *bytes,float scale) {
    for(unsigned i=0;i<3;++i) v[i]=scale*(bytes[2*i]-bytes[2*i+1])/255.f;
}


typedef struct {
    uint8_t life,delay,max,step,flags,anchor[3];
    uint8_t slot,mode,frame,blend,b,g,r,a;
    float radius,height,grow;
    arc_position_t rot,pos;
} arc_column_t;

/* These eight members bind the complete 32x128 sheet (mode 6).
 * The PVR receives normalized coordinates with the per-corner reciprocal. */
void dotr_arc_column(void *work,int count) {
    if(!pool.arc || !pool.out) { pool.error=-ESTALE; return; }
    arc_column_t *o=work;
    for(int i=0;i<count;++i,++o) {
        if(!ShFx_isTimer(o)) continue;
        if(!o->max || o->mode!=6 || o->frame) { pool.error=-EINVAL; return; }
        int age=o->max-o->life;
        float h=o->radius-age*(o->radius/o->max),w=o->height+o->grow*age;
        float m[16],v[4][4]={{-h,-w,0,1},{h,-w,0,1},{-h,w,0,1},{h,w,0,1}};
        ShFx_AdjustPoint(o,&o->pos);
        arc_matrix(m,&o->pos,&o->rot);
        dotr_geom_transform_points(v,m,v,4);
        ripple_point_t p[4];
        unsigned j=0;
        for(;j<4;++j) {
            p[j]=ripple_project(v[j]);
            if(!p[j].q) break;
            if(o->flags&128) p[j].q=1;
        }
        if(j!=4) continue;
        float key=o->flags&128 ? 0 : (v[0][3]+v[1][3]+v[2][3]+v[3][3])*0.25f;
        unsigned a=!(o->flags&64) && o->life<8 ? (o->a>>3)*o->life : o->a;
        uint32_t c=arc_color(o->r,o->g,o->b,a);
        arc_rect_t rect={5,o->slot,o->blend,0,0,32,0,128};
        arc_emit(p,key,&rect,(uint32_t[]){c,c,c,c},0);
    }
}

typedef struct {
    uint8_t age,delay,life,step,flags,anchor[3];
    uint8_t count,index,pad[2];
    uint8_t *points;
    float scale,radius,width;
    uint8_t b0,g0,r0,a0,b1,g1,r1,a1;
    arc_position_t pos,target,velocity;
    int rot[4],spin[4];
} arc_spiral_t;

void dotr_arc_spiral(void *work,int count,const void *table) {
    if(!pool.arc || !pool.out) { pool.error=-ESTALE; return; }
    arc_spiral_t *e=work;
    for(int i=0;i<count;++i,++e) {
        if(!ShFx_isTimer(e)) continue;
        uint8_t k=e->index;
        float step=20.f+e->points[k++],angle=0;
        int age=e->life-e->age;
        float m[16],local[16],base,other;
        ripple_point_t center,target={0};
        RhView_GetWorldScreenMatrix(m);
        bool paired=e->flags&2;
        if(paired) {
            if(!arc_project(m,&e->target,&target,&other)) continue;
            RhGeom_GetScaleRotXYZTransMatrix(local,NULL,e->rot,&e->target);
        } else {
            e->pos.x+=e->velocity.x;
            e->pos.y+=e->velocity.y;
            e->pos.z+=e->velocity.z;
            for(unsigned j=0;j<3;++j) e->rot[j]=(unsigned)e->rot[j]+e->spin[j];
            ShFx_AdjustPoint(e,&e->pos);
            RhGeom_GetScaleRotXYZTransMatrix(local,NULL,e->rot,&e->pos);
        }
        if(!arc_project(m,&e->pos,&center,&base)) continue;
        RhGeom_MulMatrix(m,local);
        unsigned a=e->age<16 ? (e->a1>>4)*e->age : e->a1;
        uint32_t near=arc_color(e->r0,e->g0,e->b0,0),far=arc_color(e->r1,e->g1,e->b1,a);
        arc_rect_t rect=arc_rect(table,paired);
        float h=e->width/(base/256.f);
        for(unsigned j=0;j<e->count;++j) {
            float v[3],depth;
            if(e->flags&1) {
                arc_scatter(v,e->points+k,e->scale);
                k+=6;
            } else {
                angle+=step;
                if(angle>360) angle-=360;
                float r=e->radius*e->points[k++]/255.f;
                v[0]=r*RhMath_Cos(3.1415927f*angle/180.f);
                v[2]=r*RhMath_Sin(3.1415927f*angle/180.f);
                float half=e->scale/2;
                v[1]=half+half*e->points[k++]/255.f;
            }
            for(unsigned l=0;l<3;++l) v[l]*=age;
            ripple_point_t t;
            if(!arc_project(m,v,&t,&depth)) continue;
            float w=e->width/(depth/256.f);
            bool wide=abs(center.x-t.x)>abs(center.y-t.y);
            ripple_point_t p[4];
            if(paired) {
                p[0]=t;
                p[1]=arc_offset(t,wide ? 0 : w,wide ? w : 0);
                p[2]=center;
                p[3]=target;
            } else {
                p[0]=arc_offset(t,wide ? 0 : -w,wide ? -w : 0);
                p[1]=arc_offset(center,wide ? 0 : -h,wide ? -h : 0);
                p[2]=t;
                p[3]=center;
                p[1].q=t.q;
                p[2].q=center.q;
            }
            arc_emit(p,depth<base ? depth : base,&rect,(uint32_t[]){near,near,paired ? far : near,far},0);
        }
    }
}

/* The original 0x40-byte controller owns the motion and RNG stream.
 * Project each joint once, then reuse its endpoints for every halo. */
extern void ShFx_Vib2P(void *);
#include "dreamcast/native_math.h"
typedef struct {
    uint8_t life,pad1,total,pad3,flags,mode,selector,pad7;
    uint8_t segments,first,last,slot,cell,divisor,pad[2];
    float jitter,grow;
    uint8_t b,g,r,a;
    float start[3],end[3],velocity[3];
} arc_bolt_t;
_Static_assert(sizeof(arc_bolt_t)==0x40,"bolt work layout");

void dotr_arc_bolt(void *work,int count,const void *table) {
    if(!pool.arc || !pool.out) { pool.error=-ESTALE; return; }
    arc_bolt_t *e=work;
    for(int i=0;i<count;++i,++e) {
        if(!ShFx_isTimer(e)) continue;
        if(!e->segments || e->segments>16 || !e->divisor || e->cell>=2) {
            pool.error=-EINVAL;
            return;
        }
        float points[17][3],m[16];
        struct {
            int count;
            float amplitude,start[3],end[3];
            float *points;
        } path={.count=e->segments,.amplitude=e->jitter,.points=points[0]};
        if(e->mode) {
            float pos[4]={0};
            e->selector=e->first;
            ShFx_AdjustPoint(e,pos);
            memcpy(path.start,pos,sizeof path.start);
            if(e->flags&2) {
                for(int j=0;j<3;++j) path.end[j]=pos[j]+e->start[j];
            } else {
                e->selector=e->last;
                ShFx_AdjustPoint(e,pos);
                memcpy(path.end,pos,sizeof path.end);
            }
        } else {
            for(int j=0;j<3;++j) {
                path.start[j]=(e->start[j]+=e->velocity[j]);
                path.end[j]=(e->end[j]+=e->velocity[j]);
            }
        }
        RhView_GetWorldScreenMatrix(m);
        ShFx_Vib2P(&path);
        arc_rect_t r=arc_rect(table,e->cell);
        r.category=5;
        r.slot=e->slot;
        uint32_t c=arc_color(e->r,e->g,e->b,e->a);
        int start=!(e->flags&4) && e->life<path.count ? path.count-e->life : 0;
        int end=path.count;
        if((e->flags&1) && e->total-e->life<end) end=e->total-e->life;
        if(start>=end) continue;
        ripple_point_t a,b;
        float d,h;
        bool visible=arc_project(m,points[start],&b,&h);
        for(int j=start;j<end;++j) {
            bool prev=visible;
            a=b; d=h;
            visible=arc_project(m,points[j+1],&b,&h);
            if(!prev || !visible) continue;
            float dx=abs(a.x-b.x),dy=abs(a.y-b.y);
            float w=dotr_sqrtf(dx*dx+dy*dy)/e->divisor;
            float key=d<h ? d : h;
            if(e->flags&128) { key=0; a.q=b.q=1; }
            for(int k=0;k<=(e->life&3);++k) {
                w+=k*(w*e->grow);
                float x=dx>dy ? 0 : w,y=dx>dy ? w : 0;
                ripple_point_t p[]={arc_offset(a,-x,-y),arc_offset(b,-x,-y),
                                    arc_offset(a,x,y),arc_offset(b,x,y)};
                static const unsigned flip[]={0,3,1,2};
                unsigned f=flip[(e->life+j)&3];
                arc_emit((ripple_point_t[]){p[f],p[f^1],p[f^2],p[f^3]},key,&r,
                         (uint32_t[]){c,c,c,c},0);
            }
        }
    }
}

typedef struct {
    uint8_t age,pad,life,mask,flags,follow,ref[2],slot,b9,blend,b11,r,g,b,a;
    float size;
    int range;
    float pos[3],velocity[3],offset[3];
} arc_spark_t;
_Static_assert(sizeof(arc_spark_t)==0x3c,"spark work layout");

void dotr_arc_spark(void *work,int count) {
    if(!pool.arc || !pool.out) { pool.error=-ESTALE; return; }
    arc_spark_t *p=work;
    for(int i=0;i<count;++i,++p) {
        if(!ShFx_isTimer(p)) continue;
        for(unsigned j=0;j<3;++j) p->pos[j]+=p->velocity[j];
        unsigned tick=p->mask&(p->life-p->age);
        if(!tick || p->life-1==p->age) {
            if(p->follow) {
                float v[4]={0};
                ShFx_AdjustPoint(p,v);
                memcpy(p->pos,v,sizeof p->pos);
            }
            if(p->range<=0) { pool.error=-EINVAL; return; }
            for(int j=0;j<3;++j)
                p->offset[j]=((func_0019A5C8()>>4)%p->range-(p->range>>1))/100.f;
        }
        unsigned frame=p->age<4 ? 7u-p->age : tick&7u;
        if((p->flags&1) && !frame)
            p->flags=(p->flags&0xc7)|(func_0019A5C8()&0x30);
        float pos[3],m[16],depth;
        for(unsigned j=0;j<3;++j) pos[j]=p->pos[j]+p->offset[j];
        RhView_GetWorldScreenMatrix(m);
        ripple_point_t c;
        if(!arc_project(m,pos,&c,&depth)) continue;
        if(p->flags&128) c.q=1;
        unsigned a=!(p->flags&64) && p->age<8 ? (p->a>>3)*p->age : p->a;
        arc_rect_t r=arc_cell(p->slot,p->blend,frame);
        arc_square(c,ShFx_GetDrawSize(p->size,depth),0,&r,arc_color(p->b,p->g,p->r,a),(p->flags>>4)&3);
    }
}

void dotr_arc_needle(void *work,int count,const void *table) {
    if(!pool.arc || !pool.out) { pool.error=-ESTALE; return; }
    arc_ray_t *o=work;
    for(int k=0;k<count;++k,++o) {
        if(!ShFx_isTimer(o)) continue;
        arc_rect_t r=o->flags&4 ? arc_cell(o->texkind,o->texpage,o->texmode) : arc_rect(table,0);
        if(!(o->flags&2)) { r.right-=16; r.bottom-=16; }
        int span=o->total-(o->step<o->delay ? o->delay : o->step);
        o->pos.x+=o->vel.x;
        o->pos.y+=o->vel.y;
        o->pos.z+=o->vel.z;
        for(unsigned i=0;i<3;++i) o->rot[i]=(unsigned)o->rot[i]+o->spin[i];
        ShFx_AdjustPoint(o,&o->pos);
        if(o->flags&8) {
            float p[4]={0};
            SzEffect_GetRef2(SzEffect_GetFrom(),o->target,p);
            p[0]-=o->pos.x; p[1]-=o->pos.y; p[2]-=o->pos.z;
            ShFx_Vec2Rot(p,o->rot);
        }
        float m[16],base,angle=0;
        arc_matrix(m,&o->pos,o->rot);
        ripple_point_t c;
        if(!arc_project(m,(float[]){0,0,0},&c,&base)) continue;
        unsigned a=o->a0,b=o->a1;
        uint8_t idx=o->index;
        if(o->step<8 && !(o->flags&64)) { a=(a>>3)*o->step; b=(b>>3)*o->step; }
        uint32_t first=arc_color(o->r0,o->g0,o->b0,a);
        uint32_t colors[]={first,first,arc_color(o->r1,o->g1,o->b1,a),arc_color(o->r1,o->g1,o->b1,b)};
        for(unsigned j=0;j<o->segments;++j) {
            float v[3],depth;
            if(o->flags&1) {
                arc_scatter(v,o->table+idx,o->size);
                idx+=6;
            } else {
                angle+=17;
                if(angle>360) angle-=360;
                float radius=o->radius*o->table[idx++]/255.f;
                v[0]=radius*RhMath_Cos(3.1415927f*angle/180.f);
                v[2]=radius*RhMath_Sin(3.1415927f*angle/180.f);
                v[1]=o->size*0.5f;
                v[1]+=v[1]*(o->table[idx++]/255.f);
            }
            for(unsigned i=0;i<3;++i) v[i]*=span;
            ripple_point_t t;
            if(!arc_project(m,v,&t,&depth)) continue;
            float w=ShFx_GetDrawSize(o->width,depth);
            float key=depth<base ? depth : base;
            if(o->flags&128) { key=0; c.q=t.q=1; }
            bool wide=abs(c.x-t.x)>abs(c.y-t.y);
            float dx=wide ? 0 : w, dy=wide ? w : 0;
            ripple_point_t p[]={arc_offset(t,t.x<c.x ? -dy : dy,t.y<c.y ? -dx : dx),
                                arc_offset(t,-dx,-dy),arc_offset(t,dx,dy),c};
            p[2].q=c.q;
            arc_emit(p,key,&r,colors,0);
        }
    }
}

void dotr_arc_ribbon(void *work,int count,const void *table) {
    if(!pool.arc || !pool.out) { pool.error=-ESTALE; return; }
    arc_ribbon_t *o=work;
    for(int i=0;i<count;++i,++o) {
        if(!ShFx_isTimer(o)) continue;
        float m[16],angle=0;
        for(unsigned j=0;j<3;++j) o->pos[j]+=o->vel[j];
        ShFx_AdjustPoint(o,o->pos);
        arc_matrix(m,o->pos,o->rot);
        int age=o->life-o->age;
        arc_rect_t r;
        if(o->flags&4) {
            unsigned frame=o->frame;
            if(o->flags&8) frame=o->age<4 ? 7-o->age : age&7;
            if(frame>=8) continue;
            r=arc_cell(o->idx,o->b5c,frame);
        } else {
            if(o->idx>=4) { pool.error=-EINVAL; return; }
            r=arc_rect(table,o->idx);
        }
        uint32_t color=arc_color(o->b,o->g,o->r,o->age<8 ? (o->a>>3)*o->age : o->a);
        uint8_t k=o->k;
        for(unsigned j=0;j<o->count;++j) {
            float v[4]={0},t[3],d0,d1;
            if(o->flags&1) {
                arc_scatter(v,o->pts+k,o->scale);
                k+=6;
            } else {
                angle+=17;
                if(angle>360) angle-=360;
                float a=o->pts[k++]/255.f,b=o->f18*o->pts[k++]/255.f;
                v[0]=a*b*RhMath_Cos(3.1415927f*angle/180.f);
                v[1]=a*o->scale;
                v[2]=a*b*RhMath_Sin(3.1415927f*angle/180.f);
            }
            float width=o->width+o->grow*age;
            if(o->div>1 && o->scale!=0) width/=1.f+RhGeom_GetVectorScalor(v)/(o->scale/o->div);
            for(unsigned l=0;l<3;++l) t[l]=v[l]*age;
            ripple_point_t a,b;
            if(!arc_project(m,t,&a,&d0)) continue;
            float w=ShFx_GetDrawSize(width,d0);
            if(!(o->flags&2)) { arc_square(a,w,d0,&r,color,0); continue; }
            for(unsigned l=0;l<3;++l) t[l]+=4*v[l];
            if(!arc_project(m,t,&b,&d1)) continue;
            float h=ShFx_GetDrawSize(width,d1);
            bool wide=abs(a.x-b.x)>abs(a.y-b.y);
            ripple_point_t p[]={arc_offset(a,wide ? 0 : -w,wide ? -w : 0),
                                arc_offset(a,wide ? 0 : w,wide ? w : 0),
                                arc_offset(b,wide ? 0 : -h,wide ? -h : 0),
                                arc_offset(b,wide ? 0 : h,wide ? h : 0)};
            arc_emit(p,d0,&r,(uint32_t[]){color,color,color,color},0);
        }
    }
}

extern int ShFx_GetTempIndex(void *,int,int);
extern void ShFx_initPartsTimer(void *,int,int);
extern int ShFx_Spline(void *);

static arc_position_t arc_mix(arc_position_t a,arc_position_t b,float t) {
    return (arc_position_t){a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),a.z+t*(b.z-a.z),1};
}

static void arc_trail(float m[16],arc_blade_t *o,arc_spline_t s[2],
                      const void *table,const void *line,const void *tip) {
    int segs=(s[0].n-1)*4;
    if(segs<=1) return;
    if(o->type>=3) { pool.error=-EINVAL; return; }
    arc_rect_t face=arc_rect(table,o->type);
    if(o->type && o->vset) face.bottom=o->vset;
    arc_rect_t edge=arc_rect(o->flags&8 ? tip : line,0);
    float a=(o->kind<8 ? o->kind*o->a1/8.f : o->a1)/segs;
    float b=(o->kind<8 ? o->kind*o->a3/8.f : o->a3)/segs;
    unsigned lines=o->flags&4 ? 3 : o->flags&2 ? 1 : 0;
    arc_position_t *base=s[1].out;
    for(int k=0;k<segs-1;++k) {
        arc_position_t left=arc_mix(base[k],s[0].out[k],o->t1);
        arc_position_t right=arc_mix(base[k+1],s[0].out[k+1],o->t1);
        if(o->flags&1) {
            ripple_point_t p[4];
            float depth;
            if(arc_project(m,&left,p,&depth) && arc_project(m,&right,p+1,&depth) &&
               arc_project(m,base+k,p+2,&depth) && arc_project(m,base+k+1,p+3,&depth)) {
                uint32_t far=arc_color(o->r2,o->g2,o->b2,0);
                uint32_t colors[]={arc_color(o->r1,o->g1,o->b1,a*(segs-k)),
                                   arc_color(o->r1,o->g1,o->b1,a*(segs-k-1)),far,far};
                arc_emit(p,0,&face,colors,0);
            }
        }
        for(unsigned j=0;j<lines;++j) {
            arc_position_t u=left,v=o->flags&8 ? arc_mix(left,right,o->t2) : right;
            int sign=j==1 ? 1 : j==2 ? -1 : 0;
            u.x+=sign*o->dx; u.y+=sign*o->dy;
            v.x+=sign*o->dx; v.y+=sign*o->dy;
            ripple_point_t p,q;
            float depth,other;
            if(!arc_project(m,&u,&p,&depth) || !arc_project(m,&v,&q,&other)) continue;
            float w=o->width/(depth/256.f),h=o->flags&8 ? 0 : w;
            uint32_t c=arc_color(o->r3,o->g3,o->b3,k ? b*(segs-k) : 0);
            uint32_t d=arc_color(o->r3,o->g3,o->b3,b*(segs-k-1));
            uint32_t colors[]={c,c,d,d};
            arc_emit((ripple_point_t[]){arc_offset(p,0,w),arc_offset(p,0,-w),
                                        arc_offset(q,0,h),arc_offset(q,0,-h)},0,&edge,colors,0);
            arc_emit((ripple_point_t[]){arc_offset(p,-w,0),arc_offset(p,w,0),
                                        arc_offset(q,-h,0),arc_offset(q,h,0)},0,&edge,colors,0);
        }
    }
}

void dotr_arc_blade(void *work,int count,const void *table,const void *line,const void *tip) {
    if(!pool.arc || !pool.out) { pool.error=-ESTALE; return; }
    arc_blade_t *o=work;
    arc_pool_t *points=o->pool;
    for(int i=0;i<count;++i,++o) {
        if(!ShFx_isTimer(o)) continue;
        if(o->count>8) { pool.error=-EINVAL; return; }
        float m[16];
        RhView_GetWorldScreenMatrix(m);
        arc_position_t pos[2]={{0}};
        o->b5=1;
        o->b6=o->selA;
        ShFx_AdjustPoint(o,pos);
        o->b6=o->selB;
        ShFx_AdjustPoint(o,pos+1);
        for(unsigned j=0;j<2;++j) {
            int16_t *idx=o->idx[j];
            for(int k=o->count;k>0;--k) {
                if(idx[k-1]>=0) points[idx[k-1]].kind=o->kind;
                idx[k]=idx[k-1];
            }
            if(idx[o->count]>=0) {
                points[idx[o->count]].kind=0;
                idx[o->count]=-1;
            }
        }
        if(!o->kind) continue;
        arc_spline_t s[2];
        for(unsigned j=0;j<2;++j) {
            int index=ShFx_GetTempIndex(points,sizeof *points,o->slot);
            o->idx[j][0]=index<0 ? -1 : index;
            if(index>=0) {
                ShFx_initPartsTimer(points+index,o->kind,0);
                points[index].x=pos[j].x;
                points[index].y=pos[j].y;
                points[index].z=pos[j].z;
            }
            s[j].n=0;
            for(unsigned k=0;k<o->count;++k) {
                if(o->idx[j][k]<0) continue;
                arc_pool_t *p=points+o->idx[j][k];
                int n=s[j].n++;
                s[j].x[n]=p->x;
                s[j].y[n]=p->y;
                s[j].z[n]=p->z;
            }
        }
        if(s[0].n==s[1].n && ShFx_Spline(s) && ShFx_Spline(s+1))
            arc_trail(m,o,s,table,line,tip);
    }
}
